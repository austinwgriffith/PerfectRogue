// Atomic Acres (2026-12-07): a hand-built arena, a 1950s test-site
// neighbourhood. An original layout: two two-storey houses staggered across
// a street, the map turned half round its middle from one side to the other
// (rotational symmetry, not a mirror), so each side has the same routes but
// no two windows look straight at each other.
//
// Each house: kitchen, living room, den, a back hall, a stair up from the
// back hall to a landing; upstairs two bedrooms with railed windows over the
// front yard, a window over the carport, and a back balcony with a drop-down
// gap into the back yard. Round the street: front yards, sidewalks, a north
// and a south lane running the map's width (two of the long sight lines), the
// carport and back yard on each side. The street: a siren mast on a planter
// island, parked cars and crates as cover. Starts on both sides, guards for
// Perfect Rogue runs.
//
// Build (as abyss.c): gcc -O1 -std=gnu99 -w -I source/src/include -I source/src/game
//   source/tools/levelgen/atomic.c source/src/game/modlevelgenfile.c -o atomic -lm -lz
// run where bgdata/ is: writes bgdata/bg_atomic.* and Ump_setupatomicZ.
#define main gridAuthorMain
#include "ravine2.c"
#undef main

#define GW 60
#define GD 48
enum { YARD_CEIL = 820 };
// themes (LG_AESTH_ATOMIC's surface sets; the second of each pair the east's)
enum { T_KITCHEN = 2, T_HALL = 3, T_STREET = 7, T_LANE = 8 };
static const int T_HOUSE_[2] = { 1, 4 }, T_LAWN_[2] = { 5, 6 }, T_CARPORT_[2] = { 9, 10 }, T_BALCONY_[2] = { 11, 0 };
#define T_HOUSE T_HOUSE_[E]
#define T_LAWN T_LAWN_[E]

static int E;   // building the east side: the west side turned half round

static int RX(int x, int w) { return E ? GW - x - w : x; }
static int RZ(int z, int d) { return E ? GD - z - d : z; }

static int area(int x, int z, int w, int d, int floor, int ceil, int layer, int theme)
{
    int id = room(RX(x, w), RZ(z, d), w, d, floor, ceil, layer, LG_ROOM_HALL);
    map.areas[id].theme = theme;
    return id;
}

static int yard(int x, int z, int w, int d, int theme)
{
    int id = area(x, z, w, d, 0, YARD_CEIL, 0, theme);
    map.areas[id].open = 1;
    return id;
}

static int ground(int x, int z, int w, int d, int theme) { return area(x, z, w, d, 0, 380, 0, theme); }
static int upper(int x, int z, int w, int d, int theme) { return area(x, z, w, d, 400, 780, 1, theme); }

// an opening between two neighbours over [from, to) along their shared edge,
// in the west side's numbers; either order
static LgPortal *join(int a, int b, int from, int to, int ledge)
{
    LgArea *A = &map.areas[a], *B = &map.areas[b];
    int alongz = A->x + A->w == B->x || B->x + B->w == A->x;
    if (E) {
        int n = alongz ? GD : GW, f = n - to, t = n - from;
        from = f; to = t;
    }
    if ((alongz && B->x + B->w == A->x) || (!alongz && B->z + B->d == A->z)) {
        int t = a; a = b; b = t;
    }
    return opening(a, b, from, to, ledge);
}

// a railing along an opening's ledge, on area `hi`'s side, over [from, to)
static void railOn(int hi, int other, int from, int to)
{
    LgArea *A = &map.areas[hi], *B = &map.areas[other];
    int alongz = A->x + A->w == B->x || B->x + B->w == A->x;
    int line, highside;
    if (E) {
        int n = alongz ? GD : GW, f = n - to, t = n - from;
        from = f; to = t;
    }
    if (alongz) { line = A->x + A->w == B->x ? A->x + A->w : A->x; highside = A->x + A->w == B->x ? 0 : 1; }
    else { line = A->z + A->d == B->z ? A->z + A->d : A->z; highside = A->z + A->d == B->z ? 0 : 1; }
    rail(hi, !alongz, line, from, to, highside);
}

static void block(int id, int cx, int cz, int w, int d, int h)
{
    LgObstacle *o = &map.obst[map.numobst++];
    memset(o, 0, sizeof *o);
    cx = RX(cx, w); cz = RZ(cz, d);
    o->area = id; o->cx = cx + w / 2; o->cz = cz + d / 2; o->height = h;
    o->x = lgWorldX(&map, cx) + w * 50; o->z = lgWorldZ(&map, cz) + d * 50;
    o->halfx = w * 50 - 6; o->halfz = d * 50 - 6;
}

static void crate(int id, int cx, int cz, int model)
{
    LgObstacle *o = &map.obst[map.numobst++];
    memset(o, 0, sizeof *o);
    cx = RX(cx, 1); cz = RZ(cz, 1);
    o->area = id; o->cx = cx; o->cz = cz;
    o->x = lgWorldX(&map, cx) + 50; o->z = lgWorldZ(&map, cz) + 50;
    o->halfx = o->halfz = 50; o->height = 100;
    o->crate = 1; o->model = (uint8_t)model; o->scale = 256;
}

// one of the game's props at cell (cx, cz)'s middle, turned (0 +z, 1 -x, 2 -z, 3 +x)
static void prop(int id, int prop, int cx, int cz, int turn)
{
    cx = RX(cx, 1); cz = RZ(cz, 1);
    if (E) turn = (turn + 2) & 3;
    if (!lgTryProp(&map, id, prop, lgWorldX(&map, cx) + 50, lgWorldZ(&map, cz) + 50, turn, 10, 0, 40))
        printf("atomic: prop %d at %d %d did not fit\n", prop, cx, cz);
}

static void startAt(int id, int x, int z, int facing) { starts(id, RX(x, 1), RZ(z, 1), E ? (facing + 180) % 360 : facing); }
static void guardAt(int id, int x, int z, int facing) { guards(id, RX(x, 1), RZ(z, 1), E ? (facing + 180) % 360 : facing); }

static int WFY[2], NLANE, SLANE;
static int side[2][16];
enum { S_CARPORT, S_KIT, S_LIV, S_DEN, S_STAIR, S_HALL, S_YARD, S_LAND, S_BEDA, S_BEDB, S_BAL };

static void buildSide(void)
{
    int *s = side[E];
    int fy = WFY[E];

    s[S_CARPORT] = yard(4, 6, 10, 6, T_CARPORT_[E]);
    s[S_KIT]   = ground(4, 12, 4, 8, T_KITCHEN);
    s[S_LIV]   = ground(8, 12, 6, 10, T_HOUSE);
    s[S_DEN]   = ground(8, 22, 6, 6, T_HOUSE);
    s[S_STAIR] = area(4, 20, 4, 8, 0, 780, 0, T_HOUSE);
    map.areas[s[S_STAIR]].floor = 400;
    map.areas[s[S_STAIR]].floorlo = 0;
    map.areas[s[S_STAIR]].ramp = E ? LG_RAMP_ZP : LG_RAMP_ZN;   // rising toward the landing
    s[S_HALL]  = ground(4, 28, 10, 3, T_HALL);
    map.areas[s[S_HALL]].kind = LG_AREA_CORRIDOR;
    s[S_YARD]  = yard(4, 31, 10, 11, T_LAWN);
    s[S_LAND]  = upper(4, 12, 4, 8, T_HOUSE);
    s[S_BEDA]  = upper(8, 12, 6, 10, T_HOUSE);
    s[S_BEDB]  = upper(8, 22, 6, 6, T_HOUSE);
    s[S_BAL]   = area(4, 28, 10, 3, 400, YARD_CEIL, 1, T_BALCONY_[E]);
    map.areas[s[S_BAL]].open = 1;

    // ground floor
    join(s[S_LIV], fy, 15, 18, 0);             // front door
    join(s[S_KIT], s[S_LIV], 13, 16, 0);
    join(s[S_CARPORT], s[S_KIT], 5, 7, 0);     // side door
    join(s[S_LIV], s[S_DEN], 9, 13, 0);        // wide arch
    join(s[S_DEN], s[S_HALL], 9, 12, 0);
    join(s[S_STAIR], s[S_HALL], 4, 8, 0);      // the stair's foot
    join(s[S_HALL], s[S_YARD], 9, 12, 0);      // back door
    join(s[S_HALL], fy, 28, 31, 0);            // side door
    // upstairs
    join(s[S_LAND], s[S_STAIR], 4, 8, 0);      // the stair's head
    join(s[S_LAND], s[S_BEDA], 14, 17, 0);
    join(s[S_BEDA], s[S_BEDB], 9, 12, 0);
    join(s[S_BEDB], s[S_BAL], 9, 12, 0);
    // windows and ledges: railed, one gap to drop into the back yard
    join(s[S_BEDA], fy, 14, 20, 1);  railOn(s[S_BEDA], fy, 14, 20);
    join(s[S_BEDB], fy, 23, 27, 1);  railOn(s[S_BEDB], fy, 23, 27);
    join(s[S_CARPORT], s[S_LAND], 5, 7, 1); railOn(s[S_LAND], s[S_CARPORT], 5, 7);
    join(s[S_BAL], s[S_YARD], 4, 14, 1);
    railOn(s[S_BAL], s[S_YARD], 4, 9); railOn(s[S_BAL], s[S_YARD], 11, 14);
    join(s[S_BAL], fy, 28, 31, 1);   railOn(s[S_BAL], fy, 28, 31);
    // outside
    // (turned half round, the west's north lane is the east's south lane)
    join(s[S_CARPORT], E ? SLANE : NLANE, 6, 10, 0);
    join(s[S_CARPORT], fy, 10, 12, 0);
    join(s[S_YARD], fy, 31, 38, 0);
    join(s[S_YARD], E ? NLANE : SLANE, 38, 42, 0);

    // dressing
    block(s[S_YARD], 5, 37, 3, 3, 260);        // the shed
    block(s[S_YARD], 10, 35, 3, 1, 110);       // a low wall by the lawn
    prop(s[S_CARPORT], LG_PROP_HOVCAB, 9, 8, 1);
    crate(s[S_CARPORT], 5, 7, 0);
    prop(s[S_LIV], LG_PROP_REDSOFA, 10, 13, 0);
    prop(s[S_LIV], LG_PROP_ARMCHAIR, 12, 20, 2);
    prop(s[S_KIT], LG_PROP_A51TABLE, 5, 17, 1);
    prop(s[S_DEN], LG_PROP_DDDESK, 12, 26, 2);
    prop(s[S_BEDA], LG_PROP_BED, 9, 18, 3);
    prop(s[S_BEDA], LG_PROP_LAMP, 9, 13, 0);
    prop(s[S_BEDB], LG_PROP_CICABINET, 9, 26, 3);
    prop(s[S_HALL], LG_PROP_BARREL, 13, 29, 0);
    crate(s[S_YARD], 12, 40, 1);
}

static void buildAtomic(void)
{
    // the middle, shared: lanes, front yards, sidewalks, the street
    NLANE = room(14, 6, 32, 4, 0, YARD_CEIL, 0, LG_ROOM_HALL);
    SLANE = room(14, 38, 32, 4, 0, YARD_CEIL, 0, LG_ROOM_HALL);
    WFY[0] = room(14, 10, 6, 28, 0, YARD_CEIL, 0, LG_ROOM_HALL);
    WFY[1] = room(40, 10, 6, 28, 0, YARD_CEIL, 0, LG_ROOM_HALL);
    int NS = room(20, 10, 20, 4, 0, YARD_CEIL, 0, LG_ROOM_HALL);
    int SS = room(20, 34, 20, 4, 0, YARD_CEIL, 0, LG_ROOM_HALL);
    int ST = room(20, 14, 20, 20, 0, YARD_CEIL, 0, LG_ROOM_HALL);
    int mid[] = { NLANE, SLANE, WFY[0], WFY[1], NS, SS, ST };
    int mt[] = { T_LANE, T_LANE, 5, 6, T_LANE, T_LANE, T_STREET };
    for (int i = 0; i < 7; i++) { map.areas[mid[i]].open = 1; map.areas[mid[i]].theme = mt[i]; }

    E = 0;
    join(NLANE, WFY[0], 14, 20, 0); join(NLANE, NS, 20, 40, 0); join(NLANE, WFY[1], 40, 46, 0);
    join(WFY[0], SLANE, 14, 20, 0); join(SS, SLANE, 20, 40, 0); join(WFY[1], SLANE, 40, 46, 0);
    join(WFY[0], NS, 10, 14, 0); join(WFY[0], ST, 14, 34, 0); join(WFY[0], SS, 34, 38, 0);
    join(NS, WFY[1], 10, 14, 0); join(ST, WFY[1], 14, 34, 0); join(SS, WFY[1], 34, 38, 0);
    join(NS, ST, 20, 40, 0); join(ST, SS, 20, 40, 0);

    for (E = 0; E < 2; E++) buildSide();
    E = 0;

    // the street: a planter island with the siren mast, parked cars, crates
    block(ST, 27, 22, 6, 4, 50);
    pillar(ST, 30, 24);
    prop(ST, LG_PROP_TAXI, 23, 17, 1);
    prop(ST, LG_PROP_POLICE, 36, 30, 3);
    prop(ST, LG_PROP_LIMO, 25, 29, 3);
    crate(ST, 34, 17, 2); crate(ST, 35, 17, 0); crate(ST, 34, 18, 1);
    crate(ST, 26, 30 - 0, 0);
    crate(ST, 22, 26, 1); crate(ST, 37, 21, 1);
    prop(NS, LG_PROP_DUMPSTER, 31, 11, 0);
    prop(SS, LG_PROP_DUMPSTER, 28, 36, 2);
    prop(NLANE, LG_PROP_BARREL, 24, 7, 0); prop(SLANE, LG_PROP_BARREL, 35, 40, 0);
    block(WFY[0], 17, 22, 1, 4, 110);        // front hedges
    block(WFY[1], 42, 22, 1, 4, 110);

    if (!lgBuildNav(&map, error, sizeof error)) { puts(error); exit(1); }
    for (E = 0; E < 2; E++) {
        int *s = side[E];
        startAt(s[S_LIV], 11, 16, 90); startAt(s[S_YARD], 8, 33, 90);
        startAt(s[S_CARPORT], 6, 10, 90); startAt(s[S_BEDA], 12, 15, 90);
        startAt(s[S_DEN], 11, 24, 90); startAt(WFY[E], 15, 34, 90);
        guardAt(s[S_KIT], 6, 14, 90); guardAt(s[S_BEDB], 12, 24, 90);
        guardAt(s[S_YARD], 11, 38, 0); guardAt(s[S_HALL], 6, 29, 90);
        guardAt(s[S_LAND], 6, 14, 180);
    }
    E = 0;
    guards(ST, 24, 22, 90); guards(ST, 35, 25, 270);
    guards(NLANE, 30, 7, 90); guards(SLANE, 29, 40, 270);
}

int main(int argc, char **argv)
{
    map.gw = GW; map.gd = GD; map.originx = -3000; map.originz = -2400;
    map.theme = (LgTheme){ LG_LAYOUT_TRAIL, LG_AESTH_ATOMIC };
    buildAtomic();
    if (argc > 1 && !strcmp(argv[1], "--plan")) {
        printf("origin %d %d %d %d\n", map.originx, map.originz, map.gw, map.gd);
        for (int i = 0; i < map.numareas; i++) {
            const LgArea *a = &map.areas[i];
            printf("room %d %d %d %d %d %d %d %d %d %d\n", i, a->x, a->z, a->w, a->d, a->layer, a->glassDeckY, a->ramp, a->floor, a->open);
        }
        for (int i = 0; i < map.numportals; i++) {
            const LgPortal *p = &map.portals[i];
            printf("portal %d %d %d %d %d %d %d %d %d\n", p->a, p->b, p->x0, p->z0, p->x1, p->z1, p->drop, p->door, p->norail);
        }
        for (int i = 0; i < map.numobst; i++) {
            const LgObstacle *p = &map.obst[i];
            if (p->rail) printf("rail %d %d %d %d %d\n", p->area, p->x, p->z, p->halfx, p->halfz);
            else printf("block %d %d %d %d %d %d %d\n", p->area, p->x, p->z, p->halfx, p->halfz, p->height, p->crate ? p->model : -1);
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
        char path[80]; snprintf(path, sizeof path, paths[i], "atomic");
        FILE *o = fopen(path, "wb");
        if (!o || fwrite(b[i].data, 1, b[i].size, o) != b[i].size || fclose(o)) return 1;
    }
    printf("atomic: %d areas, %d portals, %d pads, %d obstacles\n", map.numareas, map.numportals, map.numpads, map.numobst);
    modLevelGenFilesFree(&f);
    return 0;
}
