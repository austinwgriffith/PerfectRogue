#ifndef _IN_GAME_WALLHIT_H
#define _IN_GAME_WALLHIT_H
#include <ultra64.h>
#include "data.h"
#include "types.h"

void wallhitReset(void);

s16 wallhitFinaliseAxis(f32 arg0);
void wallhitFree(struct wallhit *wallhit);
void wallhitsFreeByProp(struct prop *prop, s8 layer);
bool chrIsUsingPaintball(struct chrdata *chr);
void wallhitChooseBloodColour(struct prop *prop);
void wallhitFade(struct wallhit *wallhit, u32 arg1);
bool wallhitRemoveOneInRoom(s32 arg0);
void wallhitRemoveOne(void);
void wallhitsTick(void);
#ifndef PLATFORM_N64
void wallhitBeginViewport(void);
#endif

void wallhitCreate(struct coord *relpos, struct coord *arg1, struct coord *arg2, s16 arg3[3],
		s16 arg4[3], s16 texnum, RoomNum room, struct prop *objprop,
		s8 mtxindex, s8 arg9, struct chrdata *chr, bool xlu);

void wallhitCreateWith20Args(struct coord *relpos, struct coord *arg1, struct coord *arg2, s16 arg3[3],
		s16 arg4[3], s16 texnum, RoomNum room, struct prop *objprop,
		struct prop *chrprop, s8 mtxindex, s8 arg10, struct chrdata *chr,
		f32 width, f32 height, u8 minalpha, u8 maxalpha,
		s32 rotdeg, u32 timermax, u32 timerspeed, bool xlu);

s32 wallhit0f140750(struct coord *coord);
Gfx *wallhitRenderPropHits(Gfx *gdl, struct prop *prop, bool xlupass);
Gfx *wallhitRenderBgHits(s32 roomnum, Gfx *gdl);
void wallhitsRecolour(void);
void wallhitFadeSplatsForRemovedChr(struct prop *chrprop);
void wallhitRemoveOldestWoundedSplatByChr(struct prop *chrprop);

#ifndef PLATFORM_N64
// MOD: decal regression test (modstress.c, --selftest-decals)
s32 wallhitTestScout(s32 attempts);
void wallhitTestSetRoom(s32 room, f32 cx, f32 cz, f32 radius);
s32 wallhitTestRoomCount(s32 room);
void wallhitTestDescribe(s32 room, const struct coord *eye);
void wallhitTestSetSize(f32 scale);
s32 wallhitTestSpawn(s32 count, s32 timeredper);
s32 wallhitTestCheckLists(s32 *faults, s32 *slots);
s32 wallhitTestAnimating(void);
s32 wallhitTestFreeSome(s32 max);
#endif

#endif
