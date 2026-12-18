#include "modding.h"
#include "ultra64.h"
#include "enums.h"
#include "common_structs.h"
#include "model_pack.h"

extern s32 func_global_asm_80636A8C(s32 propType);
extern void *getPointerTableFile(s32 table, s32 file, u8 arg2, u8 arg3);
extern void *_malloc(u32 size);
extern void *memcpy(void *destination, const void *source, u32 size);
extern void func_global_asm_8066B7AC(s32 texture, s32 arg1, s32 arg2);
extern void func_global_asm_8066B434(void *texture, s32 arg1, s32 arg2);
extern u8 D_global_asm_80750AB4;

extern void func_global_asm_806130A4(s32 dl, s32 *end);
extern void func_global_asm_8061324C(s32 dl, s32 *end, void *arg2, s32 delta);
extern void func_global_asm_8065CDB0(s32 dl, s32 *end);
extern void func_global_asm_806133C8(s32 dl, s32 *end);
extern void func_global_asm_80687D50(Actor *actor, void *header);

RECOMP_PATCH void func_global_asm_80636B50(Gfx *start, Gfx *end, u8 resolveAddresses) {
    Gfx *cmd;

    if (start->words.w0 == (G_NOOP << 24) && start->words.w1 == MODEL_PACK_DL_TAG) {
        return;
    }
    for (cmd = start; cmd != end; cmd++) {
        u32 texture = cmd->words.w1;
        s32 unused = 0;
        s32 resolved = 0;

        if ((cmd->words.w0 >> 24) != G_SETTIMG) {
            continue;
        }
        if (resolveAddresses) {
            func_global_asm_8066B7AC((s32)texture, (s32)&unused, (s32)&resolved);
        }
        func_global_asm_8066B434((void *)texture, 0xBCD, 7);
        if (resolveAddresses) {
            cmd->words.w1 = (u32)resolved;
        }
    }
}

RECOMP_PATCH void func_global_asm_806368F0(Prop *prop, s32 propType) {
    u8 *geometry = getPointerTableFile(4, propType, 1, func_global_asm_80636A8C(propType) != 0);
    u8 *model = 0;
    PropModel *propModel;
    const ModelPackEntry *entry;

    prop->unk24 = (Prop_unk24 *)geometry;
    if (geometry == 0) {
        prop->model_pointer = 0;
        return;
    }
    prop->unk8C = 0;
    prop->unk86 = geometry[0x1C];
    prop->object_type = propType;

    if (geometry[0x1C] == 2) {
        model = _malloc(0x60);
        if (model != 0) {
            *(s16 *)(model + 0x4A) = propType;
            *(s32 *)(model + 0x50) = 0;
            *(s32 *)(model + 0x54) = 0;
            *(s16 *)(model + 0x4C) = -1;
            model[0x4E] = 0;
            model[0x5B] = 0;
            *(void **)(model + 0x14) = _malloc((u32)D_global_asm_80750AB4 << 6);
            *(void **)(model + 0x18) = _malloc((u32)D_global_asm_80750AB4 << 6);
        }
    } else if (geometry[0x1C] == 1) {
        model = _malloc(sizeof(PropModel));
        propModel = (PropModel *)model;
        if (propModel != 0) {
            propModel->unkB4 = propType;
            propModel->unkB8 = 0;
            propModel->unkA0[0] = (s32)(geometry + *(u32 *)(geometry + 0x40));
            propModel->unkA0[2] = (s32)(geometry + *(u32 *)(geometry + 0x44));
            propModel->unkB0 = (s32)(geometry + *(u32 *)(geometry + 0x48));
            propModel->unkBC = 0;
            propModel->unkB6 = -1;
            propModel->unkC3 = 0;

            entry = find_replacement(MODEL_PACK_PROP, propType, 0);
            if (entry != 0) {
                propModel->unkA0[0] = (s32)get_pack_data(entry->dl1Offset, entry->dl1Size);
                propModel->unkA0[2] = (s32)get_pack_data(entry->dl2Offset, entry->dl2Size);
                propModel->unkB0 = (s32)get_pack_data(entry->segment8Offset, entry->segment8Size);
            }
        }
    }
    prop->model_pointer = (PropModel *)model;
}

typedef struct {
    u16 modelId;
    u16 users;
    void *header;
    u8 variant;
} ActorModelCache;

typedef struct {
    s32 vertices;
    s32 *displayLists;
    s32 bones;
    s32 unkC;
    s32 unk10;
    void *unk14;
    u8 pad18[8];
    u8 boneCount;
    u8 displayListCount;
    u8 pad22[6];
} ActorModelHeader;

extern ActorModelCache D_global_asm_807FB630[];
extern void *D_global_asm_807FB634;
extern u16 D_global_asm_807FBB30;
extern u16 D_global_asm_807FBB32;
extern s32 D_global_asm_80746B64;

static s32 *copy_actor_display_list(const Gfx *dl, u32 size) {
    u8 *copy = _malloc(size + sizeof(s32));
    s32 *displayLists;

    if (copy == 0) {
        return 0;
    }
    memcpy(copy, dl, size);
    displayLists = (s32 *)(copy + size);
    displayLists[0] = (s32)copy;
    return displayLists;
}

static void restore_display_list_calls(const Gfx *dl, u32 size, Gfx *copy) {
    u32 i;

    for (i = 0; i < size / sizeof(Gfx); i++) {
        if ((dl[i].words.w0 >> 24) == G_DL && ((dl[i].words.w0 >> 16) & 0xFF) == G_DL_PUSH) {
            copy[i] = dl[i];
        }
    }
}

RECOMP_PATCH void *func_global_asm_80612E90(Actor *actor, s32 modelId, u8 variant) {
    const ModelPackEntry *entry;
    const Gfx *dl = 0;
    s32 *replacement = 0;
    ActorModelHeader *header;
    s32 delta;
    s32 i;

    for (i = 0; i < D_global_asm_807FBB30; i++) {
        if (modelId == D_global_asm_807FB630[i].modelId && variant == D_global_asm_807FB630[i].variant) {
            D_global_asm_807FB630[i].users++;
            func_global_asm_80687D50(actor, D_global_asm_807FB630[i].header);
            return D_global_asm_807FB630[i].header;
        }
    }
    if (D_global_asm_807FBB32 >= 0x20) {
        return D_global_asm_807FB634;
    }
    header = getPointerTableFile(5, modelId - 1, 1, 1);
    if (header == 0) {
        return 0;
    }
    entry = (variant <= 1 && header->displayListCount == 1) ? find_replacement(MODEL_PACK_ACTOR, modelId, header->boneCount) : 0;
    if (entry != 0) {
        dl = get_pack_data(entry->dl1Offset, entry->dl1Size);
        replacement = copy_actor_display_list(dl, entry->dl1Size);
    }

    D_global_asm_807FB630[i].modelId = modelId;
    D_global_asm_807FB630[i].variant = variant;
    D_global_asm_807FB630[i].users = 1;
    D_global_asm_807FB630[i].header = header;
    D_global_asm_807FBB30++;

    delta = (s32)header - header->vertices + sizeof(ActorModelHeader);
    header->vertices += delta;
    header->displayLists = (s32 *)((s32)header->displayLists + delta);
    for (i = 0; i < header->displayListCount; i++) {
        header->displayLists[i] += delta;
    }
    if (header->bones != 0) {
        header->bones += delta;
    } else {
        header->bones = (s32)&D_global_asm_80746B64;
        header->boneCount = 1;
    }
    header->unkC += delta;
    header->unk10 += delta;

    if (replacement != 0) {
        header->displayLists = replacement;
    }
    func_global_asm_8061324C(*header->displayLists, header->displayLists, &header->unk14, delta);
    if (replacement != 0) {
        restore_display_list_calls(dl, entry->dl1Size, (Gfx *)*header->displayLists);
    } else {
        func_global_asm_8065CDB0(*header->displayLists, header->displayLists);
        func_global_asm_806133C8(*header->displayLists, header->displayLists);
    }
    func_global_asm_80687D50(actor, header);
    if ((variant & 1) && replacement == 0) {
        func_global_asm_806130A4(*header->displayLists, header->displayLists);
    }
    return header;
}
