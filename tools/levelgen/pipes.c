// Original Pipes candidates. Shared helpers serialize explicitly authored rooms.
#define main gridAuthorMain
#include "ravine2.c"
#undef main

static void pipeRun(int a, int b, int x, int z, int w, int d, int across)
{
    int id=room(x,z,w,d,400,780,1,LG_ROOM_STORAGE);
    map.areas[id].special=LG_SPECIAL_PIPE;
    map.areas[id].theme=4;
    int from=across?z:x, to=from+(across?d:w);
    opening(a,id,from,to,0);
    opening(id,b,from,to,0);
}

// Parallel pump rooms joined by a walkable pressure main and a lower tunnel.
static void pipes2(void)
{
    int left[2],right[2];
    for(int l=0;l<2;l++){
        left[l]=deck(5,8,9,20,l,LG_ROOM_OFFICE);
        right[l]=deck(28,8,9,20,l,LG_ROOM_LAB);
        pillar(left[l],7,19);pillar(right[l],34,14);
        starts(left[l],10,12,90);starts(right[l],31,24,270);
    }
    int hall=deck(14,17,14,4,0,LG_ROOM_HALL);
    opening(left[0],hall,17,21,0);opening(hall,right[0],17,21,0);
    pipeRun(left[1],right[1],14,17,14,4,1);
    int bypass=deck(14,8,14,4,1,LG_ROOM_HALL);
    opening(left[1],bypass,8,12,0);opening(bypass,right[1],8,12,0);
    int ramp=incline(14,24,14,4,LG_RAMP_XP);
    opening(left[0],ramp,24,28,0);opening(ramp,right[1],24,28,0);
    lift(room(37,19,4,4,0,780,0,LG_ROOM_HALL),right[0],right[1],0,19,23);
}

// Three chambers around a dogleg tunnel. Two ramps create a full vertical circuit.
static void pipes3(void)
{
    int north[2],east[2],south[2];
    for(int l=0;l<2;l++){
        north[l]=deck(6,5,12,10,l,LG_ROOM_OFFICE);
        east[l]=deck(29,5,10,27,l,LG_ROOM_STORAGE);
        south[l]=deck(6,27,12,10,l,LG_ROOM_LAB);
        pillar(north[l],9,8);pillar(east[l],35,18);pillar(south[l],14,32);
        starts(north[l],14,10,90);starts(south[l],9,34,180);
    }
    int top=deck(18,7,11,4,0,LG_ROOM_HALL);
    opening(north[0],top,7,11,0);opening(top,east[0],7,11,0);
    int bottom=deck(18,28,11,4,0,LG_ROOM_HALL);
    opening(south[0],bottom,28,32,0);opening(bottom,east[0],28,32,0);
    pipeRun(north[1],east[1],18,7,11,4,1);
    pipeRun(south[1],east[1],18,28,11,4,1);
    int climb=incline(6,15,4,12,LG_RAMP_ZP);
    opening(north[0],climb,6,10,0);opening(climb,south[1],6,10,0);
    int back=incline(14,15,4,12,LG_RAMP_ZN);
    opening(north[1],back,14,18,0);opening(back,south[0],14,18,0);
    lift(room(39,19,4,4,0,780,0,LG_ROOM_HALL),east[0],east[1],0,19,23);
}

// A compact hub with two pipe bridges and a sheltered outer maintenance loop.
static void pipes4(void)
{
    int north[2],south[2];
    for(int l=0;l<2;l++){
        north[l]=deck(8,6,26,9,l,LG_ROOM_LAB);
        south[l]=deck(8,29,26,9,l,LG_ROOM_OFFICE);
        int side=deck(30,15,4,14,l,LG_ROOM_HALL);
        opening(north[l],side,30,34,0);opening(side,south[l],30,34,0);
        pillar(north[l],18,10);pillar(south[l],24,33);
        starts(north[l],12,11,0);starts(south[l],26,34,180);
    }
    int hub=deck(8,15,22,14,0,LG_ROOM_HALL);
    opening(north[0],hub,10,14,0);opening(hub,south[0],22,26,0);
    pillar(hub,17,19);pillar(hub,21,24);
    pipeRun(north[1],south[1],10,15,4,14,0);
    pipeRun(north[1],south[1],23,15,4,14,0);
    int foot=deck(4,10,4,5,0,LG_ROOM_HALL);
    int head=deck(4,29,4,5,1,LG_ROOM_HALL);
    int ramp=incline(4,15,4,14,LG_RAMP_ZP);
    opening(foot,north[0],11,14,0);opening(foot,ramp,4,8,0);
    opening(ramp,head,4,8,0);opening(head,south[1],30,33,0);
    lift(room(18,38,4,4,0,780,0,LG_ROOM_HALL),south[0],south[1],2,18,22);
}

int main(int argc,char **argv)
{
    if(argc<2)return 1;
    const char *key=argv[1];
    map.gw=46;map.gd=48;map.originx=-2300;map.originz=-2400;
    map.theme=(LgTheme){LG_LAYOUT_MALL,LG_AESTH_PIPES2};
    if(!strcmp(key,"pipes2"))pipes2();
    else if(!strcmp(key,"pipes3"))pipes3();
    else if(!strcmp(key,"pipes4"))pipes4();
    else return 1;
    if(!lgBuildNav(&map,error,sizeof error)){puts(error);return 1;}
    if(argc>2){
        for(int i=0;i<map.numareas;i++){
            LgArea *a=&map.areas[i];
            printf("room %d %d %d %d %d %d %d %d\n",i,a->x,a->z,a->w,a->d,a->layer,a->special==LG_SPECIAL_PIPE,a->ramp);
        }
        for(int i=0;i<map.numportals;i++){
            LgPortal *p=&map.portals[i];
            printf("portal %d %d %d %d %d %d %d %d\n",p->a,p->b,p->x0,p->z0,p->x1,p->z1,p->drop,p->door);
        }
        for(int i=0;i<map.numobst;i++)printf("pillar %d %d %d\n",map.obst[i].area,map.obst[i].cx,map.obst[i].cz);
        printf("lift %d\n",map.lifts[0].area);return 0;
    }
    LgFiles f;LgBoxParams material;modLevelGenBoxDefaults(&material);
    if(!modLevelGenLayoutFiles(&map,&material,&f,error,sizeof error)||!modLevelGenLayoutCheck(&map,&f,error,sizeof error)){puts(error);return 1;}
    LgBuf b[]={f.bg,f.tiles,f.pads,f.setup};
    const char *paths[]={"bgdata/bg_%s.seg","bgdata/bg_%s_tilesZ","bgdata/bg_%s_padsZ","Ump_setup%sZ"};
    for(int i=0;i<4;i++){char path[80];snprintf(path,sizeof path,paths[i],key);FILE *o=fopen(path,"wb");if(!o||fwrite(b[i].data,1,b[i].size,o)!=b[i].size||fclose(o))return 1;}
    printf("%s: %d rooms, %d portals, %d pads\n",key,map.numareas,map.numportals,map.numpads);
    modLevelGenFilesFree(&f);return 0;
}
