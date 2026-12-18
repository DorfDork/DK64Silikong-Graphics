#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

extern "C" {
#include <PR/ultratypes.h>
#include <PR/mbi.h>
}

enum NodeType {
    NODE_TYPE_DISPLAY_LIST,
    NODE_TYPE_VERTEX,
    NODE_TYPE_TEXTURE,
    NODE_TYPE_LIGHTS0,
    NODE_TYPE_LIGHTS1,
    NODE_TYPE_MATRIX,
    NODE_TYPE_PROP_ASSET,
    NODE_TYPE_ACTOR_ASSET,
};

struct Node;

struct Relocation {
    u32 offset;
    Node *target;
    u32 addend;
};

struct Node {
    NodeType type;
    std::string name;
    std::string file;
    u32 elementSize = 1;

    std::string pngPath;
    std::string pngFormat;
    bool pngPalette = false;
    u32 pngWidth = 0;
    u32 pngHeight = 0;
    std::string hdPath;

    std::vector<std::string> tokens;
    bool parsing = false;
    bool parsed = false;

    std::vector<u8> data;
    std::vector<Relocation> relocations;
    u32 packOffset = 0;
};

struct GfxData {
    std::string folder;
    std::string srcRoot;
    std::unordered_map<std::string, std::string> defines;
    std::vector<std::unique_ptr<Node>> nodes;
    std::unordered_map<std::string, Node *> nodesByName;
    std::vector<Node *> parsedNodes;
};

struct Model {
    std::string name;
    bool isActor;
    u32 id;
    u32 boneCount;
    Node *dl1;
    Node *dl2;
    Node *segment8;
};

struct TextureSize {
    u32 width;
    u32 height;
};

Node *node_find(GfxData *gfxData, const std::string &name);
Node *node_parse(GfxData *gfxData, Node *node);
void node_finish(GfxData *gfxData, Node *node);

void write_u16_be(std::vector<u8> &data, u16 value);
void write_u32_be(std::vector<u8> &data, u32 value);
void put_u32_be(std::vector<u8> &data, u32 offset, u32 value);

void print_error(const char *fmt, ...);
void print_node_error(const Node *node, const char *fmt, ...);
u32 get_error_count(void);

u32 get_bits(u32 word, u32 shift, u32 width);
bool is_identifier_start(char c);
bool is_identifier_char(char c);
bool ends_with(const std::string &text, const std::string &suffix);

bool parse_integer(const std::string &text, s64 *value);
bool parse_value(GfxData *gfxData, const std::string &text, s64 *value);

bool file_exists(const std::string &path);
bool read_file(const std::string &path, std::string *contents);

bool read_source(GfxData *gfxData, const std::string &path);
void read_tokens(const std::string &text, std::vector<std::string> &tokens);

bool gfx_find_constant(const std::string &name, s64 *value);
void gfx_parse(GfxData *gfxData, Node *node);

void tex_parse(GfxData *gfxData, Node *node);
void tex_convert_pngs(const std::vector<GfxData *> &gfxDatas, const std::unordered_map<const Node *, TextureSize> &loadedSizes);

void model_load_folder(GfxData *gfxData, std::vector<Model> &models);
bool pack_write(const std::vector<GfxData *> &gfxDatas, const std::vector<Model> &models, const std::string &packPath);

bool rt64_find_loaded_sizes(const std::vector<Model> &models, std::unordered_map<const Node *, TextureSize> &sizes);
bool rt64_write_texture_pack(const std::vector<GfxData *> &gfxDatas, const std::vector<Model> &models,
                             const std::string &packDir, std::vector<std::string> &packFiles);

bool build_mod(const std::string &packPath);
bool write_mod_toml(const std::vector<std::string> &extraFiles);
