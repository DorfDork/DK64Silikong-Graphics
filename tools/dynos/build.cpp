#include "dynos.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

#define BUILD_DIR "build"
#define MODELS_ASM BUILD_DIR "/models.s"
#define MODELS_OBJ BUILD_DIR "/models.o"
#define MOD_ELF BUILD_DIR "/mod.elf"

static const std::string sCompiler = "clang";
static const std::string sLinker = "ld.lld";
static const std::string sCompilerFlags =
    "-target mips -mips2 -mabi=32 -O2 -G0 -mno-abicalls -mno-odd-spreg -mno-check-zero-division "
    "-fomit-frame-pointer -ffast-math -fno-unsafe-math-optimizations -fno-builtin-memset "
    "-Wall -Wextra -Wno-incompatible-library-redeclaration -Wno-unused-parameter -Wno-unknown-pragmas -Wno-unused-variable "
    "-Wno-missing-braces -Wno-unsupported-floating-point-opt -Werror=section";
static const std::string sAssemblerFlags = "-target mips -mips2 -mabi=32 -G0 -mno-abicalls -mno-check-zero-division -x assembler-with-cpp -modd-spreg";
static const std::string sPreprocessorFlags = "-nostdinc -D_LANGUAGE_C -DMIPS -DF3DEX_GBI_2 -I include "
                                              "-I dk64_decomp/include -I dk64_decomp/include/2.0L -I src -I " BUILD_DIR "/src";
static const std::string sLinkerFlags =
    "-m elf32btsmip -nostdlib -T mod.ld -Map " BUILD_DIR "/mod.map --unresolved-symbols=ignore-all --emit-relocs -e 0 --no-nmagic";

static bool run(const std::string &command) {
    printf("%s\n", command.c_str());
    fflush(stdout);
    if (std::system(command.c_str()) != 0) {
        print_error("command failed: %s", command.c_str());
        return false;
    }
    return true;
}

static bool is_newer(const std::string &path, fs::file_time_type time) {
    std::error_code error;
    fs::file_time_type pathTime = fs::last_write_time(path, error);

    return error || pathTime > time;
}

static bool needs_compile(const std::string &source, const std::string &object, const std::string &dependencies) {
    std::error_code error;
    fs::file_time_type objectTime = fs::last_write_time(object, error);
    std::string contents;

    if (error || is_newer(source, objectTime) || !read_file(dependencies, &contents)) {
        return true;
    }

    size_t colon = contents.find(": ");
    if (colon == std::string::npos) {
        return true;
    }
    std::string prerequisite;
    for (size_t i = colon + 1; i <= contents.size(); i++) {
        char c = (i < contents.size()) ? contents[i] : ' ';

        if (c == '\\' && i + 1 < contents.size() && (contents[i + 1] == '\n' || contents[i + 1] == '\r')) {
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            if (!prerequisite.empty() && is_newer(prerequisite, objectTime)) {
                return true;
            }
            prerequisite.clear();
        } else {
            prerequisite += c;
        }
    }
    return false;
}

static bool write_models_asm(const std::string &packPath) {
    FILE *file = fopen(MODELS_ASM, "w");

    if (file == NULL) {
        print_error("cannot write %s", MODELS_ASM);
        return false;
    }
    fprintf(file,
        ".section .data\n"
        ".balign 8\n"
        ".global gModelPack\n"
        ".type gModelPack, @object\n"
        "gModelPack:\n"
        ".incbin \"%s\"\n"
        ".size gModelPack, . - gModelPack\n",
        packPath.c_str());
    fclose(file);
    return true;
}

#define MOD_TOML "mod.toml"
#define BUILD_MOD_TOML BUILD_DIR "/mod.toml"

static std::string rebase_paths(const std::string &line) {
    std::string result;
    bool quoted = false;

    for (char c : line) {
        result += c;
        if (c == '"') {
            if (!quoted) {
                result += "../";
            }
            quoted = !quoted;
        }
    }
    return result;
}

bool write_mod_toml(const std::vector<std::string> &extraFiles) {
    std::ifstream input(MOD_TOML);
    std::string output;
    std::string section;
    std::string line;
    bool hasFiles = false;

    if (!input) {
        print_error("cannot read %s", MOD_TOML);
        return false;
    }
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (!line.empty() && line[0] == '[') {
            section = line;
        } else if (section == "[inputs]" && line.compare(0, 12, "mod_filename") != 0) {
            line = rebase_paths(line);
        }
        if (line.compare(0, 16, "additional_files") == 0 && line.rfind(']') != std::string::npos) {
            std::string files;
            for (const std::string &file : extraFiles) {
                files += ", \"../" + file + "\"";
            }
            line.insert(line.rfind(']'), files);
            hasFiles = true;
        }
        output += line + "\n";
    }
    if (!hasFiles) {
        print_error("%s needs an additional_files line", MOD_TOML);
        return false;
    }

    FILE *file = fopen(BUILD_MOD_TOML, "w");
    if (file == NULL) {
        print_error("cannot write %s", BUILD_MOD_TOML);
        return false;
    }
    fputs(output.c_str(), file);
    fclose(file);
    return true;
}

bool build_mod(const std::string &packPath) {
    std::vector<std::string> objects;
    std::vector<std::string> sources;
    std::error_code error;

    fs::create_directories(BUILD_DIR "/src", error);
    for (const auto &entry : fs::directory_iterator("src", error)) {
        if (entry.is_regular_file() && entry.path().extension() == ".c") {
            sources.push_back(entry.path().filename().string());
        }
    }
    std::sort(sources.begin(), sources.end());

    for (const std::string &fileName : sources) {
        std::string stem = fileName.substr(0, fileName.size() - 2);
        std::string source = "src/" + fileName;
        std::string object = BUILD_DIR "/src/" + stem + ".o";
        std::string dependencies = BUILD_DIR "/src/" + stem + ".d";

        if (needs_compile(source, object, dependencies) &&
            !run(sCompiler + " " + sCompilerFlags + " " + sPreprocessorFlags + " " + source + " -MMD -MF " + dependencies + " -c -o " + object)) {
            return false;
        }
        objects.push_back(object);
    }

    if (!write_models_asm(packPath) || !run(sCompiler + " " + sAssemblerFlags + " " MODELS_ASM " -c -o " MODELS_OBJ)) {
        return false;
    }
    objects.push_back(MODELS_OBJ);

    std::string link = sLinker;
    for (const std::string &object : objects) {
        link += " " + object;
    }
    return run(link + " " + sLinkerFlags + " -o " MOD_ELF);
}
