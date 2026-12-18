#include "dynos.hpp"

#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

static u32 sErrorCount = 0;

static void print_error_message(const std::string &context, const char *fmt, va_list args) {
    fprintf(stderr, "ERROR: %s", context.c_str());
    vfprintf(stderr, fmt, args);
    fprintf(stderr, "\n");
    sErrorCount++;
}

void print_error(const char *fmt, ...) {
    va_list args;

    va_start(args, fmt);
    print_error_message("", fmt, args);
    va_end(args);
}

void print_node_error(const Node *node, const char *fmt, ...) {
    va_list args;

    va_start(args, fmt);
    print_error_message(node->file + ": " + node->name + ": ", fmt, args);
    va_end(args);
}

u32 get_error_count(void) {
    return sErrorCount;
}

u32 get_bits(u32 word, u32 shift, u32 width) {
    return (word >> shift) & ((1u << width) - 1);
}

bool is_identifier_start(char c) {
    return isalpha((unsigned char)c) || c == '_';
}

bool is_identifier_char(char c) {
    return isalnum((unsigned char)c) || c == '_';
}

bool ends_with(const std::string &text, const std::string &suffix) {
    return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

static size_t get_integer_length(const char *text) {
    size_t i = 0;

    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        i = 2;
        while (isxdigit((unsigned char)text[i])) {
            i++;
        }
        if (i == 2) {
            return 0;
        }
    } else {
        while (text[i] >= '0' && text[i] <= '9') {
            i++;
        }
        if (i == 0) {
            return 0;
        }
    }
    while (text[i] == 'u' || text[i] == 'U' || text[i] == 'l' || text[i] == 'L') {
        i++;
    }
    return i;
}

static s64 read_integer(const char *text) {
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        return (s64)strtoull(text + 2, NULL, 16);
    }
    return (s64)strtoull(text, NULL, 10);
}

bool parse_integer(const std::string &text, s64 *value) {
    const char *start = text.c_str();
    bool negative = false;

    if (*start == '-' || *start == '+') {
        negative = (*start == '-');
        start++;
    }
    size_t length = get_integer_length(start);
    if (length == 0 || start[length] != '\0') {
        return false;
    }
    *value = negative ? -read_integer(start) : read_integer(start);
    return true;
}

static std::string trim(const std::string &text) {
    size_t start = text.find_first_not_of(" \t\r\n");
    size_t end = text.find_last_not_of(" \t\r\n");
    return (start == std::string::npos) ? "" : text.substr(start, end - start + 1);
}

static size_t find_close(const std::string &text, size_t open) {
    s32 depth = 0;

    for (size_t i = open; i < text.size(); i++) {
        if (text[i] == '(') {
            depth++;
        } else if (text[i] == ')' && --depth == 0) {
            return i;
        }
    }
    return std::string::npos;
}

static bool is_cast(const std::string &name) {
    return name == "u8" || name == "u16" || name == "u32" || name == "s8" || name == "s16" || name == "s32" || name == "int" ||
           name == "unsigned";
}

static bool parse_blender(GfxData *gfxData, const std::string &text, s64 *value) {
    std::string list = text.substr(7, text.size() - 8);
    s64 args[4];
    size_t start = 0;

    for (s32 i = 0; i < 4; i++) {
        size_t comma = (i < 3) ? list.find(',', start) : list.size();
        if (comma == std::string::npos || !parse_value(gfxData, list.substr(start, comma - start), &args[i])) {
            return false;
        }
        start = comma + 1;
    }
    *value = (text[5] == '1') ? GBL_c1(args[0], args[1], args[2], args[3]) : GBL_c2(args[0], args[1], args[2], args[3]);
    return true;
}

static bool parse_term(GfxData *gfxData, const std::string &text, s64 *value) {
    static u32 sDefineDepth = 0;

    if (text.empty()) {
        return false;
    }
    if (parse_integer(text, value) || gfx_find_constant(text, value)) {
        return true;
    }
    if (text[0] == '(') {
        size_t close = find_close(text, 0);
        if (close == std::string::npos) {
            return false;
        }
        std::string inside = trim(text.substr(1, close - 1));
        if (close == text.size() - 1) {
            return parse_value(gfxData, inside, value);
        }
        return is_cast(inside) && parse_term(gfxData, trim(text.substr(close + 1)), value);
    }
    if (text.compare(0, 7, "GBL_c1(") == 0 || text.compare(0, 7, "GBL_c2(") == 0) {
        return find_close(text, 6) == text.size() - 1 && parse_blender(gfxData, text, value);
    }

    auto define = gfxData->defines.find(text);
    if (define == gfxData->defines.end() || sDefineDepth > 16) {
        return false;
    }
    sDefineDepth++;
    bool found = parse_value(gfxData, define->second, value);
    sDefineDepth--;
    return found;
}

bool parse_value(GfxData *gfxData, const std::string &text, s64 *value) {
    s64 result = 0;
    size_t start = 0;
    s32 depth = 0;

    for (size_t i = 0; i <= text.size(); i++) {
        if (i < text.size() && text[i] == '(') {
            depth++;
        } else if (i < text.size() && text[i] == ')') {
            depth--;
        } else if (i == text.size() || (text[i] == '|' && depth == 0)) {
            s64 term = 0;
            if (!parse_term(gfxData, trim(text.substr(start, i - start)), &term)) {
                return false;
            }
            result |= term;
            start = i + 1;
        }
    }
    *value = result;
    return true;
}

bool file_exists(const std::string &path) {
    std::error_code error;

    return std::filesystem::is_regular_file(path, error);
}

bool read_file(const std::string &path, std::string *contents) {
    std::ifstream file(path, std::ios::binary);

    if (!file) {
        return false;
    }
    std::ostringstream stream;
    stream << file.rdbuf();
    *contents = stream.str();
    return true;
}
