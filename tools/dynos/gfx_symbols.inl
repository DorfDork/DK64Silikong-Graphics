/*
    Parameters are, in this order:
      1  : Symbol category (0 for manual definition and 1 for automatic).
      2  : Symbol name.
      3  : Number of arguments.
      4+ : Type of the arguments in the order they appear in the command.
    Argument types are the following:
    - GFX_PARAM_INT = integer
    - GFX_PARAM_PTR = Undefined pointer type
    - GFX_PARAM_VTX = Vtx pointer
    - GFX_PARAM_TEX = Texture pointer
    - GFX_PARAM_GFX = Gfx pointer
*/

GFX_SYMBOL(1, gsDPFullSync,            0)
GFX_SYMBOL(1, gsDPTileSync,            0)
GFX_SYMBOL(1, gsDPPipeSync,            0)
GFX_SYMBOL(1, gsDPLoadSync,            0)
GFX_SYMBOL(1, gsDPNoOp,                0)
GFX_SYMBOL(1, gsDPNoOpTag,             1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPEndDisplayList,      0)
GFX_SYMBOL(1, gsSPDisplayList,         1,  GFX_PARAM_GFX)
GFX_SYMBOL(1, gsSPBranchList,          1,  GFX_PARAM_GFX)
GFX_SYMBOL(1, gsSPCullDisplayList,     2,  GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPSegment,             2,  GFX_PARAM_INT, GFX_PARAM_PTR)
GFX_SYMBOL(1, gsSPMatrix,              2,  GFX_PARAM_PTR, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPPopMatrix,           1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPPopMatrixN,          2,  GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPPerspNormalize,      1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPVertex,              3,  GFX_PARAM_VTX, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPModifyVertex,        3,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSP1Triangle,           4,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSP2Triangles,          8,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT,
                                           GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSP1Quadrangle,         5,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPLine3D,              3,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPNumLights,           1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPLight,               2,  GFX_PARAM_PTR, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPTexture,             5,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPGeometryMode,        2,  GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPSetGeometryMode,     1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPClearGeometryMode,   1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPLoadGeometryMode,    1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPSetOtherMode,        4,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPFogPosition,         2,  GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsSPFogFactor,           2,  GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsMoveWd,                3,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetOtherMode,        2,  GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPPipelineMode,        1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetCycleType,        1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetTexturePersp,     1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetTextureDetail,    1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetTextureLOD,       1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetTextureLUT,       1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetTextureFilter,    1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetTextureConvert,   1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetCombineKey,       1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetColorDither,      1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetAlphaDither,      1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetAlphaCompare,     1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetDepthSource,      1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetRenderMode,       2,  GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetPrimColor,        6,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT,
                                           GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetEnvColor,         4,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetFogColor,         4,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetBlendColor,       4,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetFillColor,        1,  GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetPrimDepth,        2,  GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetKeyR,             3,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetKeyGB,            6,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT,
                                           GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetConvert,          6,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT,
                                           GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetScissor,          5,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPFillRectangle,       4,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetTextureImage,     4,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_TEX)
GFX_SYMBOL(1, gsDPSetTile,             12, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT,
                                           GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT,
                                           GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPSetTileSize,         5,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPLoadTile,            5,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPLoadBlock,           5,  GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPLoadTLUTCmd,         2,  GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(1, gsDPLoadTLUT_pal16,      2,  GFX_PARAM_INT, GFX_PARAM_TEX)
GFX_SYMBOL(1, gsDPLoadTLUT_pal256,     1,  GFX_PARAM_TEX)

GFX_SYMBOL(0, gsSPSetLights0,          1,  GFX_PARAM_PTR)
GFX_SYMBOL(0, gsSPSetLights1,          1,  GFX_PARAM_PTR)
GFX_SYMBOL(0, gsSPLightColor,          2,  GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(0, gsDPSetCombineMode,      2,  GFX_PARAM_INT, GFX_PARAM_INT)
GFX_SYMBOL(0, gsDPSetCombineLERP,      16, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT,
                                           GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT,
                                           GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT,
                                           GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT, GFX_PARAM_INT)
