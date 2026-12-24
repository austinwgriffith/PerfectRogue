#include <ultra64.h>
#include "constants.h"
#include "game/tiles.h"
#include "game/bg.h"
#include "game/file.h"
#include "bss.h"
#include "data.h"
#include "types.h"

#ifndef PLATFORM_N64
#include <stddef.h>
#include <string.h>
#include "files.h"
#include "game/aztecladder.h"
#include "gelevels.h"
#include "lib/memp.h"

// Append integer quads to a room before stageParseTiles converts their bounds.
static u8 *tilesReserveQuads(s32 room, s32 count)
{
	const u32 tilesize = offsetof(struct geotilei, vertices) + 4 * sizeof(s16[3]);
	const u32 extra = count * tilesize;
	const u32 insert = g_TileRooms[room + 1];
	const u32 end = g_TileRooms[g_TileNumRooms];
	u8 *data = mempAlloc(ALIGN16(end + extra), MEMPOOL_STAGE);

	if (!data) {
		return NULL;
	}

	memcpy(data, g_TileFileData.u8, insert);
	memcpy(data + insert + extra, g_TileFileData.u8 + insert, end - insert);
	g_TileFileData.u8 = data;
	g_TileRooms = g_TileFileData.u32 + 1;
	for (s32 next = room + 1; next <= g_TileNumRooms; next++) {
		g_TileRooms[next] += extra;
	}

	return data + insert;
}

static void tilesAddAztecRavineLadder(void)
{
	static const struct geotilei ladder = {
		.header = { GEOTYPE_TILE_I, 4, GEOFLAG_LADDER_PLAYERONLY },
		.ymin = 0, .ymax = 1, .zmin = 0, .zmax = 2,
		.vertices = {
			{ AZTEC_LADDER_FACE_X, AZTEC_LADDER_BOTTOM, AZTEC_LADDER_ZMIN },
			{ AZTEC_LADDER_FACE_X, AZTEC_LADDER_LIP + 8, AZTEC_LADDER_ZMIN },
			{ AZTEC_LADDER_FACE_X, AZTEC_LADDER_LIP + 8, AZTEC_LADDER_ZMAX },
			{ AZTEC_LADDER_FACE_X, AZTEC_LADDER_BOTTOM, AZTEC_LADDER_ZMAX },
		},
	};

	if (g_TileNumRooms > AZTEC_LADDER_TRENCH_ROOM) {
		u8 *quad = tilesReserveQuads(AZTEC_LADDER_TRENCH_ROOM, 1);

		if (quad) {
			memcpy(quad, &ladder, offsetof(struct geotilei, vertices) + sizeof(s16[4][3]));
		}
	}
}

static void tilesEnableAztecLedgeClimb(void)
{
	enum { LEDGE_ROOM = 92 };
	static const s16 ledge[4][3] = {
		{ -5183, 11, 750 }, { -5330, 11, 750 },
		{ -5330, 137, 750 }, { -5183, 137, 750 },
	};

	if (g_TileNumRooms <= LEDGE_ROOM) return;

	u8 *cursor = g_TileFileData.u8 + g_TileRooms[LEDGE_ROOM];
	const u8 *end = g_TileFileData.u8 + g_TileRooms[LEDGE_ROOM + 1];
	while (cursor < end) {
		struct geotilei *tile = (struct geotilei *)cursor;
		if (tile->header.type != GEOTYPE_TILE_I) return;
		if ((tile->header.flags & GEOFLAG_WALL) && tile->header.numvertices == ARRAYCOUNT(ledge)
				&& memcmp(tile->vertices, ledge, sizeof(ledge)) == 0) {
			// The linked GoldenEye riser became a wall. Use the player's
			// ledge climb to reach the sloped floor attached to its top.
			tile->header.flags |= GEOFLAG_LADDER_PLAYERONLY;
			return;
		}
		cursor += offsetof(struct geotilei, vertices) + tile->header.numvertices * sizeof(s16[3]);
	}
}

static void tilesAddDefectionStreetWalls(void)
{
	enum { STREET_ROOM = 13, WALL_BOTTOM = -8700, WALL_TOP = -8100 };
	static const s16 edges[][4] = {
		// The street steps out to a wider platform. Leave the doorway at x = 925 open.
		{ 925, -330, 1038, -330 },
		{ 1038, -330, 1038, -399 },
		{ 1038, -399, 1386, -399 },
		{ 1386, -399, 1386, 408 },
		{ 1386, 408, 1038, 408 },
		{ 1038, 408, 1038, 330 },
		{ 1038, 330, 925, 330 },
		{ 925, 330, 925, 98 },
		{ 925, -90, 925, -330 },
	};
	if (g_TileNumRooms <= STREET_ROOM) {
		return;
	}

	const u32 tilesize = offsetof(struct geotilei, vertices) + 4 * sizeof(s16[3]);
	u8 *quads = tilesReserveQuads(STREET_ROOM, ARRAYCOUNT(edges));

	if (!quads) {
		return;
	}

	for (s32 i = 0; i < ARRAYCOUNT(edges); i++) {
		const s16 *edge = edges[i];
		struct geotilei tile = {
			.header = { GEOTYPE_TILE_I, 4, GEOFLAG_WALL },
			.xmin = edge[0] <= edge[2] ? 0 : 2,
			.xmax = edge[0] >= edge[2] ? 0 : 2,
			.ymin = 0,
			.ymax = 1,
			.zmin = edge[1] <= edge[3] ? 0 : 2,
			.zmax = edge[1] >= edge[3] ? 0 : 2,
			.vertices = {
				{ edge[0], WALL_BOTTOM, edge[1] },
				{ edge[0], WALL_TOP, edge[1] },
				{ edge[2], WALL_TOP, edge[3] },
				{ edge[2], WALL_BOTTOM, edge[3] },
			},
		};

		memcpy(quads + i * tilesize, &tile, tilesize);
	}
}

static bool rescueStairs;

bool rescueStairsActive(void)
{
	return rescueStairs && g_Vars.stagenum == STAGE_RESCUE;
}

static void rescueAddStairs(void)
{
	if (g_TileNumRooms <= 113) return;
	// Confirm the open west end of the catwalk before extending it.
	bool deck = false, floor = false;
	struct geotilei *lip = NULL;
	for (u8 *p = g_TileFileData.u8 + g_TileRooms[113]; p < g_TileFileData.u8 + g_TileRooms[114]; ) {
		struct geotilei *tile = (void *)p;
		if (tile->header.type != GEOTYPE_TILE_I) return;
		if ((tile->header.flags & GEOFLAG_WALL) && tile->header.numvertices == 4) {
			int corners = 0;
			for (int j = 0; j < 4; j++) {
				s16 *v = tile->vertices[j];
				if (v[0] == 1392 && (v[1] == -1050 || v[1] == -1158)
						&& (v[2] == -10567 || v[2] == -10217)) {
					corners |= 1 << ((v[1] == -1050)*2 + (v[2] == -10217));
				}
			}
			if (corners == 15) lip = tile;
		}
		if (tile->header.flags & GEOFLAG_FLOOR1) {
			int mask = 0;
			for (int j = 0; j < tile->header.numvertices; j++) {
				s16 *v = tile->vertices[j];
				if (v[0] == 1392 && v[1] == -1050) {
					if (v[2] == -10567) mask |= 1;
					if (v[2] == -10217) mask |= 2;
				}
				if (v[0] == 667 && v[1] == -1450 && v[2] == -10567) floor = true;
			}
			if (mask == 3) deck = true;
		}
		p += 14 + 6*tile->header.numvertices;
	}
	if (!deck || !floor || !lip) return;
	// Like Warehouse, use a single inclined floor over the room floor.
	// With no blocking walls beneath, normal ground selection picks up
	// the slope as the player walks under it towards the low end.
	static const struct geotilei ramp = {
		.header = {GEOTYPE_TILE_I, 4, GEOFLAG_FLOOR1 | GEOFLAG_FLOOR2 | GEOFLAG_BLOCK_SIGHT | GEOFLAG_BLOCK_SHOOT},
		.floortype = FLOORTYPE_METAL, .floorcol = 0x888,
		.xmax = 2, .ymax = 2, .zmax = 1,
		.vertices = {{672,-1450,-10567},{672,-1450,-10217},{1392,-1050,-10217},{1392,-1050,-10567}},
	};
	size_t lipOffset = (u8 *)lip - g_TileFileData.u8;
	u8 *dst = tilesReserveQuads(113, 1);
	if (!dst) return;
	// The old end fascia obstructs AI line tests at the ramp landing.
	((struct geotilei *)(g_TileFileData.u8 + lipOffset))->header.flags = 0;
	memcpy(dst, &ramp, offsetof(struct geotilei, vertices) + 4*sizeof(s16[3]));
	rescueStairs = true;
	// Room 102 carries the rail on the far side of the opening.
	for (u8 *p = g_TileFileData.u8 + g_TileRooms[100]; p < g_TileFileData.u8 + g_TileRooms[101]; ) {
		struct geotilei *tile = (void *)p;
		if (tile->header.type != GEOTYPE_TILE_I) break;
		static const s16 rail[4][3] = {
			{1450,-1050,-6067},{1450,-933,-6067},{1450,-933,-7867},{1450,-1050,-7867}
		};
		if (tile->header.flags == GEOFLAG_WALL && tile->header.numvertices == 4
				&& !memcmp(tile->vertices, rail, sizeof(rail))) {
			tile->vertices[2][2] = tile->vertices[3][2] = RESCUE_DROP_RAIL_Z;
			break;
		}
		p += 14 + 6*tile->header.numvertices;
	}
	// Open only the transverse railing where the grated bridge meets
	// the lower hangar ledge. Keep the rails running down both sides.
	for (u8 *p = g_TileFileData.u8 + g_TileRooms[76]; p < g_TileFileData.u8 + g_TileRooms[77]; ) {
		struct geotilei *tile = (void *)p;
		if (tile->header.type != GEOTYPE_TILE_I) break;
		if (tile->header.flags == GEOFLAG_WALL && tile->header.numvertices == 4) {
			static const s16 rail[4][3] = {
				{-100,-1517,-2850},{-100,-1425,-2850},{-300,-1425,-2850},{-300,-1517,-2850}
			};
			if (!memcmp(tile->vertices, rail, sizeof(rail))) tile->header.flags = 0;
		}
		p += 14 + 6*tile->header.numvertices;
	}
}

// See-through grates: floor tiles NPC shots must stop on and the player's must not.
// The stock data leaves BLOCK_SHOOT off them, so NPCs fired through bars the
// player couldn't. They get the flag here (not BLOCK_SIGHT: NPCs still see
// through). The player's bullets skip the drawn grate (bgTestHitInRoomShot()) and
// auto-aim clears the flag for its own line test.
#define MAXGRATES 8

static struct geotilei *grates[MAXGRATES];
static s32 numGrates;


// Whether pos is on one of the grates: over the tile (16 units of slack, as the
// drawing needn't match it exactly) and within 25 units of its height.
// Whether pos is on this floor tile, with slack as the drawing needn't match it
static bool tilesFloorContains(const struct geotilei *tile, const struct coord *pos)
{
	const s32 n = tile->header.numvertices;
	const s16 *a = tile->vertices[0];
	const s16 *b = tile->vertices[1];
	const s16 *d = tile->vertices[2];
	const f32 ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
	const f32 vx = d[0] - a[0], vy = d[1] - a[1], vz = d[2] - a[2];
	const f32 nx = uy * vz - uz * vy;
	const f32 ny = uz * vx - ux * vz;
	const f32 nz = ux * vy - uy * vx;
	f32 height;
	bool inside = true;

	if (ny == 0.0f) {
		return false;
	}

	height = a[1] - (nx * (pos->x - a[0]) + nz * (pos->z - a[2])) / ny;

	if (pos->y < height - 25.0f || pos->y > height + 25.0f) {
		return false;
	}

	for (s32 j = 0; j < n && inside; j++) {
		const s16 *p = tile->vertices[j];
		const s16 *q = tile->vertices[(j + 1) % n];
		const f32 ex = q[0] - p[0];
		const f32 ez = q[2] - p[2];
		const f32 len = sqrtf(ex * ex + ez * ez);

		// ny's sign gives the winding
		if (len > 0.0f && (ez * (pos->x - p[0]) - ex * (pos->z - p[2])) / len * (ny > 0.0f ? 1.0f : -1.0f) < -16.0f) {
			inside = false;
		}
	}

	return inside;
}

bool tilesIsGrateAt(const struct coord *pos)
{
	for (s32 i = 0; i < numGrates; i++) {
		if (tilesFloorContains(grates[i], pos)) {
			return true;
		}
	}

	return false;
}

// Whether pos is on a floor that the collision lets bullets through (a catwalk)
bool tilesIsOpenFloorAt(const struct coord *pos)
{
	for (s32 room = 0; room < g_TileNumRooms; room++) {
		for (u8 *p = g_TileFileData.u8 + g_TileRooms[room]; p < g_TileFileData.u8 + g_TileRooms[room + 1]; ) {
			const struct geotilei *tile = (void *)p;
			if (tile->header.type != GEOTYPE_TILE_I) break;

			if ((tile->header.flags & (GEOFLAG_FLOOR1 | GEOFLAG_FLOOR2))
					&& !(tile->header.flags & GEOFLAG_BLOCK_SHOOT)
					&& tilesFloorContains(tile, pos)) {
				return true;
			}

			p += 14 + 6*tile->header.numvertices;
		}
	}

	return false;
}

// Make every floor tile of the room that lies wholly inside the box a grate
static void tilesAddGrates(s32 room, s16 xmin, s16 xmax, s16 ymin, s16 ymax, s16 zmin, s16 zmax)
{
	if (g_TileNumRooms <= room) return;
	for (u8 *p = g_TileFileData.u8 + g_TileRooms[room]; p < g_TileFileData.u8 + g_TileRooms[room + 1]; ) {
		struct geotilei *tile = (void *)p;
		if (tile->header.type != GEOTYPE_TILE_I) break;
		if ((tile->header.flags & (GEOFLAG_FLOOR1 | GEOFLAG_FLOOR2)) && numGrates < MAXGRATES) {
			bool within = true;
			for (s32 j = 0; j < tile->header.numvertices; j++) {
				s16 *v = tile->vertices[j];
				if (v[0] < xmin || v[0] > xmax || v[1] < ymin || v[1] > ymax || v[2] < zmin || v[2] > zmax) {
					within = false;
				}
			}
			if (within) {
				grates[numGrates++] = tile;
			}
		}
		p += 14 + 6*tile->header.numvertices;
	}
}

// Area 51 Rescue's railings: only the player shoots through them. Their
// collision tiles are plain walls (GEOFLAG_WALL alone), so NPCs see and shoot
// past them. The flags are left alone, so NPCs still see the player and open
// fire; chrTickShoot() stops their bullets with tilesRailHit().
#define MAXRAILS 2048

static struct geotilei *rails[MAXRAILS];
static s32 numRails;
static bool railsSolid; // Rescue: the railings' collision alone says where they are

// A rail's run (unit x/z direction from its first vertex) and the unit normal
static bool tilesRailAxis(const struct geotilei *tile, f32 *ax, f32 *az)
{
	const s16 *a = tile->vertices[0];

	for (s32 j = 1; j < tile->header.numvertices; j++) {
		const f32 dx = tile->vertices[j][0] - a[0];
		const f32 dz = tile->vertices[j][2] - a[2];
		const f32 len = sqrtf(dx * dx + dz * dz);

		if (len > 0.0f) {
			*ax = dx / len;
			*az = dz / len;
			return true;
		}
	}

	return false;
}

// Whether the point s along the rail at height y is on it, within slack
static bool tilesRailContains(const struct geotilei *tile, f32 ax, f32 az, f32 s, f32 y, f32 slack)
{
	const s32 n = tile->header.numvertices;
	const s16 *a = tile->vertices[0];
	bool above = false;
	bool below = false;

	for (s32 j = 0; j < n; j++) {
		const s16 *p = tile->vertices[j];
		const s16 *q = tile->vertices[(j + 1) % n];
		const f32 ps = (p[0] - a[0]) * ax + (p[2] - a[2]) * az;
		const f32 es = (q[0] - a[0]) * ax + (q[2] - a[2]) * az - ps;
		const f32 ey = q[1] - p[1];
		const f32 len = sqrtf(es * es + ey * ey);

		if (len > 0.0f) {
			const f32 side = (es * (y - p[1]) - ey * (s - ps)) / len;

			above = above || side > slack;
			below = below || side < -slack;
		}
	}

	// inside if it's on the same side of every edge
	return !(above && below);
}

// The nearest point at which the line from [from] to [to] crosses a railing
bool tilesRailHit(const struct coord *from, const struct coord *to, struct coord *hit)
{
	const f32 dx = to->x - from->x;
	const f32 dy = to->y - from->y;
	const f32 dz = to->z - from->z;
	f32 best = 2.0f;

	if (!railsSolid) {
		return false; // elsewhere only what is drawn see-through counts (bg.c)
	}

	for (s32 i = 0; i < numRails; i++) {
		const struct geotilei *tile = rails[i];
		const s16 *a = tile->vertices[0];
		f32 ax, az, d0, denom, t;

		if (!tilesRailAxis(tile, &ax, &az)) {
			continue;
		}

		d0 = (from->x - a[0]) * -az + (from->z - a[2]) * ax;
		denom = dx * -az + dz * ax;

		if (denom == 0.0f) {
			continue;
		}

		t = -d0 / denom;

		if (t > 0.0f && t < 1.0f && t < best
				&& tilesRailContains(tile, ax, az,
					(from->x + dx * t - a[0]) * ax + (from->z + dz * t - a[2]) * az,
					from->y + dy * t, 0.5f)) {
			best = t;
		}
	}

	if (best > 1.0f) {
		return false;
	}

	hit->x = from->x + dx * best;
	hit->y = from->y + dy * best;
	hit->z = from->z + dz * best;

	return true;
}

// Whether pos is on a railing, with slack as the drawing needn't match it exactly
bool tilesIsRailAt(const struct coord *pos)
{
	for (s32 i = 0; i < numRails; i++) {
		const struct geotilei *tile = rails[i];
		const s16 *a = tile->vertices[0];
		f32 ax, az;

		if (tilesRailAxis(tile, &ax, &az)
				&& fabsf((pos->x - a[0]) * -az + (pos->z - a[2]) * ax) <= 20.0f
				&& tilesRailContains(tile, ax, az,
					(pos->x - a[0]) * ax + (pos->z - a[2]) * az, pos->y, 16.0f)) {
			return true;
		}
	}

	return false;
}

// Collect the level's railings: upright four-cornered walls 60 to 140 high that
// stop walking and nothing else
static void tilesFindRails(void)
{
	for (s32 room = 0; room < g_TileNumRooms; room++) {
		for (u8 *p = g_TileFileData.u8 + g_TileRooms[room]; p < g_TileFileData.u8 + g_TileRooms[room + 1]; ) {
			struct geotilei *tile = (void *)p;
			if (tile->header.type != GEOTYPE_TILE_I) break;

			if (tile->header.flags == GEOFLAG_WALL && tile->header.numvertices == 4 && numRails < MAXRAILS) {
				bool rail = true;

				for (s32 j = 0; j < 4 && rail; j++) {
					const s16 *v = tile->vertices[j];
					s32 height = 0;
					s32 ends = 0;

					// each corner has one other directly above or below it
					for (s32 k = 0; k < 4; k++) {
						const s16 *w = tile->vertices[k];

						if (k != j && w[0] == v[0] && w[2] == v[2]) {
							height = w[1] > v[1] ? w[1] - v[1] : v[1] - w[1];
							ends++;
						}
					}

					rail = ends == 1 && height >= 60 && height <= 140;
				}

				if (rail) {
					rails[numRails++] = tile;
				}
			}

			p += 14 + 6*tile->header.numvertices;
		}
	}
}
#endif

void stageParseTiles(void);

void tilesReset(void)
{
	s32 index = bgGetStageIndex(g_Vars.stagenum);

	if (index < 0) {
		index = 0;
	}

	g_LoadType = LOADTYPE_TILES;
	g_TileFileData.u8 = fileLoadToNew(g_Stages[index].tilefileid, FILELOADMETHOD_DEFAULT, LOADTYPE_TILES);
	g_TileNumRooms = *g_TileFileData.u32;
	g_TileRooms = g_TileFileData.u32 + 1;

#ifndef PLATFORM_N64
	ciStairTiles();
	numGrates = 0;
	if (g_Vars.stagenum == STAGE_MP_SEWERS && g_Stages[index].tilefileid == FILE_BG_MP10_TILES) {
		tilesAddGrates(0x28, -2574, -2351, 303, 431, -384, -161); // the grated ramp
	}
	if (g_Vars.stagenum == STAGE_MP_G5BUILDING && g_Stages[index].tilefileid == FILE_BG_CRYP_TILES) {
		tilesAddGrates(4, -822, -366, 250, 250, -217, 752); // the L-shaped catwalk
		tilesAddGrates(4, -651, -195, -35, 250, 581, 752);  // and its ramp
	}
	rescueStairs = false;
	if (g_Vars.stagenum == STAGE_RESCUE && g_Stages[index].tilefileid == FILE_BG_LUE_TILES) rescueAddStairs();
	numRails = 0;
	tilesFindRails(); // after the stairs, which move rails
	railsSolid = g_Vars.stagenum == STAGE_RESCUE && g_Stages[index].tilefileid == FILE_BG_LUE_TILES;
	if (g_Vars.stagenum == STAGE_DEFECTION && g_Stages[index].tilefileid == FILE_BG_AME_TILES) {
		tilesAddDefectionStreetWalls();
	}
	const char *levelname = gelevelsName(g_Vars.stagenum);
	if (levelname && strcmp(levelname, "Aztec") == 0) {
		tilesEnableAztecLedgeClimb();
		tilesAddAztecRavineLadder();
	}
#endif

	stageParseTiles();
}

#define mult6(a) (((a) << 1) + ((a) << 2))

void stageParseTiles(void)
{
	struct geo *geo = (struct geo *)(g_TileFileData.u8 + g_TileRooms[0]);
	struct geo *end = (struct geo *)(g_TileFileData.u8 + g_TileRooms[g_TileNumRooms]);

	while (geo < end) {
		if (geo->type == GEOTYPE_TILE_I) {
			struct geotilei *tile = (struct geotilei *) geo;
			tile->xmin = mult6(tile->xmin) + 14;
			tile->xmax = mult6(tile->xmax) + 14;
			tile->ymin = mult6(tile->ymin) + 16;
			tile->ymax = mult6(tile->ymax) + 16;
			tile->zmin = mult6(tile->zmin) + 18;
			tile->zmax = mult6(tile->zmax) + 18;
			geo = (struct geo *)((u8 *)geo + (uintptr_t)(geo->numvertices - 0x40) * 6 + 0x18e);
		} else if (geo->type == GEOTYPE_TILE_F) {
			geo = (struct geo *)((u8 *)geo + (uintptr_t)(geo->numvertices - 0x40) * 12 + 0x310);
		} else if (geo->type == GEOTYPE_BLOCK) {
			geo = (struct geo *)((u8 *)geo + sizeof(struct geoblock));
		} else if (geo->type == GEOTYPE_CYL) {
			geo = (struct geo *)((u8 *)geo + sizeof(struct geocyl));
		}
	}
}
