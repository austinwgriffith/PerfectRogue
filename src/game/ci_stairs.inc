// Defense's lower lobby spur (65) and upper lift spur (68).
// Extend 65 to the far threshold. Coordinates are the original wall corners.
#include <string.h>
static const s16 ciCorners[4][3] = {
	{-2022, 0, -1759}, {-2197, 0, -2008},
	{-2406, 325, -1568}, {-2544, 325, -1807},
};

static u8 *ciTile(u8 *dst, u16 flags, int a, int b, int c, int d)
{
	struct geotilei *t = (void *)dst;
	int order[] = {a,b,c,d};
	int n = d < 0 ? 3 : 4;
	memset(dst, 0, 14 + 6*n);
	t->header.type = GEOTYPE_TILE_I;
	t->header.numvertices = n;
	t->header.flags = flags;
	t->floortype = FLOORTYPE_STONE;
	t->floorcol = 0x0fff; // Neutral light. Only the visible tiles are blue.
	for (int i = 0; i < n; i++) {
		int k = order[i] % 4;
		memcpy(t->vertices[i], ciCorners[k], 6);
		if (order[i] >= 4) t->vertices[i][1] = k < 2 ? 300 : 600;
	}
	// stageParseTiles converts extrema from indices to byte offsets.
	for (int axis = 0; axis < 3; axis++) {
		int lo = 0, hi = 0;
		for (int i = 1; i < n; i++) {
			if (t->vertices[i][axis] < t->vertices[lo][axis]) lo = i;
			if (t->vertices[i][axis] > t->vertices[hi][axis]) hi = i;
		}
		dst[6+axis] = lo;
		dst[9+axis] = hi;
	}
	return dst + 14 + 6*n;
}

static bool ciInstalled;
static const struct geo *ciRamp[2];
static int ciBatchCount;

bool ciStairsActive(void)
{
	return ciInstalled && g_Vars.stagenum == STAGE_DEFENSE;
}

void ciStairTiles(void)
{
	ciInstalled = false;
	ciBatchCount = 0;
	if (g_Vars.stagenum != STAGE_DEFENSE || g_TileNumRooms <= 68) return;
	// Validate the two wall meshes before opening either end.
	struct geotilei *walls[4];
	int count = 0;
	for (int r = 65; r <= 68; r += 3) {
		for (u8 *p = g_TileFileData.u8 + g_TileRooms[r]; p < g_TileFileData.u8 + g_TileRooms[r+1]; ) {
			struct geotilei *t = (void *)p;
			if (t->header.type != GEOTYPE_TILE_I) return;
			int k = r == 65 ? 0 : 2;
			int mask = 0;
			for (int i = 0; i < t->header.numvertices; i++) {
				const s16 *v = t->vertices[i];
				if (v[0] == ciCorners[k][0] && v[2] == ciCorners[k][2]) mask |= 1;
				else if (v[0] == ciCorners[k+1][0] && v[2] == ciCorners[k+1][2]) mask |= 2;
				else mask |= 4;
			}
			if (mask == 3 && (t->header.flags & GEOFLAG_WALL)) {
				if (count >= 4) return;
				walls[count++] = t;
			}
			p += 14 + 6*t->header.numvertices;
		}
		if (count != (r == 65 ? 2 : 4)) return;
	}
	u32 split = g_TileRooms[66], size = g_TileRooms[g_TileNumRooms];
	u8 *data = mempAlloc(ALIGN16(size+256), MEMPOOL_STAGE);
	if (!data) return;
	for (int i = 0; i < count; i++) walls[i]->header.flags = 0;
	memcpy(data, g_TileFileData.u8, split);
	// Two triangles support smooth movement across the slightly skew flight.
	u16 solid = GEOFLAG_BLOCK_SIGHT | GEOFLAG_BLOCK_SHOOT;
	u16 floor = solid | GEOFLAG_FLOOR1 | GEOFLAG_FLOOR2 | GEOFLAG_STEP;
	ciRamp[0] = (const struct geo *)(data+split);
	u8 *p = ciTile(data+split, floor, 0,1,2,-1);
	ciRamp[1] = (const struct geo *)p;
	p = ciTile(p, floor, 1,3,2,-1);
	p = ciTile(p, solid | GEOFLAG_WALL, 2,0,4,6);
	p = ciTile(p, solid | GEOFLAG_WALL, 1,3,7,5);
	p = ciTile(p, solid, 4,6,5,-1);
	p = ciTile(p, solid, 5,6,7,-1);
	memcpy(p, g_TileFileData.u8+split, size-split);
	g_TileFileData.u8 = data;
	g_TileRooms = g_TileFileData.u32+1;
	for (int r = 66; r <= g_TileNumRooms; r++) g_TileRooms[r] += p - (data+split);
	ciInstalled = true;
}

static void ciStairPortal(int n, int end)
{
	// Insert a record before the sentinel, preserving existing portal numbers.
	int shift = sizeof(struct bgportal);
	int head = (n+1)*shift;
	struct bgportal *list = mempAlloc(ALIGN16(end+shift+56), MEMPOOL_STAGE);
	memcpy(list, g_BgPortals, head);
	memcpy((u8 *)list+head+shift, (u8 *)g_BgPortals+head, end-head);
	for (int i = 0; i < n; i++) list[i].verticesoffset += shift;
	memset(list+n, 0, 2*shift);
	list[n].roomnum1 = 65;
	list[n].roomnum2 = 68;
	list[n].verticesoffset = end+shift;
	struct portalvertices *pv = (void *)((u8 *)list+end+shift);
	memset(pv, 0, 56);
	pv->count = 4;
	for (int i = 0; i < 4; i++) {
		const s16 *v = ciCorners[i == 0 || i == 3 ? 2 : 3];
		pv->vertices[i].x = v[0];
		pv->vertices[i].y = i < 2 ? 325 : 600;
		pv->vertices[i].z = v[2];
	}
	g_BgPortals = list;
}

static bool ciWallPanel(int room, const Vtx *v, int first, int bottom, int top)
{
	const struct coord origin = g_BgRooms[room].pos;
	for (int i = 0; i < 4; i++) {
		// The upper panels wind in the opposite direction.
		int side = i == 1 || i == 2;
		const s16 *corner = ciCorners[first + (room == 65 ? side : 1 - side)];
		if (v[i].x + origin.x != corner[0] || v[i].z + origin.z != corner[2]
				|| v[i].y + origin.y != (i < 2 ? bottom : top)) return false;
	}
	return true;
}

static void ciOpenStairWall(int room, struct roomgfxdata *g)
{
	// These vertices belong only to the blank panels, not to floor or trim.
	if (room == 65 && g->numvertices == 92 && ciWallPanel(room, g->vertices + 52, 0, 0, 300)) {
		for (int i = 53; i <= 55; i++) g->vertices[i] = g->vertices[52];
	} else if (room == 68 && g->numvertices == 46
			&& ciWallPanel(room, g->vertices, 2, 325, 458)
			&& ciWallPanel(room, g->vertices + 22, 2, 458, 600)) {
		// The landing ceiling duplicates a corner across the diagonal with
		// different shading. Share its light and soften the former wall shadow.
		Vtx *v = g->vertices;
		if (v[18].x == v[21].x && v[18].z == v[21].z && v[18].y == v[21].y
				&& v[18].y + g_BgRooms[room].pos.y == 600) {
			v[17].colour = v[20].colour = v[21].colour;
			v[21].colour = v[18].colour;
		}
		for (int i = 1; i <= 3; i++) {
			g->vertices[i] = g->vertices[0];
			g->vertices[22+i] = g->vertices[22];
		}
	}
}

// Local axes: u across the hall, t up the flight, h above the sloping floor.
// Six sections per half sample the light falloff along the walls, ceiling
// and handrails. Each half has three wall faces, a ceiling and six rail faces.
enum { CI_SECTIONS = 6, CI_VERTICES = 18*8 + 2*CI_SECTIONS*10*4 };
// Only one stair mesh exists per stage. Rescue shares the display list,
// vertex batches and hit detection with Defense.
static Vtx ciVerts[CI_VERTICES];
static Col ciColours[CI_VERTICES];
static int ciCount;

// Baked spill from the two openings, with a little reflected light left
// on the treads so the step edges remain legible in the middle.
static float ciLight(float t, float h)
{
	float lower = (1-t)*(1-t);
	float upper = t*t;
	float spill = .78f*lower*lower + .80f*upper*upper;
	return (h < 25 ? .18f : .105f) + spill;
}

// Model lighting samples the ground under the body, independent of pose.
// Equal RGB444 channels let the room's own lighting and flashes show through.
u16 ciStairFloorColour(const struct geo *geo, float ground, u16 original)
{
	if (!ciStairsActive() || (geo != ciRamp[0] && geo != ciRamp[1])) return original;
	float t = ground < 0 ? 0 : ground > 325 ? 1 : ground / 325.f;
	return (u16)roundf(15 * ciLight(t, 0)) * 0x111;
}

static u32 ciShade(u32 colour, float t, float h)
{
	float light = ciLight(t, h);
	u32 r = (colour >> 16) * light;
	u32 g = ((colour >> 8) & 255) * light;
	u32 b = (colour & 255) * light;
	return (r << 16) | (g << 8) | b;
}

static void ciVertex(float u, float t, float h, u32 colour)
{
	Vtx *v = &ciVerts[ciCount];
	struct coord origin = g_BgRooms[65].pos;
	for (int axis = 0; axis <= 2; axis += 2) {
		float foot = (1-u)*ciCorners[0][axis] + u*ciCorners[1][axis];
		float head = (1-u)*ciCorners[2][axis] + u*ciCorners[3][axis];
		s16 value = roundf(foot + t*(head-foot) - origin.f[axis]);
		if (axis == 0) v->x = value;
		else v->z = value;
	}
	v->y = roundf(325*t + h - origin.y);
	ciColours[ciCount++].word = PD_BE32((ciShade(colour, t, h) << 8) | 255);
}

static void ciStrip(float left, float right, float t0, float t1, float h0, float h1, u32 a, u32 b)
{
	ciVertex(left,t0,h0,a);
	ciVertex(right,t0,h0,a);
	ciVertex(right,t1,h1,b);
	ciVertex(left,t1,h1,b);
}

static void ciPanel(float u, float t0, float t1, float base, float top, u32 a, u32 b)
{
	ciVertex(u,t0,base,a);
	ciVertex(u,t1,base,a);
	ciVertex(u,t1,top == 300 ? top-25*t1 : top,b);
	ciVertex(u,t0,top == 300 ? top-25*t0 : top,b);
}

// Use the actual hall materials. The same segmented display list is read by
// rendering, background ray tests, decal clipping and blood wrapping.
static Gfx ciFlight[768];
enum {
	CI_TILE = 647, CI_LOBBY = 587, CI_CEILING = 585,
	CI_WAINSCOT = 583, CI_UPPER = 591, RESCUE_CATWALK = 0x010f
};

static Gfx *ciSurface(Gfx *gdl, int first, int texture, bool reverse)
{
	if (texture) {
		bool catwalk = texture == RESCUE_CATWALK;
		bool portrait = texture == CI_TILE || texture == CI_UPPER;
		struct textureconfig config = {
			.texturenum = texture, .width = portrait ? 32 : 64,
			.height = catwalk ? 16 : portrait ? 64 : 32, .level = 5,
			.s = catwalk ? G_TX_MIRROR : G_TX_WRAP, .t = G_TX_WRAP,
		};
		texSelect(&gdl, &config, catwalk ? 3 : 1, 1, 0, true, NULL);
	} else {
		gDPPipeSync(gdl++);
		gSPTexture(gdl++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
		gDPSetCycleType(gdl++, G_CYC_1CYCLE);
		gDPSetCombineMode(gdl++, G_CC_SHADE, G_CC_SHADE);
		gDPSetRenderMode(gdl++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
	}
	for (int i = first; i < ciCount; i += 16) {
		int n = ciCount-i < 16 ? ciCount-i : 16;
		for (int k = 0; k < n; k++) ciVerts[i+k].colour = k*4;
		gSPColor(gdl++, &ciColours[i], n);
		gSPVertex(gdl++, SEGADDR((SPSEGMENT_BG_VTX << 24) | (i*sizeof(Vtx))), n, 0);
		ciBatchCount++;
		for (int k = 0; k < n; k += 4) {
			if (reverse) {
				gSPTri2(gdl++, k,k+2,k+1, k,k+3,k+2);
			} else {
				gSPTri2(gdl++, k,k+1,k+2, k,k+2,k+3);
			}
		}
	}
	return gdl;
}

static void ciUV(int i, float s, float t)
{
	ciVerts[i].s = roundf(s);
	ciVerts[i].t = roundf(t);
}

static void ciWall(float side, float start, float end, float bottom, float top, int width, int height)
{
	for (int j = 0; j < CI_SECTIONS; j++) {
		float a = (float)j/CI_SECTIONS, b = (float)(j+1)/CI_SECTIONS;
		int i = ciCount;
		ciPanel(side, start+a*(end-start), start+b*(end-start), bottom, top, 0x989898, 0x989898);
		ciUV(i, a*width, 0);
		ciUV(i+1, b*width, 0);
		ciUV(i+2, b*width, height);
		ciUV(i+3, a*width, height);
	}
}

static void ciBuildFlight(void)
{
	Gfx *gdl = ciFlight;
	ciCount = 0;
	gDPPipeSync(gdl++);
	gSPClearGeometryMode(gdl++, G_CULL_BOTH | G_LIGHTING);
	gSPSetGeometryMode(gdl++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER);

	// Continue room 68's floor UVs from the two corners of its threshold.
	for (int i = 0; i < 18; i++) {
		float t = i/18.f, end = (i+1)/18.f;
		int first = ciCount;
		ciStrip(0,1,t,end,325.f/18,0,0xe0e0e0,0xb8b8b8);
		ciStrip(0,1,t,t,0,325.f/18,0x707070,0xb0b0b0);
		for (int j = 0; j < 4; j++) {
			bool right = j == 1 || j == 2;
			float s = right ? 5004 : 2205;
			float v = right ? -2096 : -3744;
			float ds = right ? 2350 : 2230;
			float dv = right ? 4060 : 4490;
			ciUV(first+j, s+ds*(1-(j<2?t:end)), v-dv*(1-(j<2?t:end)));
			ciUV(first+4+j, s+ds*(1-t), v-dv*(1-t)-(j<2?212:0));
		}
	}
	gdl = ciSurface(gdl, 0, CI_TILE, false);

	// Change finishes halfway up, keeping the upper hall's 133-unit dado.
	for (int side = 0; side < 2; side++) {
		int first = ciCount;
		ciWall(side,0,.5f,-2,300,2048,3016);
		gdl = ciSurface(gdl, first, CI_LOBBY, side);
		first = ciCount;
		ciWall(side,.5f,1,-2,133,2048,1016);
		gdl = ciSurface(gdl, first, CI_WAINSCOT, side);
		first = ciCount;
		ciWall(side,.5f,1,133,300,1536,2052);
		gdl = ciSurface(gdl, first, CI_UPPER, side);
	}
	for (int half = 0; half < 2; half++) {
		int first = ciCount;
		for (int j = 0; j < CI_SECTIONS; j++) {
			float u = (float)j/CI_SECTIONS, v = (float)(j+1)/CI_SECTIONS;
			float a = (half+u)*.5f, b = (half+v)*.5f;
			int i = ciCount;
			ciStrip(0,1,a,b,300-25*a,300-25*b,0x909090,0x909090);
			ciUV(i, -3072*u, 2051);
			ciUV(i+1, -3072*u, 0);
			ciUV(i+2, -3072*v, 0);
			ciUV(i+3, -3072*v, 2051);
		}
		gdl = ciSurface(gdl, first, half ? CI_CEILING : CI_LOBBY, true);
	}

	int trim = ciCount;
	for (int side = 0; side < 2; side++) {
		float inset = side ? .98f : .02f;
		for (int j = 0; j < 2*CI_SECTIONS; j++) {
			float a = (float)j/(2*CI_SECTIONS), b = (float)(j+1)/(2*CI_SECTIONS);
			ciPanel(inset,a,b,91,102,0x282631,0x585766);
			ciStrip(side,inset,a,b,102,102,0x90969c,0x90969c);
			ciStrip(side,inset,a,b,91,91,0x23232c,0x23232c);
		}
	}
	gdl = ciSurface(gdl, trim, 0, false);
	gDPPipeSync(gdl++);
	gSPSetGeometryMode(gdl++, G_CULL_BACK);
	gSPEndDisplayList(gdl++);
}

static Gfx *ciDrawFlight(Gfx *gdl)
{
	gSPSegment(gdl++, SPSEGMENT_BG_VTX, ciVerts);
	gSPDisplayList(gdl++, ciFlight);
	return gdl;
}
