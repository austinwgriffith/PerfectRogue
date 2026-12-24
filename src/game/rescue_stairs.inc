// Area 51 Rescue, room 113. Local origin at the foot against the back wall.
// +X climbs toward the catwalk, +Z faces the open aisle.
static bool stairMeshInRoom(int room)
{
	return (room == 113 && rescueStairsActive()) || (room == 65 && ciStairsActive());
}

// Match the grating on the diagonal bridge in room 101.
// Shade each strip towards the landing lamp, with less spill against the wall.
static void rescueRampVertex(int row, int z, int drop, u32 colour)
{
	const struct coord *origin = &g_BgRooms[113].pos;
	Vtx *v = &ciVerts[ciCount];
	float run = row / 10.0f;
	float light = (0.39f + 0.53f * run * run) * (0.80f + 0.20f * z / 350.0f);
	u32 r = (colour >> 16) * light;
	u32 g = ((colour >> 8) & 255) * light;
	u32 b = (colour & 255) * light;
	v->x = 672 + 72 * row - origin->x;
	v->y = -1450 + 40 * row - drop - origin->y;
	v->z = -10567 + z - origin->z;
	// Mirror the half-width pattern so both outside edges carry the stripe.
	v->s = z == 0 ? 4096 : 0;
	v->t = (10 - row) * 597;
	ciColours[ciCount++].word = PD_BE32((r << 24) | (g << 16) | (b << 8) | 255);
}

static void rescueBuildFlight(void)
{
	Gfx *gdl = ciFlight;
	ciCount = 0;
	gDPPipeSync(gdl++);
	gSPClearGeometryMode(gdl++, G_CULL_BOTH | G_LIGHTING);
	gSPSetGeometryMode(gdl++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER);

	// Share the same plane so the openings line up from either side.
	gSPSetGeometryMode(gdl++, G_CULL_BACK);
	for (int side = 0; side < 2; side++) {
		int start = ciCount;
		u32 colour = side ? 0x555960 : 0xffffff;
		for (int i = 0; i < 10; i++) {
			rescueRampVertex(i, 0, 0, colour);
			rescueRampVertex(i, 350, 0, colour);
			rescueRampVertex(i+1, 350, 0, colour);
			rescueRampVertex(i+1, 0, 0, colour);
		}
		gdl = ciSurface(gdl, start, RESCUE_CATWALK, side);
	}
	gSPClearGeometryMode(gdl++, G_CULL_BOTH);

	// Exposed edge sits entirely below the walking surface.
	int first = ciCount;
	for (int i = 0; i < 10; i++) {
		rescueRampVertex(i, 350, 10, 0x30363b);
		rescueRampVertex(i+1, 350, 10, 0x30363b);
		rescueRampVertex(i+1, 350, 0, 0xa1a9ae);
		rescueRampVertex(i, 350, 0, 0xa1a9ae);
	}
	gdl = ciSurface(gdl, first, 0, false);
	gDPPipeSync(gdl++);
	gSPSetGeometryMode(gdl++, G_CULL_BACK);
	gSPEndDisplayList(gdl++);
}
