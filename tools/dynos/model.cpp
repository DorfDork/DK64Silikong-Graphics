#include "dynos.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>

extern "C" {
#include "model_pack.h"
}

#define PROP_ASSET_FIELD_COUNT 4
#define ACTOR_ASSET_FIELD_COUNT 3
#define PACK_ALIGNMENT 8

static std::vector<std::string> get_asset_fields(const Node *node) {
    std::vector<std::string> fields;

    for (size_t i = 0; i < node->tokens.size(); i++) {
        if (node->tokens[i] == "sizeof") {
            i++;
            continue;
        }
        fields.push_back(node->tokens[i]);
    }
    return fields;
}

static Node *parse_asset_pointer(GfxData *gfxData, const Node *asset, const std::string &field, bool isDisplayList) {
    if (field == "NULL" || field == "0") {
        return NULL;
    }

    std::string name = (field[0] == '&') ? field.substr(1) : field;
    Node *node = node_find(gfxData, name);
    if (node == NULL) {
        print_node_error(asset, "%s is not defined in the model folder", name.c_str());
        return NULL;
    }
    if (isDisplayList && node->type != NODE_TYPE_DISPLAY_LIST) {
        print_node_error(asset, "%s is not a display list", name.c_str());
        return NULL;
    }
    return node_parse(gfxData, node);
}

static u32 parse_asset_value(GfxData *gfxData, const Node *asset, const std::string &field) {
    s64 value = 0;

    if (!parse_value(gfxData, field, &value)) {
        print_node_error(asset, "unknown value %s", field.c_str());
    }
    return (u32)value;
}

static void tag_display_list(Node *dl) {
    Gfx tag[] = { gsDPNoOpTag(MODEL_PACK_DL_TAG) };
    std::vector<u8> bytes;

    write_u32_be(bytes, tag[0].words.w0);
    write_u32_be(bytes, tag[0].words.w1);
    if (dl->data.size() >= bytes.size() && std::equal(bytes.begin(), bytes.end(), dl->data.begin())) {
        return;
    }
    dl->data.insert(dl->data.begin(), bytes.begin(), bytes.end());
    for (Relocation &relocation : dl->relocations) {
        relocation.offset += sizeof(Gfx);
    }
}

static bool read_asset(GfxData *gfxData, const Node *asset, Model *model) {
    std::vector<std::string> fields = get_asset_fields(asset);

    model->name = asset->name;
    model->isActor = (asset->type == NODE_TYPE_ACTOR_ASSET);
    model->boneCount = 0;
    model->dl1 = NULL;
    model->dl2 = NULL;
    model->segment8 = NULL;
    for (const std::string &field : fields) {
        if (field[0] == '.') {
            print_node_error(asset, "designated initializers not supported");
            return false;
        }
    }

    if (model->isActor) {
        if (fields.size() != ACTOR_ASSET_FIELD_COUNT) {
            print_node_error(asset, "needs %d fields which are modelId, boneCount and dl", ACTOR_ASSET_FIELD_COUNT);
            return false;
        }
        model->id = parse_asset_value(gfxData, asset, fields[0]);
        model->boneCount = parse_asset_value(gfxData, asset, fields[1]);
        model->dl1 = parse_asset_pointer(gfxData, asset, fields[2], true);
        return model->dl1 != NULL;
    }

    if (fields.size() != PROP_ASSET_FIELD_COUNT) {
        print_node_error(asset, "needs %d fields which are propType, dl1, dl2 and segment8Data", PROP_ASSET_FIELD_COUNT);
        return false;
    }
    model->id = parse_asset_value(gfxData, asset, fields[0]);
    model->dl1 = parse_asset_pointer(gfxData, asset, fields[1], true);
    model->dl2 = parse_asset_pointer(gfxData, asset, fields[2], true);
    model->segment8 = parse_asset_pointer(gfxData, asset, fields[3], false);
    if (model->dl1 == NULL || model->dl2 == NULL || model->segment8 == NULL) {
        print_node_error(asset, "a prop needs dl1, dl2 and segment8Data");
        return false;
    }
    tag_display_list(model->dl1);
    return true;
}

void model_load_folder(GfxData *gfxData, std::vector<Model> &models) {
    namespace fs = std::filesystem;
    std::vector<std::string> sources;
    std::error_code error;

    if (!read_source(gfxData, gfxData->folder + "/header.h")) {
        return;
    }
    for (const auto &entry : fs::directory_iterator(gfxData->folder, error)) {
        std::string fileName = entry.path().filename().string();

        if (entry.is_regular_file() && ends_with(fileName, ".c") && (!ends_with(fileName, ".inc.c") || fileName == "model.inc.c")) {
            sources.push_back(gfxData->folder + "/" + fileName);
        }
    }
    std::sort(sources.begin(), sources.end());
    for (const std::string &source : sources) {
        read_source(gfxData, source);
    }

    bool found = false;
    for (size_t i = 0; i < gfxData->nodes.size(); i++) {
        const Node *node = gfxData->nodes[i].get();
        Model model;

        if (node->type != NODE_TYPE_PROP_ASSET && node->type != NODE_TYPE_ACTOR_ASSET) {
            continue;
        }
        found = true;
        if (read_asset(gfxData, node, &model)) {
            models.push_back(model);
        }
    }
    if (!found) {
        print_error("%s: no CustomModelAsset or CustomActorAsset found", gfxData->folder.c_str());
    }
}


static u32 align(u32 value) {
    return (value + PACK_ALIGNMENT - 1) & ~(u32)(PACK_ALIGNMENT - 1);
}

static void write_node_reference(std::vector<u8> &pack, const Node *node) {
    write_u32_be(pack, node != NULL ? node->packOffset : 0);
    write_u32_be(pack, node != NULL ? (u32)node->data.size() : 0);
}

bool pack_write(const std::vector<GfxData *> &gfxDatas, const std::vector<Model> &models, const std::string &packPath) {
    u32 relocationCount = 0;

    for (const GfxData *gfxData : gfxDatas) {
        for (const Node *node : gfxData->parsedNodes) {
            relocationCount += (u32)node->relocations.size();
        }
    }

    u32 modelTableOffset = sizeof(ModelPackHeader);
    u32 relocationTableOffset = modelTableOffset + (u32)(models.size() * sizeof(ModelPackEntry));
    u32 offset = align(relocationTableOffset + relocationCount * 4);
    for (GfxData *gfxData : gfxDatas) {
        for (Node *node : gfxData->parsedNodes) {
            node->packOffset = offset;
            offset = align(offset + (u32)node->data.size());
        }
    }

    std::vector<u8> pack;
    pack.reserve(offset);
    write_u32_be(pack, MODEL_PACK_MAGIC);
    write_u32_be(pack, MODEL_PACK_VERSION);
    write_u32_be(pack, (u32)models.size());
    write_u32_be(pack, modelTableOffset);
    write_u32_be(pack, relocationCount);
    write_u32_be(pack, relocationTableOffset);

    for (const Model &model : models) {
        write_u32_be(pack, model.isActor ? MODEL_PACK_ACTOR : MODEL_PACK_PROP);
        write_u32_be(pack, model.id);
        write_u32_be(pack, model.boneCount);
        write_node_reference(pack, model.dl1);
        write_node_reference(pack, model.dl2);
        write_node_reference(pack, model.segment8);
    }

    for (const GfxData *gfxData : gfxDatas) {
        for (const Node *node : gfxData->parsedNodes) {
            for (const Relocation &relocation : node->relocations) {
                write_u32_be(pack, node->packOffset + relocation.offset);
            }
        }
    }

    for (const GfxData *gfxData : gfxDatas) {
        for (const Node *node : gfxData->parsedNodes) {
            pack.resize(node->packOffset, 0);
            pack.insert(pack.end(), node->data.begin(), node->data.end());
            for (const Relocation &relocation : node->relocations) {
                put_u32_be(pack, node->packOffset + relocation.offset, relocation.target->packOffset + relocation.addend);
            }
        }
    }
    pack.resize(offset, 0);

    FILE *packFile = fopen(packPath.c_str(), "wb");
    if (packFile == NULL || fwrite(pack.data(), 1, pack.size(), packFile) != pack.size()) {
        print_error("cannot write %s", packPath.c_str());
        if (packFile != NULL) {
            fclose(packFile);
        }
        return false;
    }
    fclose(packFile);
    return true;
}
