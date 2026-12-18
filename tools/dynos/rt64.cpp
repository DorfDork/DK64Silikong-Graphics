#include "dynos.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <unordered_map>
#include <unordered_set>

#define XXH_INLINE_ALL
#include "xxhash.h"

namespace fs = std::filesystem;

#define RDP_TMEM_BYTES 4096
#define RDP_TMEM_MASK8 4095
#define RDP_TMEM_MASK16 2047
#define RDP_TMEM_WORDS (RDP_TMEM_BYTES / 8)
#define RDP_TILES 8
#define TMEM_HASH_VERSION 5

struct LoadTile {
    u8 fmt;
    u8 siz;
    u16 line;
    u16 tmem;
    u8 palette;
    u8 cmt;
    u8 cms;
    u8 maskt;
    u8 masks;
    u16 uls;
    u16 ult;
    u16 lrs;
    u16 lrt;
};

struct LoadTexture {
    const Node *node;
    u32 address;
    u8 siz;
    u16 width;
};

struct TextureLoad {
    bool block;
    LoadTile tile;
    u8 siz;
};

struct RdpWalker {
    u8 tmem[RDP_TMEM_BYTES];
    const Node *tmemOwners[RDP_TMEM_WORDS];

    LoadTile tiles[RDP_TILES];
    LoadTexture texture;
    u32 otherModeH;
    u8 textureTile;
    std::map<u64, const Node *> hashes;
    std::unordered_map<const Node *, std::unordered_map<u32, const Relocation *>> relocations;
    std::unordered_map<const Node *, bool> warned;
    u32 depth;

    std::unordered_map<const Node *, TextureLoad> lastLoads;
    std::unordered_map<const Node *, TextureSize> *sizes;
};

static u8 read_texture(const LoadTexture &texture, u32 address) {
    if (texture.node == NULL || address >= texture.node->data.size()) {
        return 0;
    }
    return texture.node->data[address];
}

static void load_word(RdpWalker &walker, u32 tmemAddress, u32 tmemXorMask, u32 textureAddress, bool rgba32, bool tlut) {
    const u32 offsetMask = tlut ? 0x1 : 0x7;
    const LoadTexture &texture = walker.texture;
    u8 *tmem = walker.tmem;

    if (rgba32) {
        const u32 upperTmem = RDP_TMEM_BYTES >> 1;
        tmem[(tmemAddress + 0) ^ tmemXorMask] = read_texture(texture, textureAddress + (0 & offsetMask));
        tmem[(tmemAddress + 1) ^ tmemXorMask] = read_texture(texture, textureAddress + (1 & offsetMask));
        tmem[(tmemAddress + 2) ^ tmemXorMask] = read_texture(texture, textureAddress + (4 & offsetMask));
        tmem[(tmemAddress + 3) ^ tmemXorMask] = read_texture(texture, textureAddress + (5 & offsetMask));
        tmem[((tmemAddress + 0) ^ tmemXorMask) | upperTmem] = read_texture(texture, textureAddress + (2 & offsetMask));
        tmem[((tmemAddress + 1) ^ tmemXorMask) | upperTmem] = read_texture(texture, textureAddress + (3 & offsetMask));
        tmem[((tmemAddress + 2) ^ tmemXorMask) | upperTmem] = read_texture(texture, textureAddress + (6 & offsetMask));
        tmem[((tmemAddress + 3) ^ tmemXorMask) | upperTmem] = read_texture(texture, textureAddress + (7 & offsetMask));
        walker.tmemOwners[(tmemAddress ^ tmemXorMask) >> 3] = texture.node;
        walker.tmemOwners[((tmemAddress ^ tmemXorMask) | upperTmem) >> 3] = texture.node;
    } else {
        for (u32 i = 0; i < 8; i++) {
            tmem[(tmemAddress + i) ^ tmemXorMask] = read_texture(texture, textureAddress + (i & offsetMask));
        }
        walker.tmemOwners[(tmemAddress ^ tmemXorMask) >> 3] = texture.node;
    }
}

static void load_to_tmem(RdpWalker &walker, bool rgba32, bool block, bool tlut, u32 textureStart, u32 textureStride,
                         u32 tmemStart, u32 tmemStride, u32 wordsPerRow, u32 rowCount, u32 dxtIncrement) {
    const u32 dxtSwap = 0x800;
    const u32 tmemMask = rgba32 ? RDP_TMEM_MASK16 : RDP_TMEM_MASK8;
    const u32 tmemAdvance = rgba32 ? 0x4 : 0x8;
    const u32 textureAdvance = tlut ? 0x2 : 0x8;
    u32 textureAddress = 0;
    u32 tmemAddress = 0;
    u32 tmemXorMask = 0x0;
    u32 dxtCounter = 0x0;

    u32 textureAddressRow = textureStart;
    u32 tmemAddressRow = tmemStart & tmemMask;

    if ((tmemStride > 0) && ((wordsPerRow * tmemAdvance) <= tmemStride)) {
        s32 rowsToSkip = (s32)rowCount - (s32)((tmemMask + tmemStride) / tmemStride);
        if (rowsToSkip > 0) {
            tmemAddressRow += (tmemAddressRow + tmemStride * rowsToSkip) & tmemMask;
            textureAddressRow += textureStride * rowsToSkip;
            tmemXorMask = (rowsToSkip & 0x1) << 2;
            rowCount -= rowsToSkip;
        }
    }

    while (rowCount > 0) {
        textureAddress = textureAddressRow;
        tmemAddress = tmemAddressRow;
        for (u32 wordCount = wordsPerRow; wordCount > 0; wordCount--) {
            load_word(walker, tmemAddress, tmemXorMask, textureAddress, rgba32, tlut);
            if (block) {
                dxtCounter += dxtIncrement;
                while (dxtCounter >= dxtSwap) {
                    tmemAddress = (tmemAddress + tmemStride) & tmemMask;
                    dxtCounter -= dxtSwap;
                    tmemXorMask ^= 0x4;
                }
            }
            textureAddress += textureAdvance;
            tmemAddress = (tmemAddress + tmemAdvance) & tmemMask;
        }

        tmemAddressRow = (tmemAddressRow + tmemStride) & tmemMask;
        textureAddressRow += textureStride;
        tmemXorMask ^= 0x4;
        rowCount--;
    }
}

static bool is_rgba32(const LoadTile &tile) {
    return tile.siz == G_IM_SIZ_32b && tile.fmt == G_IM_FMT_RGBA;
}

static void load_tile(RdpWalker &walker, const LoadTile &tile) {
    const LoadTexture &texture = walker.texture;
    const u32 bytesOffset = (tile.uls >> 2) << texture.siz >> 1;
    const u32 bytesPerRow = texture.width << texture.siz >> 1;
    const u32 textureStart = texture.address + bytesOffset + bytesPerRow * (tile.ult >> 2);
    const u32 rowCount = 1 + ((tile.lrt >> 2) - (tile.ult >> 2));
    const u32 tileWidth = ((tile.lrs >> 2) - (tile.uls >> 2));
    const u32 wordsPerRow = (tileWidth >> (4 - tile.siz)) + 1;

    if (tile.uls > tile.lrs) {
        return;
    }
    load_to_tmem(walker, is_rgba32(tile), false, false, textureStart, bytesPerRow, tile.tmem << 3, tile.line << 3, wordsPerRow, rowCount, 0);
}

static void load_block(RdpWalker &walker, const LoadTile &tile) {
    const LoadTexture &texture = walker.texture;
    const u32 bytesOffset = tile.uls << texture.siz >> 1;
    const u32 bytesPerRow = texture.width << texture.siz >> 1;
    const u32 textureStart = texture.address + bytesOffset + bytesPerRow * tile.ult;
    const u32 wordCount = ((tile.lrs - tile.uls) >> (4 - tile.siz)) + 1;

    if (tile.uls > tile.lrs || tile.lrs >= 0x800) {
        return;
    }
    load_to_tmem(walker, is_rgba32(tile), true, false, textureStart, bytesPerRow, tile.tmem << 3, tile.line << 3, wordCount, 1, tile.lrt);
}

static void load_tlut(RdpWalker &walker, const LoadTile &tile) {
    const LoadTexture &texture = walker.texture;
    const u32 bytesOffset = (tile.uls >> 2) << texture.siz >> 1;
    const u32 bytesPerRow = texture.width << texture.siz >> 1;
    const u32 textureStart = texture.address + bytesOffset + bytesPerRow * (tile.ult >> 2);
    const u32 rowCount = 1 + ((tile.lrt >> 2) - (tile.ult >> 2));
    const u32 wordsPerRow = ((tile.lrs >> 2) - (tile.uls >> 2)) + 1;

    load_to_tmem(walker, is_rgba32(tile), false, true, textureStart, bytesPerRow, tile.tmem << 3, tile.line << 5, wordsPerRow, rowCount, 0);
}

static u64 hash_tmem(const u8 *tmem, const LoadTile &loadTile, u16 width, u16 height, u32 tlut) {
    const u32 tmemBytes = RDP_TMEM_BYTES;
    XXH3_state_t xxh3;
    XXH3_64bits_reset(&xxh3);
    const bool rgba32 = is_rgba32(loadTile);
    const bool usesTlut = tlut > 0;
    const bool halfTmem = rgba32 || usesTlut;
    const u32 tmemSize = halfTmem ? (tmemBytes >> 1) : tmemBytes;
    const u32 drawBytesPerRow = std::max<u32>((u32)width << (rgba32 ? G_IM_SIZ_16b : loadTile.siz) >> 1U, 1U);
    const u32 drawBytesTotal = (loadTile.line << 3) * (height - 1) + drawBytesPerRow;
    const u32 tmemMask = halfTmem ? RDP_TMEM_MASK16 : RDP_TMEM_MASK8;
    const u32 tmemAddress = (loadTile.tmem << 3) & tmemMask;
    u64 tlutBitset[4] = {};

    auto hashUpdate = [&](const u8 *bytes, u32 byteCount) {
        XXH3_64bits_update(&xxh3, bytes, byteCount);

        if (usesTlut) {
            if (loadTile.siz == G_IM_SIZ_4b) {
                for (u32 i = 0; i < byteCount; i++) {
                    tlutBitset[0] |= (1ULL << (bytes[i] & 0xFU));
                    tlutBitset[0] |= (1ULL << ((bytes[i] >> 4U) & 0xFU));
                }
            } else {
                for (u32 i = 0; i < byteCount; i++) {
                    tlutBitset[bytes[i] >> 6U] |= (1ULL << (bytes[i] & 0x3FU));
                }
            }
        }
    };

    auto hashTmem = [&](u32 tmemBaseAddress, u32 tmemOrAddress, u32 byteCount, bool oddRow) {
        if ((tmemBaseAddress + byteCount) > tmemSize) {
            const u32 firstBytes = (tmemSize - tmemBaseAddress);
            hashUpdate(&tmem[tmemBaseAddress | tmemOrAddress], firstBytes);
            byteCount = std::min(byteCount - firstBytes, tmemBaseAddress);
            tmemBaseAddress = 0;
        }

        if (oddRow) {
            u32 wordCount = byteCount / 8;
            if (wordCount > 0) {
                hashUpdate(&tmem[tmemBaseAddress | tmemOrAddress], wordCount * 8);
                tmemBaseAddress += wordCount * 8;
                byteCount -= wordCount * 8;
            }
            if (byteCount > 4) {
                hashUpdate(&tmem[tmemBaseAddress | tmemOrAddress], byteCount - 4);
                hashUpdate(&tmem[(tmemBaseAddress + 4) | tmemOrAddress], 4);
            } else if (byteCount > 0) {
                hashUpdate(&tmem[(tmemBaseAddress + 4) | tmemOrAddress], byteCount);
            }
        } else {
            hashUpdate(&tmem[tmemBaseAddress | tmemOrAddress], byteCount);
        }
    };

    const u32 tmemBytesPerRow = loadTile.line << 3;
    if (tmemBytesPerRow > drawBytesPerRow) {
        for (u32 i = 0; i < height; i++) {
            hashTmem((tmemAddress + i * tmemBytesPerRow) & tmemMask, 0x0, drawBytesPerRow, i & 1);
        }
        if (rgba32) {
            for (u32 i = 0; i < height; i++) {
                hashTmem((tmemAddress + i * tmemBytesPerRow) & tmemMask, tmemSize, drawBytesPerRow, i & 1);
            }
        }
    } else {
        hashTmem(tmemAddress, 0x0, drawBytesTotal, false);
        if (rgba32) {
            hashTmem(tmemAddress, tmemSize, drawBytesTotal, false);
        }
    }

    if (usesTlut) {
        const bool ci4 = (loadTile.siz == G_IM_SIZ_4b);
        const s32 paletteOffset = ci4 ? (loadTile.palette << 7) : 0;
        const s32 paletteAddress = (tmemBytes >> 1) + paletteOffset;

        if (ci4 && (tlutBitset[0] == 0xFFFF)) {
            XXH3_64bits_update(&xxh3, &tmem[paletteAddress], 0x80);
        } else {
            const u32 bitsetCount = ci4 ? 1 : 4;
            for (u32 i = 0; i < bitsetCount; i++) {
                if (tlutBitset[i] == UINT64_MAX) {
                    XXH3_64bits_update(&xxh3, &tmem[paletteAddress + i * 0x200], 0x200);
                    continue;
                }
                while (tlutBitset[i] > 0) {
                    u32 bitsetIndex = (u32)__builtin_ctzll(tlutBitset[i]);
                    u32 paletteIndex = (i * 0x40) + bitsetIndex;
                    XXH3_64bits_update(&xxh3, &tmem[paletteAddress + paletteIndex * 8], 8);
                    tlutBitset[i] &= ~(1ULL << bitsetIndex);
                }
            }
        }
    }

    XXH3_64bits_update(&xxh3, &width, sizeof(width));
    XXH3_64bits_update(&xxh3, &height, sizeof(height));
    XXH3_64bits_update(&xxh3, &tlut, sizeof(tlut));
    XXH3_64bits_update(&xxh3, &loadTile.line, sizeof(loadTile.line));
    XXH3_64bits_update(&xxh3, &loadTile.siz, sizeof(loadTile.siz));
    XXH3_64bits_update(&xxh3, &loadTile.fmt, sizeof(loadTile.fmt));
    return XXH3_64bits_digest(&xxh3);
}

static bool requires_raw_tmem(const LoadTile &tile, u16 width, u16 height, u32 tlut) {
    const u32 tmemSize = (is_rgba32(tile) || tlut > 0) ? (RDP_TMEM_BYTES >> 1) : RDP_TMEM_BYTES;
    const u32 lastRowBytes = width << std::min(tile.siz, (u8)G_IM_SIZ_16b) >> 1;
    const u32 bytesToHash = (tile.line << 3) * (height - 1) + lastRowBytes;
    return bytesToHash > tmemSize;
}

static u32 read_word(const Node *node, u32 offset) {
    const u8 *data = node->data.data() + offset;
    return ((u32)data[0] << 24) | ((u32)data[1] << 16) | ((u32)data[2] << 8) | data[3];
}

static const Relocation *find_relocation(RdpWalker &walker, const Node *node, u32 offset) {
    auto &byOffset = walker.relocations[node];
    if (byOffset.empty()) {
        for (const Relocation &relocation : node->relocations) {
            byOffset[relocation.offset] = &relocation;
        }
    }
    auto relocation = byOffset.find(offset);
    return (relocation != byOffset.end()) ? relocation->second : NULL;
}

static void get_sample_size(const LoadTile &tile, u16 *width, u16 *height) {
    const bool clampS = (tile.masks == 0) || (tile.cms & G_TX_CLAMP);
    const bool clampT = (tile.maskt == 0) || (tile.cmt & G_TX_CLAMP);
    const s32 tileWidth = clampS ? std::max((tile.lrs - tile.uls + 4) / 4, 1) : 0xFFFF;
    const s32 tileHeight = clampT ? std::max((tile.lrt - tile.ult + 4) / 4, 1) : 0xFFFF;
    const s32 maskWidth = (tile.masks > 0) ? (1 << tile.masks) : 0xFFFF;
    const s32 maskHeight = (tile.maskt > 0) ? (1 << tile.maskt) : 0xFFFF;
    *width = (u16)std::min(tileWidth, maskWidth);
    *height = (u16)std::min(tileHeight, maskHeight);
}

static void measure_tile(RdpWalker &walker, u32 tileIndex) {
    const LoadTile &tile = walker.tiles[tileIndex % RDP_TILES];
    const Node *owner = walker.tmemOwners[tile.tmem & (RDP_TMEM_WORDS - 1)];

    if (tile.line == 0 || owner == NULL || owner->pngPath.empty() || owner->pngPalette) {
        return;
    }
    auto found = walker.lastLoads.find(owner);
    if (found == walker.lastLoads.end()) {
        return;
    }

    const TextureLoad &load = found->second;
    const u32 drawBits = 4u << tile.siz;
    const u32 loadBits = 4u << load.siz;
    TextureSize size;
    if (load.block) {
        const u32 rowBits = tile.line * 64 * (is_rgba32(tile) ? 2 : 1);
        size.width = rowBits / drawBits;
        size.height = (load.tile.lrs - load.tile.uls + 1) * loadBits / rowBits;
    } else {
        size.width = ((load.tile.lrs >> 2) - (load.tile.uls >> 2) + 1) * loadBits / drawBits;
        size.height = (load.tile.lrt >> 2) - (load.tile.ult >> 2) + 1;
    }

    auto existing = walker.sizes->find(owner);
    if (existing == walker.sizes->end()) {
        walker.sizes->emplace(owner, size);
    } else if (existing->second.width != size.width || existing->second.height != size.height) {
        if (!walker.warned[owner]) {
            print_node_error(owner, "is drawn at both %ux%u and %ux%u",
                             (unsigned)existing->second.width, (unsigned)existing->second.height, (unsigned)size.width, (unsigned)size.height);
            walker.warned[owner] = true;
        }
    }
}

static void hash_tile(RdpWalker &walker, u32 tileIndex) {
    const LoadTile &tile = walker.tiles[tileIndex % RDP_TILES];
    const Node *owner = walker.tmemOwners[tile.tmem & (RDP_TMEM_WORDS - 1)];

    if (tile.line == 0 || owner == NULL || owner->hdPath.empty()) {
        return;
    }

    u16 width;
    u16 height;
    u32 tlut = walker.otherModeH & (3u << G_MDSFT_TEXTLUT);
    get_sample_size(tile, &width, &height);
    if (requires_raw_tmem(tile, width, height, tlut)) {
        if (!walker.warned[owner]) {
            fprintf(stderr, "WARNING: %s: %s: samples %ux%u which is too big for TMEM\n",
                    owner->file.c_str(), owner->name.c_str(), (unsigned)width, (unsigned)height);
            walker.warned[owner] = true;
        }
        return;
    }
    walker.hashes.emplace(hash_tmem(walker.tmem, tile, width, height, tlut), owner);
}

static void walk_display_list(RdpWalker &walker, const Node *node) {
    if (++walker.depth > 64) {
        print_node_error(node, "display lists nest more than 64 deep");
        walker.depth--;
        return;
    }

    for (u32 offset = 0; offset + sizeof(Gfx) <= node->data.size(); offset += sizeof(Gfx)) {
        u32 w0 = read_word(node, offset);
        u32 w1 = read_word(node, offset + 4);
        u32 opcode = get_bits(w0, 24, 8);
        const Relocation *pointer = find_relocation(walker, node, offset + 4);

        if (opcode == G_DL) {
            bool isDisplayList = (pointer != NULL && pointer->target->type == NODE_TYPE_DISPLAY_LIST);
            if (isDisplayList) {
                walk_display_list(walker, pointer->target);
            }
            if (isDisplayList && get_bits(w0, 16, 8) == G_DL_NOPUSH) {
                break;
            }
        } else if (opcode == G_ENDDL) {
            break;
        } else if (opcode == G_SETTIMG) {
            walker.texture.node = (pointer != NULL) ? pointer->target : NULL;
            walker.texture.address = (pointer != NULL) ? pointer->addend : 0;
            walker.texture.siz = get_bits(w0, 19, 2);
            walker.texture.width = get_bits(w0, 0, 12) + 1;
        } else if (opcode == G_SETTILE) {
            LoadTile &tile = walker.tiles[get_bits(w1, 24, 3)];
            tile.fmt = get_bits(w0, 21, 3);
            tile.siz = get_bits(w0, 19, 2);
            tile.line = get_bits(w0, 9, 9);
            tile.tmem = get_bits(w0, 0, 9);
            tile.palette = get_bits(w1, 20, 4);
            tile.cmt = get_bits(w1, 18, 2);
            tile.maskt = get_bits(w1, 14, 4);
            tile.cms = get_bits(w1, 8, 2);
            tile.masks = get_bits(w1, 4, 4);
        } else if (opcode == G_SETTILESIZE || opcode == G_LOADTILE || opcode == G_LOADBLOCK || opcode == G_LOADTLUT) {
            LoadTile &tile = walker.tiles[get_bits(w1, 24, 3)];
            tile.uls = get_bits(w0, 12, 12);
            tile.ult = get_bits(w0, 0, 12);
            tile.lrs = get_bits(w1, 12, 12);
            tile.lrt = get_bits(w1, 0, 12);
            if ((opcode == G_LOADTILE || opcode == G_LOADBLOCK) && walker.texture.node != NULL) {
                walker.lastLoads[walker.texture.node] = { opcode == G_LOADBLOCK, tile, walker.texture.siz };
            }
            if (opcode == G_LOADTILE) {
                load_tile(walker, tile);
            } else if (opcode == G_LOADBLOCK) {
                load_block(walker, tile);
            } else if (opcode == G_LOADTLUT) {
                load_tlut(walker, tile);
            }
        } else if (opcode == G_SETOTHERMODE_H) {
            u32 length = get_bits(w0, 0, 8) + 1;
            u32 shift = 32 - get_bits(w0, 8, 8) - length;
            u32 mask = (length >= 32) ? 0xFFFFFFFF : (((1u << length) - 1) << shift);
            walker.otherModeH = (walker.otherModeH & ~mask) | (w1 & mask);
        } else if (opcode == G_TEXTURE) {
            walker.textureTile = get_bits(w0, 8, 3);
        } else if (opcode == G_TRI1 || opcode == G_TRI2 || opcode == G_QUAD) {
            if (walker.sizes != NULL) {
                measure_tile(walker, walker.textureTile);
                measure_tile(walker, walker.textureTile + 1);
            } else {
                hash_tile(walker, walker.textureTile);
                hash_tile(walker, walker.textureTile + 1);
            }
        }
    }
    walker.depth--;
}

static std::unique_ptr<RdpWalker> new_walker(std::unordered_map<const Node *, TextureSize> *sizes) {
    auto walker = std::make_unique<RdpWalker>();

    walker->texture.width = 1;
    walker->sizes = sizes;
    return walker;
}

bool rt64_find_loaded_sizes(const std::vector<Model> &models, std::unordered_map<const Node *, TextureSize> &sizes) {
    u32 errorCount = get_error_count();

    for (const Model &model : models) {
        for (const Node *root : { model.dl1, model.dl2 }) {
            if (root != NULL) {
                walk_display_list(*new_walker(&sizes), root);
            }
        }
    }
    return get_error_count() == errorCount;
}

static bool write_pack_json(const std::string &path, const std::vector<std::pair<u64, std::string>> &entries) {
    FILE *file = fopen(path.c_str(), "w");

    if (file == NULL) {
        print_error("cannot write %s", path.c_str());
        return false;
    }
    fprintf(file,
        "{\n"
        "    \"configuration\": {\n"
        "        \"autoPath\": \"rt64\",\n"
        "        \"configurationVersion\": 3,\n"
        "        \"defaultOperation\": \"stream\",\n"
        "        \"defaultShift\": \"half\",\n"
        "        \"hashVersion\": %d\n"
        "    },\n"
        "    \"extraFiles\": [],\n"
        "    \"operationFilters\": [],\n"
        "    \"shiftFilters\": [],\n"
        "    \"textures\": [\n",
        TMEM_HASH_VERSION);
    for (size_t i = 0; i < entries.size(); i++) {
        fprintf(file,
            "        {\n"
            "            \"hashes\": {\n"
            "                \"rice\": \"\",\n"
            "                \"rt64\": \"%016llx\"\n"
            "            },\n"
            "            \"path\": \"%s\"\n"
            "        }%s\n",
            (unsigned long long)entries[i].first, entries[i].second.c_str(), (i + 1 < entries.size()) ? "," : "");
    }
    fprintf(file, "    ]\n}\n");
    fclose(file);
    return true;
}

static bool same_hd_image(const Node *a, const Node *b) {
    std::string contentsA;
    std::string contentsB;

    if (a->hdPath == b->hdPath) {
        return true;
    }
    return read_file(a->hdPath, &contentsA) && read_file(b->hdPath, &contentsB) && contentsA == contentsB;
}

bool rt64_write_texture_pack(const std::vector<GfxData *> &gfxDatas, const std::vector<Model> &models,
                             const std::string &packDir, std::vector<std::string> &packFiles) {
    std::map<u64, const Node *> hashes;
    std::unordered_set<const Node *> drawn;
    std::error_code error;
    u32 errorCount = get_error_count();

    fs::remove_all(packDir, error);
    for (const Model &model : models) {
        for (const Node *root : { model.dl1, model.dl2 }) {
            if (root == NULL) {
                continue;
            }

            auto walker = new_walker(NULL);
            walk_display_list(*walker, root);
            for (const auto &hash : walker->hashes) {
                auto existing = hashes.find(hash.first);
                if (existing != hashes.end() && !same_hd_image(existing->second, hash.second)) {
                    print_node_error(hash.second, "has the same hash as %s but a different HD image", existing->second->name.c_str());
                }
                hashes.emplace(hash);
                drawn.insert(hash.second);
            }
        }
    }
    if (get_error_count() != errorCount) {
        return false;
    }

    for (const GfxData *gfxData : gfxDatas) {
        for (const Node *node : gfxData->parsedNodes) {
            if (!node->hdPath.empty() && drawn.count(node) == 0) {
                fprintf(stderr, "WARNING: %s: %s: is never drawn so its HD image was skipped\n", node->file.c_str(), node->name.c_str());
            }
        }
    }
    if (hashes.empty()) {
        return true;
    }

    fs::create_directories(packDir, error);
    std::vector<std::pair<u64, std::string>> entries;
    std::unordered_map<const Node *, bool> copied;
    for (const auto &hash : hashes) {
        const Node *node = hash.second;
        if (!copied[node]) {
            std::string path = packDir + "/" + node->name + ".png";
            if (!fs::copy_file(node->hdPath, path, fs::copy_options::overwrite_existing, error)) {
                print_node_error(node, "cannot copy %s to %s", node->hdPath.c_str(), path.c_str());
                return false;
            }
            copied[node] = true;
            packFiles.push_back(path);
        }
        entries.emplace_back(hash.first, node->name);
    }

    std::string jsonPath = packDir + "/rt64.json";
    if (!write_pack_json(jsonPath, entries)) {
        return false;
    }
    packFiles.push_back(jsonPath);
    printf("Wrote %s with %zu HD textures for %zu hashes\n", jsonPath.c_str(), copied.size(), entries.size());
    return true;
}
