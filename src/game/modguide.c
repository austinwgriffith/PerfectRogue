#include <ultra64.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "constants.h"
#include "game/camera.h"
#include "game/chr.h"
#include "game/chraction.h"
#include "game/gfxmemory.h"
#include "game/modguide.h"
#include "game/modrandom.h"
#include "game/pad.h"
#include "game/padhalllv.h"
#include "game/player.h"
#include "game/playermgr.h"
#include "game/prop.h"
#include "bss.h"
#include "lib/collision.h"
#include "lib/mtx.h"
#include "data.h"
#include "types.h"
#include "system.h"

/**
 * Guide Arrows.
 *
 * The way is over the level's own waypoints, the ones the guards walk by, so it
 * goes round walls, up stairs and through doors. How far every waypoint is from
 * the target is worked out once (guideField()), outward from the target, and
 * again when the target has moved to another waypoint; it serves every player.
 * A player's way is then downhill from the waypoint nearest to them, every two
 * seconds (at once for a new objective), with the corners near them cut where the ground between is open.
 *
 * What is drawn is laid along that at a height taken from the floor. Each arrow
 * is placed by how far is left to go, so they stay put as the player walks and
 * drift towards the target.
 */

#define GUIDE_STEP      40.0f   // between samples of the floor
#define GUIDE_MAXSTEP   55.0f   // more up or down than this in a step is not walked
#define GUIDE_LENGTH    4000.0f // how much of the way is shown
#define GUIDE_FADE      1200.0f // the end of that over which it fades out
#define GUIDE_SPACING   130.0f
#define GUIDE_SPEED     0.7f    // a 60th of a second
#define GUIDE_STOP      110.0f  // short of the target
#define GUIDE_PERIOD    TICKS(120) // a way stands this long before it is worked out again
#define GUIDE_RETRY     TICKS(15)  // ...or this, if there was none
#define GUIDE_NODES     48
#define GUIDE_SAMPLES   220
#define GUIDE_LIFTCOST  1200.0f // a lift is worth this much of a walk round
#define GUIDE_VSCALE    4.0f

#define WPLINK_ID(link)     ((link) & 0x3fff)
#define WPLINK_OUTWARDSONLY 0x4000

struct guidesample {
	struct coord pos; // on the floor
	f32 left;         // to go from here to the target
	bool gap;         // no floor on the way here from the last one (a lift, a drop)
};

struct guidepath {
	s32 next60;
	s32 count;
	s32 stage;
	s32 lastframe;
	s32 target; // whom it leads to, -2 for the way out
	f32 whole;
	bool reached; // the way goes all the way
	struct guidesample samples[GUIDE_SAMPLES];
};

static struct {
	struct waypoint *waypoints; // the level's, when this was made
	s32 count;
	s32 stage;
	s32 target; // the waypoint the distances are to
	s32 cap;
	struct coord *pos;
	s16 *room;
	u8 *lift;
	f32 *dist;
	s32 *heap;
	s32 *heappos;
	s32 heaplen;
} g_Field;

static struct guidepath g_GuidePaths[MAX_PLAYERS];
s32 g_ModGuideDrawn[MAX_PLAYERS];
static s32 g_GuideWorstUs, g_GuideSumUs, g_GuidePlans; // what working out a way costs

/** Where to: the way out if that is open, or the current objective's target. */
static bool guideTarget(struct coord *pos, RoomNum **rooms, bool *exit, bool *pacify)
{
	struct chrdata *chr;

	*rooms = NULL;
	*pacify = false;
	*exit = modRandomGetClimaxZone(pos);

	if (*exit) {
		return true;
	}

	chr = modRandomIsOn() ? chrFindByLiteralId(modRandomGetObjectiveTarget()) : NULL;

	if (!chr || !chr->prop || !chr->model || chrIsDead(chr)) {
		return false;
	}

	*pos = chr->prop->pos;
	*rooms = chr->prop->rooms;
	*pacify = modRandomObjectiveTargetIsPacify();

	return true;
}

static void guideHeapSwap(s32 a, s32 b)
{
	const s32 tmp = g_Field.heap[a];

	g_Field.heap[a] = g_Field.heap[b];
	g_Field.heap[b] = tmp;
	g_Field.heappos[g_Field.heap[a]] = a;
	g_Field.heappos[g_Field.heap[b]] = b;
}

static void guideHeapUp(s32 i)
{
	while (i > 0 && g_Field.dist[g_Field.heap[i]] < g_Field.dist[g_Field.heap[(i - 1) / 2]]) {
		guideHeapSwap(i, (i - 1) / 2);
		i = (i - 1) / 2;
	}
}

static s32 guideHeapPop(void)
{
	const s32 top = g_Field.heap[0];
	s32 i = 0;

	guideHeapSwap(0, --g_Field.heaplen);
	g_Field.heappos[top] = -1;

	while (true) {
		s32 best = i;
		s32 k;

		for (k = i * 2 + 1; k <= i * 2 + 2; k++) {
			if (k < g_Field.heaplen && g_Field.dist[g_Field.heap[k]] < g_Field.dist[g_Field.heap[best]]) {
				best = k;
			}
		}

		if (best == i) {
			return top;
		}

		guideHeapSwap(i, best);
		i = best;
	}
}

/** The level's waypoints, read once a level (and again if the mod has added some). */
static bool guideReadWaypoints(void)
{
	struct waypoint *waypoints = g_StageSetup.waypoints;
	s32 count = 0;
	s32 i;

	if (!waypoints || !g_PadsFile) {
		return false;
	}

	while (waypoints[count].padnum >= 0) {
		count++;
	}

	if (count == 0) {
		return false;
	}

	if (waypoints == g_Field.waypoints && count == g_Field.count && g_Vars.stagenum == g_Field.stage) {
		return true;
	}

	if (count > g_Field.cap) {
		free(g_Field.pos);
		free(g_Field.room);
		free(g_Field.lift);
		free(g_Field.dist);
		free(g_Field.heap);
		free(g_Field.heappos);
		g_Field.pos = malloc(count * sizeof(*g_Field.pos));
		g_Field.room = malloc(count * sizeof(*g_Field.room));
		g_Field.lift = malloc(count);
		g_Field.dist = malloc(count * sizeof(*g_Field.dist));
		g_Field.heap = malloc(count * sizeof(*g_Field.heap));
		g_Field.heappos = malloc(count * sizeof(*g_Field.heappos));
		g_Field.cap = count;

		if (!g_Field.pos || !g_Field.room || !g_Field.lift || !g_Field.dist || !g_Field.heap || !g_Field.heappos) {
			g_Field.cap = 0;
			g_Field.waypoints = NULL;
			return false;
		}
	}

	for (i = 0; i < count; i++) {
		struct pad pad;

		padUnpack(waypoints[i].padnum, PADFIELD_POS | PADFIELD_ROOM | PADFIELD_FLAGS, &pad);
		g_Field.pos[i] = pad.pos;
		g_Field.room[i] = pad.room;
		g_Field.lift[i] = (pad.flags & (PADFLAG_AIWAITLIFT | PADFLAG_AIONLIFT)) != 0;
	}

	g_Field.waypoints = waypoints;
	g_Field.count = count;
	g_Field.stage = g_Vars.stagenum;
	g_Field.target = -1;

	return true;
}

/** The waypoint nearest a place: one with a clear line to it, or if none is near, the nearest there is. */
static s32 guideNearest(struct coord *pos, RoomNum *rooms)
{
	struct waypoint *near = rooms ? waypointFindClosestToPos(pos, rooms) : NULL;
	f32 bestdist = 0;
	s32 best = -1;
	s32 i;

	if (near) {
		return near - g_StageSetup.waypoints;
	}

	for (i = 0; i < g_Field.count; i++) {
		const f32 dx = g_Field.pos[i].x - pos->x;
		const f32 dy = (g_Field.pos[i].y - pos->y) * 4.0f; // another floor is not near
		const f32 dz = g_Field.pos[i].z - pos->z;
		const f32 dist = dx * dx + dy * dy + dz * dz;

		if (best < 0 || dist < bestdist) {
			best = i;
			bestdist = dist;
		}
	}

	return best;
}

static f32 guideLeg(s32 a, s32 b)
{
	const f32 dx = g_Field.pos[a].x - g_Field.pos[b].x;
	const f32 dy = g_Field.pos[a].y - g_Field.pos[b].y;
	const f32 dz = g_Field.pos[a].z - g_Field.pos[b].z;

	return sqrtf(dx * dx + dy * dy + dz * dz) + (g_Field.lift[a] && g_Field.lift[b] ? GUIDE_LIFTCOST : 0.0f);
}

/** How far each waypoint is from this one, walking to it (Dijkstra, from the far end). */
static void guideField(s32 target)
{
	s32 i;

	if (target == g_Field.target) {
		return;
	}

	for (i = 0; i < g_Field.count; i++) {
		g_Field.dist[i] = -1.0f; // not reached
		g_Field.heappos[i] = -1;
	}

	g_Field.target = target;
	g_Field.dist[target] = 0;
	g_Field.heap[0] = target;
	g_Field.heappos[target] = 0;
	g_Field.heaplen = 1;

	while (g_Field.heaplen > 0) {
		const s32 at = guideHeapPop();
		const s32 *link = g_Field.waypoints[at].neighbours;

		for (; link && *link >= 0; link++) {
			const s32 from = WPLINK_ID(*link);
			f32 dist;

			if ((*link & WPLINK_OUTWARDSONLY) || from >= g_Field.count) {
				continue; // (one can drop from here to there, not come back)
			}

			dist = g_Field.dist[at] + guideLeg(from, at);

			if (g_Field.dist[from] < 0) {
				g_Field.dist[from] = dist;
				g_Field.heap[g_Field.heaplen] = from;
				g_Field.heappos[from] = g_Field.heaplen;
				guideHeapUp(g_Field.heaplen++);
			} else if (dist < g_Field.dist[from] && g_Field.heappos[from] >= 0) {
				g_Field.dist[from] = dist;
				guideHeapUp(g_Field.heappos[from]);
			}
		}
	}
}

/** The next waypoint on the way, -1 at the target or where there is none. */
static s32 guideNext(s32 at)
{
	const s32 *link = g_Field.waypoints[at].neighbours;
	f32 bestdist = 0;
	s32 best = -1;

	for (; link && *link >= 0; link++) {
		const s32 to = WPLINK_ID(*link);
		f32 dist;

		if ((*link & 0x8000) || to >= g_Field.count || g_Field.dist[to] < 0 || g_Field.dist[to] >= g_Field.dist[at]) {
			continue;
		}

		dist = g_Field.dist[to] + guideLeg(at, to);

		if (best < 0 || dist < bestdist) {
			best = to;
			bestdist = dist;
		}
	}

	return best;
}

static bool guideFloor(struct coord *pos, RoomNum *rooms, f32 *floor)
{
	RoomNum floorroom = -1;
	const f32 y = cdFindGroundInfoAtCyl(pos, 5, rooms, NULL, NULL, NULL, &floorroom, NULL, NULL);

	if (floorroom < 0 || y < -30000.0f) {
		return false;
	}

	*floor = y;
	return true;
}

/**
 * Along the ground from one place to another. With a path, the samples are put on
 * it, gaps and all; without one, it answers whether it can be walked.
 */
static bool guideWalk(const struct coord *from, RoomNum *fromrooms, const struct coord *to, struct guidepath *path)
{
	const f32 dx = to->x - from->x;
	const f32 dz = to->z - from->z;
	const s32 steps = 1 + (s32)(sqrtf(dx * dx + dz * dz) / GUIDE_STEP);
	struct coord at = *from;
	RoomNum rooms[8];
	f32 floor = from->y;
	s32 i;

	roomsCopy(fromrooms, rooms);
	at.y += 60.0f;

	for (i = 1; i <= steps; i++) {
		struct coord next;
		RoomNum nextrooms[8];
		f32 y = floor;
		bool ok;

		next.x = from->x + dx * i / steps;
		next.z = from->z + dz * i / steps;
		next.y = floor + 60.0f;
		func0f065e74(&at, rooms, &next, nextrooms);
		ok = nextrooms[0] != -1 && guideFloor(&next, nextrooms, &y) && fabsf(y - floor) <= GUIDE_MAXSTEP;

		if (!path) {
			if (!ok) {
				return false;
			}
		} else {
			struct guidesample *sample = &path->samples[path->count];

			if (path->count >= GUIDE_SAMPLES) {
				return false;
			}

			if (!ok) {
				y = from->y + (to->y - from->y) * i / steps; // (as the waypoints have it)
			}

			sample->pos.x = next.x;
			sample->pos.y = y;
			sample->pos.z = next.z;
			sample->gap = !ok;
			path->count++;
		}

		if (nextrooms[0] != -1) {
			at = next;
			roomsCopy(nextrooms, rooms);
			floor = y;
		}
	}

	return fabsf(floor - to->y) <= GUIDE_MAXSTEP * 1.5f;
}

/** Nothing in the way for someone walking straight from one to the other. */
static bool guideIsOpen(const struct coord *from, RoomNum *fromrooms, const struct coord *to, RoomNum *torooms)
{
	const f32 dx = to->x - from->x;
	const f32 dz = to->z - from->z;
	const f32 len = sqrtf(dx * dx + dz * dz);
	s32 side;

	if (len > 2500.0f || fabsf(to->y - from->y) > 400.0f) {
		return false;
	}

	for (side = -1; side <= 1; side += 2) {
		const f32 ox = len > 1.0f ? -dz / len * 25.0f * side : 0.0f;
		const f32 oz = len > 1.0f ? dx / len * 25.0f * side : 0.0f;
		struct coord a = { from->x + ox, from->y + 70.0f, from->z + oz };
		struct coord b = { to->x + ox, to->y + 70.0f, to->z + oz };
		struct coord mid = { from->x, from->y + 70.0f, from->z };
		RoomNum rooms[8];

		func0f065e74(&mid, fromrooms, &a, rooms);

		if (rooms[0] == -1 || !cdTestLos05(&a, rooms, &b, torooms, CDTYPE_BG | CDTYPE_OBJS | CDTYPE_PATHBLOCKER,
				GEOFLAG_WALL | GEOFLAG_BLOCK_SIGHT)) {
			return false;
		}
	}

	return guideWalk(from, fromrooms, to, NULL);
}

static void guidePlan(struct guidepath *path, struct player *player, struct coord *target, RoomNum *targetrooms)
{
	struct { struct coord pos; RoomNum rooms[8]; } nodes[GUIDE_NODES];
	f32 along = 0;
	f32 past = 0;
	s32 numnodes = 0;
	s32 at;
	s32 end;
	s32 i;

	path->count = 0;
	path->reached = false;

	if (!guideReadWaypoints()) {
		return;
	}

	end = guideNearest(target, targetrooms);
	at = guideNearest(&player->prop->pos, player->prop->rooms);

	if (at < 0 || end < 0) {
		return;
	}

	guideField(end);

	if (g_Field.dist[at] < 0) {
		return; // (no way there over the waypoints)
	}

	nodes[0].pos = player->prop->pos;
	nodes[0].pos.y = player->vv_manground;
	roomsCopy(player->prop->rooms, nodes[0].rooms);
	numnodes = 1;

	for (; at >= 0 && numnodes < GUIDE_NODES - 1; at = guideNext(at)) {
		struct coord query = g_Field.pos[at];

		nodes[numnodes].pos = g_Field.pos[at];
		nodes[numnodes].rooms[0] = g_Field.room[at];
		nodes[numnodes].rooms[1] = -1;
		query.y += 30.0f;
		guideFloor(&query, nodes[numnodes].rooms, &nodes[numnodes].pos.y);

		if (numnodes > 1) {
			along += sqrtf(coordGetSquaredDistanceToCoord(&nodes[numnodes].pos, &nodes[numnodes - 1].pos));
		}

		numnodes++;
		past = g_Field.dist[at]; // what is not drawn, if it stops here

		if (at == end) {
			path->reached = true;
			past = 0;
			break;
		}

		if (along > GUIDE_LENGTH + 800.0f) {
			break;
		}
	}

	if (path->reached) {
		nodes[numnodes].pos = *target;

		if (targetrooms) {
			struct coord query = *target;

			roomsCopy(targetrooms, nodes[numnodes].rooms);
			guideFloor(&query, nodes[numnodes].rooms, &nodes[numnodes].pos.y);
		} else {
			roomsCopy(nodes[numnodes - 1].rooms, nodes[numnodes].rooms);
		}

		numnodes++;
	}

	// the player's own place, then the corners: from each node to the farthest of
	// the next three that is straight ahead over open ground (near the player only)
	path->samples[0].pos = nodes[0].pos;
	path->samples[0].gap = false;
	path->count = 1;

	for (i = 0, at = 0; at < numnodes - 1; i++) {
		s32 to = at + 1;

		if (i < 4) {
			s32 k;

			for (k = MIN(at + 3, numnodes - 1); k > at + 1; k--) {
				if (guideIsOpen(&nodes[at].pos, nodes[at].rooms, &nodes[k].pos, nodes[k].rooms)) {
					to = k;
					break;
				}
			}
		}

		guideWalk(&nodes[at].pos, nodes[at].rooms, &nodes[to].pos, path);
		at = to;

		if (path->count >= GUIDE_SAMPLES) {
			break;
		}
	}

	// how far is left at each of them
	path->samples[path->count - 1].left = past;

	for (i = path->count - 2; i >= 0; i--) {
		path->samples[i].left = path->samples[i + 1].left
			+ sqrtf(coordGetSquaredDistanceToCoord(&path->samples[i].pos, &path->samples[i + 1].pos));
	}

	path->whole = path->samples[0].left;
}

static void guideVertex(Vtx *v, const struct coord *cam, f32 x, f32 y, f32 z)
{
	// a little towards the eye, more when far, so the floor does not cover it
	const f32 dx = cam->x - x;
	const f32 dy = cam->y - y;
	const f32 dz = cam->z - z;
	const f32 len = sqrtf(dx * dx + dy * dy + dz * dz);
	const f32 pull = len > 1.0f ? (2.0f + len * 0.006f) / len : 0.0f;
	f32 out[3] = { (dx * pull - dx) * GUIDE_VSCALE, (dy * pull - dy) * GUIDE_VSCALE, (dz * pull - dz) * GUIDE_VSCALE };
	s32 i;

	for (i = 0; i < 3; i++) {
		out[i] = out[i] > 32000.0f ? 32000.0f : out[i] < -32000.0f ? -32000.0f : out[i];
	}

	v->x = (s16)out[0];
	v->y = (s16)out[1];
	v->z = (s16)out[2];
	v->flags = 0;
	v->colour = 0;
	v->s = 0;
	v->t = 0;
}

/** One arrow: two bars that meet at a point, flat on the ground, tilted with it. */
static Gfx *guideArrow(Gfx *gdl, const struct coord *cam, const struct coord *pos, const struct coord *dir, u32 colour)
{
	const f32 flat = sqrtf(dir->x * dir->x + dir->z * dir->z);
	Vtx *v;
	Col *col;
	f32 rx;
	f32 rz;
	s32 i;

	if (flat < 0.2f || gfxGetFreeGfx(gdl) < 512 || gfxGetFreeVtx() < 6 * sizeof(Vtx) + 4096) {
		return gdl;
	}

	rx = -dir->z / flat;
	rz = dir->x / flat;
	v = gfxAllocateVertices(6);
	col = gfxAllocateColours(1);
	col[0].word = PD_BE32(colour);

	for (i = 0; i < 6; i++) {
		static const f32 side[6] = { 0, 0, -16.8f, -16.8f, 16.8f, 16.8f };
		static const f32 ahead[6] = { 16.8f, 5.6f, 0, -11.2f, 0, -11.2f };

		guideVertex(&v[i], cam, pos->x + rx * side[i] + dir->x * ahead[i], pos->y + 2.0f + dir->y * ahead[i],
				pos->z + rz * side[i] + dir->z * ahead[i]);
	}

	gSPColor(gdl++, osVirtualToPhysical(col), 1);
	gSPVertex(gdl++, osVirtualToPhysical(v), 6, 0);
	gSPTri4(gdl++, 0, 1, 2, 1, 3, 2, 0, 4, 1, 1, 4, 5);

	return gdl;
}

/** With the world's other effects, for the window being drawn (lv.c). */
Gfx *modGuideRender(Gfx *gdl)
{
	const s32 playernum = g_Vars.currentplayernum;
	struct player *player = g_Vars.currentplayer;
	struct guidepath *path = &g_GuidePaths[playernum];
	struct coord target;
	struct coord cam;
	RoomNum *targetrooms;
	bool exit;
	bool pacify;
	u32 colour;
	f32 nearest = 0;
	f32 begin;
	f32 left;
	s32 first = 0;
	s32 i;
	Mtxf m;
	Mtxf *mtx;

	g_ModGuideDrawn[playernum] = 0;

	if (!PLAYER_EXTCFG().guidearrows || !modRandomIsOn() || !player->prop || player->isdead
			|| g_InCutscene || g_Vars.in_cutscene || g_MainIsEndscreen
			|| player->cameramode == CAMERAMODE_THIRDPERSON || player->cameramode == CAMERAMODE_EYESPY
			|| !guideTarget(&target, &targetrooms, &exit, &pacify)) {
		path->next60 = 0;
		path->count = 0;
		return gdl;
	}

	// (another level, or the same one again: its clock starts over)
	if (path->stage != g_Vars.stagenum || g_Vars.lvframenum < path->lastframe) {
		path->next60 = 0;
		path->stage = g_Vars.stagenum;
		g_Field.waypoints = NULL;
	}

	path->lastframe = g_Vars.lvframenum;

	// a new objective does not wait
	if (path->target != (exit ? -2 : modRandomGetObjectiveTarget())) {
		path->target = exit ? -2 : modRandomGetObjectiveTarget();
		path->next60 = 0;
	}

	if (g_Vars.lvframe60 >= path->next60) {
		const u64 began = sysGetMicroseconds();
		s32 us;

		guidePlan(path, player, &target, targetrooms);
		path->next60 = g_Vars.lvframe60 + (path->count >= 2 ? GUIDE_PERIOD : GUIDE_RETRY);
		us = sysGetMicroseconds() - began;
		g_GuideWorstUs = MAX(g_GuideWorstUs, us);
		g_GuideSumUs += us;
		g_GuidePlans++;
	}

	if (path->count < 2) {
		return gdl;
	}

	// from where the player is on it now
	for (i = 0; i < path->count && i < 60; i++) {
		const f32 dx = path->samples[i].pos.x - player->prop->pos.x;
		const f32 dy = path->samples[i].pos.y - player->vv_manground;
		const f32 dz = path->samples[i].pos.z - player->prop->pos.z;
		const f32 dist = dx * dx + dy * dy + dz * dz;

		if (i == 0 || dist < nearest) {
			nearest = dist;
			first = i;
		}
	}

	colour = exit ? 0xff30e000 : pacify ? 0x3090ff00 : 0xffc81000; // as their markers are

	cam.x = player->cam_pos.x;
	cam.y = player->cam_pos.y;
	cam.z = player->cam_pos.z;

	gDPPipeSync(gdl++);
	gSPClearGeometryMode(gdl++, G_CULL_BOTH | G_LIGHTING | G_TEXTURE_GEN | G_FOG);
	gSPSetGeometryMode(gdl++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER);
	gDPSetCycleType(gdl++, G_CYC_1CYCLE);
	gDPSetRenderMode(gdl++, G_RM_ZB_XLU_SURF, G_RM_ZB_XLU_SURF2);
	gDPSetAlphaCompare(gdl++, G_AC_NONE);
	gDPSetCombineLERP(gdl++,
			0, 0, 0, SHADE, 0, 0, 0, SHADE,
			0, 0, 0, SHADE, 0, 0, 0, SHADE);
	gSPTexture(gdl++, 0xffff, 0xffff, 0, G_TX_RENDERTILE, G_OFF);

	mtx4LoadIdentity(&m);
	m.m[0][0] = m.m[1][1] = m.m[2][2] = 1.0f / GUIDE_VSCALE;
	mtx4SetTranslation(&cam, &m);
	mtx00015be0(camGetWorldToScreenMtxf(), &m);
	mtx = gfxAllocateMatrix();
	mtxF2L(&m, mtx);
	gSPMatrix(gdl++, osVirtualToPhysical(mtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);

	// the arrows stand where what is left is a whole number of spacings, less the drift
	begin = path->samples[first].left;
	left = fmodf(g_Vars.lvframe60 * GUIDE_SPEED, GUIDE_SPACING);
	left = floorf((begin - 60.0f + left) / GUIDE_SPACING) * GUIDE_SPACING - left;

	for (i = first; i + 1 < path->count && left > GUIDE_STOP; left -= GUIDE_SPACING) {
		const struct guidesample *a;
		const struct guidesample *b;
		struct coord pos;
		struct coord dir;
		const f32 away = begin - left;
		f32 seg;
		f32 frac;
		f32 alpha;

		if (away > GUIDE_LENGTH) {
			break;
		}

		while (i + 1 < path->count && path->samples[i + 1].left > left) {
			i++;
		}

		if (i + 1 >= path->count) {
			break;
		}

		a = &path->samples[i];
		b = &path->samples[i + 1];
		seg = a->left - b->left;

		if (b->gap || seg < 0.5f) {
			continue;
		}

		frac = (a->left - left) / seg;
		dir.x = (b->pos.x - a->pos.x) / seg;
		dir.y = (b->pos.y - a->pos.y) / seg;
		dir.z = (b->pos.z - a->pos.z) / seg;
		pos.x = a->pos.x + dir.x * seg * frac;
		pos.y = a->pos.y + dir.y * seg * frac;
		pos.z = a->pos.z + dir.z * seg * frac;

		alpha = 95.0f;
		alpha *= MIN(1.0f, away / 200.0f); // not in a heap at the feet
		alpha *= MIN(1.0f, (GUIDE_LENGTH - away) / GUIDE_FADE);
		alpha *= MIN(1.0f, (left - GUIDE_STOP) / 100.0f);

		if (alpha < 4.0f) {
			continue;
		}

		gdl = guideArrow(gdl, &cam, &pos, &dir, colour | (u32)alpha);
		g_ModGuideDrawn[playernum]++;
	}

	gDPPipeSync(gdl++);
	gSPSetGeometryMode(gdl++, G_CULL_BACK);

	return gdl;
}

bool modGuideCheckPath(s32 playernum, char *text, size_t size)
{
	const struct guidepath *path = &g_GuidePaths[playernum];
	s32 gaps = 0;
	s32 i;

	for (i = 0; i < path->count; i++) {
		gaps += path->samples[i].gap;
	}

	snprintf(text, size, "%d samples, %d gaps, %.0f m to go, %s, %d arrows, %d us to work out (%d at worst)", path->count, gaps, path->whole / 100.0f,
			path->reached ? "shown to the end" : "its beginning shown", g_ModGuideDrawn[playernum],
			g_GuidePlans ? g_GuideSumUs / g_GuidePlans : 0, g_GuideWorstUs);

	return path->count >= 2;
}

f32 modGuideFacing(s32 playernum)
{
	const struct guidepath *path = &g_GuidePaths[playernum];
	const s32 to = MIN(path->count - 1, 6);
	f32 angle;

	if (to < 1) {
		return 0;
	}

	angle = atan2f(-(path->samples[to].pos.x - path->samples[0].pos.x), path->samples[to].pos.z - path->samples[0].pos.z) * 180.0f / M_PI;

	return angle < 0 ? angle + 360.0f : angle;
}

/**
 * Two Gameplay Helpers, for the view of a player who has them on. Highlight Allies:
 * the living characters on their side are green (partners, anyone turned by the
 * psychosis gun, armed civilians, the other players), bystanders aren't. Highlight
 * Objectives: an objective still to do has the colour of its marker and of the
 * path to it, yellow to kill and blue to pacify. chr.c asks as it draws a character.
 */
bool modGuideHighlight(struct chrdata *chr, s32 *colour)
{
	static const u8 colours[][4] = { { 0, 230, 50, 130 }, { 255, 200, 16, 130 }, { 48, 144, 255, 140 } };
	struct player *player = g_Vars.currentplayer;
	s32 which;

	if (!modRandomIsOn() || !chr || !chr->prop || !player->prop || !player->prop->chr || chr->prop == player->prop
			|| (!PLAYER_EXTCFG().highlightallies && !PLAYER_EXTCFG().highlightobjectives) || chrIsDead(chr)) {
		return false;
	}

	which = chr->prop->type == PROPTYPE_PLAYER ? 0 : modRandomObjectiveKind(chr->chrnum);

	if (which ? !PLAYER_EXTCFG().highlightobjectives : !PLAYER_EXTCFG().highlightallies) {
		return false;
	}

	if (which == 0 && chr->prop->type != PROPTYPE_PLAYER
			&& (chr->team == TEAM_NONCOMBAT || !chrCompareTeams(player->prop->chr, chr, COMPARE_FRIENDS))) {
		return false;
	}

	for (s32 i = 0; i < 4; i++) {
		colour[i] = colours[which][i];
	}

	return true;
}
