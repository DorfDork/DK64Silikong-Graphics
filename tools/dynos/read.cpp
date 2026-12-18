#include "dynos.hpp"

#include <cctype>

static size_t skip_literal(const std::string &text, size_t i) {
    char quote = text[i++];

    while (i < text.size() && text[i] != quote) {
        if (text[i] == '\\') {
            i++;
        }
        i++;
    }
    return i + 1;
}

static std::string strip_comments(const std::string &text) {
    std::string result;
    size_t i = 0;

    result.reserve(text.size());
    while (i < text.size()) {
        if (text[i] == '"' || text[i] == '\'') {
            size_t end = skip_literal(text, i);
            result.append(text, i, end - i);
            i = end;
        } else if (text.compare(i, 2, "//") == 0) {
            while (i < text.size() && text[i] != '\n') {
                i++;
            }
        } else if (text.compare(i, 2, "/*") == 0) {
            size_t end = text.find("*/", i + 2);
            i = (end == std::string::npos) ? text.size() : end + 2;
            result += ' ';
        } else {
            result += text[i++];
        }
    }
    return result;
}

static size_t read_directive(GfxData *gfxData, const std::string &text, size_t i) {
    std::string line;

    while (i < text.size() && text[i] != '\n') {
        if (text[i] == '\\' && i + 1 < text.size() && (text[i + 1] == '\n' || text[i + 1] == '\r')) {
            i += (text[i + 1] == '\r' && i + 2 < text.size() && text[i + 2] == '\n') ? 3 : 2;
            line += ' ';
            continue;
        }
        line += text[i++];
    }

    size_t position = 1;
    while (position < line.size() && isspace((unsigned char)line[position])) {
        position++;
    }
    if (line.compare(position, 6, "define") != 0) {
        return i;
    }
    position += 6;
    while (position < line.size() && isspace((unsigned char)line[position])) {
        position++;
    }
    size_t nameStart = position;
    while (position < line.size() && is_identifier_char(line[position])) {
        position++;
    }
    if (position == nameStart || (position < line.size() && line[position] == '(')) {
        return i;
    }

    std::string name = line.substr(nameStart, position - nameStart);
    size_t valueStart = line.find_first_not_of(" \t\r", position);
    size_t valueEnd = line.find_last_not_of(" \t\r");
    gfxData->defines[name] = (valueStart == std::string::npos) ? "" : line.substr(valueStart, valueEnd - valueStart + 1);
    return i;
}

void read_tokens(const std::string &text, std::vector<std::string> &tokens) {
    std::string token;
    s32 parens = 0;

    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];

        if (c == '"') {
            size_t end = skip_literal(text, i);
            token.append(text, i, end - i);
            i = end - 1;
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        if (c == '(') {
            parens++;
        }
        if (parens <= 1 && (c == '(' || c == ')' || c == ',' || c == '{' || c == '}')) {
            if (!token.empty()) {
                tokens.push_back(token);
                token.clear();
            }
        } else {
            token += c;
        }
        if (c == ')') {
            parens--;
        }
    }
    if (!token.empty()) {
        tokens.push_back(token);
    }
}

static bool get_node_type(const std::string &typeName, NodeType *type, u32 *elementSize) {
    static const struct {
        const char *name;
        NodeType type;
        u32 elementSize;
    } sTypes[] = {
        { "Gfx",              NODE_TYPE_DISPLAY_LIST, 8 },
        { "Vtx",              NODE_TYPE_VERTEX,       16 },
        { "Lights0",          NODE_TYPE_LIGHTS0,      sizeof(Lights0) },
        { "Lights1",          NODE_TYPE_LIGHTS1,      sizeof(Lights1) },
        { "Mtx",              NODE_TYPE_MATRIX,       64 },
        { "Texture",          NODE_TYPE_TEXTURE,      1 },
        { "u8",               NODE_TYPE_TEXTURE,      1 },
        { "s8",               NODE_TYPE_TEXTURE,      1 },
        { "u16",              NODE_TYPE_TEXTURE,      2 },
        { "s16",              NODE_TYPE_TEXTURE,      2 },
        { "u32",              NODE_TYPE_TEXTURE,      4 },
        { "s32",              NODE_TYPE_TEXTURE,      4 },
        { "u64",              NODE_TYPE_TEXTURE,      8 },
        { "s64",              NODE_TYPE_TEXTURE,      8 },
        { "CustomModelAsset", NODE_TYPE_PROP_ASSET,   0 },
        { "CustomActorAsset", NODE_TYPE_ACTOR_ASSET,  0 },
    };

    for (const auto &entry : sTypes) {
        if (typeName == entry.name) {
            *type = entry.type;
            *elementSize = entry.elementSize;
            return true;
        }
    }
    return false;
}

static void add_node(GfxData *gfxData, const std::string &path, const std::string &header, const std::string &data) {
    static const char *const sQualifiers[] = { "static", "const", "volatile", "ALIGNED8", "ALIGNED16", "UNUSED", "struct" };
    std::vector<std::string> identifiers;

    if (header.find('*') != std::string::npos || header.find('(') != std::string::npos) {
        return;
    }
    for (size_t i = 0; i < header.size();) {
        if (!is_identifier_start(header[i])) {
            i++;
            continue;
        }
        size_t start = i;
        while (i < header.size() && is_identifier_char(header[i])) {
            i++;
        }

        std::string identifier = header.substr(start, i - start);
        bool qualifier = false;
        for (const char *name : sQualifiers) {
            qualifier = qualifier || identifier == name;
        }
        if (!qualifier) {
            identifiers.push_back(identifier);
        }
    }
    if (identifiers.size() < 2) {
        return;
    }

    NodeType type;
    u32 elementSize;
    if (!get_node_type(identifiers.front(), &type, &elementSize)) {
        return;
    }

    const std::string &name = identifiers.back();
    if (node_find(gfxData, name) != NULL) {
        print_error("%s: %s is defined twice", path.c_str(), name.c_str());
        return;
    }

    auto node = std::make_unique<Node>();
    node->type = type;
    node->name = name;
    node->file = path;
    node->elementSize = elementSize;
    read_tokens(data, node->tokens);
    gfxData->nodesByName[name] = node.get();
    gfxData->nodes.push_back(std::move(node));
}

bool read_source(GfxData *gfxData, const std::string &path) {
    std::string raw;

    if (!read_file(path, &raw)) {
        print_error("cannot open %s", path.c_str());
        return false;
    }

    std::string text = strip_comments(raw);
    size_t length = text.size();
    size_t i = 0;
    while (i < length) {
        char c = text[i];

        if (isspace((unsigned char)c) || c == ';') {
            i++;
            continue;
        }
        if (c == '#') {
            i = read_directive(gfxData, text, i);
            continue;
        }

        size_t start = i;
        s32 parens = 0;
        while (i < length) {
            c = text[i];
            if (c == '"' || c == '\'') {
                i = skip_literal(text, i);
                continue;
            }
            if (c == '(') {
                parens++;
            } else if (c == ')') {
                parens--;
            } else if (parens == 0 && (c == '=' || c == ';' || c == '{')) {
                break;
            }
            i++;
        }
        if (i >= length) {
            break;
        }

        std::string header = text.substr(start, i - start);
        if (text[i] == ';') {
            i++;
            continue;
        }
        if (text[i] == '{') {
            s32 depth = 0;
            while (i < length) {
                c = text[i];
                if (c == '"' || c == '\'') {
                    i = skip_literal(text, i);
                    continue;
                }
                if (c == '{') {
                    depth++;
                } else if (c == '}' && --depth == 0) {
                    i++;
                    break;
                }
                i++;
            }
            continue;
        }

        size_t dataStart = ++i;
        s32 depth = 0;
        while (i < length) {
            c = text[i];
            if (c == '"' || c == '\'') {
                i = skip_literal(text, i);
                continue;
            }
            if (c == '{' || c == '(') {
                depth++;
            } else if (c == '}' || c == ')') {
                depth--;
            } else if (c == ';' && depth == 0) {
                break;
            }
            i++;
        }
        add_node(gfxData, path, header, text.substr(dataStart, i - dataStart));
        i++;
    }
    return true;
}
