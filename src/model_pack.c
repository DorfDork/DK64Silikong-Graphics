#include "modding.h"
#include "ultra64.h"
#include "model_pack.h"

extern u8 gModelPack[];

static const ModelPackEntry *sEntries;
static u32 sEntryCount;

const void *get_pack_data(u32 offset, u32 size) {
    return (size != 0) ? gModelPack + offset : NULL;
}

const ModelPackEntry *find_replacement(ModelPackType type, s32 id, u32 boneCount) {
    u32 i;

    for (i = 0; i < sEntryCount; i++) {
        if (sEntries[i].type == type && sEntries[i].id == (u32)id && sEntries[i].boneCount == boneCount) {
            return &sEntries[i];
        }
    }
    return NULL;
}

RECOMP_CALLBACK("*", recomp_on_init) void model_pack_register(void) {
    const ModelPackHeader *header = (const ModelPackHeader *)gModelPack;
    const u32 *relocations;
    u32 i;

    if (header->magic != MODEL_PACK_MAGIC || header->version != MODEL_PACK_VERSION) {
        recomp_printf("Silikong Graphics: the model pack version doesn't match. Rebuild it with run.bat\n");
        return;
    }

    relocations = (const u32 *)(gModelPack + header->relocationTableOffset);
    for (i = 0; i < header->relocationCount; i++) {
        *(u32 *)(gModelPack + relocations[i]) += (u32)gModelPack;
    }
    sEntries = (const ModelPackEntry *)(gModelPack + header->modelTableOffset);
    sEntryCount = header->modelCount;
}
