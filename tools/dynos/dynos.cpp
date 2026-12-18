#include "dynos.hpp"

static bool parse_lights_values(GfxData *gfxData, Node *node, const char *macro, size_t count, s64 *values) {
    if (node->tokens.size() != count + 1 || node->tokens[0] != macro) {
        print_node_error(node, "%s needs %s with %zu values", node->type == NODE_TYPE_LIGHTS0 ? "Lights0" : "Lights1", macro, count);
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        if (!parse_value(gfxData, node->tokens[i + 1], &values[i])) {
            print_node_error(node, "unknown value %s", node->tokens[i + 1].c_str());
            return false;
        }
    }
    return true;
}

static void lights_parse(GfxData *gfxData, Node *node) {
    s64 values[9] = { 0 };

    if (node->type == NODE_TYPE_LIGHTS0) {
        if (parse_lights_values(gfxData, node, "gdSPDefLights0", 3, values)) {
            Lights0 lights = gdSPDefLights0((u8)values[0], (u8)values[1], (u8)values[2]);
            node->data.assign((const u8 *)&lights, (const u8 *)&lights + sizeof(lights));
        }
    } else {
        if (parse_lights_values(gfxData, node, "gdSPDefLights1", 9, values)) {
            Lights1 lights = gdSPDefLights1((u8)values[0], (u8)values[1], (u8)values[2], (u8)values[3], (u8)values[4], (u8)values[5],
                                            (s8)values[6], (s8)values[7], (s8)values[8]);
            node->data.assign((const u8 *)&lights, (const u8 *)&lights + sizeof(lights));
        }
    }
    node_finish(gfxData, node);
}

#define VTX_VALUE_COUNT 10

static void vtx_parse(GfxData *gfxData, Node *node) {
    if (node->tokens.size() % VTX_VALUE_COUNT != 0) {
        print_node_error(node, "has %zu values but each vertex needs %d", node->tokens.size(), VTX_VALUE_COUNT);
    }

    size_t count = node->tokens.size() / VTX_VALUE_COUNT;
    for (size_t i = 0; i < count; i++) {
        s64 values[VTX_VALUE_COUNT];

        for (size_t j = 0; j < VTX_VALUE_COUNT; j++) {
            const std::string &token = node->tokens[i * VTX_VALUE_COUNT + j];
            if (!parse_value(gfxData, token, &values[j])) {
                print_node_error(node, "unknown value %s", token.c_str());
                values[j] = 0;
            }
        }

        for (size_t j = 0; j < 6; j++) {
            write_u16_be(node->data, (u16)values[j]);
        }
        for (size_t j = 6; j < VTX_VALUE_COUNT; j++) {
            node->data.push_back((u8)values[j]);
        }
    }
    node_finish(gfxData, node);
}

#define MTX_WORD_COUNT 16

static void mtx_parse(GfxData *gfxData, Node *node) {
    if (node->tokens.size() != MTX_WORD_COUNT) {
        print_node_error(node, "an Mtx needs %d words, not %zu", MTX_WORD_COUNT, node->tokens.size());
    }
    for (size_t i = 0; i < MTX_WORD_COUNT; i++) {
        s64 value = 0;

        if (i < node->tokens.size() && !parse_value(gfxData, node->tokens[i], &value)) {
            print_node_error(node, "unknown value %s", node->tokens[i].c_str());
        }
        write_u32_be(node->data, (u32)value);
    }
    node_finish(gfxData, node);
}

Node *node_find(GfxData *gfxData, const std::string &name) {
    auto found = gfxData->nodesByName.find(name);

    return (found != gfxData->nodesByName.end()) ? found->second : NULL;
}

Node *node_parse(GfxData *gfxData, Node *node) {
    if (node->parsed || node->parsing) {
        return node;
    }
    node->parsing = true;
    switch (node->type) {
        case NODE_TYPE_DISPLAY_LIST: gfx_parse(gfxData, node);    break;
        case NODE_TYPE_VERTEX:       vtx_parse(gfxData, node);    break;
        case NODE_TYPE_TEXTURE:      tex_parse(gfxData, node);    break;
        case NODE_TYPE_LIGHTS0:      lights_parse(gfxData, node); break;
        case NODE_TYPE_LIGHTS1:      lights_parse(gfxData, node); break;
        case NODE_TYPE_MATRIX:       mtx_parse(gfxData, node);    break;
        default:
            print_node_error(node, "a model asset can't be used as data");
            break;
    }
    node->parsing = false;
    return node;
}

void node_finish(GfxData *gfxData, Node *node) {
    node->parsed = true;
    gfxData->parsedNodes.push_back(node);
}

void write_u16_be(std::vector<u8> &data, u16 value) {
    data.push_back((u8)(value >> 8));
    data.push_back((u8)value);
}

void write_u32_be(std::vector<u8> &data, u32 value) {
    data.push_back((u8)(value >> 24));
    data.push_back((u8)(value >> 16));
    data.push_back((u8)(value >> 8));
    data.push_back((u8)value);
}

void put_u32_be(std::vector<u8> &data, u32 offset, u32 value) {
    data[offset + 0] = (u8)(value >> 24);
    data[offset + 1] = (u8)(value >> 16);
    data[offset + 2] = (u8)(value >> 8);
    data[offset + 3] = (u8)value;
}
