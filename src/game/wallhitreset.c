#include <ultra64.h>
#include "constants.h"
#include "prcompat.h"
#include "bss.h"
#include "lib/memp.h"
#include "data.h"
#include "types.h"
#ifndef PLATFORM_N64
#include "video.h" // MOD: Video.UnlimitedDecals
#include <stdlib.h>
#include <string.h>
#define DECALS_HARDCAP (1 << 22) // MOD: unlimited decals - the most slots the pool grows to (about 500 MB of address space, only the used part is touched); past it new decals stop, none is recycled
extern s32 g_BenchStockBlood; // MOD: bench - modstress.c: --bench-decals 2 leaves the stock blood limits
#endif

u16 *g_WallhitCountsPerRoom;
s32 g_WallhitsMax;
s32 g_WallhitsCap; // MOD: unlimited decals - slots the pool can grow to (0: a fixed pool); g_WallhitsMax is how many exist now
#ifndef PLATFORM_N64
static struct wallhit *g_WallhitsHeap; // MOD: unlimited decals - the grown pool's memory (malloc, not the stage pool)
#endif
u32 g_WallhitsNumSettled;
u32 g_WallhitsNumFree;
u32 g_WallhitsNumUsed;
u32 g_WallhitsNumBloodSettled;
u32 g_WallhitsNumNonbloodSettled;
s32 g_MinPropWallhits;
u32 g_MaxPropWallhits;
s32 g_MinBgWallhitsPerRoom;
s32 g_MaxBgWallhitsPerRoom;
u32 var8009cc6c;
s32 g_WallhitsCriticalSpareLimit;
s32 g_WallhitsGoalSpareLimit;
f32 g_WallhitTargetBloodRatio;

/**
 * Initialises an array of room numbers and a linked list of structs.
 *
 * Related to blood splats, bullet holes and scorch marks.
 * With this function nopped they do not appear.
 */
void wallhitReset(void)
{
	s32 stack;
	s32 type = 2;
	s32 i;

#ifndef PLATFORM_N64
	g_WallhitsCap = 0;
#endif

	if (IS4MB()) {
		type = 0;
	} else if ((g_Vars.coopplayernum >= 0 || g_Vars.antiplayernum >= 0) && PLAYERCOUNT() == 2) {
#ifndef PLATFORM_N64
		type = 2; // MOD: co-op effects - as many bullet holes and blood marks as solo
#else
		type = 1;
#endif
	} else if (PLAYERCOUNT() >= 2) {
#ifndef PLATFORM_N64
		type = 2; // MOD: split-screen decals - as many bullet holes and blood marks as solo (and unlimited)
#else
		type = 0;
#endif
	}

	switch (type) {
	case 0:
		// 4MB or MP with 2+ players
		g_WallhitsMax = 80;
		g_MinPropWallhits = 10;
		g_MaxPropWallhits = 40;
		g_MinBgWallhitsPerRoom = 1;
		g_MaxBgWallhitsPerRoom = 25;
		var8009cc6c = 20;
		g_WallhitsCriticalSpareLimit = 5;
		g_WallhitsGoalSpareLimit = 15;
		g_WallhitTargetBloodRatio = 0.3f;
		break;
	case 1:
		// 2 player coop/anti
		g_WallhitsMax = 200;
		g_MinPropWallhits = 25;
		g_MaxPropWallhits = 100;
		g_MinBgWallhitsPerRoom = 4;
		g_MaxBgWallhitsPerRoom = 40;
		var8009cc6c = 80;
		g_WallhitsCriticalSpareLimit = 20;
		g_WallhitsGoalSpareLimit = 30;
		g_WallhitTargetBloodRatio = 0.4f;
		break;
	case 2:
	default:
		// 1 player 8MB
		g_WallhitsMax = 360;
		g_MinPropWallhits = 50;
		g_MaxPropWallhits = 120;
		g_MinBgWallhitsPerRoom = 10;
		g_MaxBgWallhitsPerRoom = 60;
		var8009cc6c = 180;
		g_WallhitsCriticalSpareLimit = 25;
		g_WallhitsGoalSpareLimit = 40;
		g_WallhitTargetBloodRatio = 0.5f;
		break;
	}

#ifndef PLATFORM_N64
	// MOD: decal limit (Video.Decals) - how many bullet holes, blood and scorch marks are kept,
	// the oldest recycled when it's full, as before: 0 none, 360 the original's (one player's,
	// the port's in split screen and co-op too), the room and prop limits scaled with it (720 and
	// 2880, the menu's other steps, x2 and x8); 8192, the most, keeps the old Unlimited's limits
	{
		const s32 count = videoDecalLimitCount();

		if (count == 0) {
			g_WallhitsMax = 0;
		} else if (type != 0 && count == DECALS_MAX) {
			g_WallhitsMax = DECALS_MAX;
			g_MinPropWallhits = 1000;
			g_MaxPropWallhits = 4096;
			g_MinBgWallhitsPerRoom = 1000;
			g_MaxBgWallhitsPerRoom = DECALS_MAX;
			var8009cc6c = 4096;
			g_WallhitsCriticalSpareLimit = 25;
			g_WallhitsGoalSpareLimit = 40;
		} else if (type != 0 && count != DECALS_VANILLA) {
#define DECALS_SCALE(v) ((v) * count / DECALS_VANILLA > 1 ? (v) * count / DECALS_VANILLA : 1)
			g_WallhitsMax = count;
			g_MinPropWallhits = DECALS_SCALE(50);
			g_MaxPropWallhits = DECALS_SCALE(120);
			g_MinBgWallhitsPerRoom = DECALS_SCALE(10);
			g_MaxBgWallhitsPerRoom = DECALS_SCALE(60);
			var8009cc6c = DECALS_SCALE(180);

			if (count < DECALS_VANILLA) {
				// fewer than the original's: the spare ones kept free scale down too
				g_WallhitsCriticalSpareLimit = DECALS_SCALE(25);
				g_WallhitsGoalSpareLimit = DECALS_SCALE(40) + 1;
			}
#undef DECALS_SCALE
		}
	}

	// MOD: gore - no limit on blood decals but the memory. The pool is as big
	// as a quarter of the stage pool's free space allows (a slot is the decal
	// and its clip record, about 2 KB), up to 20000 slots for one player and
	// 8000 for more, and no room or object holds fewer than the whole pool.
	// Stock's sizes are the floor. (CE v3: this is the Decal Limit's top setting, "Unlimited",
	// the default; the lower settings keep CE's fixed counts)
	if (STAGE_IS_LEVEL(g_Vars.stagenum) && !g_BenchStockBlood && videoDecalLimitCount() == DECALS_MAX) {
		s32 want = type == 2 ? 20000 : 8000;
		s32 fit = (s32)((mempGetStageFreeTotal() / 4) / (sizeof(struct wallhit) + 2048));

		if (fit > want) {
			fit = want;
		}

		if (fit > g_WallhitsMax) {
			g_WallhitsMax = fit;
		}

		if (g_WallhitsMax < DECALS_MAX) {
			g_WallhitsMax = DECALS_MAX; // the pool starts at 8192 slots whatever the stage pool's room
		}

		// no limit: the pool grows as decals go up (wallhitGrow, wallhit.c), the room and prop
		// limits are the whole of it
		g_WallhitsCap = DECALS_HARDCAP;
		g_WallhitsCriticalSpareLimit = 0; // no decal is faded to make room (wallhitsTick): the pool just grows
		g_WallhitsGoalSpareLimit = 0;
		g_MaxBgWallhitsPerRoom = DECALS_HARDCAP;
		g_MaxPropWallhits = DECALS_HARDCAP;
	}
#endif

#ifndef PLATFORM_N64
	{
		extern void wallhitListsReset(void); // MOD: wallhit perf - wallhit.c
		wallhitListsReset();
	}
#endif

	g_WallhitCountsPerRoom = NULL;
	g_WallhitsNumSettled = 0;
	g_WallhitsNumFree = 0;
	g_WallhitsNumUsed = 0;
	g_WallhitsNumBloodSettled = 0;
	g_WallhitsNumNonbloodSettled = 0;

	if (!STAGE_IS_LEVEL(g_Vars.stagenum)) {
		g_WallhitsMax = 0;
	}

	if (g_WallhitsMax == 0) {
		g_Wallhits = NULL;
#ifndef PLATFORM_N64
		free(g_WallhitsHeap);
		g_WallhitsHeap = NULL;
		g_WallhitsCap = 0;
		// MOD: decal limit - Disable Decals: the last level's lists (in its freed memory) are
		// dropped too, or a new wallhit was taken from them
		g_FreeWallhits = NULL;
		g_ActiveWallhits = NULL;
#endif
	} else {
		// Allocate an array of s16 room numbers followed by a bunch of structs
		u32 numberssize;
		u32 structssize;
		void *ptr;

		structssize = g_WallhitsMax * sizeof(struct wallhit);
		structssize += 0xf;
		structssize &= ~0xf;

		numberssize = g_Vars.roomcount * 2;
		numberssize += 0xf;
		numberssize &= ~0xf;

#ifndef PLATFORM_N64
		if (g_WallhitsCap > 0) {
			// MOD: unlimited decals - the structs are in their own memory, sized for the most the
			// pool grows to; only the first g_WallhitsMax are set up (the rest by wallhitGrow)
			free(g_WallhitsHeap);
			g_WallhitsHeap = (struct wallhit *)malloc((size_t)g_WallhitsCap * sizeof(struct wallhit));

			if (g_WallhitsHeap == NULL) {
				g_WallhitsCap = 0;
			} else {
				memset(g_WallhitsHeap, 0, (size_t)g_WallhitsMax * sizeof(struct wallhit));
			}
		} else {
			free(g_WallhitsHeap);
			g_WallhitsHeap = NULL;
		}

		if (g_WallhitsCap > 0) {
			ptr = mempAlloc(numberssize, MEMPOOL_STAGE);
		} else {
			ptr = mempAlloc(structssize + numberssize, MEMPOOL_STAGE);
		}
#else
		ptr = mempAlloc(structssize + numberssize, MEMPOOL_STAGE);
#endif

		g_WallhitCountsPerRoom = ptr;
#ifndef PLATFORM_N64
		if (g_WallhitsCap > 0) {
			g_Wallhits = g_WallhitsHeap;
		} else
#endif
		g_Wallhits = (struct wallhit *)((uintptr_t)ptr + numberssize);
		g_FreeWallhits = NULL;
		g_ActiveWallhits = 0;

		// Initialise structs
		for (i = 0; i < g_WallhitsMax; i++) {
			g_Wallhits[i].timermax = 0;
			g_Wallhits[i].timercur = 0;
			g_Wallhits[i].createdframe = 0;
			g_Wallhits[i].inuse = false;
			g_Wallhits[i].roomnum = -1;
			g_Wallhits[i].chrprop = NULL;
			g_Wallhits[i].objprop = NULL;
			g_Wallhits[i].localnext = NULL;
			g_Wallhits[i].localprev = NULL;
			g_Wallhits[i].animslot = 0;
			g_Wallhits[i].propslot = 0;

			g_WallhitsNumFree++;

			g_Wallhits[i].globalnext = g_FreeWallhits;
			g_FreeWallhits = &g_Wallhits[i];
		}

		// Initialise room numbers
		for (i = 0; i < g_Vars.roomcount; i++) {
			g_WallhitCountsPerRoom[i] = 0;
		}
	}
}
