#pragma once

#include <PR/ultratypes.h>

#define MODEL_PACK_MAGIC 0x534C4B50
#define MODEL_PACK_VERSION 2

/* A prop's first display list starts with a gsDPNoOpTag of this. */
#define MODEL_PACK_DL_TAG 0x534C4B47

typedef enum ModelPackType {
    MODEL_PACK_PROP,
    MODEL_PACK_ACTOR,
} ModelPackType;

typedef struct ModelPackHeader {
    u32 magic;
    u32 version;
    u32 modelCount;
    u32 modelTableOffset;
    u32 relocationCount;
    u32 relocationTableOffset;
} ModelPackHeader;

typedef struct ModelPackEntry {
    u32 type;
    u32 id;
    u32 boneCount;
    u32 dl1Offset;
    u32 dl1Size;
    u32 dl2Offset;
    u32 dl2Size;
    u32 segment8Offset;
    u32 segment8Size;
} ModelPackEntry;

const void *get_pack_data(u32 offset, u32 size);
const ModelPackEntry *find_replacement(ModelPackType type, s32 id, u32 boneCount);
