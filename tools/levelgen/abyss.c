// The Abyss (2026-12-02): a hand-built map, a sea cult's temple dug round a
// great cavern. User: "Maps should have a large set piece area, and detailed
// hallways connecting verticality and side areas. There should be up to 3 long
// sight lines, and a theme that can be discerned by the textures and geometry.
// Rooms should never have only one entrance, and hallways shouldn't be wide.
// Each room should have some interesting gameplay element, either a slope,
// some pillars, some glass, a fall to a lower room or a precarious path above
// a death floor. ... a cult underground with a large central cavern with criss
// crossing bridges over a death pit."
//
// The cavern: a 24 x 24 pit of glowing ichor (a kill floor), rims round it at
// two heights (west/east 640, north/south 1040), three low bridges east-west
// at 640 (one to an altar island, the island's far side a bare one-cell
// catwalk), three high bridges north-south at 1040 over them (the middle one
// over the island, with gaps in its railings to drop through). Round it: the
// Sanctum (north, pillared), the West Gallery (a colonnade), the Ossuary
// (south: a sunken nave between two raised flanks), the Reliquary (east: a
// glass floor over a crypt), joined by two-cell passages, ramps and a
// catacomb under the south. Sight lines: the middle high bridge north-south
// (Sanctum to the Ossuary's nave), the north low bridge and the island's
// line east-west (West Gallery to the Reliquary).
//
// Built with the pipeworks' machinery (theme LG_LAYOUT_PIPEWORKS: one room
// for the cavern's pieces, lgPwPiece/lgPwEdges for the bridges), the look
// LG_AESTH_CULT.
#define main gridAuthorMain
#include "ravine2.c"
#undef main

enum { PIT = 0, CRYPT = 240, LO = 640, HI = 1040, CAVE = 1840 };
enum { T_RIM, T_SANCTUM, T_PASSAGE, T_RAMP, T_ALTAR, T_PIT, T_BRIDGE, T_RELIQ, T_OSSUARY, T_CATACOMB, T_CHAPEL, T_GALLERY };

// a piece of the cavern: room 0, its ceiling the cave's roof
static int cav(int x, int z, int w, int d, int floor, int special, int theme)
{
    int id = room(x, z, w, d, floor, CAVE, 0, LG_ROOM_HALL);
    map.areas[id].room = 0;
    map.areas[id].special = special;
    map.areas[id].theme = theme;
    return id;
}

// a room of its own
static int rm(int x, int z, int w, int d, int floor, int height, int theme)
{
    int id = room(x, z, w, d, floor, floor + height, 0, LG_ROOM_HALL);
    map.areas[id].theme = theme;
    return id;
}

// a passage two cells wide, dressed as a corridor
static int hall(int x, int z, int w, int d, int floor, int theme)
{
    int id = rm(x, z, w, d, floor, 300, theme);
    map.areas[id].kind = LG_AREA_CORRIDOR;
    return id;
}

// a sloped passage from `lo` to `hi`, rising towards `dir`
static int slope(int x, int z, int w, int d, int lo, int hi, int dir)
{
    int id = rm(x, z, w, d, lo, hi - lo + 300, T_RAMP);
    map.areas[id].floor = hi;
    map.areas[id].floorlo = lo;
    map.areas[id].ramp = dir;
    map.areas[id].kind = LG_AREA_CORRIDOR;
    return id;
}

// an opening whose ledge is railed (opening() leaves its ledges open)
static void railed(LgPortal *p) { p->norail = 0; }

// low cover: an altar block
static void altar(int id, int cx, int cz, int h)
{
    LgObstacle *o = &map.obst[map.numobst++];
    memset(o, 0, sizeof *o);
    o->area = id; o->cx = cx; o->cz = cz; o->height = h;
    o->x = lgWorldX(&map, cx) + 50; o->z = lgWorldZ(&map, cz) + 50;
    o->halfx = o->halfz = 46;
}

// railings along every railed drop, on its high side
static void railsFromDrops(void)
{
    for (int i = 0; i < map.numportals; i++) {
        const LgPortal *p = &map.portals[i];
        if (!p->drop || p->norail) continue;
        int hi = map.areas[p->a].floor > map.areas[p->b].floor ? p->a : p->b;
        if (map.areas[hi].ramp || map.areas[hi].glassDeckY) continue;
        int alongx = p->z0 == p->z1;
        int len = (alongx ? p->x1 - p->x0 : p->z1 - p->z0) * LG_CELL;
        if (len < 100) continue;
        LgObstacle *o = &map.obst[map.numobst++];
        memset(o, 0, sizeof *o);
        o->area = hi; o->rail = 1; o->height = LG_RAIL_HEIGHT;
        int off = hi == p->b ? 25 : -25;
        if (alongx) {
            o->x = lgWorldX(&map, p->x0) + len / 2; o->z = lgWorldZ(&map, p->z0) + off;
            o->halfx = len / 2 - 30; o->halfz = 10;
        } else {
            o->x = lgWorldX(&map, p->x0) + off; o->z = lgWorldZ(&map, p->z0) + len / 2;
            o->halfx = 10; o->halfz = len / 2 - 30;
        }
        o->cx = (o->x - map.originx) / LG_CELL;
        o->cz = (o->z - map.originz) / LG_CELL;
    }
}

// the rims' ledges over the pit, in runs of three, every third open
static void rimRuns(void)
{
    int n0 = map.numportals, seg = 0;
    for (int i = 0; i < n0; i++) {
        LgPortal *pt = &map.portals[i];
        const LgArea *a = &map.areas[pt->a], *c = &map.areas[pt->b];
        if (!pt->drop || a->layer || c->layer || (a->special == LG_SPECIAL_PIT) == (c->special == LG_SPECIAL_PIT)) continue;
        int alongz = pt->x0 == pt->x1, p0 = alongz ? pt->z0 : pt->x0, p1 = alongz ? pt->z1 : pt->x1;
        for (int q = p0 + 3; q < p1; q += 3) {
            LgPortal *n = &map.portals[map.numportals++];
            *n = *pt;
            if (alongz) { n->z0 = q; n->z1 = q + 3 < p1 ? q + 3 : p1; }
            else { n->x0 = q; n->x1 = q + 3 < p1 ? q + 3 : p1; }
            n->norail = ++seg % 3 == 0;
            pt = &map.portals[i];
        }
        if (alongz) pt->z1 = p0 + 3 < p1 ? p0 + 3 : p1; else pt->x1 = p0 + 3 < p1 ? p0 + 3 : p1;
        pt->norail = 0;
    }
}

static int bridge(int layer, int x, int z, int w, int d, int floor, int special, int theme)
{
    int gi = lgPwPiece(&map, layer, x, z, w, d, floor, special, theme);
    if (gi < 0) { printf("bridge %d %d %d %d not over the pit (%d)\n", x, z, w, d, gi); exit(1); }
    return gi;
}

static void buildAbyss(void)
{
    // ---- the cavern
    int pNW = cav(20, 20, 12, 12, PIT, LG_SPECIAL_PIT, T_PIT), pNE = cav(32, 20, 12, 12, PIT, LG_SPECIAL_PIT, T_PIT);
    int pSW = cav(20, 32, 12, 12, PIT, LG_SPECIAL_PIT, T_PIT), pSE = cav(32, 32, 12, 12, PIT, LG_SPECIAL_PIT, T_PIT);
    opening(pNW, pNE, 20, 32, 0); opening(pSW, pSE, 32, 44, 0);
    opening(pNW, pSW, 20, 32, 0); opening(pNE, pSE, 32, 44, 0);
    int N1 = cav(20, 16, 12, 4, HI, 0, T_RIM), N2 = cav(32, 16, 12, 4, HI, 0, T_RIM);
    int S1 = cav(20, 44, 12, 4, HI, 0, T_RIM), S2 = cav(32, 44, 12, 4, HI, 0, T_RIM);
    int W1 = cav(16, 20, 4, 12, LO, 0, T_RIM), W2 = cav(16, 32, 4, 12, LO, 0, T_RIM);
    int E1 = cav(44, 20, 4, 12, LO, 0, T_RIM), E2 = cav(44, 32, 4, 12, LO, 0, T_RIM);
    opening(N1, N2, 16, 20, 0); opening(S1, S2, 44, 48, 0);
    opening(W1, W2, 16, 20, 0); opening(E1, E2, 44, 48, 0);
    opening(N1, pNW, 20, 32, 1); opening(N2, pNE, 32, 44, 1);
    opening(pSW, S1, 20, 32, 1); opening(pSE, S2, 32, 44, 1);
    opening(W1, pNW, 20, 32, 1); opening(W2, pSW, 32, 44, 1);
    opening(pNE, E1, 20, 32, 1); opening(pSE, E2, 32, 44, 1);

    // the low bridges (640, east-west), the altar island and its catwalk
    int lowfirst = map.numareas;
    bridge(1, 20, 22, 12, 2, LO, LG_SPECIAL_BRIDGE, T_BRIDGE); bridge(1, 32, 22, 12, 2, LO, LG_SPECIAL_BRIDGE, T_BRIDGE);
    bridge(1, 20, 40, 12, 2, LO, LG_SPECIAL_BRIDGE, T_BRIDGE); bridge(1, 32, 40, 12, 2, LO, LG_SPECIAL_BRIDGE, T_BRIDGE);
    bridge(1, 20, 31, 9, 2, LO, LG_SPECIAL_BRIDGE, T_BRIDGE);
    int island = bridge(1, 29, 29, 6, 6, LO, 0, T_ALTAR);
    int catwalk = bridge(1, 35, 32, 9, 1, LO, LG_SPECIAL_BRIDGE, T_BRIDGE);
    // the high bridges (1040, north-south) over them
    int highfirst = map.numareas;
    static const int hx[3] = { 26, 31, 36 };
    for (int k = 0; k < 3; k++) {
        bridge(2, hx[k], 20, 2, 12, HI, LG_SPECIAL_BRIDGE, T_BRIDGE);
        bridge(2, hx[k], 32, 2, 12, HI, LG_SPECIAL_BRIDGE, T_BRIDGE);
    }
    for (int i = lowfirst; i < map.numareas; i++) {
        if (!lgPwEdges(&map, i, i != catwalk, error, sizeof error)) { puts(error); exit(1); }
    }
    (void)highfirst;
    rimRuns();
    altar(island, 30, 34, 110); altar(island, 34, 30, 110);

    // ---- north: the Sanctum (1040), three passages to the north rim
    int SN = rm(22, 4, 20, 8, HI, 600, T_SANCTUM);
    for (int k = 0; k < 4; k++) { static const int px[4] = { 25, 29, 35, 39 }; pillar(SN, px[k], 6); pillar(SN, px[k], 9); }
    int PN1 = hall(22, 12, 2, 4, HI, T_PASSAGE), PN0 = hall(31, 12, 2, 4, HI, T_PASSAGE), PN2 = hall(40, 12, 2, 4, HI, T_PASSAGE);
    opening(SN, PN1, 22, 24, 0); opening(PN1, N1, 22, 24, 0);
    opening(SN, PN0, 31, 33, 0); opening(PN0, N1, 31, 32, 0); opening(PN0, N2, 32, 33, 0);
    opening(SN, PN2, 40, 42, 0); opening(PN2, N2, 40, 42, 0);
    int NWC = hall(12, 7, 10, 2, HI, T_PASSAGE), NEC = hall(42, 7, 10, 2, HI, T_PASSAGE);
    opening(NWC, SN, 7, 9, 0); opening(SN, NEC, 7, 9, 0);
    int NWR = slope(12, 9, 2, 10, LO, HI, LG_RAMP_ZN), NER = slope(50, 9, 2, 10, LO, HI, LG_RAMP_ZN);
    opening(NWC, NWR, 12, 14, 0); opening(NEC, NER, 50, 52, 0);

    // ---- west: the Gallery (640), a colonnade; passages to the west rim
    int WG = rm(8, 19, 6, 26, LO, 460, T_GALLERY);
    opening(NWR, WG, 12, 14, 0);
    static const int gp[6][2] = { {10,22}, {10,26}, {12,29}, {10,34}, {12,36}, {10,41} };
    for (int k = 0; k < 6; k++) pillar(WG, gp[k][0], gp[k][1]);
    int PW1 = hall(14, 22, 2, 2, LO, T_PASSAGE), PW0 = hall(14, 31, 2, 2, LO, T_PASSAGE), PW2 = hall(14, 37, 2, 2, LO, T_PASSAGE);
    opening(WG, PW1, 22, 24, 0); opening(PW1, W1, 22, 24, 0);
    opening(WG, PW0, 31, 33, 0); opening(PW0, W1, 31, 32, 0); opening(PW0, W2, 32, 33, 0);
    opening(WG, PW2, 37, 39, 0); opening(PW2, W2, 37, 39, 0);

    // ---- east: the Reliquary, a glass floor (640) over a crypt (240)
    int ER = rm(50, 22, 6, 20, CRYPT, 860, T_RELIQ);
    map.areas[ER].glassDeckY = LO;
    pillar(ER, 52, 29); pillar(ER, 54, 35);
    int PE1 = hall(48, 22, 2, 2, LO, T_PASSAGE), PE0 = hall(48, 31, 2, 2, LO, T_PASSAGE), PE2 = hall(48, 37, 2, 2, LO, T_PASSAGE);
    opening(E1, PE1, 22, 24, 0); opening(PE1, ER, 22, 24, 1);
    opening(E1, PE0, 31, 32, 0); opening(E2, PE0, 32, 33, 0); opening(PE0, ER, 31, 33, 1);
    opening(E2, PE2, 37, 39, 0); opening(PE2, ER, 37, 39, 1);
    int ENL = hall(50, 19, 6, 3, LO, T_PASSAGE), ESL = hall(50, 42, 6, 3, LO, T_PASSAGE);
    opening(NER, ENL, 50, 52, 0); opening(ENL, ER, 50, 56, 1); opening(ER, ESL, 50, 56, 1);
    int SER = slope(50, 45, 2, 10, LO, HI, LG_RAMP_ZP);
    opening(ESL, SER, 50, 52, 0);

    // ---- south: the Ossuary, a sunken nave (640) between raised flanks (1040)
    int SOW = rm(22, 52, 6, 8, HI, 460, T_OSSUARY), NAVE = rm(28, 52, 8, 8, LO, 860, T_OSSUARY), SOE = rm(36, 52, 6, 8, HI, 460, T_OSSUARY);
    railed(opening(SOW, NAVE, 52, 55, 1)); opening(SOW, NAVE, 55, 57, 1); railed(opening(SOW, NAVE, 57, 60, 1));
    railed(opening(NAVE, SOE, 52, 55, 1)); opening(NAVE, SOE, 55, 57, 1); railed(opening(NAVE, SOE, 57, 60, 1));
    pillar(SOW, 26, 54); pillar(SOW, 24, 58); pillar(SOE, 38, 54); pillar(SOE, 40, 58);
    pillar(NAVE, 29, 58); pillar(NAVE, 34, 58);
    int PS1 = hall(23, 48, 2, 4, HI, T_PASSAGE), PS0 = hall(31, 48, 2, 4, HI, T_PASSAGE), PS2 = hall(39, 48, 2, 4, HI, T_PASSAGE);
    opening(S1, PS1, 23, 25, 0); opening(PS1, SOW, 23, 25, 0);
    opening(S1, PS0, 31, 32, 0); opening(S2, PS0, 32, 33, 0); opening(PS0, NAVE, 31, 33, 1);   // a drop into the nave
    opening(S2, PS2, 39, 41, 0); opening(PS2, SOE, 39, 41, 0);
    int SWR = slope(12, 45, 2, 10, LO, HI, LG_RAMP_ZP), SWT = hall(12, 55, 10, 2, HI, T_PASSAGE);
    opening(WG, SWR, 12, 14, 0); opening(SWR, SWT, 12, 14, 0); opening(SWT, SOW, 55, 57, 0);
    int SET = hall(42, 55, 10, 2, HI, T_PASSAGE);
    opening(SER, SET, 50, 52, 0); opening(SOE, SET, 55, 57, 0);

    // ---- the catacombs (640 and down to the crypt, 240)
    int SWL = hall(8, 45, 2, 15, LO, T_CATACOMB);
    opening(WG, SWL, 8, 10, 0);
    int SC1 = hall(8, 60, 12, 2, LO, T_CATACOMB), SC2 = hall(20, 60, 10, 2, LO, T_CATACOMB);
    int CH = rm(30, 60, 4, 4, LO, 360, T_CHAPEL);
    int SC3 = hall(34, 62, 10, 2, LO, T_CATACOMB), SC4 = hall(44, 62, 14, 2, LO, T_CATACOMB);
    opening(SWL, SC1, 8, 10, 0); opening(SC1, SC2, 60, 62, 0); opening(SC2, CH, 60, 62, 0);
    opening(CH, SC3, 62, 64, 0); opening(SC3, SC4, 62, 64, 0);
    opening(NAVE, SC2, 28, 30, 0); opening(NAVE, CH, 31, 33, 0);
    altar(CH, 31, 62, 110);
    int ECRr = slope(56, 52, 2, 10, CRYPT, LO, LG_RAMP_ZP), ECR = hall(56, 26, 2, 26, CRYPT, T_CATACOMB);
    opening(ECRr, SC4, 56, 58, 0); opening(ECR, ECRr, 56, 58, 0);
    opening(ER, ECR, 27, 29, 0); opening(ER, ECR, 35, 37, 0);

    railsFromDrops();

    if (!lgBuildNav(&map, error, sizeof error)) { puts(error); exit(1); }
    starts(SN, 23, 6, 0);   starts(SN, 40, 10, 0);
    starts(WG, 9, 24, 270); starts(WG, 13, 40, 270);
    starts(SOW, 23, 53, 180); starts(SOE, 41, 59, 180);
    starts(ENL, 54, 20, 90); starts(ESL, 54, 43, 90);
    starts(CH, 33, 63, 180); starts(SC4, 50, 63, 90);
    starts(W1, 17, 27, 270); starts(E2, 46, 36, 90);
    guards(SN, 32, 7, 0);   guards(SN, 27, 10, 0);
    guards(WG, 11, 32, 270); guards(SOW, 26, 57, 180); guards(SOE, 38, 56, 180);
    guards(NAVE, 31, 55, 180); guards(CH, 32, 61, 180); guards(SC4, 52, 63, 90);
    guards(ECR, 56, 40, 90); guards(island, 30, 30, 0); guards(N2, 38, 17, 0);
    guards(S1, 21, 46, 180); guards(W2, 18, 40, 270); guards(E1, 46, 26, 90);
    guards(NWC, 15, 7, 0); guards(NEC, 48, 8, 0);
}

int main(int argc, char **argv)
{
    map.gw = 62; map.gd = 68; map.originx = -3100; map.originz = -3400;
    map.theme = (LgTheme){ LG_LAYOUT_PIPEWORKS, LG_AESTH_CULT };
    buildAbyss();
    if (argc > 1 && !strcmp(argv[1], "--plan")) {
        printf("origin %d %d %d %d\n", map.originx, map.originz, map.gw, map.gd);
        for (int i = 0; i < map.numareas; i++) {
            const LgArea *a = &map.areas[i];
            printf("room %d %d %d %d %d %d %d %d %d %d\n", i, a->x, a->z, a->w, a->d, a->layer, a->glassDeckY, a->ramp, a->floor, a->special);
        }
        for (int i = 0; i < map.numportals; i++) {
            const LgPortal *p = &map.portals[i];
            printf("portal %d %d %d %d %d %d %d %d %d\n", p->a, p->b, p->x0, p->z0, p->x1, p->z1, p->drop, p->door, p->norail);
        }
        for (int i = 0; i < map.numobst; i++) {
            const LgObstacle *p = &map.obst[i];
            if (p->rail) printf("rail %d %d %d %d %d\n", p->area, p->x, p->z, p->halfx, p->halfz);
            else printf("pillar %d %d %d %d\n", p->area, p->cx, p->cz, p->height);
        }
        for (int i = 0; i < map.numpads; i++) {
            const LgPad *p = &map.pads[i];
            if (p->kind != LG_PAD_NAV) printf("pad %d %d %d %d\n", p->kind, p->x, p->z, p->area);
        }
        return 0;
    }
    LgFiles f; LgBoxParams material; modLevelGenBoxDefaults(&material);
    if (!modLevelGenLayoutFiles(&map, &material, &f, error, sizeof error) || !modLevelGenLayoutCheck(&map, &f, error, sizeof error)) { puts(error); return 1; }
    LgBuf b[] = { f.bg, f.tiles, f.pads, f.setup };
    const char *paths[] = { "bgdata/bg_%s.seg", "bgdata/bg_%s_tilesZ", "bgdata/bg_%s_padsZ", "Ump_setup%sZ" };
    for (int i = 0; i < 4; i++) {
        char path[80]; snprintf(path, sizeof path, paths[i], "abyss");
        FILE *o = fopen(path, "wb");
        if (!o || fwrite(b[i].data, 1, b[i].size, o) != b[i].size || fclose(o)) return 1;
    }
    printf("abyss: %d areas, %d portals, %d pads, %d obstacles\n", map.numareas, map.numportals, map.numpads, map.numobst);
    modLevelGenFilesFree(&f);
    return 0;
}
