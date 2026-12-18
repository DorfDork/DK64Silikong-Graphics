#pragma once

#include "ultra64.h"

typedef struct CustomModelAsset {
    s32 propType;

    const Gfx *dl1;
    u32 dl1Size;

    const Gfx *dl2;
    u32 dl2Size;

    const void *segment8Data;
    u32 segment8Size;
} CustomModelAsset;

typedef struct CustomActorAsset {
    s32 modelId;
    u8 boneCount;
    const Gfx *dl;
    u32 dlSize;
} CustomActorAsset;
