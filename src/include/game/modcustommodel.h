#ifndef _IN_GAME_MODCUSTOMMODEL_H
#define _IN_GAME_MODCUSTOMMODEL_H
#include <ultra64.h>
#include "types.h"

/**
 * MOD: custom character models (see claude/custom-models-plan.md).
 *
 * data/models/models.txt maps body numbers to OBJ meshes:
 *     body 0x68 camisole_woman.obj
 * The body keeps its own skeleton, hit boxes and head spot; its geometry is
 * replaced by the OBJ's, whose groups j<N> are attached to the joint with
 * matrix index N, in the body's rest pose (model units).
 *
 * Own body slots (Perfect Random's look selector lists them):
 *     model <slot 0-311> <template body> <obj> <name shown in the selector>
 *     model 0 0x68 maid_torn.obj Maid (Torn)
 * Slot N is body CUSTOMMODEL_FIRST + N, a copy of the template body's row
 * (file, gender, flags) drawn with the OBJ; the template itself is unchanged.
 * Add neck=<donor body> before the display name if the OBJ uses a different
 * body's neck geometry. If present, head=<slot> comes before neck=<donor body>.
 *
 * --custommodel-dump           write data/models/dump/body-XX-skeleton.txt and
 *                              body-XX.obj for every body loaded (before any
 *                              replacement), for authoring
 * --custommodel-force <body>   every chr spawned from a setup uses that body
 */

// Separate from GoldenEye, imported outfits and the 512..575 head bank.
#define GUARD_FIT_FIRST 576
#define GUARD_FIT_LIMIT 608
s32 guardFitBase(s32 body);
s32 guardFitVariant(s32 body);
#define CUSTOMMODEL_FIRST 200   // first unused custom row
#define CUSTOMMODEL_MAX   312 // rows 200..511, immediately below the face bank

// Keep the on-disk packedchr layout and stock 255 random-body sentinel.
// Custom IDs use blocks of 55, with the block in the unused setup byte.
// Offset the tag so neither zero nor -1 padding can select a higher block.
static inline void customModelPackBody(struct packedchr *chr, s32 body)
{
    if (body >= GUARD_FIT_FIRST && body < GUARD_FIT_LIMIT) {
        // Tag the reserved block after all six custom model blocks.
        chr->bodynum = CUSTOMMODEL_FIRST + body - GUARD_FIT_FIRST;
        chr->unk02 = -70;
        return;
    }
    if (body >= CUSTOMMODEL_FIRST && body < CUSTOMMODEL_FIRST + CUSTOMMODEL_MAX) {
        s32 slot = body - CUSTOMMODEL_FIRST;
        chr->bodynum = CUSTOMMODEL_FIRST + slot % 55;
        chr->unk02 = slot < 55 ? 0 : -64 - slot / 55;
    } else {
        chr->bodynum = body;
        chr->unk02 = 0;
    }
}

static inline s32 customModelUnpackBody(const struct packedchr *chr)
{
    if (chr->unk02 == -70 && chr->bodynum >= CUSTOMMODEL_FIRST
            && chr->bodynum < CUSTOMMODEL_FIRST + GUARD_FIT_LIMIT - GUARD_FIT_FIRST)
        return GUARD_FIT_FIRST + chr->bodynum - CUSTOMMODEL_FIRST;
    s32 block = -64 - chr->unk02;
    s32 body = chr->bodynum + block * 55;
    if (chr->bodynum >= CUSTOMMODEL_FIRST && chr->bodynum < 255 && block > 0
            && body < CUSTOMMODEL_FIRST + CUSTOMMODEL_MAX) return body;
    return chr->bodynum;
}

#define CUSTOMMODEL_HEAD_MAX 32 // signed setup head IDs have 32 reserved slots

// Custom models with their own slot ("model" lines), in slot order
s32 customModelCount(void);
s32 customModelSlotAt(s32 index);     // the slot of the index-th one, or -1
s32 customModelSlotIndex(s32 slot);   // its index, or -1 when not defined
const char *customModelName(s32 slot);
s32 customModelHead(s32 slot);        // its paired custom head ("head=" on its line), or -1
s32 customModelModHeadCount(void);
s32 customModelModHeadAt(s32 index);
s32 customModelBody(s32 slot);        // CUSTOMMODEL_FIRST + slot, or -1
s32 customModelNeckBody(s32 bodynum); // neck donor if the custom mesh is loaded
bool customModelMakeHeadVerticesWritable(s32 headnum, struct modelrodata_dl *rodata);

// Call right after a body's modeldef is loaded from its file
void customModelOnBodyLoaded(s32 bodynum, struct modeldef *modeldef);

// The body a setup chr should use (the forced one with --custommodel-force)
s32 customModelSpawnBody(s32 bodynum);

// --custommodel-shot <prefix>: test pictures of a custom body (each frame)
void customModelShotTick(void);

// The head for a forced chr: a bank head with --custommodel-head <slot>
s32 customModelForcedHead(s32 headnum);

// MOD: skin tint. After a chr's head is on: its body skin is tinted towards
// the head's skin, for that chr only
void customModelTintSkin(struct model *model, s32 bodynum, s32 headnum, struct modeldef *bodydef, struct modeldef *headdef);

// MOD: --custommodel-hittest, from chr.c once a chr's matrices are set
void customModelAfterMatrices(struct chrdata *chr);

// Forget per-stage caches (from bodyreset.c)
void customModelStageReset(void);

// True when --custommodel-force is active
bool customModelForcing(void);

// MOD: detail levels (Video.ModelLod, Video.ModelLodNear, Video.ModelLodFar).
// Custom meshes get reduced copies when first built; distance nodes pick one.
extern s32 g_ModelLod;
extern s32 g_ModelLodNear;
extern s32 g_ModelLodFar;
s32 customModelLodLevel(struct modelnode *node); // -1 unless one of our distance nodes
struct modelnode *customModelMeshAfterBbox(struct model *model, struct modelnode *bbox);
void customModelForceFullDetail(struct model *model);
void customModelLodSync(struct model *model, bool forcefull); // one level for the whole chr (after its matrices)
extern s32 g_ModelStockMerge;
void customModelStockBatchOpen(void); // MOD: perf - propsRender: bodies of one room drawn batched
Gfx *customModelStockBatchClose(Gfx *gdl);
s32 customModelShownLevel(struct model *model); // MOD: debug - 0 full, 1 medium, 2 low, -1 unknown
struct modelrenderdata;
bool customModelStockRender(struct modelrenderdata *renderdata, struct model *model, struct modelnode *node,
		void (*applymode)(struct modelrenderdata *renderdata, s32 mcount)); // MOD: perf - stock bodies at distance
#define CM_DL_HITONLY    1 // our display list node: hit tests only, never drawn
#define CM_DL_RENDERONLY 2 // drawn, never hit-tested
s32 customModelDlKind(struct modelnode *node);
void customModelPrepareLods(void); // at boot (first body load): make any missing levels (cached)

#endif
