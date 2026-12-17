// Runtime additions only. Load the player's Combat Simulator Pipes through the
// normal game stage manager. Coordinates are in the native CRAD room space.
const fs=require('fs'),path=require('path'),cp=require('child_process')
process.chdir(__dirname)
const root=path.resolve('../../..'),out=path.resolve('preview/studio-build').replaceAll('\\','/')
const faces=[],deck=0xc1,metal=0xc0,trim=0xbb,copper=0xba
const rust=0x975334ff,steel=0x78888aff,light=0xc1ad85ff,teal=0x4a928cff,dark=0x343b40ff
function face(room,v,kind,texture,colour){
 const delta=(a,b)=>b.map((n,i)=>n-a[i])
 const [x,y,z]=delta(v[0],v[1]),[u,w,t]=delta(v[0],v[2])
 const n=[y*t-z*w,z*u-x*t,x*w-y*u]
 if(!n.some(Boolean)||!v.flat().every(Number.isInteger))throw Error(JSON.stringify(v))
 if((kind===0&&n[1]<=0)||(kind===1&&n[1]>=0))throw Error('bad normal')
 const dist=(a,b)=>Math.round(Math.hypot(...delta(a,b))*7)
 faces.push({room,v,kind,texture,colour,s:dist(v[0],v[1]),t:dist(v[1],v[2])})
}
// Tops run clockwise as viewed from below. The same faces feed both collision systems.
function slab(room,x,z,X,Z,y,base,dx=0,dz=0,side=metal,tint=steel,top=deck,ink=light){
 const h=[[x,y,z],[x,y+dz,Z],[X,y+dx+dz,Z],[X,y+dx,z]]
 const b=h.map(([x,h,z])=>[x,base<0?h+base:base,z])
 face(room,h,0,top,ink)
 face(room,[...b].reverse(),1,side,dark)
 for(let i=0;i<4;i++){
  const j=(i+1)%4
  face(room,[h[j],h[i],b[i],b[j]],2,side,tint)
 }
}
function curb(r,x,z,X,Z,y,height,colour=rust){
 slab(r,x,z,X,Z,y+height-12,12-height,0,0,copper,colour,metal,steel)
 slab(r,x,z,X,Z,y+height,-12,0,0,trim,light,metal,steel)
}
// West high pipe now enters a descending dogleg instead of ending in a drop.
// Retain clearance over the lower channel, with a short cross-plank beneath.
slab(43,-2340,-602,-1540,-430,800,-24,-270)
slab(44,-1540,-602,-1135,-430,530,-24)
slab(44,-1305,-430,-1135,113,530,184,0,-330,metal,steel)
curb(44,-1535,-602,-1250,-579,530,93,teal)
curb(44,-1159,-602,-1135,-432,530,93,teal)
slab(43,-1740,-413,-1540,-257,200,-15,0,0,metal,rust,metal,teal)
curb(43,-2090,-813,-2000,-735,200,107)
curb(44,-995,-315,-915,-203,200,112)
curb(44,-1325,-1110,-1150,-1040,200,110,teal)
// Narrow contrasting edge strips keep the traversable width visible.
for(const z of [-602,-442]){
 slab(43,-2340,z,-1540,z+12,802,-5,-270,0,metal,light,metal,0xe1ad62ff)
}
for(const x of [-1305,-1147])slab(44,x,-430,x+12,113,532,-5,0,-330,metal,light,metal,0xe1ad62ff)
// South tower: add a transverse mid-level crossing to the sloping grate.
slab(19,-2140,1280,-1520,1428,200,-20,322,0,metal,steel)
slab(19,-1320,1280,-700,1428,522,-20,278,0,metal,steel)
slab(19,-900,1173,-700,1280,710,-20,90,0,metal,steel)
curb(19,-1520,1398,-1320,1426,522,84)
for(const z of [1280,1417]){
 slab(19,-2140,z,-1520,z+11,202,-4,322,0,trim,rust,trim,light)
 slab(19,-1320,z,-700,z+11,524,-4,278,0,trim,rust,trim,light)
}
curb(20,-1370,650,-1120,730,200,112,teal)
// East tower: a second access to the T landing via a maintenance ladder.
slab(2,-295,1173,-115,1340,800,-25)
slab(2,-275,1300,-135,1340,778,200,0,0,metal,steel)
face(2,[[-266,201,1344],[-144,201,1344],[-144,808,1344],[-266,808,1344]],3,0,0)
for(let y=222;y<798;y+=42)face(2,[[-256,y,1346],[-154,y,1346],[-154,y+10,1346],[-256,y+10,1346]],4,trim,light)
for(const x of [-263,-161])face(2,[[x,201,1346],[x+14,201,1346],[x+14,801,1346],[x,801,1346]],4,copper,rust)
curb(2,115,905,295,973,200,107)
curb(2,-493,923,-342,995,200,122,teal)
// Short returns inside the north bays. Keep the lower pipe entries clear.
curb(54,-1170,-2470,-1105,-2280,200,104,teal)
curb(56,-332,-1752,-246,-1570,200,105)
curb(73,296,-1281,370,-1190,200,117,teal)
// The two west chambers share a new doorway across the 40/22 sector seam.
// East pit exit passes directly through a second new portal to the return.
function wall(r,x,z,X,Z,lo=-134,hi=149,tex=metal,col=steel){
 face(r,[[x,lo,z],[x,hi,z],[X,hi,Z],[X,lo,Z]],2,tex,col)
}
function shell(r,x,z,X,Z,y=-134,ink=light){
 face(r,[[x,y,z],[x,y,Z],[X,y,Z],[X,y,z]],0,deck,ink)
 const roof=x===-3880?341:149
 face(r,[[x,roof,z],[X,roof,z],[X,roof,Z],[x,roof,Z]],1,0xb5,dark)
}
function rib(r,x,z,X,Z,ink){
 wall(r,x,z,X,Z,-134,-48,copper,ink)
 wall(r,x,z,X,Z,-48,-34,trim,light)
 wall(r,x,z,X,Z,-34,112,metal,steel)
 wall(r,x,z,X,Z,112,149,trim,dark)
}
function breach(r,x,z,Z,l,h,y){
 wall(r,x,z,x,l,-503,149)
 wall(r,x,h,x,Z,-503,149)
 wall(r,x,l,x,h,-503,y)
}
function casing(r,x,z,X,Z,ink){
 slab(r,x,z,X,Z,121,-255,0,0,metal,steel)
 slab(r,x-4,z-4,X+4,Z+4,-35,-99,0,0,copper,ink)
 slab(r,x-4,z-4,X+4,Z+4,149,-34,0,0,trim,ink)
}
function guide(r,x,z,X,Z,ink){
 face(r,[[x,148,z],[X,148,z],[X,148,Z],[x,148,Z]],4,0xc1,ink)
}
// Pump gallery. Sheltered sightline at the pipe end, with a split around two
// compressor banks. The west wall angles in toward the inspection passage.
breach(40,-2140,-902,602,-198,2,-134)
breach(40,-900,-902,602,-198,2,-134)
shell(40,-2520,-198,-2140,2)
for(const z of [-198,2])rib(40,-2520,z,-2140,z,rust)
shell(40,-3880,-820,-2520,345)
for(const [x,z,X,Z] of [[-2520,-820,-2520,-198],[-2520,2,-2520,345],[-3880,-820,-2520,-820],[-3880,-820,-3880,110],[-3880,110,-3645,345],[-3645,345,-3470,345],[-3210,345,-2520,345]])rib(40,x,z,X,Z,rust)
for(const x of [-3470,-3210])rib(40,x,345,x,602,rust)
shell(40,-3470,345,-3210,602)
casing(40,-3080,-330,-2930,-137,rust)
casing(40,-3560,-590,-3400,-420,rust)
curb(40,-3410,-278,-3080,-205,-134,119,rust)
curb(40,-2870,134,-2520,212,-134,110,rust)
curb(40,-3880,-222,-3670,-130,-134,138,teal)

for(const z of [-764,-714,-664])slab(40,-3380,z,-2680,z+33,120,-46,0,0,trim,rust)
guide(40,-2510,-114,-2150,-82,0xffcc89ff)
// Turbine exchange. The second tube is lower, with a dogleg service aisle.
breach(22,-2140,602,1773,1400,1568,-132)
shell(22,-3470,602,-3210,820)
for(const x of [-3470,-3210])rib(22,x,602,x,820,teal)
shell(22,-3690,820,-2460,1740)
for(const [x,z,X,Z] of [[-3690,820,-3470,820],[-3210,820,-2460,820],[-2460,820,-2460,1400],[-2460,1568,-2460,1740],[-2460,1740,-3690,1740],[-3690,1740,-3690,820]])rib(22,x,z,X,Z,teal)
shell(22,-2460,1400,-2140,1568,-132)
for(const z of [1400,1568])rib(22,-2460,z,-2140,z,teal)
casing(22,-3190,1140,-3050,1390,teal)
curb(22,-3050,1140,-2730,1220,-134,123,teal)
curb(22,-3690,1350,-3460,1440,-134,106,rust)
curb(22,-2820,1590,-2740,1740,-134,147,rust)
for(let x=-3580;x<=-2500;x+=260)guide(22,x,840,x+38,1715,0x9cfffaff)
for(let i=0;i<3;i++)slab(22,-3000+i*104,830,-2928+i*104,970,92,-226,0,0,metal,teal)
// Bleed valve: cut the opposite tunnel wall, retaining both old tunnel exits.
shell(69,-900,-902,-100,2,-122)
wall(69,-900,-902,-900,-198,-122)
wall(69,-900,-198,-900,2,-134,-122)
wall(69,-900,-902,-100,-902,-122)
rib(69,-900,2,-100,2,goldInk())
rib(69,-100,-902,-100,-788,teal)
rib(69,-100,-563,-100,66,teal)
casing(69,-508,-537,-367,-355,teal)
curb(69,-295,-250,-100,-182,-122,112,rust)
curb(69,-900,-626,-716,-550,-122,113,teal)
for(const z of [-810,-309,-105])guide(69,-880,z,-115,z+22,0xa1ecffff)
function goldInk(){return 0xa87438ff}
// Turn the sunken pipe below the column hall into a climbable return.
// Split the rails at the horizontal sector portal so both sides see them.
slab(40,-1740,-799,-1624,-609,-88,-22,0,0,metal,teal,metal,steel)
wall(40,-1740,-784,-1740,-624,-100,149,copper,rust)
for(const [r,y,Y] of [[40,-92,149],[43,149,211]]){
 face(r,[[-1735,y,-780],[-1735,Y,-780],[-1735,Y,-630],[-1735,y,-630]],3,0,0)
 for(const z of [-769,-654])face(r,[[-1730,y,z],[-1730,Y,z],[-1730,Y,z+12],[-1730,y,z+12]],4,metal,0xffca72ff)
 for(let j=-70;j<200;j+=40)if(j>=y&&j<Y)
  face(r,[[-1729,j,-766],[-1729,j+10,-766],[-1729,j+10,-644],[-1729,j,-644]],4,metal,light)
}
// Highlight the lip of the climb and the new pipe gates.
slab(43,-1760,-785,-1740,-620,202,-5,0,0,metal,teal,metal,0xffc458ff)
for(const [r,x,z,Z,y,ink] of [[40,-2140,-198,2,-134,0xffa555ff],[22,-2140,1400,1568,-132,0x6be9e6ff],[40,-900,-198,2,-134,0x88f0c7ff]]){
 const sign=x===-900?-1:1
 for(const [a,b] of [[z-22,z],[Z,Z+22]])face(r,[[x+sign,y,a],[x+sign,148,a],[x+sign,148,b],[x+sign,y,b]],4,metal,ink)
}
// Taller coffer over the main bank, with paired pipe runs on trestles.
for(const [x,z,X,Z] of [[-3880,-820,-2520,-820],[-2520,-820,-2520,345],[-2520,345,-3880,345],[-3880,345,-3880,-820]])
 wall(40,x,z,X,Z,149,341,copper,rust)
for(const x of [-3570,-3220,-2760]){
 slab(40,x,-820,x+52,345,320,-54,0,0,copper,steel)
 slab(40,x+56,-820,x+108,345,320,-54,0,0,copper,steel)
 for(const z of [-600,-100,237])slab(40,x-8,z,x+116,z+20,330,-78,0,0,trim,light)
}
for(const x of [-3730,-3320,-2660])face(40,[[x,340,-812],[x+40,340,-812],[x+40,340,337],[x,340,337]],4,metal,0xffda95ff)
faces.sort((a,b)=>a.room-b.room||a.texture-b.texture)
const header='struct CfFace { int room,kind,tex,s,t; unsigned int ink; short v[4][3]; };\nstatic const struct CfFace cfFaces[]={\n'+faces.map(q=>'{'+[q.room,q.kind,q.texture,q.s,q.t,'0x'+q.colour.toString(16)+'u','{'+q.v.map(v=>'{'+v.join(',')+'}').join(',')+'}'].join(',')+'}').join(',\n')+'\n};\n'
fs.writeFileSync(out+'/cfdata.h',header)
const dir=__dirname
process.chdir('../../build-win')
const cmake='CMakeFiles/pd.dir/',read=f=>fs.readFileSync(f,'utf8').replaceAll('\r','')
const flags=read(cmake+'flags.make').split('\n').filter(l=>/^C_/.test(l)).flatMap(l=>l.split(' = ')[1].split(/\s+/))
let objects=read(out+'/studio.rsp')
process.env.PATH='C:/msys64/mingw64/bin;'+process.env.PATH
function patch(s,a,b){
 if(s.split(a).length!==2)throw Error(a)
 return s.replace(a,b)
}
function compile(src,code,orig='objects/src-game-'+src+'.c.obj'){
 const file=out+'/cf-'+src+'.c',obj=file+'.obj'
 fs.writeFileSync(file,code)
 objects=patch(objects,out+'/'+orig,obj)
 cp.execFileSync('cc.exe',[...flags,'-include','system.h','-I'+dir,'-I'+out,'-I../port/src','-I../src/game','-DSTUDIO_REGISTRY','-c',file,'-o',obj],{windowsHide:true,stdio:'inherit'})
}
const include=k=>'\n#define CF_'+k+'\n#include "spillway.h"\n'
const game=n=>read('../src/game/'+n+'.c')
let bg=patch(game('bg'),'g_BgNumPortalCameraCacheItems = numportals;', 'numportals=swPortals(numportals);\n\t\t$&')
bg=patch(bg,'if (pvertices == target) {','if (pvertices == target || (g_Vars.stagenum==STAGE_MP_PIPES && (uintptr_t)target+swShift==(uintptr_t)pvertices)) {')
bg=patch(bg,'g_Rooms[r].bbmax[2] = *bboxptr + g_BgRooms[r].pos.z; bboxptr++;', '$&\n if(g_Vars.stagenum==STAGE_MP_PIPES){if(r==40||r==22)g_Rooms[r].bbmin[0]=-3880;if(r==69)g_Rooms[r].bbmin[0]=-900;}')
bg=patch(bg,'bgFindRoomVtxBatches(roomnum);','swOpen(roomnum);\n\t\t$&')
bg=patch(bg,'void bgReset(s32 stagenum)',include('DRAW')+'void bgReset(s32 stagenum)')
compile('bg',patch(bg,'gdl = bgRenderRoomPass(gdl, roomnum, g_Rooms[roomnum].gfxdata->opablocks, true);','$&\n gdl=cfDraw(gdl,roomnum);'),'src-game-bg.obj')
let tr=patch(game('tilesreset'),'void stageParseTiles(void);',include('TILES')+'void stageParseTiles(void);')
compile('tilesreset',patch(tr,'\n\tstageParseTiles();','\n cfTiles();\n stageParseTiles();'))
let clip=patch(read('../port/src/clipcheck.c'),'static void clipAddRoom(s32 roomnum)',include('CLIP')+'static void clipAddRoom(s32 roomnum)')
clip=patch(clip,'CLIP_CACHE_DIR "/stage_%02x.bin"','g_Vars.stagenum==STAGE_MP_PIPES?CLIP_CACHE_DIR "/spillway_'+require('crypto').createHash('sha256').update(header+read(dir+'/spillway.h')).digest('hex').slice(0,10)+'_%02x.bin":CLIP_CACHE_DIR "/stage_%02x.bin"')
compile('clipcheck',patch(clip,'for (i = 0; i < 3; i++) {\n\t\tif (meshes[i].numtris > 0)','cfClip(roomnum,meshes);\n\t$&'),'objects/port-src-clipcheck.c.obj')
compile('modrun',patch(game('modrun'),'bool modRunIsArenaMission(void)\n{','$&\n if(g_Vars.stagenum==STAGE_MP_PIPES && sysArgCheck("--stage-shots"))return true;'))
// Keep the existing navigation graph except for chords through the new
// ladder backing, switchback and cover. Confirm alternate paths at build time.
const blocked=[[78,86],[82,87],[84,87],[85,86],[117,119],[124,125],[151,154]]
const way=require('../../src/assets/ntsc-final/pads/crad.json').waypoints
for(const [a,b] of blocked){
 const seen=new Set([a])
 for(const i of seen)for(const n of way[i].neighbours){
  const j=parseInt(n.waypoint.slice(-4),16)
  if(!blocked.some(([u,v])=>u===i&&v===j||u===j&&v===i))seen.add(j)
 }
 if(!seen.has(b))throw Error('Lost route '+a+' to '+b)
}
// Add a waypoint group per branch, keeping the native waypoint and pad IDs.
const branches=[],edges=[]
function pathLink(...ids){for(let i=1;i<ids.length;i++)edges.push([ids[i-1],ids[i]])}
function spot(r,x,z){branches.push([r,x,r===69?-22:-34,z]);return way.length+branches.length-1}
const w0=spot(40,-2350,-98),w1=spot(40,-2710,-98),w2=spot(40,-2830,12),w3=spot(40,-3330,12)
const elbow=spot(40,-3330,333),throat=spot(40,-3330,505),gate=spot(22,-3330,705),split=spot(22,-3330,990)
const rear=spot(22,-3320,1510),bay=spot(22,-2980,1490),outlet=spot(22,-2580,1480)
pathLink(102,w0,w1,w2,w3,elbow,throat,gate,split,rear,bay,outlet,spot(22,-2290,1480),92)
pathLink(w1,spot(40,-2730,-503),spot(40,-3210,-570),spot(40,-3700,-606),spot(40,-3720,-357),spot(40,-3550,22),w3)
pathLink(split,spot(22,-2850,986),spot(22,-2590,1007),outlet)
const eastIn=spot(69,-668,-100),eastOut=spot(69,-236,-682)
pathLink(104,eastIn,spot(69,-610,-672),eastOut,spot(69,0,-671),101)
pathLink(eastIn,spot(69,-324,-102),spot(69,-308,-329),eastOut)
const ng=require('../../src/assets/ntsc-final/pads/crad.json').waygroups.length
const group=i=>i<way.length?parseInt(way[i].waygroup.slice(-4),16):ng+(branches[i-way.length][0]===69?1:0)
const groupEdges=[...new Set(edges.map(([a,b])=>[group(a),group(b)].sort((a,b)=>a-b)).filter(([a,b])=>a!==b).map(a=>a.join(',')))].map(a=>a.split(',').map(Number))
const adj=(pairs,i)=>pairs.filter(p=>p.includes(i)).map(p=>p[0]===i?p[1]:p[0])
const graph=`
static s32 *spillExtend(const s32 *list,int n,const s32 *extra){
 int count=0;
 if(list)while(list[count]>=0)count++;
 s32 *dst=mempAlloc(ALIGN16((count+n+1)*sizeof(s32)),MEMPOOL_STAGE);
 if(count)memcpy(dst,list,count*sizeof(s32));
 memcpy(dst+count,extra,n*sizeof(s32));dst[count+n]=-1;
 return dst;
}
void spillRoutes(void){
 if(g_Vars.stagenum!=STAGE_MP_PIPES)return;
 static const struct coord pts[]={${branches.map(([r,x,y,z])=>'{.x='+x+',.y='+y+',.z='+z+'}').join(',')}};
 static const RoomNum rooms[]={${branches.map(p=>p[0]).join(',')}};
 const int n=${way.length},ng=${ng},total=n+ARRAYCOUNT(pts);
 int c=0;
 while(g_StageSetup.waypoints[c].padnum>=0)c++;
 if(c!=n)return;
 struct waypoint *w=mempAlloc(ALIGN16((total+1)*sizeof(*w)),MEMPOOL_STAGE);
 struct waygroup *g=mempAlloc(ALIGN16((ng+3)*sizeof(*g)),MEMPOOL_STAGE);
 if(!w||!g)return;
 int start=modAlarmAppendPads(pts,rooms,ARRAYCOUNT(pts));
 if(start<0)return;
 memset(w,0,(total+1)*sizeof(*w));memcpy(w,g_StageSetup.waypoints,n*sizeof(*w));
 memset(g,0,(ng+3)*sizeof(*g));memcpy(g,g_StageSetup.waygroups,ng*sizeof(*g));
 w[total].padnum=-1;
 for(int i=n;i<total;i++){w[i].padnum=start+i-n;w[i].step=-1;w[i].groupnum=ng+(rooms[i-n]==69);}
 ${[...new Set(edges.flat())].map(i=>'w['+i+'].neighbours=spillExtend(w['+i+'].neighbours,'+adj(edges,i).length+',(s32[]){'+adj(edges,i)+'});').join('\n')}
 ${[...new Set(groupEdges.flat())].map(i=>'g['+i+'].neighbours=spillExtend(g['+i+'].neighbours,'+adj(groupEdges,i).length+',(s32[]){'+adj(groupEdges,i)+'});').join('\n')}
 ${[ng,ng+1].map(i=>{let ids=branches.map((_,j)=>j+way.length).filter(j=>group(j)===i);return 'g['+i+'].step=-1;g['+i+'].waypoints=spillExtend(NULL,'+ids.length+',(s32[]){'+ids+'});'}).join('\n')}
 g_StageSetup.waypoints=w;g_StageSetup.waygroups=g;
 sysLogPrintf(0,"Spillway: %d new waypoints",total-n);
 if(sysArgCheck("--stage-shots")){
  static const int links[][2]={${edges.map(a=>'{'+a+'}').join(',')}};
  for(int i=0;i<ARRAYCOUNT(links);i++){
   int a=links[i][0],b=links[i][1];
   if(!modAlarmNavPadsWalkable(w[a].padnum,w[b].padnum))sysLogPrintf(0,"Spillway: check route %d-%d",a,b);
  }
 }
}
`
compile('modalarm',game('modalarm')+graph)
compile('setup',patch(patch(game('setup'),'setupLoadWaypoints();','{extern void spillRoutes(void);spillRoutes();}\n setupLoadWaypoints();'),'modRandomPrepareArenaSetup();',`
 if(g_Vars.stagenum==STAGE_MP_PIPES && g_StageSetup.waypoints){
  extern void navDisableSegment(struct waypoint *,struct waypoint *);
  struct waypoint *w=g_StageSetup.waypoints;
  int count=0;
  while(w[count].padnum>=0)count++;
  if(count==${way.length+branches.length}){
   ${blocked.map(([a,b])=>'navDisableSegment(w+'+a+',w+'+b+');').join('\n   ')}
   sysLogPrintf(0,"Spillway: rerouted seven blocked waypoint links");
  }
 }
 modRandomPrepareArenaSetup();`))
const original=objects.includes('/profile-filemgr.obj')?'profile-filemgr.obj':'objects/src-game-filemgr.c.obj'
compile('filemgr',patch(game('filemgr'),'g_Vars.bossfileid = g_Menus[g_MpPlayerNum].fm.fileid;',`
  {
    static bool launched=false;
    extern void modRunStartArenaMission(s32);
    if(!launched && sysArgCheck("--spillway")){
      launched=true;
      sysLogPrintf(0,"Spillway: loaded profile %d",g_GameFileGuid.fileid);
      modRunStartArenaMission(STAGE_MP_PIPES);
      break;
    }
  }
  $&`),original)
fs.writeFileSync(out+'/cf.rsp',objects)
cp.execFileSync('c++.exe',['-mwindows','-s','@'+out+'/cf.rsp','-o',dir+'/preview/engine-probe/spillway.exe','@'+cmake+'linkLibs.rsp'],{windowsHide:true,stdio:'inherit'})
