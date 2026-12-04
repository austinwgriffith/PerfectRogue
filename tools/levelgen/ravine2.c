// Offline authoring source for the Grid arenas. Coordinates are in 100-unit cells.
// Reuses native room, navigation and asset writers. All geometry is specified below.
#include "../../src/game/modlevelgen.c"
#include "game/modlevelgenfile.h"

static LgLayout map;
static char error[256];

static int room(int x, int z, int w, int d, int floor, int ceiling, int layer, int type)
{
    int id = map.numareas++;
    LgRect rect = {x,z,w,d};
    LgArea *a = &map.areas[id];
    lgSetRoomArea(a, &rect, type, id, 0, ceiling);
    a->floor = a->floorlo = floor;
    a->layer = layer;
    for (int row=z; row<z+d; row++) for (int col=x; col<x+w; col++) {
        if (LG_CELLS(&map,layer)[row][col]) abort();
        LG_CELLS(&map,layer)[row][col] = id+1;
    }
    map.numrooms++;
    return id;
}

// Connect two explicitly selected neighbours over [from,to) along their common edge.
static LgPortal *opening(int a, int b, int from, int to, int ledge)
{
    LgArea *left=&map.areas[a], *right=&map.areas[b];
    int alongz = left->x+left->w == right->x;
    int line = alongz ? right->x : right->z;
    if (!alongz && left->z+left->d != right->z) abort();
    if (!lgStPortal2(&map,alongz,line,from,to,a,b,ledge,1,error,sizeof error)) abort();
    if (!left->layer && !right->layer) {
        for (int i=from;i<to;i++) {
            if (alongz) map.open[i][line-1] |= LG_OPEN_XP;
            else map.open[line-1][i] |= LG_OPEN_ZP;
        }
    }
    return &map.portals[map.numportals-1];
}

static void pillar(int id, int cx, int cz)
{
    LgObstacle *p=&map.obst[map.numobst++];
    p->area=id; p->cx=cx; p->cz=cz;
    p->x=lgWorldX(&map,cx)+50; p->z=lgWorldZ(&map,cz)+50;
    p->halfx=p->halfz=54;
}

static void buildGrid2(void)
{
    map.gw=42; map.gd=48; map.originx=-2100; map.originz=-2400;
    map.theme=(LgTheme){LG_LAYOUT_MALL,LG_AESTH_GRID2};
    // North security concourse, south machine hall, and the spine between them.
    // Each concourse is split at column lines so sightlines and openings differ.
    int north[2][3], south[2][3], spine[2];
    int x[]={7,15,25}, width[]={8,10,8};
    for (int level=0;level<2;level++) {
        int y=400*level, ceiling=y+380;
        for (int col=0;col<3;col++) {
            north[level][col]=room(x[col],5,width[col],12,y,ceiling,level,LG_ROOM_OFFICE);
            south[level][col]=room(x[col],27,width[col],13,y,ceiling,level,LG_ROOM_STORAGE);
        }
        spine[level]=room(15,17,10,10,y,ceiling,level,LG_ROOM_LAB);
        opening(north[level][0],north[level][1],7,12,0);
        opening(north[level][1],north[level][2],11,15,0);
        opening(south[level][0],south[level][1],32,37,0);
        opening(south[level][1],south[level][2],29,33,0);
        opening(north[level][1],spine[level],16,20,0);
        opening(spine[level],south[level][1],20,24,0);
        for(int col=0;col<3;col++) {
            pillar(north[level][col],x[col]+2,8);
            pillar(south[level][col],x[col]+width[col]-3,35);
        }
        pillar(spine[level],17,23); pillar(spine[level],22,19);
    }
    // Two full-height inspection bays. Their upper crossings are actual pane props.
    for (int col=0;col<3;col+=2) {
        int bay=room(x[col],17,width[col],10,0,780,0,LG_ROOM_LAB);
        map.areas[bay].glassDeckY=400;
        for(int l=0;l<2;l++) {
            opening(north[l][col],bay,x[col]+2,x[col]+6,l);
            opening(bay,south[l][col],x[col]+2,x[col]+6,l);
        }
    }
    // West stairwell uses a continuous incline with landings at both ends.
    int foot=room(3,12,4,5,0,380,0,LG_ROOM_HALL);
    int ramp=room(3,17,4,10,0,780,0,LG_ROOM_HALL);
    map.areas[ramp].floor=400; map.areas[ramp].ramp=LG_RAMP_ZP;
    int head=room(3,27,4,5,400,780,1,LG_ROOM_HALL);
    opening(foot,north[0][0],13,16,0); opening(foot,ramp,3,7,0);
    opening(ramp,head,3,7,0); opening(head,south[1][0],28,31,0);
    // East passenger lift. The same doors call the car and select the opposite stop.
    int shaft=room(33,8,4,4,0,780,0,LG_ROOM_HALL);
    map.numlifts=1;
    map.lifts[0]=(LgLift){.area=shaft,.side=0,.nstops=2,.stop={0,400}};
    for(int l=0;l<2;l++)
        opening(north[l][2],shaft,8,12,l)->door=LG_DOOR_LIFT+l;
    if (!lgBuildNav(&map,error,sizeof error)) {puts(error);exit(1);}
    for(int l=0;l<2;l++) for(int c=0;c<3;c++) {
        lgAddPad(&map,LG_PAD_START,lgWorldX(&map,x[c]+5),lgWorldZ(&map,14),180,north[l][c]);
        lgAddPad(&map,LG_PAD_GUARD,lgWorldX(&map,x[c]+3),lgWorldZ(&map,30),0,south[l][c]);
    }
}

static int deck(int x, int z, int w, int d, int level, int type)
{
    return room(x, z, w, d, 400 * level, 380 + 400 * level, level, type);
}

static int glassBay(int x, int z, int w, int d)
{
    int id = room(x, z, w, d, 0, 780, 0, LG_ROOM_LAB);
    map.areas[id].glassDeckY = 400;
    return id;
}

static void lift(int shaft, int lower, int upper, int side, int from, int to)
{
    int lobby[] = {lower, upper};
    map.lifts[map.numlifts++] = (LgLift){.area=shaft, .side=side, .nstops=2, .stop={0,400}};
    for (int level = 0; level < 2; level++) {
        LgPortal *p = side == 0 || side == 2
            ? opening(lobby[level], shaft, from, to, level)
            : opening(shaft, lobby[level], from, to, level);
        p->door = LG_DOOR_LIFT + level;
    }
}

static int incline(int x, int z, int w, int d, int direction)
{
    int id = room(x, z, w, d, 0, 780, 0, LG_ROOM_HALL);
    map.areas[id].floor = 400;
    map.areas[id].ramp = direction;
    return id;
}

static void starts(int id, int x, int z, int facing)
{
    lgAddPad(&map, LG_PAD_START, lgWorldX(&map,x)+50, lgWorldZ(&map,z)+50, facing, id);
}

// A ring around a maintenance atrium, with a glass crossing through its center.
static void buildGrid3(void)
{
    int atrium = glassBay(15, 14, 12, 15);
    int north[2], south[2];
    for (int l = 0; l < 2; l++) {
        north[l] = deck(7, 6, 28, 8, l, LG_ROOM_OFFICE);
        south[l] = deck(7, 29, 28, 9, l, LG_ROOM_STORAGE);
        int west = deck(7, 14, 8, 15, l, LG_ROOM_HALL);
        int east = deck(27, 14, 8, 15, l, LG_ROOM_HALL);
        opening(north[l], west, 8, 13, 0);
        opening(north[l], east, 29, 34, 0);
        opening(west, south[l], 9, 14, 0);
        opening(east, south[l], 28, 33, 0);
        opening(north[l], atrium, 18, 24, l);
        opening(atrium, south[l], 18, 24, l);
        pillar(north[l], 14, 10);
        pillar(north[l], 28, 10);
        pillar(south[l], 14, 33);
        pillar(south[l], 28, 33);
        pillar(west, 9, 20);
        pillar(east, 32, 23);
        starts(north[l], 11, 8, 0);
        starts(south[l], 29, 35, 180);
    }
    int ramp = incline(12, 2, 18, 4, LG_RAMP_XP);
    int foot = deck(7, 2, 5, 4, 0, LG_ROOM_HALL);
    int head = deck(30, 2, 5, 4, 1, LG_ROOM_HALL);
    opening(foot, ramp, 2, 6, 0);
    opening(ramp, head, 2, 6, 0);
    opening(foot, north[0], 8, 11, 0);
    opening(head, north[1], 31, 34, 0);
    lift(room(19,38,4,4,0,780,0,LG_ROOM_HALL), south[0], south[1], 2, 19, 23);
}

// A switchback: offset openings connect three wings, with a dark side route.
static void buildGrid4(void)
{
    int bay = glassBay(17, 18, 9, 9);
    int north[2], south[2];
    for (int l = 0; l < 2; l++) {
        north[l] = deck(6, 7, 20, 11, l, LG_ROOM_OFFICE);
        south[l] = deck(17, 27, 20, 12, l, LG_ROOM_STORAGE);
        int west = deck(6, 18, 11, 14, l, LG_ROOM_HALL);
        int east = deck(26, 13, 11, 14, l, LG_ROOM_LAB);
        int link = deck(10, 32, 7, 6, l, LG_ROOM_OFFICE);
        opening(north[l], west, 7, 12, 0);
        opening(north[l], east, 14, 17, 0);
        opening(north[l], bay, 20, 24, l);
        opening(bay, south[l], 19, 23, l);
        opening(east, south[l], 30, 35, 0);
        opening(west, link, 11, 16, 0);
        opening(link, south[l], 34, 37, 0);
        pillar(north[l], 13, 12);
        pillar(north[l], 21, 15);
        pillar(east, 33, 20);
        pillar(west, 10, 25);
        pillar(south[l], 23, 32);
        pillar(south[l], 32, 35);
        starts(west, 9, 22, 0);
        starts(east, 33, 24, 180);
    }
    int ramp = incline(33, 39, 4, 10, LG_RAMP_ZP);
    int head = deck(29, 49, 8, 4, 1, LG_ROOM_HALL);
    int returnHall = deck(25, 39, 4, 14, 1, LG_ROOM_HALL);
    opening(south[0], ramp, 33, 37, 0);
    opening(ramp, head, 33, 37, 0);
    opening(returnHall, head, 49, 53, 0);
    opening(south[1], returnHall, 25, 29, 0);
    lift(room(2,9,4,4,0,780,0,LG_ROOM_HALL), north[0], north[1], 1, 9, 13);
}

// Two glass galleries link a north balcony and a south control room.
static void buildGrid5(void)
{
    int westGlass = glassBay(8, 16, 6, 12);
    int eastGlass = glassBay(27, 16, 8, 12);
    int north[2], south[2];
    for (int l = 0; l < 2; l++) {
        north[l] = deck(8, 7, 27, 9, l, LG_ROOM_OFFICE);
        south[l] = deck(8, 28, 27, 9, l, LG_ROOM_STORAGE);
        opening(north[l], westGlass, 9, 13, l);
        opening(north[l], eastGlass, 29, 33, l);
        opening(westGlass, south[l], 9, 13, l);
        opening(eastGlass, south[l], 29, 33, l);
        pillar(north[l], 15, 10);
        pillar(north[l], 23, 12);
        pillar(south[l], 15, 32);
        pillar(south[l], 25, 34);
        starts(north[l], 25, 9, 0);
        starts(south[l], 12, 34, 180);
    }
    // Turning solid route under the galleries, with an upper bypass to the east.
    int lower = deck(14, 16, 13, 12, 0, LG_ROOM_LAB);
    opening(north[0], lower, 16, 20, 0);
    opening(lower, south[0], 22, 26, 0);
    pillar(lower, 20, 23);
    int upper = deck(35, 12, 5, 21, 1, LG_ROOM_HALL);
    opening(north[1], upper, 12, 16, 0);
    opening(south[1], upper, 28, 32, 0);
    int ramp = incline(3, 16, 5, 12, LG_RAMP_ZN);
    int foot = deck(3, 28, 5, 5, 0, LG_ROOM_HALL);
    int head = deck(3, 11, 5, 5, 1, LG_ROOM_HALL);
    opening(ramp, foot, 3, 8, 0);
    opening(head, ramp, 3, 8, 0);
    opening(foot, south[0], 29, 32, 0);
    opening(head, north[1], 12, 15, 0);
    lift(room(19,3,4,4,0,780,0,LG_ROOM_HALL), north[0], north[1], 3, 19, 23);
}

// Grid 6 (2026-12-02): built back from the original Grid (bg_mp15) rather
// than away from it. The original is two double-height halls lined with
// pillars, galleries at 400 looking down into the north one, side blocks
// with a lift and a ramp. Grid 6 keeps that and closes the loops the
// original leaves open:
//   - the North Hall (18 x 12) and the South Hall (18 x 18), floor to 780,
//     two rows of pillars each;
//   - a two-storey ring round both: north and south bands, west and east
//     wings, each storey its own loop, the galleries' inner edges open
//     (railed, with a drop-down gap) onto the halls;
//   - the Bridge: the upper storey of the band between the halls, railed on
//     both sides, looking down into both; under it the ground crossing;
//   - ways up at all four corners: stairs on the west and east sides (the
//     writer draws the inclines as steps), lifts in the north-west and
//     north-east corners.
// Ground doorways into the halls are narrower than the galleries' openings
// above, so the upper storey sees down more than the floor sees out.

static void rail(int area, int alongx, int line, int from, int to, int highside)
{
    // a railing on `area`'s side of the cell line `line` (alongx: z = line),
    // over cells [from, to), in pieces of up to four cells
    for (int at = from; at < to; ) {
        int len = to - at > 4 ? 4 : to - at;
        LgObstacle *o = &map.obst[map.numobst++];
        memset(o, 0, sizeof *o);
        o->area = area;
        o->rail = 1;
        o->height = LG_RAIL_HEIGHT;
        if (alongx) {
            o->x = lgWorldX(&map, at) + len * 50;
            o->z = lgWorldZ(&map, line) + (highside ? 25 : -25);
            o->halfx = len * 50 - 8; o->halfz = 10;
        } else {
            o->x = lgWorldX(&map, line) + (highside ? 25 : -25);
            o->z = lgWorldZ(&map, at) + len * 50;
            o->halfx = 10; o->halfz = len * 50 - 8;
        }
        o->cx = (o->x - map.originx) / LG_CELL;
        o->cz = (o->z - map.originz) / LG_CELL;
        at += len;
    }
}

static void guards(int id, int x, int z, int facing)
{
    lgAddPad(&map, LG_PAD_GUARD, lgWorldX(&map,x)+50, lgWorldZ(&map,z)+50, facing, id);
}

// Grid 6, second go (2026-12-02: "you cant shoot over the railing, and the map
// aesthetically looks bad. Also there are too many open areas."). Closer to the
// original Grid's scale: three-cell corridors, rooms of five or so, two-cell
// doorways, and the two double-height halls looked into through short railed
// balconies rather than galleries open along their whole length.
static int corridor(int id)
{
    // passages get the corridor dressing (bevels, door frames, kick strips)
    map.areas[id].kind = LG_AREA_CORRIDOR;
    map.areas[id].theme = 3;
    return id;
}

static int themed(int id, int theme)
{
    map.areas[id].theme = theme;
    return id;
}

static void buildGrid6(void)
{
    int nhall = themed(room(16, 7, 14, 10, 0, 780, 0, LG_ROOM_HALL), 1);   // North Hall 14 x 10
    int shall = themed(room(18, 21, 10, 20, 0, 780, 0, LG_ROOM_HALL), 1);  // South Hall 10 x 20
    int N[2], S[2], NW[2], NE[2], W[2], E[2], WC[2], EC[2], WJ[2], X[2], EJ[2], WF[2][3], EF[2][3];
    static const int fz[4] = { 21, 29, 35, 41 };   // the flank rooms' z bounds

    for (int l = 0; l < 2; l++) {
        N[l]  = corridor(deck(13, 4, 20, 3, l, LG_ROOM_OFFICE));
        S[l]  = corridor(deck(13, 41, 20, 3, l, LG_ROOM_OFFICE));
        WC[l] = corridor(deck(13, 7, 3, 10, l, LG_ROOM_OFFICE));
        EC[l] = corridor(deck(30, 7, 3, 10, l, LG_ROOM_OFFICE));
        NW[l] = themed(deck(8, 4, 5, 8, l, LG_ROOM_LAB), 0);
        NE[l] = themed(deck(33, 4, 5, 8, l, LG_ROOM_LAB), 0);
        W[l]  = themed(deck(8, 12, 5, 9, l, LG_ROOM_OFFICE), 0);
        E[l]  = themed(deck(33, 12, 5, 9, l, LG_ROOM_OFFICE), 0);
        WJ[l] = themed(deck(13, 17, 6, 4, l, LG_ROOM_OFFICE), 3);
        X[l]  = themed(deck(19, 17, 8, 4, l, LG_ROOM_LAB), 3);
        EJ[l] = themed(deck(27, 17, 6, 4, l, LG_ROOM_OFFICE), 3);
        for (int k = 0; k < 3; k++) {
            int t = k == 1 ? 4 : 0;   // the middle flank rooms are stores
            WF[l][k] = themed(deck(13, fz[k], 5, fz[k + 1] - fz[k], l, LG_ROOM_STORAGE), t);
            EF[l][k] = themed(deck(28, fz[k], 5, fz[k + 1] - fz[k], l, LG_ROOM_STORAGE), t);
        }

        // each storey's ring of passages and rooms; doorways two or three cells
        opening(NW[l], N[l], 5, 7, 0);       opening(N[l], NE[l], 5, 7, 0);
        opening(N[l], WC[l], 13, 16, 0);     opening(N[l], EC[l], 30, 33, 0);
        opening(NW[l], W[l], 9, 12, 0);      opening(NE[l], E[l], 34, 37, 0);
        opening(W[l], WC[l], 13, 15, 0);     opening(EC[l], E[l], 13, 15, 0);
        opening(WC[l], WJ[l], 13, 16, 0);    opening(EC[l], EJ[l], 30, 33, 0);
        opening(W[l], WJ[l], 18, 20, 0);     opening(EJ[l], E[l], 18, 20, 0);
        opening(WJ[l], X[l], 18, 21, 0);     opening(X[l], EJ[l], 18, 21, 0);
        opening(WJ[l], WF[l][0], 14, 17, 0); opening(EJ[l], EF[l][0], 29, 32, 0);
        for (int k = 0; k < 2; k++) {
            opening(WF[l][k], WF[l][k + 1], 14, 17, 0);
            opening(EF[l][k], EF[l][k + 1], 29, 32, 0);
        }
        opening(WF[l][2], S[l], 14, 17, 0);  opening(EF[l][2], S[l], 29, 32, 0);
    }

    // ground: doorways into the halls
    opening(WC[0], nhall, 8, 10, 0);  opening(WC[0], nhall, 13, 15, 0);
    opening(nhall, EC[0], 8, 10, 0);  opening(nhall, EC[0], 13, 15, 0);
    opening(N[0], nhall, 18, 20, 0);  opening(N[0], nhall, 26, 28, 0);
    opening(nhall, X[0], 21, 25, 0);  opening(X[0], shall, 21, 25, 0);
    opening(WF[0][0], shall, 24, 27, 0); opening(WF[0][1], shall, 31, 33, 0); opening(WF[0][2], shall, 37, 39, 0);
    opening(shall, EF[0][0], 24, 27, 0); opening(shall, EF[0][1], 31, 33, 0); opening(shall, EF[0][2], 37, 39, 0);
    opening(shall, S[0], 21, 25, 0);

    // upper storey: short railed balconies over the halls (railings are wall-only
    // tiles now, not glass panes: shots and sight go over them), a few with a
    // two-cell gap to drop down through
    opening(N[1], nhall, 18, 22, 1);   rail(N[1], 1, 7, 18, 22, 0);
    opening(N[1], nhall, 24, 28, 1);   rail(N[1], 1, 7, 24, 28, 0);
    opening(WC[1], nhall, 9, 15, 1);   rail(WC[1], 0, 16, 9, 11, 0); rail(WC[1], 0, 16, 13, 15, 0);
    opening(nhall, EC[1], 9, 15, 1);   rail(EC[1], 0, 30, 9, 11, 1); rail(EC[1], 0, 30, 13, 15, 1);
    opening(nhall, X[1], 20, 26, 1);   rail(X[1], 1, 17, 20, 26, 1);     // the Bridge
    opening(X[1], shall, 20, 26, 1);   rail(X[1], 1, 21, 20, 22, 0); rail(X[1], 1, 21, 24, 26, 0);
    opening(WF[1][0], shall, 23, 27, 1); rail(WF[1][0], 0, 18, 23, 27, 0);
    opening(WF[1][2], shall, 36, 39, 1); rail(WF[1][2], 0, 18, 36, 39, 0);
    opening(shall, EF[1][0], 23, 27, 1); rail(EF[1][0], 0, 28, 23, 27, 1);
    opening(shall, EF[1][2], 36, 39, 1); rail(EF[1][2], 0, 28, 36, 39, 1);
    opening(shall, S[1], 20, 26, 1);   rail(S[1], 1, 41, 20, 26, 1);

    // pillars: cover down both halls, and one in each side room
    for (int z = 10; z <= 14; z += 4) { pillar(nhall, 19, z); pillar(nhall, 26, z); }
    for (int z = 24; z <= 36; z += 4) { pillar(shall, 20, z); pillar(shall, 25, z); }
    for (int l = 0; l < 2; l++) {
        pillar(W[l], 10, 16); pillar(E[l], 35, 16);
        pillar(WF[l][1], 15, 32); pillar(EF[l][1], 30, 32);
    }

    // ways up: stairs down the outer sides south of the side rooms (the foot
    // south, the head north), lifts off the north-west and north-east rooms
    int wfoot = themed(deck(9, 37, 4, 4, 0, LG_ROOM_HALL), 2), wstair = themed(incline(9, 25, 4, 12, LG_RAMP_ZN), 2), whead = themed(deck(9, 21, 4, 4, 1, LG_ROOM_HALL), 2);
    opening(wstair, wfoot, 9, 13, 0);  opening(whead, wstair, 9, 13, 0);
    opening(wfoot, WF[0][2], 37, 41, 0); opening(whead, WF[1][0], 21, 25, 0); opening(W[1], whead, 9, 12, 0);
    int efoot = themed(deck(33, 37, 4, 4, 0, LG_ROOM_HALL), 2), estair = themed(incline(33, 25, 4, 12, LG_RAMP_ZN), 2), ehead = themed(deck(33, 21, 4, 4, 1, LG_ROOM_HALL), 2);
    opening(estair, efoot, 33, 37, 0); opening(ehead, estair, 33, 37, 0);
    opening(EF[0][2], efoot, 37, 41, 0); opening(EF[1][0], ehead, 21, 25, 0); opening(E[1], ehead, 34, 37, 0);
    lift(themed(room(4, 6, 4, 4, 0, 780, 0, LG_ROOM_HALL), 2), NW[0], NW[1], 1, 6, 10);
    lift(themed(room(38, 6, 4, 4, 0, 780, 0, LG_ROOM_HALL), 2), NE[0], NE[1], 0, 6, 10);

    if (!lgBuildNav(&map, error, sizeof error)) { puts(error); exit(1); }
    for (int l = 0; l < 2; l++) {
        starts(N[l], 14, 5, 90);  starts(N[l], 31, 5, 270);
        starts(S[l], 14, 42, 90); starts(S[l], 31, 42, 270);
        starts(W[l], 11, 14, 90); starts(E[l], 34, 14, 270);
        guards(NW[l], 10, 8, 90); guards(NE[l], 35, 8, 270);
        guards(WF[l][1], 14, 30, 90); guards(EF[l][1], 31, 30, 270);
        guards(X[l], 21, 19, 180); guards(X[l], 24, 18, 0);
    }
    guards(nhall, 22, 9, 180); guards(nhall, 23, 15, 0);
    guards(shall, 22, 26, 180); guards(shall, 23, 38, 0);
}

int main(int argc, char **argv)
{
    LgFiles f;
    LgBoxParams materials;
    const char *key = argc >= 2 ? argv[1] : "ravine2";
    if (!strcmp(key,"ravine2")) {
        buildGrid2();
    } else {
        map.gw=46; map.gd=56; map.originx=-2300; map.originz=-2800;
        map.theme=(LgTheme){LG_LAYOUT_MALL,LG_AESTH_GRID2};
        if (!strcmp(key,"grid3")) buildGrid3();
        else if (!strcmp(key,"grid4")) buildGrid4();
        else if (!strcmp(key,"grid5")) buildGrid5();
        else if (!strcmp(key,"grid6")) buildGrid6();   /* (builds its own nav, then its pads) */
        else return 1;
        if (strcmp(key,"grid6") && !lgBuildNav(&map,error,sizeof error)) {puts(error);return 1;}
    }
    if (argc == 3 && !strcmp(argv[2], "--plan")) {
        for (int i = 0; i < map.numareas; i++) {
            const LgArea *a = &map.areas[i];
            printf("room %d %d %d %d %d %d %d %d\n", i, a->x, a->z, a->w, a->d,
                a->layer, a->glassDeckY, a->ramp);
        }
        for (int i = 0; i < map.numportals; i++) {
            const LgPortal *p = &map.portals[i];
            printf("portal %d %d %d %d %d %d %d %d\n", p->a, p->b, p->x0, p->z0,
                p->x1, p->z1, p->drop, p->door);
        }
        for (int i = 0; i < map.numobst; i++) {
            const LgObstacle *p = &map.obst[i];
            if (p->rail) printf("rail %d %d %d %d %d\n", p->area, p->x, p->z, p->halfx, p->halfz);
            else printf("pillar %d %d %d\n", p->area, p->cx, p->cz);
        }
        printf("lift %d\n", map.lifts[0].area);
        return 0;
    }
    modLevelGenBoxDefaults(&materials);
    if(!modLevelGenLayoutFiles(&map,&materials,&f,error,sizeof error)
        || !modLevelGenLayoutCheck(&map,&f,error,sizeof error)) {puts(error);return 1;}
    LgBuf files[]={f.bg,f.tiles,f.pads,f.setup};
    const char *paths[]={"bgdata/bg_%s.seg","bgdata/bg_%s_tilesZ","bgdata/bg_%s_padsZ","Ump_setup%sZ"};
    for(int i=0;i<4;i++) {
        char path[64];
        snprintf(path,sizeof path,paths[i],key);
        FILE *out=fopen(path,"wb");
        if(!out || fwrite(files[i].data,1,files[i].size,out)!=files[i].size || fclose(out))return 1;
    }
    printf("%d rooms, %d connections, %d pads, %d pillars\n",map.numareas,map.numportals,map.numpads,map.numobst);
    modLevelGenFilesFree(&f);
}
