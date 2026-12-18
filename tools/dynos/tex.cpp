#include "dynos.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>

extern "C" {
#include "n64graphics.h"
}

#define INCLUDE_PREFIX "#include"
#define INC_C_SUFFIX ".inc.c"
#define PAL_SUFFIX ".pal"

enum TextureType {
    TEXTURE_TYPE_NONE,
    TEXTURE_TYPE_RGBA,
    TEXTURE_TYPE_IA,
    TEXTURE_TYPE_I,
    TEXTURE_TYPE_CI,
};

static void write_element(std::vector<u8> &data, u64 value, u32 elementSize) {
    for (u32 i = 0; i < elementSize; i++) {
        data.push_back((u8)(value >> (8 * (elementSize - 1 - i))));
    }
}

static void parse_values(GfxData *gfxData, Node *node, const std::vector<std::string> &tokens) {
    for (const std::string &token : tokens) {
        s64 value = 0;

        if (!parse_value(gfxData, token, &value)) {
            print_node_error(node, "unknown value %s", token.c_str());
            return;
        }
        write_element(node->data, (u64)value, node->elementSize);
    }
}

static std::vector<u8> downscale(const u8 *pixels, s32 channelCount, s32 sourceWidth, s32 sourceHeight, s32 width, s32 height) {
    std::vector<u8> result(width * height * channelCount);

    for (s32 y = 0; y < height; y++) {
        s32 y0 = y * sourceHeight / height;
        s32 y1 = std::max((y + 1) * sourceHeight / height, y0 + 1);
        for (s32 x = 0; x < width; x++) {
            s32 x0 = x * sourceWidth / width;
            s32 x1 = std::max((x + 1) * sourceWidth / width, x0 + 1);
            for (s32 channel = 0; channel < channelCount; channel++) {
                u32 sum = 0;
                for (s32 sy = y0; sy < y1; sy++) {
                    for (s32 sx = x0; sx < x1; sx++) {
                        sum += pixels[(sy * sourceWidth + sx) * channelCount + channel];
                    }
                }
                u32 count = (u32)((y1 - y0) * (x1 - x0));
                result[(y * width + x) * channelCount + channel] = (u8)((sum + count / 2) / count);
            }
        }
    }
    return result;
}

static bool convert_png(Node *node, const std::string &pngPath, const std::string &format, bool palette, u32 *width, u32 *height,
                        bool *scaled, std::vector<u8> &raw) {
    static const struct {
        const char *name;
        TextureType type;
        s32 depth;
    } sFormats[] = {
        { "rgba16", TEXTURE_TYPE_RGBA, 16 }, { "rgba32", TEXTURE_TYPE_RGBA, 32 },
        { "ia1",    TEXTURE_TYPE_IA, 1 },    { "ia4",    TEXTURE_TYPE_IA, 4 },   { "ia8", TEXTURE_TYPE_IA, 8 }, { "ia16", TEXTURE_TYPE_IA, 16 },
        { "i4",     TEXTURE_TYPE_I, 4 },     { "i8",     TEXTURE_TYPE_I, 8 },
        { "ci4",    TEXTURE_TYPE_CI, 4 },    { "ci8",    TEXTURE_TYPE_CI, 8 },
    };
    TextureType type = TEXTURE_TYPE_NONE;
    s32 depth = 0;
    int pngWidth = 0;
    int pngHeight = 0;

    for (const auto &entry : sFormats) {
        if (format == entry.name) {
            type = entry.type;
            depth = entry.depth;
        }
    }
    if (type == TEXTURE_TYPE_NONE) {
        print_node_error(node, "unknown texture format .%s in %s", format.c_str(), pngPath.c_str());
        return false;
    }
    if (palette && type != TEXTURE_TYPE_CI) {
        print_node_error(node, "%s has a palette but is not CI", pngPath.c_str());
        return false;
    }

    bool isRgba = (type == TEXTURE_TYPE_RGBA || type == TEXTURE_TYPE_CI);
    void *image = isRgba ? (void *)png2rgba(pngPath.c_str(), &pngWidth, &pngHeight) : (void *)png2ia(pngPath.c_str(), &pngWidth, &pngHeight);
    if (image == NULL) {
        print_node_error(node, "cannot read %s", pngPath.c_str());
        return false;
    }
    s32 channelCount = isRgba ? (s32)sizeof(rgba) : (s32)sizeof(ia);
    std::vector<u8> pixels((const u8 *)image, (const u8 *)image + pngWidth * pngHeight * channelCount);
    free(image);

    if (*width == 0) {
        *width = pngWidth;
        *height = pngHeight;
    }
    *scaled = (*width != (u32)pngWidth || *height != (u32)pngHeight);
    if (*scaled) {
        if (*width > (u32)pngWidth || *height > (u32)pngHeight) {
            print_node_error(node, "%s is %dx%d but loaded at %ux%u", pngPath.c_str(), pngWidth, pngHeight, (unsigned)*width,
                             (unsigned)*height);
            return false;
        }
        if (type == TEXTURE_TYPE_CI) {
            print_node_error(node, "CI texture %s is %dx%d but loaded at %ux%u", pngPath.c_str(), pngWidth, pngHeight, (unsigned)*width,
                             (unsigned)*height);
            return false;
        }
        pixels = downscale(pixels.data(), channelCount, pngWidth, pngHeight, *width, *height);
    }
    s32 targetWidth = (s32)*width;
    s32 targetHeight = (s32)*height;

    if (!isRgba) {
        raw.assign((targetWidth * targetHeight * depth + 7) / 8, 0);
        const ia *iaPixels = (const ia *)pixels.data();
        s32 length = (type == TEXTURE_TYPE_IA) ? ia2raw(raw.data(), iaPixels, targetWidth, targetHeight, depth)
                                               : i2raw(raw.data(), iaPixels, targetWidth, targetHeight, depth);
        if (length <= 0) {
            print_node_error(node, "cannot convert %s", pngPath.c_str());
            return false;
        }
        return true;
    }

    s32 rawDepth = (type == TEXTURE_TYPE_CI) ? 16 : depth;
    std::vector<u8> texels((targetWidth * targetHeight * rawDepth + 7) / 8);
    s32 length = rgba2raw(texels.data(), (const rgba *)pixels.data(), targetWidth, targetHeight, rawDepth);
    if (length <= 0) {
        print_node_error(node, "cannot convert %s", pngPath.c_str());
        return false;
    }
    if (type == TEXTURE_TYPE_RGBA) {
        raw = texels;
        return true;
    }

    palette_t paletteData = {};
    paletteData.max = 1 << depth;
    std::vector<u8> indices(targetWidth * targetHeight * depth / 8);
    if (!raw2ci(indices.data(), &paletteData, texels.data(), length, depth)) {
        print_node_error(node, "%s has more than %d colors", pngPath.c_str(), paletteData.max);
        return false;
    }
    if (!palette) {
        raw = indices;
        return true;
    }
    raw.clear();
    for (s32 i = 0; i < paletteData.max; i++) {
        write_u16_be(raw, paletteData.data[i]);
    }
    return true;
}

static void convert_node_png(Node *node, u32 width, u32 height) {
    std::vector<u8> raw;
    bool scaled = false;

    if (!convert_png(node, node->pngPath, node->pngFormat, node->pngPalette, &width, &height, &scaled, raw)) {
        return;
    }
    node->pngWidth = width;
    node->pngHeight = height;
    if (scaled && !node->pngPalette) {
        node->hdPath = node->pngPath;
    }
    for (size_t i = 0; i < raw.size(); i += node->elementSize) {
        u64 value = 0;
        for (u32 j = 0; j < node->elementSize; j++) {
            value = (value << 8) | ((i + j < raw.size()) ? raw[i + j] : 0);
        }
        write_element(node->data, value, node->elementSize);
    }
}

void tex_convert_pngs(const std::vector<GfxData *> &gfxDatas, const std::unordered_map<const Node *, TextureSize> &loadedSizes) {
    for (const GfxData *gfxData : gfxDatas) {
        std::unordered_map<std::string, const Node *> textures;
        for (Node *node : gfxData->parsedNodes) {
            if (node->pngPath.empty() || node->pngPalette) {
                continue;
            }
            auto size = loadedSizes.find(node);
            u32 width = (size != loadedSizes.end()) ? size->second.width : 0;
            u32 height = (size != loadedSizes.end()) ? size->second.height : 0;
            convert_node_png(node, width, height);
            textures[node->pngPath] = node;
        }

        for (Node *node : gfxData->parsedNodes) {
            if (node->pngPath.empty() || !node->pngPalette) {
                continue;
            }
            auto texture = textures.find(node->pngPath);
            if (texture == textures.end()) {
                convert_node_png(node, 0, 0);
            } else {
                convert_node_png(node, texture->second->pngWidth, texture->second->pngHeight);
            }
        }
    }
}

static void parse_include(GfxData *gfxData, Node *node, const std::string &includePath) {
    std::string path = gfxData->srcRoot + "/" + includePath;
    std::string contents;

    if (read_file(path, &contents)) {
        std::vector<std::string> tokens;
        read_tokens(contents, tokens);
        parse_values(gfxData, node, tokens);
        return;
    }

    if (!ends_with(includePath, INC_C_SUFFIX)) {
        print_node_error(node, "cannot open %s", path.c_str());
        return;
    }
    std::string base = includePath.substr(0, includePath.size() - strlen(INC_C_SUFFIX));
    bool palette = ends_with(base, PAL_SUFFIX);
    if (palette) {
        base.erase(base.size() - strlen(PAL_SUFFIX));
    }
    size_t dot = base.find_last_of('.');
    size_t slash = base.find_last_of('/');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) {
        print_node_error(node, "cannot open %s", path.c_str());
        return;
    }

    std::string pngPath = gfxData->srcRoot + "/" + base + ".png";
    if (!file_exists(pngPath)) {
        print_node_error(node, "neither %s nor %s exists", path.c_str(), pngPath.c_str());
        return;
    }
    node->pngPath = pngPath;
    node->pngFormat = base.substr(dot + 1);
    node->pngPalette = palette;
}

void tex_parse(GfxData *gfxData, Node *node) {
    if (node->tokens.size() == 1 && node->tokens[0].compare(0, strlen(INCLUDE_PREFIX), INCLUDE_PREFIX) == 0) {
        const std::string &token = node->tokens[0];
        size_t open = token.find('"');
        size_t close = token.rfind('"');

        if (open == std::string::npos || close <= open) {
            print_node_error(node, "cannot read the path in %s", token.c_str());
        } else {
            parse_include(gfxData, node, token.substr(open + 1, close - open - 1));
        }
    } else {
        parse_values(gfxData, node, node->tokens);
    }
    node_finish(gfxData, node);
}
