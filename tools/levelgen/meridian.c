// Meridian Tower: a fixed corporate headquarters, authored in metres (100 game units).
#define main gridAuthorMain
#include "ravine2.c"
#undef main

static const char *labels[32];
static int zone(const char *name,int x,int z,int w,int d,int level,int material)
{
    int id=deck(x,z,w,d,level,LG_ROOM_OFFICE);
    map.areas[id].theme=material; labels[id]=name; return id;
}
static void furnish(int area,int model,int x,int z,int turn)
{
    if(!lgTryProp(&map,area,model,lgWorldX(&map,x)+50,lgWorldZ(&map,z)+50,turn,10,0,15)) {
        fprintf(stderr,"Furniture does not fit: room %d model %d at %d,%d\n",area,model,x,z);exit(1);
    }
}
static void cityWindow(int inside,int z,int depth)
{
    int city=room(15,z,8,depth,-1200,2200,1,LG_ROOM_HALL);
    labels[city]="City backdrop";map.areas[city].theme=8;
    map.areas[city].open=1;map.areas[city].special=LG_SPECIAL_PIT;
    int pane=room(23,z+2,1,depth-4,470,740,1,LG_ROOM_HALL);
    labels[pane]="Facade glazing";map.areas[pane].theme=4;
    map.areas[pane].special=LG_SPECIAL_WINDOW;
    opening(city,pane,z+2,z+depth-2,1)->window=1;
    opening(pane,inside,z+2,z+depth-2,1)->window=1;
    pillar(city,17,z+2);map.obst[map.numobst-1].halfx=140;map.obst[map.numobst-1].halfz=180;map.obst[map.numobst-1].height=2050;
    pillar(city,20,z+depth-3);map.obst[map.numobst-1].halfx=120;map.obst[map.numobst-1].halfz=170;map.obst[map.numobst-1].height=1750;
}
int main(int argc,char **argv)
{
    map.gw=60;map.gd=112;map.originx=-3000;map.originz=-5600;
    map.theme=(LgTheme){LG_LAYOUT_MALL,LG_AESTH_MERIDIAN};
    int forecourt=zone("Entrance forecourt",18,3,18,9,0,0);
    map.areas[forecourt].open=1;map.areas[forecourt].ceil=800;
    int reception=zone("Reception",18,12,18,12,0,1);
    int corridor=zone("Staff corridor",18,24,6,10,0,2);
    int staff=zone("Open-plan offices",24,24,16,10,0,2);
    int accounts=zone("Accounts offices",24,34,16,10,0,2);
    int records=zone("Records loop",40,26,6,16,0,7);
    int stair=incline(24,44,6,12,LG_RAMP_ZP);
    labels[stair]="Stairwell";map.areas[stair].theme=3;
    int landing=zone("Executive landing",24,56,6,5,1,3);
    int executive=zone("Executive offices",24,61,16,13,1,4);
    int boardroom=zone("Boardroom offshoot",40,61,12,13,1,4);
    int garden=zone("Sky garden",24,74,20,14,1,5);
    map.areas[garden].open=1;map.areas[garden].ceil=1100;
    int vestibule=zone("Director's antechamber",24,88,20,4,1,1);
    int director=zone("Director's office",24,92,20,16,1,6);
    opening(forecourt,reception,25,29,0)->door=1;
    opening(reception,corridor,20,23,0);
    opening(corridor,staff,27,30,0)->door=1;
    opening(staff,accounts,29,32,0);
    opening(staff,records,28,31,0)->door=1;
    opening(accounts,records,37,40,0)->door=1;
    opening(accounts,stair,25,29,0);
    opening(stair,landing,25,29,0);
    opening(landing,executive,25,29,0)->door=1;
    opening(executive,boardroom,66,69,0)->door=1;
    opening(executive,garden,33,37,0)->door=1;
    opening(garden,vestibule,29,33,0)->door=1;
    opening(vestibule,director,35,39,0)->door=1;
    // Reserved authored pads: entrance 0, final target 1. Runtime preserves these.
    starts(forecourt,27,6,0);
    lgAddPad(&map,LG_PAD_OBJECTIVE,lgWorldX(&map,34)+50,lgWorldZ(&map,104)+50,180,director);
    // Pads 2..15 are hand-placed guards, clear of desks and door swings.
    const int guards[][3]={{reception,22,22},{reception,31,22},{staff,38,26},{staff,38,32},
        {accounts,38,42},{accounts,28,42},{records,41,34},{landing,27,59},
        {executive,37,68},{boardroom,50,72},{garden,35,86},{garden,29,76},
        {director,41,99},{director,26,101}};
    for(int i=0;i<14;i++)lgAddPad(&map,LG_PAD_GUARD,lgWorldX(&map,guards[i][1])+50,
        lgWorldZ(&map,guards[i][2])+50,180,guards[i][0]);
    map.startarea=forecourt;map.extractarea=forecourt;map.numobj=1;map.objareas[0]=director;
    map.areas[forecourt].flags=LG_AREAFLAG_START|LG_AREAFLAG_EXTRACT;
    map.areas[director].flags=LG_AREAFLAG_OBJECTIVE;
    furnish(reception,LG_PROP_DDDESK,26,19,0);
    furnish(reception,LG_PROP_DDDESK,29,19,0);
    furnish(reception,LG_PROP_REDSOFA,20,16,1);
    furnish(reception,LG_PROP_REDSOFA,33,16,3);
    furnish(reception,LG_PROP_PLANTRUBBER,20,21,0);
    furnish(reception,LG_PROP_PLANTRUBBER,33,21,0);
    for(int a=staff;a<=accounts;a++) {
        int z=map.areas[a].z;
        for(int x=26;x<=36;x+=5) {
            furnish(a,LG_PROP_DDDESK,x,z+3,0);
            furnish(a,LG_PROP_G5CHAIR,x,z+1,2);
            furnish(a,LG_PROP_DDDESK,x,z+7,2);
        }
    }
    for(int z=28;z<=39;z+=4)furnish(records,LG_PROP_CICABINET,44,z,3);
    furnish(executive,LG_PROP_DDDESK,27,65,0);
    furnish(executive,LG_PROP_ARMCHAIR,27,63,2);
    furnish(executive,LG_PROP_DDDESK,36,71,2);
    furnish(executive,LG_PROP_REDSOFA,27,71,1);
    furnish(executive,LG_PROP_PLANTRUBBER,37,63,0);
    furnish(boardroom,LG_PROP_CITABLE,46,66,0);
    furnish(boardroom,LG_PROP_CITABLE,46,69,0);
    for(int z=64;z<=71;z+=3) {
        furnish(boardroom,LG_PROP_G5CHAIR,43,z,1);
        furnish(boardroom,LG_PROP_G5CHAIR,49,z,3);
    }
    // Planted edges leave a generous central route; seating creates pause points.
    for(int z=76;z<=85;z+=3) {
        furnish(garden,LG_PROP_PLANTRUBBER,26,z,0);
        furnish(garden,LG_PROP_PLANTRUBBER,41,z,0);
    }
    furnish(garden,LG_PROP_PLANTSPIDER,32,79,0);
    furnish(garden,LG_PROP_PLANTSPIDER,37,84,0);
    furnish(garden,LG_PROP_REDSOFA,30,82,1);
    furnish(garden,LG_PROP_REDSOFA,38,78,3);
    furnish(director,LG_PROP_DDDESK,34,102,0);
    furnish(director,LG_PROP_ARMCHAIR,34,106,0);
    furnish(director,LG_PROP_REDSOFA,27,96,1);
    furnish(director,LG_PROP_REDSOFA,31,96,3);
    furnish(director,LG_PROP_CITABLE,29,96,0);
    furnish(director,LG_PROP_PLANTRUBBER,26,105,0);
    furnish(director,LG_PROP_PLANTRUBBER,41,105,0);
    cityWindow(executive,61,13);
    cityWindow(director,92,16);
    if(!lgBuildNav(&map,error,sizeof error)){puts(error);return 1;}
    if(argc>1) {
        for(int i=0;i<map.numareas;i++){LgArea *a=&map.areas[i];printf("%d,%d,%d,%d,%d,%d,%s\n",i,a->x,a->z,a->w,a->d,a->layer,labels[i]);}
        return 0;
    }
    LgFiles f;LgBoxParams material;modLevelGenBoxDefaults(&material);
    if(!modLevelGenLayoutFiles(&map,&material,&f,error,sizeof error)||!modLevelGenLayoutCheck(&map,&f,error,sizeof error)){puts(error);return 1;}
    LgBuf b[]={f.bg,f.tiles,f.pads,f.setup};
    const char *paths[]={"bgdata/bg_meridian.seg","bgdata/bg_meridian_tilesZ","bgdata/bg_meridian_padsZ","Ump_setupmeridianZ"};
    for(int i=0;i<4;i++){FILE *o=fopen(paths[i],"wb");if(!o||fwrite(b[i].data,1,b[i].size,o)!=b[i].size||fclose(o))return 1;}
    printf("Meridian Tower: %d rooms, %d connections, %d furniture props, %d pads\n",map.numareas,map.numportals,map.numobst,map.numpads);
    modLevelGenFilesFree(&f);return 0;
}
