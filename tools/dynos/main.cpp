#include "dynos.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>

namespace fs = std::filesystem;

#define SRC_DIR "src"
#define PACK_PATH "build/models.bin"
#define TEXTURE_PACK_DIR "build/texture_pack"

static std::vector<std::string> find_model_folders(void) {
    std::vector<std::string> folders;
    std::error_code error;

    for (const auto &entry : fs::directory_iterator(SRC_DIR, error)) {
        std::string folder = SRC_DIR "/" + entry.path().filename().string();
        if (entry.is_directory() && file_exists(folder + "/header.h")) {
            folders.push_back(folder);
        }
    }
    std::sort(folders.begin(), folders.end());
    return folders;
}

static void check_duplicates(const std::vector<Model> &models) {
    for (size_t i = 0; i < models.size(); i++) {
        for (size_t j = i + 1; j < models.size(); j++) {
            const Model &first = models[i];
            const Model &second = models[j];
            if (first.isActor == second.isActor && first.id == second.id && first.boneCount == second.boneCount) {
                print_error("%s and %s both replace %s 0x%03X", first.name.c_str(), second.name.c_str(), first.isActor ? "actor" : "prop",
                            (unsigned)first.id);
            }
        }
    }
}

int main(void) {
    if (!file_exists("mod.toml") || !fs::is_directory(SRC_DIR)) {
        fprintf(stderr, "ERROR: mod.toml or src not found. Run dynos from the mod folder.\n");
        return 1;
    }

    std::vector<std::unique_ptr<GfxData>> gfxDatas;
    std::vector<GfxData *> gfxDataList;
    std::vector<Model> models;
    for (const std::string &folder : find_model_folders()) {
        auto gfxData = std::make_unique<GfxData>();
        size_t firstModel = models.size();

        gfxData->folder = folder;
        gfxData->srcRoot = SRC_DIR;
        model_load_folder(gfxData.get(), models);
        for (size_t i = firstModel; i < models.size(); i++) {
            printf("%s: %s 0x%03X, %zu nodes\n", folder.c_str(), models[i].isActor ? "actor" : "prop", (unsigned)models[i].id, gfxData->parsedNodes.size());
        }
        gfxDataList.push_back(gfxData.get());
        gfxDatas.push_back(std::move(gfxData));
    }
    check_duplicates(models);

    std::unordered_map<const Node *, TextureSize> loadedSizes;
    if (get_error_count() == 0 && rt64_find_loaded_sizes(models, loadedSizes)) {
        tex_convert_pngs(gfxDataList, loadedSizes);
    }
    if (get_error_count() != 0) {
        fprintf(stderr, "%u errors so nothing was written\n", (unsigned)get_error_count());
        return 1;
    }

    std::error_code error;
    fs::create_directories("build", error);
    if (!pack_write(gfxDataList, models, PACK_PATH)) {
        return 1;
    }
    printf("Wrote %s with %zu models\n", PACK_PATH, models.size());

    std::vector<std::string> textureFiles;
    if (!rt64_write_texture_pack(gfxDataList, models, TEXTURE_PACK_DIR, textureFiles) || !write_mod_toml(textureFiles)) {
        fprintf(stderr, "%u errors\n", (unsigned)get_error_count());
        return 1;
    }

    if (!build_mod(PACK_PATH)) {
        return 1;
    }
    return 0;
}
