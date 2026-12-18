#include "dynos.hpp"

#pragma GCC diagnostic ignored "-Wnarrowing"
#ifdef __clang__
#pragma clang diagnostic ignored "-Wc++11-narrowing"
#endif

#define REPEAT_0(ACTION)
#define REPEAT_1(ACTION)  ACTION(1)
#define REPEAT_2(ACTION)  REPEAT_1(ACTION)  ACTION(2)
#define REPEAT_3(ACTION)  REPEAT_2(ACTION)  ACTION(3)
#define REPEAT_4(ACTION)  REPEAT_3(ACTION)  ACTION(4)
#define REPEAT_5(ACTION)  REPEAT_4(ACTION)  ACTION(5)
#define REPEAT_6(ACTION)  REPEAT_5(ACTION)  ACTION(6)
#define REPEAT_7(ACTION)  REPEAT_6(ACTION)  ACTION(7)
#define REPEAT_8(ACTION)  REPEAT_7(ACTION)  ACTION(8)
#define REPEAT_9(ACTION)  REPEAT_8(ACTION)  ACTION(9)
#define REPEAT_10(ACTION) REPEAT_9(ACTION)  ACTION(10)
#define REPEAT_11(ACTION) REPEAT_10(ACTION) ACTION(11)
#define REPEAT_12(ACTION) REPEAT_11(ACTION) ACTION(12)
#define REPEAT(ACTION, N) REPEAT_##N(ACTION)

#define LIST_ARGS_0(ACTION)
#define LIST_ARGS_1(ACTION)  ACTION(1)
#define LIST_ARGS_2(ACTION)  LIST_ARGS_1(ACTION),  ACTION(2)
#define LIST_ARGS_3(ACTION)  LIST_ARGS_2(ACTION),  ACTION(3)
#define LIST_ARGS_4(ACTION)  LIST_ARGS_3(ACTION),  ACTION(4)
#define LIST_ARGS_5(ACTION)  LIST_ARGS_4(ACTION),  ACTION(5)
#define LIST_ARGS_6(ACTION)  LIST_ARGS_5(ACTION),  ACTION(6)
#define LIST_ARGS_7(ACTION)  LIST_ARGS_6(ACTION),  ACTION(7)
#define LIST_ARGS_8(ACTION)  LIST_ARGS_7(ACTION),  ACTION(8)
#define LIST_ARGS_9(ACTION)  LIST_ARGS_8(ACTION),  ACTION(9)
#define LIST_ARGS_10(ACTION) LIST_ARGS_9(ACTION),  ACTION(10)
#define LIST_ARGS_11(ACTION) LIST_ARGS_10(ACTION), ACTION(11)
#define LIST_ARGS_12(ACTION) LIST_ARGS_11(ACTION), ACTION(12)
#define LIST_ARGS(ACTION, N) LIST_ARGS_##N(ACTION)

#define CALL_MACRO(MACRO, ...) MACRO(__VA_ARGS__)

enum GfxParamType {
    GFX_PARAM_INT,
    GFX_PARAM_PTR,
    GFX_PARAM_VTX,
    GFX_PARAM_TEX,
    GFX_PARAM_GFX,
};

struct GfxArg {
    s64 value;
    Node *target;
    u32 addend;
};

struct GfxParser {
    GfxData *gfxData;
    Node *node;
    size_t tokenIndex;
    std::vector<Gfx> commands;
    std::vector<Relocation> relocations;
    bool ended;
};

bool gfx_find_constant(const std::string &name, s64 *value) {
    static const std::unordered_map<std::string, s64> sConstants = {
#define GFX_CONSTANT(x) { #x, (s64)(x) },
#include "gfx_constants.inl"
#undef GFX_CONSTANT
    };

    auto constant = sConstants.find(name);
    if (constant == sConstants.end()) {
        return false;
    }
    *value = constant->second;
    return true;
}

static bool is_param_type_valid(GfxParamType paramType, NodeType nodeType) {
    switch (paramType) {
        case GFX_PARAM_VTX: return nodeType == NODE_TYPE_VERTEX;
        case GFX_PARAM_TEX: return nodeType == NODE_TYPE_TEXTURE;
        case GFX_PARAM_GFX: return nodeType == NODE_TYPE_DISPLAY_LIST;
        case GFX_PARAM_PTR: return nodeType != NODE_TYPE_PROP_ASSET && nodeType != NODE_TYPE_ACTOR_ASSET;
        default:            return false;
    }
}

static bool get_lights_member_offset(const std::string &member, u32 *offset) {
    if (member == "a") {
        *offset = offsetof(Lights1, a);
        return true;
    }
    if (member == "l") {
        *offset = offsetof(Lights1, l);
        return true;
    }
    if (member.size() >= 4 && member.compare(0, 2, "l[") == 0 && member.back() == ']') {
        s64 index;
        if (!parse_integer(member.substr(2, member.size() - 3), &index) || index < 0 || index > 7) {
            return false;
        }
        *offset = offsetof(Lights1, l) + (u32)index * sizeof(Light);
        return true;
    }
    return false;
}

static GfxArg parse_gfx_arg(GfxParser &parser, const char *prefix, GfxParamType paramType) {
    GfxArg arg = { 0, NULL, 0 };

    if (parser.tokenIndex >= parser.node->tokens.size()) {
        print_node_error(parser.node, "not enough arguments");
        parser.ended = true;
        return arg;
    }

    std::string text = prefix + parser.node->tokens[parser.tokenIndex++];
    if (paramType == GFX_PARAM_INT) {
        if (!parse_value(parser.gfxData, text, &arg.value)) {
            print_node_error(parser.node, "unknown value %s", text.c_str());
        }
        return arg;
    }

    std::string name = (text[0] == '&') ? text.substr(1) : text;
    std::string member;
    s64 offset = 0;
    size_t plus = name.find('+');
    if (plus != std::string::npos) {
        if (!parse_value(parser.gfxData, name.substr(plus + 1), &offset)) {
            print_node_error(parser.node, "unknown offset in %s", text.c_str());
        }
        name.erase(plus);
    }
    size_t dot = name.find('.');
    if (dot != std::string::npos) {
        member = name.substr(dot + 1);
        name.erase(dot);
    }

    Node *target = node_find(parser.gfxData, name);
    if (target == NULL) {
        if (!parse_value(parser.gfxData, text, &arg.value)) {
            print_node_error(parser.node, "unknown symbol %s", text.c_str());
        }
        return arg;
    }
    if (!is_param_type_valid(paramType, target->type)) {
        print_node_error(parser.node, "%s is the wrong type for this macro", name.c_str());
        return arg;
    }

    u32 memberOffset = 0;
    if (!member.empty()) {
        bool isLights = (target->type == NODE_TYPE_LIGHTS0 || target->type == NODE_TYPE_LIGHTS1);
        if (!isLights || !get_lights_member_offset(member, &memberOffset)) {
            print_node_error(parser.node, "unknown member %s", text.c_str());
            return arg;
        }
    }

    node_parse(parser.gfxData, target);
    arg.target = target;
    arg.addend = memberOffset + (u32)offset * target->elementSize;
    return arg;
}

static void emit(GfxParser &parser, const Gfx *commands, size_t count, const GfxArg *pointerArg) {
    if (pointerArg != NULL && pointerArg->target != NULL) {
        Relocation relocation = { (u32)(parser.commands.size() * sizeof(Gfx) + 4), pointerArg->target, pointerArg->addend };
        parser.relocations.push_back(relocation);
    }
    for (size_t i = 0; i < count; i++) {
        parser.commands.push_back(commands[i]);
        if (i == 0 && pointerArg != NULL && pointerArg->target != NULL) {
            parser.commands.back().words.w1 = 0;
        }
    }
}

static void emit_combine(GfxParser &parser, const s64 *inputs) {
    Gfx commands[] = { {{
        _SHIFTL(G_SETCOMBINE, 24, 8) | _SHIFTL(GCCc0w0(inputs[0], inputs[2], inputs[4], inputs[6]) | GCCc1w0(inputs[8], inputs[10]), 0, 24),
        (u32)(GCCc0w1(inputs[1], inputs[3], inputs[5], inputs[7]) | GCCc1w1(inputs[9], inputs[12], inputs[14], inputs[11], inputs[13], inputs[15]))
    }} };
    emit(parser, commands, 1, NULL);
}

#define STR_VALUE_2(...) #__VA_ARGS__
#define STR_VALUE(...) STR_VALUE_2(__VA_ARGS__)
#define GFX_COMBINE_MODE(x) if (arg == #x) { return STR_VALUE(x); }

static std::string get_combine_mode_inputs(const std::string &arg) {
    GFX_COMBINE_MODE(G_CC_PRIMITIVE)
    GFX_COMBINE_MODE(G_CC_SHADE)
    GFX_COMBINE_MODE(G_CC_MODULATEI)
    GFX_COMBINE_MODE(G_CC_MODULATEIDECALA)
    GFX_COMBINE_MODE(G_CC_MODULATEIFADE)
    GFX_COMBINE_MODE(G_CC_MODULATERGB)
    GFX_COMBINE_MODE(G_CC_MODULATERGBDECALA)
    GFX_COMBINE_MODE(G_CC_MODULATERGBFADE)
    GFX_COMBINE_MODE(G_CC_MODULATEIA)
    GFX_COMBINE_MODE(G_CC_MODULATEIFADEA)
    GFX_COMBINE_MODE(G_CC_MODULATEFADE)
    GFX_COMBINE_MODE(G_CC_MODULATERGBA)
    GFX_COMBINE_MODE(G_CC_MODULATERGBFADEA)
    GFX_COMBINE_MODE(G_CC_MODULATEI_PRIM)
    GFX_COMBINE_MODE(G_CC_MODULATEIA_PRIM)
    GFX_COMBINE_MODE(G_CC_MODULATEIDECALA_PRIM)
    GFX_COMBINE_MODE(G_CC_MODULATERGB_PRIM)
    GFX_COMBINE_MODE(G_CC_MODULATERGBA_PRIM)
    GFX_COMBINE_MODE(G_CC_MODULATERGBDECALA_PRIM)
    GFX_COMBINE_MODE(G_CC_FADE)
    GFX_COMBINE_MODE(G_CC_FADEA)
    GFX_COMBINE_MODE(G_CC_DECALRGB)
    GFX_COMBINE_MODE(G_CC_DECALRGBA)
    GFX_COMBINE_MODE(G_CC_DECALFADE)
    GFX_COMBINE_MODE(G_CC_DECALFADEA)
    GFX_COMBINE_MODE(G_CC_BLENDI)
    GFX_COMBINE_MODE(G_CC_BLENDIA)
    GFX_COMBINE_MODE(G_CC_BLENDIDECALA)
    GFX_COMBINE_MODE(G_CC_BLENDRGBA)
    GFX_COMBINE_MODE(G_CC_BLENDRGBDECALA)
    GFX_COMBINE_MODE(G_CC_BLENDRGBFADEA)
    GFX_COMBINE_MODE(G_CC_ADDRGB)
    GFX_COMBINE_MODE(G_CC_ADDRGBDECALA)
    GFX_COMBINE_MODE(G_CC_ADDRGBFADE)
    GFX_COMBINE_MODE(G_CC_REFLECTRGB)
    GFX_COMBINE_MODE(G_CC_REFLECTRGBDECALA)
    GFX_COMBINE_MODE(G_CC_HILITERGB)
    GFX_COMBINE_MODE(G_CC_HILITERGBA)
    GFX_COMBINE_MODE(G_CC_HILITERGBDECALA)
    GFX_COMBINE_MODE(G_CC_SHADEDECALA)
    GFX_COMBINE_MODE(G_CC_SHADEFADEA)
    GFX_COMBINE_MODE(G_CC_BLENDPE)
    GFX_COMBINE_MODE(G_CC_BLENDPEDECALA)
    GFX_COMBINE_MODE(_G_CC_BLENDPE)
    GFX_COMBINE_MODE(_G_CC_BLENDPEDECALA)
    GFX_COMBINE_MODE(_G_CC_TWOCOLORTEX)
    GFX_COMBINE_MODE(_G_CC_SPARSEST)
    GFX_COMBINE_MODE(G_CC_TEMPLERP)
    GFX_COMBINE_MODE(G_CC_TRILERP)
    GFX_COMBINE_MODE(G_CC_INTERFERENCE)
    GFX_COMBINE_MODE(G_CC_1CYUV2RGB)
    GFX_COMBINE_MODE(G_CC_YUV2RGB)
    GFX_COMBINE_MODE(G_CC_PASS2)
    GFX_COMBINE_MODE(G_CC_MODULATEI2)
    GFX_COMBINE_MODE(G_CC_MODULATEIA2)
    GFX_COMBINE_MODE(G_CC_MODULATERGB2)
    GFX_COMBINE_MODE(G_CC_MODULATERGBA2)
    GFX_COMBINE_MODE(G_CC_MODULATEI_PRIM2)
    GFX_COMBINE_MODE(G_CC_MODULATEIA_PRIM2)
    GFX_COMBINE_MODE(G_CC_MODULATERGB_PRIM2)
    GFX_COMBINE_MODE(G_CC_MODULATERGBA_PRIM2)
    GFX_COMBINE_MODE(G_CC_DECALRGB2)
    GFX_COMBINE_MODE(G_CC_BLENDI2)
    GFX_COMBINE_MODE(G_CC_BLENDIA2)
    GFX_COMBINE_MODE(G_CC_CHROMA_KEY2)
    GFX_COMBINE_MODE(G_CC_HILITERGB2)
    GFX_COMBINE_MODE(G_CC_HILITERGBA2)
    GFX_COMBINE_MODE(G_CC_HILITERGBDECALA2)
    GFX_COMBINE_MODE(G_CC_HILITERGBPASSA2)
    return "";
}

static bool parse_combine_mode(GfxParser &parser, s64 *inputs) {
    if (parser.tokenIndex >= parser.node->tokens.size()) {
        print_node_error(parser.node, "not enough arguments");
        return false;
    }

    const std::string &arg = parser.node->tokens[parser.tokenIndex++];
    std::string text = get_combine_mode_inputs(arg);
    std::vector<std::string> names;
    std::string name;
    for (size_t i = 0; i <= text.size(); i++) {
        if (i == text.size() || text[i] == ' ' || text[i] == '\t' || text[i] == ',') {
            if (!name.empty()) {
                names.push_back(name);
                name.clear();
            }
        } else {
            name += text[i];
        }
    }
    if (names.size() != 8) {
        print_node_error(parser.node, "unknown gsDPSetCombineMode argument %s", arg.c_str());
        return false;
    }
    for (size_t i = 0; i < 8; i++) {
        std::string constant = (i < 4 ? "G_CCMUX_" : "G_ACMUX_") + names[i];
        if (!gfx_find_constant(constant, &inputs[i])) {
            print_node_error(parser.node, "unknown combiner input %s", constant.c_str());
            return false;
        }
    }
    return true;
}

static void parse_gfx_symbol(GfxParser &parser) {
    const std::string &symbol = parser.node->tokens[parser.tokenIndex++];

#define PARSE_ARG(_num_) \
    GfxArg arg##_num_ = parse_gfx_arg(parser, "", paramTypes[_num_]);

#define FIND_POINTER_ARG(_num_) \
    if (arg##_num_.target != NULL) { pointerArg = &arg##_num_; }

#define GET_ARG(_num_) \
    arg##_num_.value

#define GFX_SYMBOL_0(...)

#define GFX_SYMBOL_1(_symb_, _numArgs_, ...) {                                        \
    if (symbol == #_symb_) {                                                          \
        static const GfxParamType paramTypes[] = { GFX_PARAM_INT, ##__VA_ARGS__ };    \
        const GfxArg *pointerArg = NULL;                                              \
        (void)paramTypes;                                                             \
        REPEAT(PARSE_ARG, _numArgs_)                                                  \
        REPEAT(FIND_POINTER_ARG, _numArgs_)                                           \
        Gfx commands[] = { CALL_MACRO(_symb_, LIST_ARGS(GET_ARG, _numArgs_)) };       \
        emit(parser, commands, sizeof(commands) / sizeof(commands[0]), pointerArg);   \
        parser.ended = (symbol == "gsSPEndDisplayList");                              \
        return;                                                                       \
    }                                                                                 \
}

#define GFX_SYMBOL(_cat_, ...) \
    GFX_SYMBOL_##_cat_(__VA_ARGS__)

#include "gfx_symbols.inl"

#undef PARSE_ARG
#undef FIND_POINTER_ARG
#undef GET_ARG
#undef GFX_SYMBOL_0
#undef GFX_SYMBOL_1
#undef GFX_SYMBOL

    if (symbol == "gsSPSetLights0" || symbol == "gsSPSetLights1") {
        GfxArg lights = parse_gfx_arg(parser, "", GFX_PARAM_PTR);
        bool isLights0 = (symbol == "gsSPSetLights0");
        NodeType expected = isLights0 ? NODE_TYPE_LIGHTS0 : NODE_TYPE_LIGHTS1;

        if (lights.target != NULL && lights.target->type != expected) {
            print_node_error(parser.node, "%s needs a %s", symbol.c_str(), isLights0 ? "Lights0" : "Lights1");
        }
        GfxArg diffuse = { 0, lights.target, lights.addend + (u32)offsetof(Lights1, l) };
        GfxArg ambient = { 0, lights.target, lights.addend + (u32)offsetof(Lights1, a) };
        Gfx numLights[] = { gsSPNumLights(isLights0 ? NUMLIGHTS_0 : NUMLIGHTS_1) };
        Gfx diffuseLight[] = { gsSPLight(0, 1) };
        Gfx ambientLight[] = { gsSPLight(0, 2) };
        emit(parser, numLights, 1, NULL);
        emit(parser, diffuseLight, 1, &diffuse);
        emit(parser, ambientLight, 1, &ambient);
        return;
    }
    if (symbol == "gsSPLightColor") {
        s64 light = parse_gfx_arg(parser, "", GFX_PARAM_INT).value;
        s64 color = parse_gfx_arg(parser, "", GFX_PARAM_INT).value;

        switch (light) {
            case LIGHT_1: { Gfx commands[] = { gsSPLightColor(LIGHT_1, color) }; emit(parser, commands, 2, NULL); } break;
            case LIGHT_2: { Gfx commands[] = { gsSPLightColor(LIGHT_2, color) }; emit(parser, commands, 2, NULL); } break;
            case LIGHT_3: { Gfx commands[] = { gsSPLightColor(LIGHT_3, color) }; emit(parser, commands, 2, NULL); } break;
            case LIGHT_4: { Gfx commands[] = { gsSPLightColor(LIGHT_4, color) }; emit(parser, commands, 2, NULL); } break;
            case LIGHT_5: { Gfx commands[] = { gsSPLightColor(LIGHT_5, color) }; emit(parser, commands, 2, NULL); } break;
            case LIGHT_6: { Gfx commands[] = { gsSPLightColor(LIGHT_6, color) }; emit(parser, commands, 2, NULL); } break;
            case LIGHT_7: { Gfx commands[] = { gsSPLightColor(LIGHT_7, color) }; emit(parser, commands, 2, NULL); } break;
            case LIGHT_8: { Gfx commands[] = { gsSPLightColor(LIGHT_8, color) }; emit(parser, commands, 2, NULL); } break;
            default:
                print_node_error(parser.node, "gsSPLightColor needs LIGHT_1 to LIGHT_8");
                break;
        }
        return;
    }

    if (symbol == "gsDPSetCombineMode") {
        s64 inputs[16] = { 0 };

        parse_combine_mode(parser, inputs);
        parse_combine_mode(parser, inputs + 8);
        emit_combine(parser, inputs);
        return;
    }
    if (symbol == "gsDPSetCombineLERP") {
        static const char *const sPrefixes[16] = {
            "G_CCMUX_", "G_CCMUX_", "G_CCMUX_", "G_CCMUX_", "G_ACMUX_", "G_ACMUX_", "G_ACMUX_", "G_ACMUX_",
            "G_CCMUX_", "G_CCMUX_", "G_CCMUX_", "G_CCMUX_", "G_ACMUX_", "G_ACMUX_", "G_ACMUX_", "G_ACMUX_",
        };
        s64 inputs[16];

        for (s32 i = 0; i < 16; i++) {
            inputs[i] = parse_gfx_arg(parser, sPrefixes[i], GFX_PARAM_INT).value;
        }
        emit_combine(parser, inputs);
        return;
    }

    print_node_error(parser.node, "unknown macro %s", symbol.c_str());
    parser.ended = true;
}

#define MAX_VERTICES 32

static const Relocation *find_relocation(const Node *node, u32 commandIndex) {
    u32 offset = commandIndex * sizeof(Gfx) + 4;

    for (const Relocation &relocation : node->relocations) {
        if (relocation.offset == offset) {
            return &relocation;
        }
    }
    return NULL;
}

static void gfx_validate(const Node *node, const std::vector<Gfx> &commands) {
    if (commands.empty()) {
        print_node_error(node, "the display list has no commands");
        return;
    }

    const Gfx &last = commands.back();
    u32 lastOpcode = get_bits(last.words.w0, 24, 8);
    bool isBranch = (lastOpcode == G_DL && get_bits(last.words.w0, 16, 8) == G_DL_NOPUSH);
    if (lastOpcode != G_ENDDL && !isBranch) {
        print_node_error(node, "the display list must end with gsSPEndDisplayList or gsSPBranchList");
        return;
    }

    for (u32 i = 0; i < commands.size(); i++) {
        const Gfx &command = commands[i];
        u32 opcode = get_bits(command.words.w0, 24, 8);

        if (opcode == G_VTX) {
            u32 count = get_bits(command.words.w0, 12, 8);
            u32 end = get_bits(command.words.w0, 1, 7);

            if (end < count) {
                print_node_error(node, "gsSPVertex loads %u vertices but ends at %u", count, end);
                return;
            }
            if (end > MAX_VERTICES) {
                print_node_error(node, "gsSPVertex goes up to vertex %u but the buffer only holds %u", end, MAX_VERTICES);
                return;
            }

            const Relocation *relocation = find_relocation(node, i);
            if (relocation != NULL) {
                u32 available = (u32)relocation->target->data.size();
                if (relocation->target->parsed && relocation->addend + count * sizeof(Vtx) > available) {
                    print_node_error(node, "gsSPVertex loads %u vertices which goes past the end of %s", count, relocation->target->name.c_str());
                    return;
                }
            }
        } else if (opcode == G_TRI1 || opcode == G_TRI2 || opcode == G_QUAD) {
            u32 indices[6] = {
                get_bits(command.words.w0, 16, 8) / 2, get_bits(command.words.w0, 8, 8) / 2, get_bits(command.words.w0, 0, 8) / 2,
                get_bits(command.words.w1, 16, 8) / 2, get_bits(command.words.w1, 8, 8) / 2, get_bits(command.words.w1, 0, 8) / 2,
            };
            u32 indexCount = (opcode == G_TRI1) ? 3 : 6;

            for (u32 j = 0; j < indexCount; j++) {
                if (indices[j] >= MAX_VERTICES) {
                    print_node_error(node, "a triangle uses vertex %u but the buffer only holds %u", indices[j], MAX_VERTICES);
                    return;
                }
            }
        }
    }
}

void gfx_parse(GfxData *gfxData, Node *node) {
    GfxParser parser = { gfxData, node, 0, {}, {}, false };
    u32 errorCount = get_error_count();

    while (!parser.ended && parser.tokenIndex < node->tokens.size()) {
        parse_gfx_symbol(parser);
    }

    for (const Gfx &command : parser.commands) {
        write_u32_be(node->data, command.words.w0);
        write_u32_be(node->data, command.words.w1);
    }
    node->relocations = parser.relocations;

    if (get_error_count() == errorCount) {
        gfx_validate(node, parser.commands);
    }
    node_finish(gfxData, node);
}
