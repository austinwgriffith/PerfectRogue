#include <ultra64.h>
#include "constants.h"
#include "game/dlights.h"
#include "game/chr.h"
#include "game/game_0b0fd0.h"
#include "game/tex.h"
#include "game/playermgr.h"
#include "game/room.h"
#include "game/gfxmemory.h"
#include "game/file.h"
#include "game/options.h"
#include "game/utils.h"
#include "game/wallhit.h"
#include "bss.h"
#include "lib/main.h"
#include "lib/rng.h"
#include "lib/mtx.h"
#include "data.h"
#include "types.h"
#ifndef PLATFORM_N64
#include <stdlib.h>
#include <string.h>
#include "gelevels.h"
#include "game/lv.h" // MOD: wallhit timers - LV_STEPS240
#include "game/camera.h"
#include "game/bg.h"
#include "lib/collision.h"
#endif

#define WALLHITTYPE_SOFT   0
#define WALLHITTYPE_BULLET 1
#define WALLHITTYPE_SCORCH 2
#define WALLHITTYPE_BLOOD  3
#define WALLHITTYPE_PAINT  4

#define IS_BLOOD_DROP(texnum) (texnum >= WALLHITTEX_BLOOD4 && texnum <= WALLHITTEX_BLOOD4)

#ifndef PLATFORM_N64
#include "system.h" // MOD: sysLogPrintf (the decal test's log)
// Keep Depot's stored marks and bound the draw work in its dense firefights.
enum {
	WALLHIT_BG_VIEW_BUDGET = 384,
	WALLHIT_PROP_VIEW_BUDGET = 128,
	WALLHIT_BG_LAYER_BUDGET = 96,
	WALLHIT_PROP_LAYER_BUDGET = 48,
};
// MOD: decal reserve - decals stop when this much of the frame's display list and vertex memory is
// left, for everything drawn after them (the other rooms, props, characters, effects, the HUD). With
// the limit off a level can hold millions of decals, and drawing them all ran the frame's display
// list to its end (the --selftest-decals crash: "Unknown GBI opcode", with the list 18 KB over).
// (the characters, ragdolls and effects drawn after the decals flickered, or dropped out, with the decals
// up to 96 KB of the end: a crowd of them takes a megabyte or more of vertices)
#define WALLHIT_GFX_RESERVE 131072         // commands (1 MB)
#define WALLHIT_VTX_RESERVE (1536 * 1024)  // bytes
// MOD: decal draw limit - the most decals drawn in one view of one frame (the frame's display list and
// vertex memory are sized for this many: DECALS_EXTRA_GFX/VTX, video.h); the rest of the rooms' decals
// wait for a frame they're nearer the list's front in. Was no limit but the memory
#define WALLHIT_DRAW_LIMIT 10000
#define WALLHIT_GROW_VTX_RESERVE (2048 * 1024) // bytes: growing decals stop here, before drawing's own reserve

static s32 g_WallhitBgDrawsLeft = WALLHIT_BG_VIEW_BUDGET;
static s32 g_WallhitPropDrawsLeft = WALLHIT_PROP_VIEW_BUDGET;
static bool g_WallhitUseDrawBudget;

void decalClipFrameStart(void); // MOD: decalclip.c - the decals drawn counter
s32 decalClipDrawnThisFrame(void);

void wallhitBeginViewport(void)
{
	decalClipFrameStart();
	const char *levelname = gelevelsName(g_Vars.stagenum);
	g_WallhitUseDrawBudget = levelname && strcmp(levelname, "Depot") == 0;
	g_WallhitBgDrawsLeft = WALLHIT_BG_VIEW_BUDGET;
	g_WallhitPropDrawsLeft = WALLHIT_PROP_VIEW_BUDGET;
}

static bool wallhitBgInView(struct wallhit *hit)
{
	const Vtx *a = &hit->vertices[0];
	const Vtx *b = &hit->vertices[2];
	// Half the Manhattan diagonal is conservative under rotation. Include
	// the small offset from the original impact to the drawn surface.
	const f32 radius = 0.5f * (abs(a->x - b->x) + abs(a->y - b->y) + abs(a->z - b->z)) + 4.0f;
	return cam0f0b5b9c(&hit->relpos, radius);
}
#endif

const char var7f1b5a10[] = "WallHit_MakeSpaceRoom : ERROR - Couldn't find any space in room %d\n";

struct wallhit *g_Wallhits;
struct wallhit *g_FreeWallhits;
struct wallhit *g_ActiveWallhits;

s32 var8007f740 = 0;
u8 g_WallhitBloodColour[4] = {0x40, 0x0a, 0x0a, 0x00};
f32 var8007f748 = 1;
f32 var8007f74c = 1;
u32 var8007f750 = 0;
f32 var8007f754 = 0;
f32 var8007f758 = 0;

struct wallhittex {
	f32 width;
	f32 height;
	u8 type;
};

struct wallhittex g_WallhitTexes[] = {
	/*0x00*/ { 10,  10,  WALLHITTYPE_BULLET }, // WALLHITTEX_WATER
	/*0x01*/ { 6,   6,   WALLHITTYPE_BULLET }, // WALLHITTEX_BULLET1
	/*0x02*/ { 8,   8,   WALLHITTYPE_SOFT   }, // WALLHITTEX_SOFT
	/*0x03*/ { 6,   6,   WALLHITTYPE_BULLET }, // WALLHITTEX_GLASS1
	/*0x04*/ { 8,   8,   WALLHITTYPE_BULLET }, // WALLHITTEX_GLASS2
	/*0x05*/ { 12,  12,  WALLHITTYPE_BULLET }, // WALLHITTEX_GLASS3
	/*0x06*/ { 6,   6,   WALLHITTYPE_BULLET }, // WALLHITTEX_BULLET2
	/*0x07*/ { 100, 100, WALLHITTYPE_SCORCH }, // WALLHITTEX_SCORCH
	/*0x08*/ { 24,  24,  WALLHITTYPE_PAINT  }, // WALLHITTEX_PAINT
	/*0x09*/ { 20,  20,  WALLHITTYPE_BLOOD  }, // WALLHITTEX_BLOOD1
	/*0x0a*/ { 20,  20,  WALLHITTYPE_BLOOD  }, // WALLHITTEX_BLOOD2
	/*0x0b*/ { 20,  20,  WALLHITTYPE_BLOOD  }, // WALLHITTEX_BLOOD3
	/*0x0c*/ { 20,  20,  WALLHITTYPE_BLOOD  }, // WALLHITTEX_BLOOD4
	/*0x0d*/ { 6,   6,   WALLHITTYPE_BULLET }, // WALLHITTEX_BPGLASS1
	/*0x0e*/ { 8,   8,   WALLHITTYPE_BULLET }, // WALLHITTEX_BPGLASS2
	/*0x0f*/ { 12,  12,  WALLHITTYPE_BULLET }, // WALLHITTEX_BPGLASS3
	/*0x10*/ { 4,   4,   WALLHITTYPE_BULLET }, // WALLHITTEX_WOOD
	/*0x11*/ { 6,   6,   WALLHITTYPE_BULLET }, // WALLHITTEX_METAL
};

s16 wallhitFinaliseAxis(f32 value)
{
	if (value > var8007f754) {
		var8007f754 = value;
	} else if (-value > var8007f758) {
		var8007f758 = -value;
	}

	if (value > 8000) {
		value = 8000;
	} else if (value < -8000) {
		value = -8000;
	}

	if (value > 0) {
		value += 0.5f;
	} else {
		value -= 0.5f;
	}

	return value;
}

#ifndef PLATFORM_N64
extern s32 g_WallhitsCap;

// MOD: unlimited decals - set up more of the pool's slots (up to g_WallhitsCap): they're
// free and on the free list, and loops over the pool now take in the new ones
static void wallhitGrow(s32 wanted)
{
	s32 end;
	s32 i;

	if (g_WallhitsCap <= g_WallhitsMax || g_Wallhits == NULL) {
		return;
	}

	end = g_WallhitsMax + wanted;

	if (end > g_WallhitsCap) {
		end = g_WallhitsCap;
	}

	memset(&g_Wallhits[g_WallhitsMax], 0, (size_t)(end - g_WallhitsMax) * sizeof(struct wallhit));

	for (i = g_WallhitsMax; i < end; i++) {
		g_Wallhits[i].timermax = 0;
		g_Wallhits[i].timercur = 0;
		g_Wallhits[i].createdframe = 0;
		g_Wallhits[i].inuse = false;
		g_Wallhits[i].fading = false;
		g_Wallhits[i].expanding = false;
		g_Wallhits[i].roomnum = -1;
		g_Wallhits[i].chrprop = NULL;
		g_Wallhits[i].objprop = NULL;
		g_Wallhits[i].vertices2 = NULL;
		g_Wallhits[i].localnext = NULL;
		g_Wallhits[i].localprev = NULL;

		g_WallhitsNumFree++;

		g_Wallhits[i].globalnext = g_FreeWallhits;
		g_FreeWallhits = &g_Wallhits[i];
	}

	g_WallhitsMax = end;
}
#endif

#ifndef PLATFORM_N64
// MOD: wallhit perf - decals that still change (growing, fading, expanding) are kept in a list of
// their own, so wallhitsTick() walks those and not every slot of a pool that can hold millions
// (a settled decal is finished once, when it comes off the list). Entries remember their place
// (animslot, 1-based, 0: not on it) so one comes off in O(1) by swapping the last into its place.
// The decals on props are kept the same way (propslot): wallhitsRecolour() visits those and the
// lists of the rooms whose light changed, not every slot.
static struct wallhit **g_WallhitsAnim = NULL;
static s32 g_WallhitsAnimCount = 0;
static s32 g_WallhitsAnimCap = 0;
static struct wallhit **g_WallhitsOnProps = NULL;
static s32 g_WallhitsOnPropsCount = 0;
static s32 g_WallhitsOnPropsCap = 0;

static bool wallhitListAdd(struct wallhit ***list, s32 *count, s32 *cap)
{
	if (*count >= *cap) {
		s32 newcap = *cap ? *cap * 2 : 1024;
		struct wallhit **grown = (struct wallhit **)realloc(*list, (size_t)newcap * sizeof(struct wallhit *));

		if (grown == NULL) {
			return false;
		}

		*list = grown;
		*cap = newcap;
	}

	return true;
}

static void wallhitAnimAdd(struct wallhit *wallhit)
{
	if (wallhit->animslot != 0 || !wallhitListAdd(&g_WallhitsAnim, &g_WallhitsAnimCount, &g_WallhitsAnimCap)) {
		return;
	}

	g_WallhitsAnim[g_WallhitsAnimCount++] = wallhit;
	wallhit->animslot = g_WallhitsAnimCount;
}

static void wallhitAnimRemove(struct wallhit *wallhit)
{
	s32 index = wallhit->animslot - 1;

	if (index < 0 || index >= g_WallhitsAnimCount) {
		wallhit->animslot = 0;
		return;
	}

	g_WallhitsAnim[index] = g_WallhitsAnim[--g_WallhitsAnimCount];
	g_WallhitsAnim[index]->animslot = index + 1;
	wallhit->animslot = 0;
}

static void wallhitPropAdd(struct wallhit *wallhit)
{
	if (wallhit->propslot != 0 || !wallhitListAdd(&g_WallhitsOnProps, &g_WallhitsOnPropsCount, &g_WallhitsOnPropsCap)) {
		return;
	}

	g_WallhitsOnProps[g_WallhitsOnPropsCount++] = wallhit;
	wallhit->propslot = g_WallhitsOnPropsCount;
}

static void wallhitPropRemove(struct wallhit *wallhit)
{
	s32 index = wallhit->propslot - 1;

	if (index < 0 || index >= g_WallhitsOnPropsCount) {
		wallhit->propslot = 0;
		return;
	}

	g_WallhitsOnProps[index] = g_WallhitsOnProps[--g_WallhitsOnPropsCount];
	g_WallhitsOnProps[index]->propslot = index + 1;
	wallhit->propslot = 0;
}

// wallhitreset.c: a new stage has a new pool, none of the old entries is valid
void wallhitListsReset(void)
{
	g_WallhitsAnimCount = 0;
	g_WallhitsOnPropsCount = 0;
}
#endif

void wallhitFree(struct wallhit *wallhit)
{
	s32 i;

	wallhit->timermax = 0;
	wallhit->timercur = 0;
	wallhit->inuse = false;

#ifndef PLATFORM_N64
	wallhitAnimRemove(wallhit); // MOD: wallhit perf
	wallhitPropRemove(wallhit);
#endif

	// MOD: wallhit perf - there is no list of the active decals any more (nothing read it; taking
	// one off walked it from the start): a freed decal only goes on the free list
	wallhit->globalnext = g_FreeWallhits;
	g_FreeWallhits = wallhit;

	// Update the room/prop's wallhit list (MOD: wallhit perf - doubly linked: off in O(1))
	{
		struct wallhit **head;

		if (wallhit->objprop == NULL) {
			head = wallhit->xlu ? &g_Rooms[wallhit->roomnum].xluwallhits : &g_Rooms[wallhit->roomnum].opawallhits;
		} else {
			head = wallhit->xlu ? &wallhit->objprop->xluwallhits : &wallhit->objprop->opawallhits;
		}

		if (wallhit->localprev != NULL) {
			wallhit->localprev->localnext = wallhit->localnext;
		} else if (*head == wallhit) {
			*head = wallhit->localnext;
		}

		if (wallhit->localnext != NULL) {
			wallhit->localnext->localprev = wallhit->localprev;
		}

		wallhit->localnext = NULL;
		wallhit->localprev = NULL;
	}

	wallhit->objprop = NULL;

	g_WallhitsNumUsed--;
	g_WallhitsNumFree++;

	for (i = 0; i < ARRAYCOUNT(wallhit->basecolours); i++) {
		wallhit->basecolours[i].a = 0;
		wallhit->finalcolours[i].a = 0;
	}
}

void wallhitsFreeByProp(struct prop *prop, s8 layer)
{
	struct prop *copy = prop;

	if (layer) {
		while (copy->xluwallhits) {
			wallhitFade(copy->xluwallhits, 1);
			wallhitFree(copy->xluwallhits);
		}
	} else {
		while (copy->opawallhits) {
			wallhitFade(copy->opawallhits, 1);
			wallhitFree(copy->opawallhits);
		}
	}
}

bool chrIsUsingPaintball(struct chrdata *chr)
{
	s32 prevplayernum = g_Vars.currentplayernum;
	bool paintball;

	if (chr && chr->prop && chr->prop->type == PROPTYPE_PLAYER) {
		setCurrentPlayerNum(playermgrGetPlayerNumByProp(chr->prop));
	} else {
		setCurrentPlayerNum(rngRandom() % PLAYERCOUNT());
	}

	paintball = optionsGetPaintball(g_Vars.currentplayerstats->mpindex);

	setCurrentPlayerNum(prevplayernum);

	return paintball;
}

void wallhitChooseBloodColour(struct prop *prop)
{
	if (prop && prop->chr && (prop->type == PROPTYPE_CHR || prop->type == PROPTYPE_PLAYER)) {
		struct chrdata *chr = prop->chr;
		chrGetBloodColour(chr->bodynum, g_WallhitBloodColour, NULL);
	} else {
		g_WallhitBloodColour[0] = 0x40;
		g_WallhitBloodColour[1] = 0x0a;
		g_WallhitBloodColour[2] = 0x0a;
	}
}

void wallhitFade(struct wallhit *wallhit, u32 arg1)
{
	if (!wallhit->fading) {
		if (wallhit->objprop) {
			g_WallhitCountsPerRoom[0]--;
		} else {
			g_WallhitCountsPerRoom[wallhit->roomnum]--;
		}

		if (wallhit->timermax == 0) {
			wallhit->timermax = arg1;
			wallhit->timercur = arg1;
		}

		wallhit->fading = true;

#ifndef PLATFORM_N64
		wallhitAnimAdd(wallhit); // MOD: wallhit perf - it fades from here
#endif

		g_WallhitsNumSettled--;
		g_WallhitsNumUsed++;

		if (g_WallhitTexes[wallhit->texturenum].type == WALLHITTYPE_BLOOD) {
			g_WallhitsNumBloodSettled--;
		} else {
			g_WallhitsNumNonbloodSettled--;
		}

		wallhit->expanding = false;
	}
}

/**
 * Remove a single wallhit from the given room.
 *
 * Room may be -1 to remove a wallhit from any room, or 0 to remove a prop
 * wallhit, or any number > 0 to remove a wallhit from that room.
 *
 * Wallhits are removed in such a way to try to meet the target blood to
 * non-blood ratio. If a blood wallhit will be removed, a blood drop will
 * be favoured over a blood puddle. The actual wallhit to be removed will
 * be the oldest one that meets that criteria.
 */
bool wallhitRemoveOneInRoom(s32 room)
{
	if (room == -1 || g_WallhitCountsPerRoom[room]) {
		f32 ratio = 0.0f;
		u32 blooddropframe = U32_MAX;
		u32 bloodpuddleframe = U32_MAX;
		u32 otherframe = U32_MAX;
		s32 blooddropindex = -1;
		s32 bloodpuddleindex = -1;
		s32 otherindex = -1;
		s32 numblood;
		s32 numother;
		s32 numtotal;
		s32 i;

		for (i = 0, numblood = 0, numother = 0; i < g_WallhitsMax; i++) {
			if (g_Wallhits[i].inuse
					&& !g_Wallhits[i].fading
					&& (room == -1
						|| (room == 0 && g_Wallhits[i].objprop != NULL)
						|| (room && room == g_Wallhits[i].roomnum))) {
				if (g_WallhitTexes[g_Wallhits[i].texturenum].type == WALLHITTYPE_BLOOD) {
					// MOD: gore - blood decals never go to make room
					numblood++;
					continue;

					if (IS_BLOOD_DROP(g_Wallhits[i].texturenum)) {
						if (g_Wallhits[i].createdframe < blooddropframe) {
							blooddropframe = g_Wallhits[i].createdframe;
							blooddropindex = i;
						}
					} else {
						if (g_Wallhits[i].createdframe < bloodpuddleframe) {
							bloodpuddleframe = g_Wallhits[i].createdframe;
							bloodpuddleindex = i;
						}
					}
				} else {
					numother++;

					if (g_Wallhits[i].createdframe < otherframe) {
						otherframe = g_Wallhits[i].createdframe;
						otherindex = i;
					}
				}
			}
		}

		numtotal = numblood + numother;

		if (numtotal > 0) {
			ratio = (f32) numblood / (f32) numtotal;
		}

		if (ratio > g_WallhitTargetBloodRatio && (blooddropindex != -1 || bloodpuddleindex != -1)) {
			if (blooddropindex != -1) {
				wallhitFade(&g_Wallhits[blooddropindex], TICKS(30));
				return true;
			} else {
				wallhitFade(&g_Wallhits[bloodpuddleindex], TICKS(30));
				return true;
			}
		} else {
			if (otherindex != -1) {
				wallhitFade(&g_Wallhits[otherindex], TICKS(30));
				return true;
			}
		}
	}

	return false;
}

/**
 * Remove a single wallhit.
 *
 * The wallhit will be removed from a room that's offscreen and not in standby
 * if possible, otherwise a room that's in standby. If wallhits only exist in
 * onscreen rooms then all rooms are considered, and prop hits too.
 *
 * The chosen room will be the one with the most wallhits within one of those
 * three categories.
 */
void wallhitRemoveOne(void)
{
	s32 room;
	u32 i;
	bool done = false;

	for (i = 0; !done && i < 3; i++) {
		s32 bestroom = -1;
		s32 bestvalue = -1;

		for (room = 0; room < g_Vars.roomcount; room++) {
			s32 onscreen = room == 0 ? 1 : (g_Rooms[room].flags & ROOMFLAG_ONSCREEN);
			s32 standby = room == 0 ? 1 : (g_Rooms[room].flags & ROOMFLAG_STANDBY);
			bool consider;

			if (i == 0) {
				consider = !onscreen && !standby;
			} else if (i == 1) {
				consider = !onscreen;
			} else {
				consider = true;
			}

			if (consider) {
				if (g_WallhitCountsPerRoom[room] > bestvalue) {
					bestvalue = g_WallhitCountsPerRoom[room];
					bestroom = room;
				}
			}
		}

		if (1);
		if (1);

		if (bestroom != -1) {
			s32 min = bestroom == 0 ? g_MinPropWallhits : g_MinBgWallhitsPerRoom;

			if (g_WallhitCountsPerRoom[bestroom] > min) {
				if (wallhitRemoveOneInRoom(bestroom)) {
					done = true;
				}
			}
		}
	}

	if (!done) {
		wallhitRemoveOneInRoom(-1);
	}

	if (1);
}

void wallhitsTick(void)
{
	f32 sp12c;
	f32 fov;
	s32 numallocated;
	s32 i;
	s32 j;
	u32 stack[3];
	f32 midx;
	f32 midy;
	f32 midz;
	f32 f22;
	f32 f24;
	struct wallhit *wallhit;
	struct coord spc8[4];
	u32 stack2[4];

	static s32 var8007f834 = 0;

#ifndef PLATFORM_N64
	// MOD: decal limit - with Off there are no wallhits (and no counts per room) to tick
	if (g_WallhitsMax == 0) {
		return;
	}

	// MOD: unlimited decals - keep a good number of free slots ahead, so the spare limits
	// below never fade a decal while the pool can still grow
	if (g_WallhitsCap > g_WallhitsMax && g_WallhitsNumFree < 1024) {
		wallhitGrow(g_WallhitsMax / 2 > 4096 ? g_WallhitsMax / 2 : 4096);
	}

	// MOD: wallhit timers - the grow/fade step was rounded per tick (too fast,
	// or not at all, above 60 FPS): the 60 FPS step once per 60th
	s32 wallsteps = LV_STEPS240(4);

	sp12c = (4 + 2.0f) * 0.25f;
#else
	sp12c = (g_Vars.lvupdate240 + 2.0f) * 0.25f;
#endif
	fov = currentPlayerGetGunZoomFov();

	mainOverrideVariable("wallhit", &var8007f750);

	var8007f740 = 0;

	if (fov == 0.0f || fov == 60.0f) {
		var8007f748 = 1;
	} else {
		f32 tmp = fov / g_Vars.currentplayer->zoominfovy;
		var8007f748 = 60.0f / fov - 1.00f / tmp + 1;
	}

	var8007f74c = 1.0f / var8007f748;

	numallocated = g_WallhitsNumFree + g_WallhitsNumUsed;

	if (numallocated < g_WallhitsCriticalSpareLimit) {
		wallhitRemoveOne();
	} else if (numallocated < g_WallhitsGoalSpareLimit) {
#ifndef PLATFORM_N64
		var8007f834 += wallsteps; // MOD: wallhit timers (per 60th)

		if (var8007f834 >= 8) {
#else
		var8007f834++;

		if (var8007f834 == 8) {
#endif
			var8007f834 = 0;
			wallhitRemoveOne();
		}
	}

	// MOD: wallhit perf - only the decals still changing (from the end: one that settles or is
	// freed has the last one swapped into its place, which was done this tick already)
	for (i = g_WallhitsAnimCount - 1; i >= 0; i--) {
		f32 f0 = sp12c;

		wallhit = g_WallhitsAnim[i];

		if (!wallhit->inuse) {
			wallhitAnimRemove(wallhit);
			continue;
		}

		if (wallhit->timerspeed != 8) {
			f0 *= 0.6f * ((wallhit->timerspeed - 8.0f) * 0.125f);
		}

		if (wallhit->timermax) {
#ifndef PLATFORM_N64
			u32 amount = (u32)(f0 + 0.5f) * wallsteps;
#else
			u32 amount = (u32)(f0 + 0.5f);
#endif

			if (wallhit->expanding) {
				if (wallhit->timercur > wallhit->timermax) {
					wallhit->timermax = 0;
					wallhit->timercur = 0;
					wallhit->inuse = true;
				}

				wallhit->timercur += amount;
			} else {
				if (amount < wallhit->timercur) {
					wallhit->timercur -= amount;
				} else {
					wallhitFree(wallhit);
				}
			}

			if (wallhit->timermax) {
				f24 = (f32) wallhit->timercur / wallhit->timermax;

				if (f24 > 1.0f) {
					f24 = 1.0f;
				}

				f22 = f24;

				if (wallhit->expanding) {
					f32 frac = 0.2f;
					f32 f30;
					s32 minindex;
					f32 tmp;
					s32 j;

					tmp = 1.5707964f * f24;
					f30 = (1.0f - frac) * sinf(tmp);
					f22 = 1.0f - tmp + 0.6f;

#ifndef PLATFORM_N64
					// MOD: decal reserve - a growing decal takes 4 vertices from the frame's memory
					// every tick; with huge numbers of them growing at once that ran the frame's
					// vertex memory out (--selftest-decals). Out of room, it's drawn at its full
					// size (vertices2 NULL) and left its colour as it was
					if (gfxGetFreeVtx() < WALLHIT_GROW_VTX_RESERVE) {
						wallhit->vertices2 = NULL;
						goto growskipped;
					}
#endif
					wallhit->vertices2 = gfxAllocateVertices(4);

					midx = var800845dc.x; \
					midy = var800845dc.y; \
					midz = var800845dc.z;

					// Copy the vertices into a float array
					for (j = 0; j < ARRAYCOUNT(wallhit->vertices); j++) {
						spc8[j].x = wallhit->vertices[j].x;
						spc8[j].y = wallhit->vertices[j].y;
						spc8[j].z = wallhit->vertices[j].z;
					}

					// Sum the vertices and divide them by 4 to get the centre
					minindex = 0;

					for (j = 0; j < ARRAYCOUNT(spc8); j++) {
						midx = midx + spc8[j].x;
						midy = midy + spc8[j].y;
						midz = midz + spc8[j].z;

						// This should be j != 0, but minindex is unused
						// so it doesn't affect anything
						if (minindex != 0 && spc8[j].y < spc8[minindex].y) {
							minindex = j;
						}
					}

					midx = 0.25f * midx;
					midy = 0.25f * midy;
					midz = 0.25f * midz;

					// Calculate and apply the new size
					for (j = 0; j < ARRAYCOUNT(spc8); j++) {
						s32 j2;
						f32 xradius = spc8[j].x - midx;
						f32 yradius = spc8[j].y - midy;
						f32 zradius = spc8[j].z - midz;

						wallhit->vertices2[j].x = midx + xradius * (0.2f + f30);
						goto foo; foo:;
						j2 = j;
						wallhit->vertices2[j2].y = midy + yradius * (0.2f + f30);
						wallhit->vertices2[j2].z = midz + zradius * (0.2f + f30);
						wallhit->vertices2[j2].s = wallhit->vertices[j].s;
						wallhit->vertices2[j2].t = wallhit->vertices[j].t;
						wallhit->vertices2[j2].colour = wallhit->vertices[j].colour;
					}

					growskipped:
					f24 *= 2.0f;

					if (f24 > 1.0f) {
						f24 = 1.0f;
					}

					;
				}

				for (j = 0; j < ARRAYCOUNT(wallhit->basecolours); j++) {
					u32 alpha;

					if (f22 > 1.0f) {
						f22 = 1.0f;
					}

					alpha = wallhit->basecolours[j].a * f24;

					if (alpha > 255) {
						alpha = 255;
					}

					wallhit->finalcolours[j].a = alpha;
				}
			} else {
				if (wallhit->inuse) {
					wallhit->vertices2 = NULL;

					for (j = 0; j < ARRAYCOUNT(wallhit->basecolours); j++) {
						wallhit->finalcolours[j].a = wallhit->basecolours[j].a;
					}
				} else {
					wallhit->vertices2 = NULL;
				}
			}
		}

		wallhit->unk6f_05 = true;

		// Settled: finished above (full alpha, no expanding vertices), nothing left to tick
		if (wallhit->timermax == 0) {
			wallhitAnimRemove(wallhit);
		}
	}
}

const char var7f1b5a5c[] = "g_MaxRound = %s%s%f";
const char var7f1b5a70[] = "";
const char var7f1b5a74[] = "";
const char var7f1b5a78[] = "g_MinRound = %s%s%f";
const char var7f1b5a8c[] = "";
const char var7f1b5a90[] = "";
const char var7f1b5a94[] = "Done %d Z buffer calcs";
const char var7f1b5aac[] = "ZOOM : g_ZoomFactor=%s%s%f";
const char var7f1b5ac8[] = "";
const char var7f1b5acc[] = "";
const char var7f1b5ad0[] = "ZOOM : g_ZoomScalar=%s%s%f";
const char var7f1b5aec[] = "";
const char var7f1b5af0[] = "";
const char var7f1b5af4[] = "ZOOM : scale=%s%s%f";
const char var7f1b5b08[] = "";
const char var7f1b5b0c[] = "";
const char var7f1b5b10[] = "WallHit_Tick : Status - RED";
const char var7f1b5b2c[] = "WallHit_Tick : Status - YELLOW (%u)";
const char var7f1b5b50[] = "WallHit_Tick : Status - GREEN";
const char var7f1b5b70[] = "WallHit_Tick : %d Used";
const char var7f1b5b88[] = "WallHit_Tick : %d Free";
const char var7f1b5ba0[] = "WallHit_Tick : %d Pending";
const char var7f1b5bbc[] = "WallHit_Tick : %d Blood";
const char var7f1b5bd4[] = "WallHit_Tick : %d Other";
const char var7f1b5bec[] = "WallHit_Tick : %d Ratio";
const char var7f1b5c04[] = "WallHit_Tick : %d(%d) Prop Hits";
const char var7f1b5c24[] = "tLifeTime=%s%s%f, tScalarGbl=%f";
const char var7f1b5c44[] = "";
const char var7f1b5c48[] = "";

void wallhitCreate(struct coord *relpos, struct coord *arg1, struct coord *arg2, s16 arg3[3],
		s16 arg4[3], s16 texnum, RoomNum room, struct prop *objprop,
		s8 mtxindex, s8 arg9, struct chrdata *chr, bool xlu)
{
	f32 scale = RANDOMFRAC() * 0.1f + 0.6f;
	f32 width = g_WallhitTexes[texnum].width * scale;
	f32 height = g_WallhitTexes[texnum].height * scale;

	wallhitCreateWith20Args(relpos, arg1, arg2, arg3,
			arg4, texnum, room, objprop,
			NULL, mtxindex, arg9, chr,
			width, height, 0xff, 0xff,
			0, 0, 0, xlu);
}

void wallhitCreateWith20Args(struct coord *relpos, struct coord *arg1, struct coord *arg2, s16 arg3[3],
		s16 arg4[3], s16 texnum, RoomNum room, struct prop *objprop,
		struct prop *chrprop, s8 mtxindex, s8 arg10, struct chrdata *chr,
		f32 width, f32 height, u8 minalpha, u8 maxalpha,
		s32 rotdeg, u32 timermax, u32 timerspeed, bool xlu)
{
	struct coord sp1f4;
	struct coord sp1e8;
	struct coord sp1dc;
	struct coord sp1d0;
	bool xiszero;
	bool ziszero;
	bool yiszero;
	struct coord sp1b8;
	struct coord sp1ac;
	struct coord sp17c[4];
	s32 type;
	f32 f0;
	u8 alpha;
	struct wallhit *wallhit;
	f32 mult = 1.0f;
	f32 brightnessfrac;
#if VERSION >= VERSION_NTSC_1_0
	bool paintball;
#endif
	u32 stack[6];
	struct coord sp13c;
	struct coord sp130;
	u32 stack2[3];
	struct coord sp118;
	s32 i;
	s32 room2;
	u32 range;
	struct coord sp100;

	sp1b8.x = arg1->x;
	sp1b8.y = arg1->y;
	sp1b8.z = arg1->z;

#if VERSION >= VERSION_NTSC_1_0
	func0f177164(&sp1b8, &sp1b8, 956, "wallhit.c");
#else
	func0f177164(&sp1b8, &sp1b8, 955, "wallhit.c");
#endif

#if VERSION >= VERSION_NTSC_1_0
	paintball = chrIsUsingPaintball(chr);

	if (paintball && g_WallhitTexes[texnum].type != WALLHITTYPE_BLOOD) {
		if (texnum != WALLHITTEX_SCORCH) {
			width = 15.0f;
			height = 15.0f;
		}

		texnum = WALLHITTEX_PAINT;
		timermax = TICKS(10);
	}

	switch (texnum) {
	case WALLHITTEX_BULLET2:
	case WALLHITTEX_BLOOD1:
	case WALLHITTEX_BLOOD2:
	case WALLHITTEX_BLOOD3:
	case WALLHITTEX_BLOOD4:
	case WALLHITTEX_BPGLASS1:
	case WALLHITTEX_BPGLASS2:
	case WALLHITTEX_BPGLASS3:
	case WALLHITTEX_METAL:
		break;
	default:
	case WALLHITTEX_SCORCH:
	case WALLHITTEX_PAINT:
	case WALLHITTEX_WOOD:
		rotdeg = rngRandom() % 360;
		break;
	}

	type = paintball ? WALLHITTYPE_PAINT : g_WallhitTexes[texnum].type;
#else
	switch (texnum) {
	case WALLHITTEX_BULLET2:
	case WALLHITTEX_PAINT:
	case WALLHITTEX_BLOOD1:
	case WALLHITTEX_BLOOD2:
	case WALLHITTEX_BLOOD3:
	case WALLHITTEX_BLOOD4:
	case WALLHITTEX_BPGLASS1:
	case WALLHITTEX_BPGLASS2:
	case WALLHITTEX_BPGLASS3:
	case WALLHITTEX_METAL:
		break;
	default:
	case WALLHITTEX_SCORCH:
	case WALLHITTEX_WOOD:
		rotdeg = rngRandom() % 360;
		break;
	}

	if (chrIsUsingPaintball(chr) && g_WallhitTexes[texnum].type != WALLHITTYPE_BLOOD) {
		if (texnum != WALLHITTEX_SCORCH) {
			width = 15.0f;
			height = 15.0f;
		}

		rotdeg = rngRandom() % 360;
		type = WALLHITTYPE_PAINT;
		timermax = TICKS(10);
	} else {
		type = g_WallhitTexes[texnum].type;
	}
#endif

#ifndef PLATFORM_N64
	if (g_FreeWallhits == NULL) {
		wallhitGrow(4096); // MOD: unlimited decals
	}
#endif

	if (g_FreeWallhits != NULL) {
		// Check if we are at a limit and need to free some old wallhits
		s32 room2 = objprop ? 0 : room;
		s32 max;

		if (objprop) {
			max = g_MaxPropWallhits - 1;
		} else {
			max = g_MaxBgWallhitsPerRoom - 1;
		}

		// MOD: gore - blood decals have no room or object limit, and nothing
		// else is refused for the blood in the room: past its limit a decal
		// still goes up, after fading what non-blood decal it can
		if (g_WallhitTexes[texnum].type == WALLHITTYPE_BLOOD) {
			// (no limit)
		} else if (g_WallhitCountsPerRoom[room2] > max) {
			wallhitRemoveOneInRoom(room2);
		} else if (g_WallhitCountsPerRoom[room] > g_MaxBgWallhitsPerRoom) {
			wallhitRemoveOneInRoom(room);
		}

		// Adjust counters
		g_WallhitCountsPerRoom[room2]++;
		g_WallhitsNumFree--;
		g_WallhitsNumSettled++;

		if (g_WallhitTexes[texnum].type == WALLHITTYPE_BLOOD) {
			g_WallhitsNumBloodSettled++;
		} else {
			g_WallhitsNumNonbloodSettled++;
		}

		// Remove the head of the free list and prepend it to the active list
		wallhit = g_FreeWallhits;
		g_FreeWallhits = wallhit->globalnext;
		wallhit->globalnext = NULL; // MOD: wallhit perf - no list of active decals

		wallhit->xlu = xlu;
		wallhit->localnext = NULL;
		wallhit->localprev = NULL;

		// Prepend to the prop-local or room-local list
		{
			struct wallhit **head;

			if (objprop != NULL) {
				head = xlu ? &objprop->xluwallhits : &objprop->opawallhits;
				wallhit->objprop = objprop;
			} else {
				head = xlu ? &g_Rooms[room].xluwallhits : &g_Rooms[room].opawallhits;
				wallhit->objprop = NULL;
			}

			wallhit->localnext = *head;

			if (*head != NULL) {
				(*head)->localprev = wallhit; // MOD: wallhit perf
			}

			*head = wallhit;
		}

		sp1ac.f[0] = relpos->x;
		sp1ac.f[1] = relpos->y;
		sp1ac.f[2] = relpos->z;

		xiszero = ABS(arg1->x) < var800845d4 ? true : false;
		yiszero = ABS(arg1->y) < var800845d4 ? true : false;
		ziszero = ABS(arg1->z) < var800845d4 ? true : false;

		if (xiszero && ziszero) {
			sp1f4.x = -1.0f;
			sp1f4.y = 0.0f;
			sp1f4.z = 0.0f;

			sp1e8.x = 0.0f;
			sp1e8.y = 0.0f;
			sp1e8.z = (arg1->y >= 0.0f ? 1.0f : -1.0f) * -1.0f;
		} else if (xiszero && yiszero) {
			sp1f4.x = arg1->z >= 0.0f ? 1.0f : -1.0f;
			sp1f4.y = 0.0f;
			sp1f4.z = 0.0f;

			sp1e8.x = 0.0f;
			sp1e8.y = -1.0f;
			sp1e8.z = 0.0f;
		} else if (yiszero && ziszero) {
			sp1f4.x = 0.0f;
			sp1f4.y = (arg1->x >= 0.0f ? 1.0f : -1.0f) * -1.0f;
			sp1f4.z = 0.0f;

			sp1e8.x = 0.0f;
			sp1e8.y = 0.0f;
			sp1e8.z = 1.0f;
		} else if (arg3 && arg4) {
			sp13c.x = arg3[0];
			sp13c.y = arg3[1];
			sp13c.z = arg3[2];

			sp130.x = arg4[0];
			sp130.y = arg4[1];
			sp130.z = arg4[2];

#if VERSION >= VERSION_NTSC_1_0
			func0f177164(&sp13c, &sp13c, 1151, "wallhit.c");
			func0f177164(&sp130, &sp130, 1152, "wallhit.c");
#else
			func0f177164(&sp13c, &sp13c, 1142, "wallhit.c");
			func0f177164(&sp130, &sp130, 1143, "wallhit.c");
#endif

			f0 = (sp13c.x * sp130.x + sp13c.y * sp130.y + sp13c.z * sp130.z) * -1.0f;

			sp118.x = f0 * sp13c.x + sp130.x;
			sp118.y = f0 * sp13c.y + sp130.y;
			sp118.z = f0 * sp13c.z + sp130.z;

			func0f1770ac(&sp13c, &sp118, &sp100);

			sp1f4.x = sp13c.x;
			sp1f4.y = sp13c.y;
			sp1f4.z = sp13c.z;

			sp1e8.x = sp118.x;
			sp1e8.y = sp118.y;
			sp1e8.z = sp118.z;
		} else {
			f32 f0 = sqrtf(sp1b8.x * sp1b8.x + sp1b8.z * sp1b8.z);
			f32 xvalue = sp1b8.x / f0;
			f32 zvalue = sp1b8.z / f0;

			sp1f4.x = zvalue;
			sp1f4.y = 0.0f;
			sp1f4.z = -xvalue;

			sp1e8.x = sp1b8.y * xvalue;
			sp1e8.y = -f0;
			sp1e8.z = sp1b8.y * zvalue;
		}

		osSyncPrintf("AFT : tVecU (along) = (%s%s%f,%f,%f)\n", "", "", sp1f4.x, sp1f4.y, sp1f4.z);
		osSyncPrintf("AFT : tVecV (up)    = (%s%s%f,%f,%f)\n", "", "", sp1e8.x, sp1e8.y, sp1e8.z);

		if (rotdeg != 0) {
			u32 stack[6];
			f32 spd0 = sinf(rotdeg * 0.017453292f);
			f32 spcc = cosf(rotdeg * 0.017453292f);
			u32 stack2[12];

			sp1dc.x = spcc * sp1f4.x + spd0 * sp1e8.x;
			sp1dc.y = spcc * sp1f4.y + spd0 * sp1e8.y;
			sp1dc.z = spcc * sp1f4.z + spd0 * sp1e8.z;

			sp1d0.x = -spd0 * sp1f4.x + spcc * sp1e8.x;
			sp1d0.y = -spd0 * sp1f4.y + spcc * sp1e8.y;
			sp1d0.z = -spd0 * sp1f4.z + spcc * sp1e8.z;
		} else {
			sp1dc.x = sp1f4.x;
			sp1dc.y = sp1f4.y;
			sp1dc.z = sp1f4.z;

			sp1d0.x = sp1e8.x;
			sp1d0.y = sp1e8.y;
			sp1d0.z = sp1e8.z;
		}

		if (objprop) {
			struct defaultobj *obj = objprop->obj;
			Mtxf *mtx = &obj->model->matrices[mtxindex];
			struct doorobj *door = objprop->door;
			struct coord sp84;
			struct coord sp78;
			Mtxf liftmtx;

			// MOD: gore - a lift's floor gets pools laid while the model's matrices
			// aren't usable (splat.c): only the scale is wanted here, so take its own
			if (obj->type == OBJTYPE_LIFT) {
				mtx3ToMtx4(obj->realrot, &liftmtx);
				mtx = &liftmtx;
			}

			if (obj->type == OBJTYPE_DOOR && (door->doorflags & DOORFLAG_FLIP)) {
				sp1d0.x = -1.0f * sp1d0.x;
				sp1d0.y = -1.0f * sp1d0.y;
				sp1d0.z = -1.0f * sp1d0.z;
			}

			sp84.x = sp1dc.x;
			sp84.y = sp1dc.y;
			sp84.z = sp1dc.z;

			sp78.x = sp1d0.x;
			sp78.y = sp1d0.y;
			sp78.z = sp1d0.z;

			mtx4RotateVecInPlace(mtx, &sp84);
			mtx4RotateVecInPlace(mtx, &sp78);

			width /= sqrtf(sp84.x * sp84.x + sp84.y * sp84.y + sp84.z * sp84.z);
			height /= sqrtf(sp78.x * sp78.x + sp78.y * sp78.y + sp78.z * sp78.z);

			if (xlu) {
				obj->hidden2 |= OBJH2FLAG_HASXLU;
			} else {
				obj->hidden2 |= OBJH2FLAG_HASOPA;
			}
		} else {
			struct coord *roompos = roomGetPosPtr(room);

			if (arg2 != NULL) {
				f32 xdist = arg2->x - relpos->x;
				f32 ydist = arg2->y - relpos->y;
				f32 zdist = arg2->z - relpos->z;
				f32 sum = xdist * sp1b8.x + ydist * sp1b8.y + zdist * sp1b8.z;

				if (sum < 0.0f) {
					sp1d0.x = -1.0f * sp1d0.x;
					sp1d0.y = -1.0f * sp1d0.y;
					sp1d0.z = -1.0f * sp1d0.z;
				}
			}

			sp1ac.x = mult * sp1ac.x;
			sp1ac.y = mult * sp1ac.y;
			sp1ac.z = mult * sp1ac.z;

			sp1ac.x -= roompos->x;
			sp1ac.y -= roompos->y;
			sp1ac.z -= roompos->z;

			width *= mult;
			height *= mult;
		}

		sp1dc.x = width * sp1dc.x;
		sp1dc.y = width * sp1dc.y;
		sp1dc.z = width * sp1dc.z;

		sp1d0.x = height * sp1d0.x;
		sp1d0.y = height * sp1d0.y;
		sp1d0.z = height * sp1d0.z;

		sp17c[0].x = sp1dc.x + sp1d0.x;
		sp17c[0].y = sp1dc.y + sp1d0.y;
		sp17c[0].z = sp1dc.z + sp1d0.z;

		sp17c[1].x = sp1dc.x - sp1d0.x;
		sp17c[1].y = sp1dc.y - sp1d0.y;
		sp17c[1].z = sp1dc.z - sp1d0.z;

		sp17c[2].x = -sp17c[0].x;
		sp17c[2].y = -sp17c[0].y;
		sp17c[2].z = -sp17c[0].z;

		sp17c[3].x = sp1d0.x - sp1dc.x; \
		sp17c[3].y = sp1d0.y - sp1dc.y; \
		sp17c[3].z = sp1d0.z - sp1dc.z;

		wallhit->relpos.x = relpos->x;
		wallhit->relpos.y = relpos->y;
		wallhit->relpos.z = relpos->z;

		wallhit->mtxindex = mtxindex;
		wallhit->unk6f_01 = arg10;
		wallhit->roomnum = room;
		wallhit->inuse = true;
		wallhit->fading = false;
		wallhit->texturenum = texnum;
		wallhit->chrprop = chrprop;
		wallhit->objprop = objprop;
		wallhit->vertices2 = NULL;
		wallhit->timermax = timermax;
		wallhit->timercur = 0;
		wallhit->expanding = true;
		wallhit->timerspeed = timerspeed ? timerspeed : 8;
		wallhit->createdframe = g_Vars.lvframenum;
		// MOD: wallhit perf - one with a timer is made drawable by its first tick (it grows in);
		// one without is already as that tick leaves it (full alpha), so it is drawable now
		wallhit->unk6f_05 = wallhit->timermax == 0;

		if (wallhit->timermax != 0) {
			wallhitAnimAdd(wallhit);
		}

		if (objprop != NULL) {
			wallhitPropAdd(wallhit);
		}

		for (i = 0; i < ARRAYCOUNT(sp17c); i++) {
			struct coord sp58;
			s16 x;
			s16 y;
			s16 z;

			sp58.x = sp17c[i].x + sp1ac.x;
			sp58.y = sp17c[i].y + sp1ac.y;
			sp58.z = sp17c[i].z + sp1ac.z;

			x = wallhitFinaliseAxis(sp58.x);
			y = wallhitFinaliseAxis(sp58.y);
			z = wallhitFinaliseAxis(sp58.z);

			wallhit->vertices[i].x = x;
			wallhit->vertices[i].y = y;
			wallhit->vertices[i].z = z;
			wallhit->vertices[i].colour = i * 4;
		}

		wallhit->vertices[0].s = 0;
		wallhit->vertices[0].t = g_TexWallhitConfigs[texnum].height * 32;
		wallhit->vertices[1].s = 0;
		wallhit->vertices[1].t = 0;
		wallhit->vertices[2].s = g_TexWallhitConfigs[texnum].width * 32;
		wallhit->vertices[2].t = 0;
		wallhit->vertices[3].s = g_TexWallhitConfigs[texnum].width * 32;
		wallhit->vertices[3].t = g_TexWallhitConfigs[texnum].height * 32;

		if (wallhit->objprop) {
			struct prop *prop = wallhit->objprop;

			while (prop->parent) {
				prop = prop->parent;
			}

			room2 = prop->rooms[0];
		} else {
			room2 = wallhit->roomnum;
		}

		{
			u8 r;
			u8 g;
			u8 b;
			u8 a;

#ifndef PLATFORM_N64
			// MOD: split-screen night vision - its colour is every player's, so in split screen not
			// lit by the goggles of the player whose turn made it (blood and bullet holes lit up
			// in the other players' views): the room's own light and flash
			if (PLAYERCOUNT() > 1) {
				s32 brightness = g_Rooms[room2].br_flash + g_Rooms[room2].br_settled_regional;

				brightnessfrac = (brightness > 255 ? 255 : brightness < 0 ? 0 : brightness) * (1.0f / 255.0f);
			} else {
				brightnessfrac = roomGetFinalBrightnessForPlayer(room2) * (1.0f / 255.0f);
			}
#else
			brightnessfrac = roomGetFinalBrightnessForPlayer(room2) * (1.0f / 255.0f);
#endif

			range = maxalpha - (u32)minalpha;

			if (range) {
				alpha = minalpha + (rngRandom() % range);
			} else {
				alpha = 0;
			}

			for (i = 0; i < ARRAYCOUNT(wallhit->basecolours); i++) {
				switch (type) {
				case WALLHITTYPE_BULLET:
					r = g = b = 255 - (rngRandom() % 40);
					a = alpha ? alpha : 255;
					break;
				case WALLHITTYPE_SOFT:
					r = g = b = rngRandom() % 70;
					a = alpha ? alpha : 255 - (rngRandom() % 50);
					break;
				case WALLHITTYPE_SCORCH:
					r = g = b = rngRandom() % 50;
					a = alpha ? alpha : 255 - (rngRandom() % 80);
					break;
				case WALLHITTYPE_BLOOD:
					r = g_WallhitBloodColour[0];
					g = g_WallhitBloodColour[1];
					b = g_WallhitBloodColour[2];
					a = alpha ? alpha : 255;
					break;
				case WALLHITTYPE_PAINT:
					r = (rngRandom() % 2) ? 0xff : 0;
					g = (rngRandom() % 2) ? 0xff : 0;
					b = (rngRandom() % 2) ? 0xff : 0;
					a = alpha ? alpha : 255;
					break;
				default:
					osSyncPrintf("Wallhit colour %d not implemented, substituting black\n", type);
					r = g = b = 0;
					a = alpha ? alpha : 255;
					break;
				}

				wallhit->basecolours[i].r = r;
				wallhit->basecolours[i].g = g;
				wallhit->basecolours[i].b = b;
				wallhit->basecolours[i].a = a;

				wallhit->finalcolours[i].r = r * brightnessfrac;
				wallhit->finalcolours[i].g = g * brightnessfrac;
				wallhit->finalcolours[i].b = b * brightnessfrac;
				wallhit->finalcolours[i].a = wallhit->timermax ? 0 : a;
			}
		}
	}
}

/**
 * Maybe a LOD calculation?
 */
s32 wallhit0f140750(struct coord *coord)
{
	f32 x;
	f32 y;
	f32 z;
	f32 tmp;

	x = g_Vars.currentplayer->projectionmtx->m[3][0] - coord->f[0];
	y = g_Vars.currentplayer->projectionmtx->m[3][1] - coord->f[1];
	z = g_Vars.currentplayer->projectionmtx->m[3][2] - coord->f[2];

	var8007f740++;

	if (x < 0) {
		x = -x;
	}

	if (y < 0) {
		y = -y;
	}

	if (z < 0) {
		z = -z;
	}

	if (y > x) {
		x = y;
	}

	if (z > x) {
		x = z;
	}

	tmp = x * var8007f74c;

	if (tmp > 1600) {
		return 4;
	}

	if (tmp > 400) {
		return 8;
	}

	if (tmp > 300) {
		return 16;
	}

	if (tmp > 200) {
		return 32;
	}

	if (tmp > 100) {
		return 64;
	}

	return 128;
}

#ifndef PLATFORM_N64
s32 decalClipRender(Gfx **gdlptr, struct wallhit *wallhit, Col *corners, s32 roomnum); // MOD: decal clipping
void decalClipDrawnWhole(Col *colours, s32 onobject); // MOD: decal clipping - counted (Video.DecalDebug tints them)

/**
 * MOD: decal edge clamp - not for a decal on glass (a window, a door's bulletproof glass): drawn
 * see-through, without its depth, it leaves what's behind it in the depth buffer, so the clamp
 * found the surface far behind the decal and left it out. On an object it's still kept to the
 * object's own pixels (G_PROPMASK_EXT); elsewhere it's drawn as the game drew it
 */
#ifndef PLATFORM_N64
// MOD: split-screen night vision - its colours for this view: in split screen they're the room's
// own light (everyone's: wallhitCreateWith..., wallhitsRecolour); a view with night vision or IR
// goggles gets them lit as the goggles light the room, as one player's game has them (they were
// pitch dark there)
static Col *wallhitViewColours(struct wallhit *wallhit, s32 roomnum, Col *buf)
{
	s32 i;

	if (PLAYERCOUNT() > 1 && roomnum > 0 && (USINGDEVICE(DEVICE_NIGHTVISION) || USINGDEVICE(DEVICE_IRSCANNER))) {
		const f32 frac = roomGetFinalBrightnessForPlayer(roomnum) * (1.0f / 255.0f);

		for (i = 0; i < 4; i++) {
			buf[i].r = wallhit->basecolours[i].r * frac;
			buf[i].g = wallhit->basecolours[i].g * frac;
			buf[i].b = wallhit->basecolours[i].b * frac;
			buf[i].a = wallhit->finalcolours[i].a;
		}

		return buf;
	}

	return wallhit->finalcolours;
}
#endif

static Gfx *wallhitDecalClamp(Gfx *gdl, struct wallhit *wallhit)
{
	const bool glass = (wallhit->texturenum >= WALLHITTEX_GLASS1 && wallhit->texturenum <= WALLHITTEX_GLASS3)
		|| (wallhit->texturenum >= WALLHITTEX_BPGLASS1 && wallhit->texturenum <= WALLHITTEX_BPGLASS3);

	gdl->words.w0 = _SHIFTL(G_DECALCLAMP_EXT, 24, 8) | (glass ? 3 : 1); // (3: not clamped, as decalclip.c's)
	gdl->words.w1 = 0;
	gdl++;

	return gdl;
}
#endif

Gfx *wallhitRenderOpaBgHits(s32 roomnum, Gfx *gdl)
{
	struct wallhit *wallhit;
	Col *colours;
#ifndef PLATFORM_N64
	Col viewcols[4]; // MOD: split-screen night vision
#endif
	s32 prevtexturenum;
	s32 prev6b;

	gSPClearGeometryMode(gdl++, G_CULL_BOTH);
	gSPSetGeometryMode(gdl++, G_CULL_BACK);
#if VERSION >= VERSION_NTSC_1_0
	gDPSetTextureDetail(gdl++, G_TD_CLAMP);
#endif
	gDPSetColorDither(gdl++, G_CD_NOISE);
	gDPSetTextureFilter(gdl++, G_TF_BILERP);

	prevtexturenum = -1;
	prev6b = -1;

	gdl = roomApplyMtx(gdl, roomnum);

	wallhit = g_Rooms[roomnum].opawallhits;

#ifndef PLATFORM_N64
	s32 drawsleft = WALLHIT_BG_LAYER_BUDGET;
#endif
	while (wallhit) {
#ifndef PLATFORM_N64
		if (g_WallhitUseDrawBudget && (!drawsleft || !g_WallhitBgDrawsLeft)) break;
#endif
#ifndef PLATFORM_N64
		// MOD: split-screen decals - never past the frame's display list or vertex memory
		if (gfxGetFreeGfx(gdl) < WALLHIT_GFX_RESERVE || gfxGetFreeVtx() < WALLHIT_VTX_RESERVE
				|| decalClipDrawnThisFrame() >= WALLHIT_DRAW_LIMIT) {
			break;
		}
#endif
		if (wallhit->inuse && wallhit->unk6f_05) {
#ifndef PLATFORM_N64
			if (g_WallhitUseDrawBudget) {
				if (!wallhitBgInView(wallhit)) {
					wallhit = wallhit->localnext;
					continue;
				}
				drawsleft--;
				g_WallhitBgDrawsLeft--;
			}
#endif
			if (wallhit->xlu) {
				wallhit->unk6b = 1;
			} else {
				wallhit->unk6b = wallhit0f140750(&wallhit->relpos);
			}

			if (wallhit->texturenum != prevtexturenum || wallhit->unk6b != prev6b) {
				texSelect(&gdl, &g_TexWallhitConfigs[wallhit->texturenum], 2, wallhit->unk6b, 2, 1, NULL);

				prevtexturenum = wallhit->texturenum;
				prev6b = wallhit->unk6b;
			}

#ifndef PLATFORM_N64
			{
				const Col *src = wallhitViewColours(wallhit, roomnum, viewcols); // MOD: split-screen night vision

				// MOD: decal clipping - cut to the level's triangles it lies on (port/src/decalclip.c)
				if (decalClipRender(&gdl, wallhit, src, roomnum)) {
					wallhit = wallhit->localnext;
					continue;
				}

				colours = gfxAllocateColours(4);
				colours[0] = src[0];
				colours[1] = src[1];
				colours[2] = src[2];
				colours[3] = src[3];
			}
#else
			colours = gfxAllocateColours(4);
			colours[0] = wallhit->finalcolours[0];
			colours[1] = wallhit->finalcolours[1];
			colours[2] = wallhit->finalcolours[2];
			colours[3] = wallhit->finalcolours[3];
#endif
#ifndef PLATFORM_N64
			decalClipDrawnWhole(colours, 0);

			// MOD: decal edge clamp - a decal drawn whole is clamped (after cut ones: decalclip.c),
			// but not one on glass (wallhitDecalClamp)
			gdl = wallhitDecalClamp(gdl, wallhit);
#endif

			gSPColor(gdl++, osVirtualToPhysical(colours), 4);

			if (wallhit->vertices2 != NULL) {
				gSPVertex(gdl++, wallhit->vertices2, 4, 0);
			} else {
				gSPVertex(gdl++, osVirtualToPhysical(&wallhit->vertices), 4, 0);
			}

			gSPTri2(gdl++, 0, 1, 2, 0, 2, 3);
#ifndef PLATFORM_N64
			// MOD: decal edge clamp - each decal on its own (decalClipRender)
			gSPDecalClampEXT(gdl++, true);
#endif
		}

		wallhit = wallhit->localnext;
	}

	gSPClearGeometryMode(gdl++, G_CULL_BOTH);
	gDPSetColorDither(gdl++, G_CD_BAYER);

	return gdl;
}

Gfx *wallhitRenderXluBgHits(s32 roomnum, Gfx *gdl)
{
	struct wallhit *wallhit;
	Col *colours;
#ifndef PLATFORM_N64
	Col viewcols[4]; // MOD: split-screen night vision
#endif
	s32 prevtexturenum;
	s32 prev6b;

	gSPClearGeometryMode(gdl++, G_CULL_BOTH);
#if VERSION >= VERSION_NTSC_1_0
	gDPSetTextureDetail(gdl++, G_TD_CLAMP);
#endif
	gDPSetColorDither(gdl++, G_CD_NOISE);
	gDPSetTextureFilter(gdl++, G_TF_BILERP);

	prevtexturenum = -1;
	prev6b = -1;

	gdl = roomApplyMtx(gdl, roomnum);

	wallhit = g_Rooms[roomnum].xluwallhits;

#ifndef PLATFORM_N64
	s32 drawsleft = WALLHIT_BG_LAYER_BUDGET;
#endif
	while (wallhit) {
#ifndef PLATFORM_N64
		if (g_WallhitUseDrawBudget && (!drawsleft || !g_WallhitBgDrawsLeft)) break;
#endif
#ifndef PLATFORM_N64
		// MOD: split-screen decals - never past the frame's display list or vertex memory
		if (gfxGetFreeGfx(gdl) < WALLHIT_GFX_RESERVE || gfxGetFreeVtx() < WALLHIT_VTX_RESERVE
				|| decalClipDrawnThisFrame() >= WALLHIT_DRAW_LIMIT) {
			break;
		}
#endif
		if (wallhit->inuse && wallhit->unk6f_05) {
#ifndef PLATFORM_N64
			if (g_WallhitUseDrawBudget) {
				if (!wallhitBgInView(wallhit)) {
					wallhit = wallhit->localnext;
					continue;
				}
				drawsleft--;
				g_WallhitBgDrawsLeft--;
			}
#endif
			wallhit->unk6b = 1;

			if (wallhit->texturenum != prevtexturenum || wallhit->unk6b != prev6b) {
				texSelect(&gdl, &g_TexWallhitConfigs[wallhit->texturenum], 2, wallhit->unk6b, 2, 1, NULL);

				prevtexturenum = wallhit->texturenum;
				prev6b = wallhit->unk6b;
			}

#ifndef PLATFORM_N64
			{
				const Col *src = wallhitViewColours(wallhit, roomnum, viewcols); // MOD: split-screen night vision

				// MOD: decal clipping - cut to the level's triangles it lies on (port/src/decalclip.c)
				if (decalClipRender(&gdl, wallhit, src, roomnum)) {
					wallhit = wallhit->localnext;
					continue;
				}

				colours = gfxAllocateColours(4);
				colours[0] = src[0];
				colours[1] = src[1];
				colours[2] = src[2];
				colours[3] = src[3];
			}
#else
			colours = gfxAllocateColours(4);
			colours[0] = wallhit->finalcolours[0];
			colours[1] = wallhit->finalcolours[1];
			colours[2] = wallhit->finalcolours[2];
			colours[3] = wallhit->finalcolours[3];
#endif
#ifndef PLATFORM_N64
			decalClipDrawnWhole(colours, 0);

			// MOD: decal edge clamp - a decal drawn whole is clamped (after cut ones: decalclip.c),
			// but not one on glass (wallhitDecalClamp)
			gdl = wallhitDecalClamp(gdl, wallhit);
#endif

			gSPColor(gdl++, osVirtualToPhysical(colours), 4);

			if (wallhit->vertices2 != NULL) {
				gSPVertex(gdl++, wallhit->vertices2, 4, 0);
			} else {
				gSPVertex(gdl++, osVirtualToPhysical(&wallhit->vertices), 4, 0);
			}

			gSPTri2(gdl++, 0, 1, 2, 0, 2, 3);
#ifndef PLATFORM_N64
			// MOD: decal edge clamp - each decal on its own (decalClipRender)
			gSPDecalClampEXT(gdl++, true);
#endif
		}

		wallhit = wallhit->localnext;
	}

	gSPClearGeometryMode(gdl++, G_CULL_BOTH);
	gDPSetColorDither(gdl++, G_CD_BAYER);

	return gdl;
}

static Gfx *wallhitRenderPropHitsInner(Gfx *gdl, struct prop *prop, bool xlu);

// MOD: the time the decal drawing takes (building their display lists), for the perf log: cumulative microseconds
static u64 g_WallhitRenderUs;

u64 wallhitRenderMicroseconds(void)
{
	return g_WallhitRenderUs;
}

// MOD: decal edge clamp - wallhits on props are clamped too
Gfx *wallhitRenderPropHits(Gfx *gdl, struct prop *prop, bool xlu)
{
	const u64 t0 = sysGetMicroseconds();

	gSPDecalClampEXT(gdl++, true);
	gSPPropMaskEXT(gdl++, G_PROPMASK_USE); // MOD: object decals - on the object's own pixels only
	gdl = wallhitRenderPropHitsInner(gdl, prop, xlu);
	gSPPropMaskEXT(gdl++, G_PROPMASK_OFF);
	gSPDecalClampEXT(gdl++, false);
	g_WallhitRenderUs += sysGetMicroseconds() - t0;

	return gdl;
}

static Gfx *wallhitRenderPropHitsInner(Gfx *gdl, struct prop *prop, bool xlu)
{
	Col *colours;
#ifndef PLATFORM_N64
	Col viewcols[4]; // MOD: split-screen night vision
#endif
	struct defaultobj *obj = prop->obj;
	bool hasany = false;
	struct wallhit *wallhit;
	s16 prevmtxindex = -1;
	s32 prevtexturenum = -1;
	s32 prev6b = -1;

	if (g_Vars.currentplayer->visionmode == VISIONMODE_XRAY) {
		return gdl;
	}

	gSPClearGeometryMode(gdl++, G_CULL_BOTH);

	if (!xlu) {
		gSPSetGeometryMode(gdl++, G_CULL_BACK);
	}

#if VERSION >= VERSION_NTSC_1_0
	gDPSetTextureDetail(gdl++, G_TD_CLAMP);
#endif
	gDPSetColorDither(gdl++, G_CD_NOISE);
	gDPSetTextureFilter(gdl++, G_TF_BILERP);

	wallhit = xlu ? prop->xluwallhits : prop->opawallhits;

#ifndef PLATFORM_N64
	s32 drawsleft = WALLHIT_PROP_LAYER_BUDGET;
#endif
	while (wallhit) {
#ifndef PLATFORM_N64
		// MOD: split-screen decals - never past the frame's display list or vertex memory
		if (gfxGetFreeGfx(gdl) < WALLHIT_GFX_RESERVE || gfxGetFreeVtx() < WALLHIT_VTX_RESERVE
				|| decalClipDrawnThisFrame() >= WALLHIT_DRAW_LIMIT) {
			break;
		}
#endif
		if (wallhit->inuse) {
			hasany = true;

#ifndef PLATFORM_N64
			if (g_WallhitUseDrawBudget) {
				if (!drawsleft || !g_WallhitPropDrawsLeft) break;
				drawsleft--;
				g_WallhitPropDrawsLeft--;
			}
#endif
			if (wallhit->mtxindex != prevmtxindex) {
				Mtxf *mtx = &obj->model->matrices[wallhit->mtxindex];
				if (wallhit->mtxindex);
				prevmtxindex = wallhit->mtxindex;
				gSPMatrix(gdl++, osVirtualToPhysical(mtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
			}

			if (!xlu) {
				if (wallhit->xlu) {
					wallhit->unk6b = 1;
				} else {
					struct coord sp74;
					sp74.x = wallhit->relpos.x + prop->pos.x;
					sp74.y = wallhit->relpos.y + prop->pos.y;
					sp74.z = wallhit->relpos.z + prop->pos.z;

					wallhit->unk6b = wallhit0f140750(&sp74);
				}
			} else {
				wallhit->unk6b = 1;
			}

			if (prevtexturenum != wallhit->texturenum || prev6b != wallhit->unk6b) {
				texSelect(&gdl, &g_TexWallhitConfigs[wallhit->texturenum], 2, wallhit->unk6b, 2, 1, NULL);

				prevtexturenum = wallhit->texturenum;
				prev6b = wallhit->unk6b;
			}

			colours = gfxAllocateColours(4);
#ifndef PLATFORM_N64
			{
				const Col *src = wallhitViewColours(wallhit, prop->rooms[0], viewcols); // MOD: split-screen night vision

				colours[0] = src[0];
				colours[1] = src[1];
				colours[2] = src[2];
				colours[3] = src[3];
			}
#else
			colours[0] = wallhit->finalcolours[0];
			colours[1] = wallhit->finalcolours[1];
			colours[2] = wallhit->finalcolours[2];
			colours[3] = wallhit->finalcolours[3];
#endif
#ifndef PLATFORM_N64
			decalClipDrawnWhole(colours, 1);
			gdl = wallhitDecalClamp(gdl, wallhit); // MOD: decal edge clamp - not on glass
#endif

			gSPColor(gdl++, osVirtualToPhysical(colours), 4);

			if (wallhit->vertices2 != NULL) {
				gSPVertex(gdl++, wallhit->vertices2, 4, 0);
			} else {
				gSPVertex(gdl++, osVirtualToPhysical(&wallhit->vertices), 4, 0);
			}

			gSPTri2(gdl++, 0, 1, 2, 0, 2, 3);
#ifndef PLATFORM_N64
			// MOD: decal edge clamp - each decal on its own (decalClipRender)
			gSPDecalClampEXT(gdl++, true);
#endif
		}

		wallhit = wallhit->localnext;
	}

	if (!hasany) {
		obj->hidden2 &= ~(1 << xlu);
	}

	gSPClearGeometryMode(gdl++, G_CULL_BOTH);
	gDPSetColorDither(gdl++, G_CD_BAYER);

	return gdl;
}

Gfx *wallhitRenderBgHits(s32 roomnum, Gfx *gdl)
{
#ifndef PLATFORM_N64
	if (g_WallhitUseDrawBudget
			&& (!g_WallhitBgDrawsLeft || (!g_Rooms[roomnum].opawallhits && !g_Rooms[roomnum].xluwallhits))) {
		return gdl;
	}
#endif
	const u64 t0 = sysGetMicroseconds();

	gSPDecalClampEXT(gdl++, true); // MOD: decal edge clamp

	if (g_Rooms[roomnum].opawallhits != NULL) {
		gdl = wallhitRenderOpaBgHits(roomnum, gdl);
	}

	if (g_Rooms[roomnum].xluwallhits != NULL) {
		gdl = wallhitRenderXluBgHits(roomnum, gdl);
	}

	gSPDecalClampEXT(gdl++, false); // MOD: decal edge clamp
	g_WallhitRenderUs += sysGetMicroseconds() - t0;

	return gdl;
}

// MOD: wallhit perf - one decal in a room whose light changed (room > 0), as wallhitsRecolour() did
// for every slot
static void wallhitRecolourOne(struct wallhit *wallhit, s32 room)
{
	f32 r = g_Rooms[room].highlightfrac_r;
	f32 g = g_Rooms[room].highlightfrac_g;
	f32 b = g_Rooms[room].highlightfrac_b;
	s32 j;

#ifndef PLATFORM_N64
	// MOD: split-screen night vision - recoloured as the room's light changes: with the
	// room's own light and flash in split screen, not the goggles' of the player whose
	// turn worked the room's light out (as when made: wallhitCreateWith...)
	if (PLAYERCOUNT() > 1 && g_Rooms[room].lightop != LIGHTOP_HIGHLIGHT) {
		s32 brightness = g_Rooms[room].br_flash + g_Rooms[room].br_settled_regional;

		r = g = b = (brightness > 255 ? 255 : brightness < 0 ? 0 : brightness) * (1.0f / 255.0f);
	}
#endif

	for (j = 0; j < ARRAYCOUNT(wallhit->basecolours); j++) {
		wallhit->finalcolours[j].r = wallhit->basecolours[j].r * r;
		wallhit->finalcolours[j].g = wallhit->basecolours[j].g * g;
		wallhit->finalcolours[j].b = wallhit->basecolours[j].b * b;
	}
}

/**
 * Called when room lighting has changed: the decals in the rooms flagged ROOMFLAG_NEEDRESHADE are
 * recoloured, those on the level from the room's own lists and those on props from the list of
 * them (a prop's decals follow the first of the rooms it is in that changed).
 */
void wallhitsRecolour(void)
{
	s32 i;
	s32 j;

	if (g_WallhitsMax == 0 || g_Wallhits == NULL) {
		return;
	}

	for (i = 1; i < g_Vars.roomcount; i++) {
		struct wallhit *wallhit;

		if (!(g_Rooms[i].flags & ROOMFLAG_NEEDRESHADE)) {
			continue;
		}

		for (wallhit = g_Rooms[i].opawallhits; wallhit; wallhit = wallhit->localnext) {
			wallhitRecolourOne(wallhit, i);
		}

		for (wallhit = g_Rooms[i].xluwallhits; wallhit; wallhit = wallhit->localnext) {
			wallhitRecolourOne(wallhit, i);
		}
	}

	for (i = 0; i < g_WallhitsOnPropsCount; i++) {
		struct wallhit *wallhit = g_WallhitsOnProps[i];
		struct prop *prop = wallhit->objprop;

		if (prop == NULL || wallhit->roomnum <= 0) {
			continue;
		}

		while (prop->parent) {
			prop = prop->parent;
		}

		for (j = 0; prop->rooms[j] != -1; j++) {
			if (g_Rooms[prop->rooms[j]].flags & ROOMFLAG_NEEDRESHADE) {
				wallhitRecolourOne(wallhit, prop->rooms[j]);
				break;
			}
		}
	}
}

void wallhitFadeSplatsForRemovedChr(struct prop *chrprop)
{
	s32 i;

	for (i = 0; i < g_WallhitsMax; i++) {
		struct wallhit *wallhit = &g_Wallhits[i];

		if (wallhit->chrprop
				&& wallhit->roomnum > 0
				&& wallhit->chrprop == chrprop
				&& g_WallhitTexes[wallhit->texturenum].type == WALLHITTYPE_BLOOD) {
			// MOD: gore - blood decals never fade, even when their chr goes
			continue;
			if (IS_BLOOD_DROP(wallhit->texturenum) || (rngRandom() % 100) < 35) {
				wallhitFade(wallhit, TICKS(120));
			} else {
				wallhit->createdframe = g_Vars.lvframenum;
			}
		}
	}
}

void wallhitRemoveOldestWoundedSplatByChr(struct prop *chrprop)
{
	s32 oldestframe = 0x0fffffff;
	s32 oldestindex = -1;
	s32 i;

	for (i = 0; i < g_WallhitsMax; i++) {
		struct wallhit *wallhit = &g_Wallhits[i];

		if (wallhit->chrprop
				&& wallhit->roomnum > 0
				&& wallhit->chrprop == chrprop
				&& !wallhit->fading
				&& g_WallhitTexes[wallhit->texturenum].type == WALLHITTYPE_BLOOD
				&& IS_BLOOD_DROP(wallhit->texturenum)
				&& false /* MOD: gore - blood decals never fade */
				&& wallhit->createdframe < oldestframe) {
			oldestframe = wallhit->createdframe;
			oldestindex = i;
		}
	}

	if (oldestindex != -1) {
		wallhitFade(&g_Wallhits[oldestindex], TICKS(120));
	}
}

Gfx *wallhit0f141814(Gfx *gdl, s32 arg1)
{
	return gdl;
}

#ifndef PLATFORM_N64
/**
 * MOD: decal regression test (modstress.c, --selftest-decals): finds surfaces over the whole level and
 * makes decals on them by the game's own wallhitCreateWith20Args(), up to a million and more.
 *
 * wallhitTestScout() collects surface samples: a floor under a random point of a random room (the
 * collision floor, which every room has, loaded or not) and a wall by a ray along the level's own
 * geometry (rooms whose geometry is loaded). wallhitTestSpawn() makes decals on random samples,
 * a little off each so they are spread over the surface and not piled on one spot.
 */
#define WH_TEST_MAXSAMPLES 20000

static struct whsample {
	f32 pos[3];
	f32 n[3];
	s16 room;
} *g_WhSamples = NULL;

static s32 g_WhNumSamples = 0;
static s32 g_WhFreeCursor = 0;
static f32 g_WhSizeScale = 1.0f; // --decals-play: bigger decals, to see them
static f32 g_WhCx = 0.0f, g_WhCz = 0.0f, g_WhRadius = 0.0f; // > 0: only this far (x, z) from the centre
static s32 g_WhOnlyRoom = 0; // > 0: only this room is scouted (--decals-play: the room the player is in)

static f32 whRand01(void)
{
	return (rngRandom() & 0xffff) / 65536.0f;
}

s32 wallhitTestScout(s32 attempts)
{
	s32 i;

	if (g_WhSamples == NULL) {
		g_WhSamples = (struct whsample *)malloc(sizeof(struct whsample) * WH_TEST_MAXSAMPLES);
		g_WhNumSamples = 0;
	}

	if (g_WhSamples == NULL || g_Vars.roomcount < 2) {
		return 0;
	}

	for (i = 0; i < attempts && g_WhNumSamples < (g_WhOnlyRoom > 0 ? 6000 : WH_TEST_MAXSAMPLES); i++) {
		s32 room = g_WhOnlyRoom > 0 ? g_WhOnlyRoom : 1 + (s32)(rngRandom() % (u32)(g_Vars.roomcount - 1));
		struct room *r = &g_Rooms[room];
		struct coord pos;
		struct whsample *smp;

		if (r->bbmax[0] <= r->bbmin[0] || r->bbmax[2] <= r->bbmin[2]) {
			continue;
		}

		{
			f32 x0 = r->bbmin[0], x1 = r->bbmax[0], z0 = r->bbmin[2], z1 = r->bbmax[2];

			if (g_WhRadius > 0.0f) {
				// (around the player: the room's whole box can be a hundred metres across)
				if (x0 < g_WhCx - g_WhRadius) x0 = g_WhCx - g_WhRadius;
				if (x1 > g_WhCx + g_WhRadius) x1 = g_WhCx + g_WhRadius;
				if (z0 < g_WhCz - g_WhRadius) z0 = g_WhCz - g_WhRadius;
				if (z1 > g_WhCz + g_WhRadius) z1 = g_WhCz + g_WhRadius;

				if (x1 <= x0 || z1 <= z0) {
					continue;
				}
			}

			pos.x = x0 + whRand01() * (x1 - x0);
			pos.y = r->bbmax[1];
			pos.z = z0 + whRand01() * (z1 - z0);
		}

		if ((i & 1) == 0) {
			// a floor
			RoomNum rooms[2];
			struct coord floor = pos;
			struct coord n = {0, 0, 0};
			struct prop *floorprop = NULL;
			RoomNum found;

			rooms[0] = room;
			rooms[1] = -1;
			found = cdFindFloorRoomYColourNormalPropAtPos(&pos, rooms, &floor.y, NULL, &n, &floorprop);

			if (found <= 0 || found >= g_Vars.roomcount || floorprop != NULL
					|| floor.y > r->bbmax[1] + 1.0f || floor.y < r->bbmin[1] - 1.0f) {
				continue;
			}

			if (n.x == 0.0f && n.y == 0.0f && n.z == 0.0f) {
				n.y = 1.0f;
			}

			if (n.y < 0.0f) {
				n.x = -n.x;
				n.y = -n.y;
				n.z = -n.z;
			}

			if (n.y < 0.5f) {
				continue;
			}

			smp = &g_WhSamples[g_WhNumSamples++];
			smp->pos[0] = floor.x;
			smp->pos[1] = floor.y + 0.5f;
			smp->pos[2] = floor.z;
			smp->n[0] = n.x;
			smp->n[1] = n.y;
			smp->n[2] = n.z;
			smp->room = found;
		} else if (r->vtxbatches != NULL) {
			// a wall: a ray along the room's own geometry
			struct hitthing hit;
			struct coord from = pos;
			struct coord to;
			f32 angle = whRand01() * 6.2831853f;
			f32 dx = cosf(angle);
			f32 dz = sinf(angle);
			f32 dot;

			from.y = r->bbmin[1] + whRand01() * (r->bbmax[1] - r->bbmin[1]);
			to.x = from.x + dx * 400.0f;
			to.y = from.y;
			to.z = from.z + dz * 400.0f;

			if (!bgTestHitInRoom(&from, &to, room, &hit) || hit.unk0c.y > 0.5f || hit.unk0c.y < -0.5f) {
				continue;
			}

			dot = hit.unk0c.x * dx + hit.unk0c.z * dz;
			smp = &g_WhSamples[g_WhNumSamples++];
			smp->pos[0] = hit.pos.x;
			smp->pos[1] = hit.pos.y;
			smp->pos[2] = hit.pos.z;
			smp->n[0] = dot > 0.0f ? -hit.unk0c.x : hit.unk0c.x;
			smp->n[1] = dot > 0.0f ? -hit.unk0c.y : hit.unk0c.y;
			smp->n[2] = dot > 0.0f ? -hit.unk0c.z : hit.unk0c.z;
			smp->room = room;
		}
	}

	return g_WhNumSamples;
}

void wallhitTestSetSize(f32 scale)
{
	g_WhSizeScale = scale;
}

/** How many decals (opaque and translucent) are in a room, for the play mode's counter. */
s32 wallhitTestRoomCount(s32 room)
{
	struct wallhit *w;
	s32 total = 0;

	if (room <= 0 || room >= g_Vars.roomcount) {
		return 0;
	}

	for (w = g_Rooms[room].opawallhits; w != NULL && total < (1 << 22); w = w->localnext) {
		total++;
	}

	for (w = g_Rooms[room].xluwallhits; w != NULL && total < (1 << 22); w = w->localnext) {
		total++;
	}

	return total;
}

/** Logs what the decals of room are like: how many, how many drawable, their alpha, how near the eye. */
void wallhitTestDescribe(s32 room, const struct coord *eye)
{
	s32 layer;

	if (room <= 0 || room >= g_Vars.roomcount) {
		return;
	}

	for (layer = 0; layer < 2; layer++) {
		struct wallhit *w = layer ? g_Rooms[room].xluwallhits : g_Rooms[room].opawallhits;
		s32 total = 0, drawable = 0, visiblealpha = 0, within500 = 0, within2000 = 0, onprop = 0;
		f32 nearest = 1e9f;
		struct wallhit *nw = NULL;

		for (; w != NULL && total < (1 << 22); w = w->localnext) {
			f32 dx = w->relpos.x - eye->x, dy = w->relpos.y - eye->y, dz = w->relpos.z - eye->z;
			f32 d = sqrtf(dx * dx + dy * dy + dz * dz);

			total++;

			if (w->inuse && w->unk6f_05) {
				drawable++;
			}

			if (w->finalcolours[0].a > 0) {
				visiblealpha++;
			}

			if (w->vertices2 != NULL) {
				onprop++;
			}

			if (d < 500.0f) {
				within500++;
			}

			if (d < 2000.0f) {
				within2000++;
			}

			if (d < nearest) {
				nearest = d;
				nw = w;
			}
		}

		{
			// the newest (the head of the list): how far from the eye, and where
			struct wallhit *h = layer ? g_Rooms[room].xluwallhits : g_Rooms[room].opawallhits;
			struct coord *rp = roomGetPosPtr(room);
			f32 sum = 0.0f, mn = 1e9f, mx = 0.0f;
			s32 k = 0;

			if (h != NULL) {
				for (; h != NULL && k < 200; h = h->localnext, k++) {
					f32 dx = h->relpos.x - eye->x, dy = h->relpos.y - eye->y, dz = h->relpos.z - eye->z;
					f32 d = sqrtf(dx * dx + dy * dy + dz * dz);

					sum += d;
					mn = d < mn ? d : mn;
					mx = d > mx ? d : mx;
				}

				h = layer ? g_Rooms[room].xluwallhits : g_Rooms[room].opawallhits;
				sysLogPrintf(LOG_NOTE, "DECALS PLAY: room %d %s: the newest %d are %.0f to %.0f from the eye (%.0f avg); newest at %.0f %.0f %.0f (relpos), room at %.0f %.0f %.0f, eye %.0f %.0f %.0f",
						room, layer ? "xlu" : "opa", k, mn, mx, sum / (k ? k : 1), h->relpos.x, h->relpos.y, h->relpos.z,
						rp->x, rp->y, rp->z, eye->x, eye->y, eye->z);
			}
		}

		if (total > 0 && nw != NULL) {
			sysLogPrintf(LOG_NOTE, "DECALS PLAY: room %d %s: %d decals, %d drawable, %d with alpha, %d growing, %d within 5 m, %d within 20 m; nearest %.0f away (tex %d, alpha %d, base alpha %d, inuse %d, fading %d, size %.0f)",
					room, layer ? "xlu" : "opa", total, drawable, visiblealpha, onprop, within500, within2000, nearest,
					nw->texturenum, nw->finalcolours[0].a, nw->basecolours[0].a, nw->inuse, nw->fading,
					sqrtf((nw->vertices[0].x - nw->vertices[2].x) * (nw->vertices[0].x - nw->vertices[2].x)
							+ (nw->vertices[0].y - nw->vertices[2].y) * (nw->vertices[0].y - nw->vertices[2].y)
							+ (nw->vertices[0].z - nw->vertices[2].z) * (nw->vertices[0].z - nw->vertices[2].z)));
		} else {
			sysLogPrintf(LOG_NOTE, "DECALS PLAY: room %d %s: no decals", room, layer ? "xlu" : "opa");
		}
	}
}

/** Scouts only room (> 0) from now on, from no samples; 0: the whole level again. */
void wallhitTestSetRoom(s32 room, f32 cx, f32 cz, f32 radius)
{
	g_WhOnlyRoom = (room > 0 && room < g_Vars.roomcount) ? room : 0;
	g_WhCx = cx;
	g_WhCz = cz;
	g_WhRadius = radius;
	g_WhNumSamples = 0;
}

/** Makes count decals (every timeredper-th one with a grow-in timer, 0: none); returns how many were made. */
s32 wallhitTestSpawn(s32 count, s32 timeredper)
{
	const u32 before = g_WallhitsNumSettled + g_WallhitsNumUsed;
	s32 i;

	if (g_WhSamples == NULL || g_WhNumSamples <= 0) {
		return 0;
	}

	wallhitChooseBloodColour(NULL);

	for (i = 0; i < count; i++) {
		const struct whsample *smp = &g_WhSamples[rngRandom() % (u32)g_WhNumSamples];
		struct coord relpos;
		struct coord n;
		struct coord t1;
		struct coord t2;
		f32 a = (whRand01() - 0.5f) * 50.0f;
		f32 b = (whRand01() - 0.5f) * 50.0f;
		f32 len;
		f32 width = (4.0f + whRand01() * 10.0f) * g_WhSizeScale;
		f32 height = (4.0f + whRand01() * 10.0f) * g_WhSizeScale;
		s16 texnum = WALLHITTEX_BLOOD1 + (rngRandom() % 3);
		u32 timermax = (timeredper > 0 && i % timeredper == 0) ? TICKS(100) : 0;

		n.x = smp->n[0];
		n.y = smp->n[1];
		n.z = smp->n[2];

		// two directions along the surface
		if (n.y > 0.9f || n.y < -0.9f) {
			t1.x = 1.0f; t1.y = 0.0f; t1.z = 0.0f;
		} else {
			t1.x = 0.0f; t1.y = 1.0f; t1.z = 0.0f;
		}

		t2.x = n.y * t1.z - n.z * t1.y;
		t2.y = n.z * t1.x - n.x * t1.z;
		t2.z = n.x * t1.y - n.y * t1.x;
		len = sqrtf(t2.x * t2.x + t2.y * t2.y + t2.z * t2.z);

		if (len < 0.0001f) {
			continue;
		}

		t2.x /= len; t2.y /= len; t2.z /= len;
		t1.x = n.y * t2.z - n.z * t2.y;
		t1.y = n.z * t2.x - n.x * t2.z;
		t1.z = n.x * t2.y - n.y * t2.x;

		relpos.x = smp->pos[0] + t1.x * a + t2.x * b;
		relpos.y = smp->pos[1] + t1.y * a + t2.y * b;
		relpos.z = smp->pos[2] + t1.z * a + t2.z * b;

		wallhitCreateWith20Args(&relpos, &n, NULL, NULL, NULL, texnum, smp->room, NULL, NULL,
				0, 0, NULL, width, height, 0xc0, 0xff, rngRandom() % 360, timermax, 0, false);
	}

	return (s32)(g_WallhitsNumSettled + g_WallhitsNumUsed - before);
}

/**
 * The room lists, walked both ways: returns how many decals they hold, and counts a decal that is
 * not in use, in the wrong room, or whose localprev is not the one before it as a fault in *faults.
 * *slots is how many slots of the pool are in use.
 */
s32 wallhitTestCheckLists(s32 *faults, s32 *slots)
{
	s32 total = 0;
	s32 bad = 0;
	s32 room;
	s32 i;

	for (room = 1; room < g_Vars.roomcount; room++) {
		s32 layer;

		for (layer = 0; layer < 2; layer++) {
			struct wallhit *prev = NULL;
			struct wallhit *w = layer ? g_Rooms[room].xluwallhits : g_Rooms[room].opawallhits;
			s32 guard = 0;

			for (; w != NULL && guard < (1 << 23); w = w->localnext, guard++) {
				if (w->localprev != prev || !w->inuse || w->roomnum != room || (s32)w->xlu != layer) {
					bad++;
				}

				prev = w;
				total++;
			}

			if (guard >= (1 << 23)) {
				bad++; // a loop
			}
		}
	}

	if (slots) {
		s32 used = 0;

		for (i = 0; i < g_WallhitsMax; i++) {
			if (g_Wallhits[i].inuse) {
				used++;
			}
		}

		*slots = used;
	}

	if (faults) {
		*faults = bad;
	}

	return total;
}

/** Decals on the list of those still growing or fading. */
s32 wallhitTestAnimating(void)
{
	return g_WallhitsAnimCount;
}

/** Frees up to max in-use decals (as wallhitsFreeByProp() does: fade, then free); returns how many are left. */
s32 wallhitTestFreeSome(s32 max)
{
	s32 freed = 0;

	while (g_WhFreeCursor < g_WallhitsMax && freed < max) {
		struct wallhit *w = &g_Wallhits[g_WhFreeCursor++];

		if (w->inuse) {
			if (!w->fading) {
				wallhitFade(w, 1);
			}

			wallhitFree(w);
			freed++;
		}
	}

	if (g_WhFreeCursor >= g_WallhitsMax) {
		g_WhFreeCursor = 0;
	}

	return (s32)(g_WallhitsNumSettled + g_WallhitsNumUsed);
}
#endif
