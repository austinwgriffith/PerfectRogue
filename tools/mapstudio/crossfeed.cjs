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
 slab(r,x,z,X,Z,y+height-12,y,0,0,copper,colour,metal,steel)
 slab(r,x,z,X,Z,y+height,y+height-12,0,0,trim,light,metal,steel)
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
const include=k=>'\n#define CF_'+k+'\n#include "crossfeed.h"\n'
const game=n=>read('../src/game/'+n+'.c')
let bg=patch(game('bg'),'Gfx *bgRenderRoomOpaque(Gfx *gdl, s32 roomnum)',include('DRAW')+'Gfx *bgRenderRoomOpaque(Gfx *gdl, s32 roomnum)')
compile('bg',patch(bg,'gdl = bgRenderRoomPass(gdl, roomnum, g_Rooms[roomnum].gfxdata->opablocks, true);','$&\n gdl=cfDraw(gdl,roomnum);'),'src-game-bg.obj')
let tr=patch(game('tilesreset'),'void stageParseTiles(void);',include('TILES')+'void stageParseTiles(void);')
compile('tilesreset',patch(tr,'\n\tstageParseTiles();','\n cfTiles();\n stageParseTiles();'))
let clip=patch(read('../port/src/clipcheck.c'),'static void clipAddRoom(s32 roomnum)',include('CLIP')+'static void clipAddRoom(s32 roomnum)')
clip=patch(clip,'CLIP_CACHE_DIR "/stage_%02x.bin"','g_Vars.stagenum==STAGE_MP_PIPES?CLIP_CACHE_DIR "/crossfeed_'+require('crypto').createHash('sha256').update(header+read(dir+'/crossfeed.h')).digest('hex').slice(0,10)+'_%02x.bin":CLIP_CACHE_DIR "/stage_%02x.bin"')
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
compile('setup',patch(game('setup'),'modRandomPrepareArenaSetup();',`
 if(g_Vars.stagenum==STAGE_MP_PIPES && g_StageSetup.waypoints){
  extern void navDisableSegment(struct waypoint *,struct waypoint *);
  struct waypoint *w=g_StageSetup.waypoints;
  int count=0;
  while(w[count].padnum>=0)count++;
  if(count==${way.length}){
   ${blocked.map(([a,b])=>'navDisableSegment(w+'+a+',w+'+b+');').join('\n   ')}
   sysLogPrintf(0,"Crossfeed: rerouted seven blocked waypoint links");
  }
 }
 modRandomPrepareArenaSetup();`))
const original=objects.includes('/profile-filemgr.obj')?'profile-filemgr.obj':'objects/src-game-filemgr.c.obj'
compile('filemgr',patch(game('filemgr'),'g_Vars.bossfileid = g_Menus[g_MpPlayerNum].fm.fileid;',`
  {
    static bool launched=false;
    extern void modRunStartArenaMission(s32);
    if(!launched && sysArgCheck("--crossfeed")){
      launched=true;
      sysLogPrintf(0,"Crossfeed: loaded profile %d",g_GameFileGuid.fileid);
      modRunStartArenaMission(STAGE_MP_PIPES);
      break;
    }
  }
  $&`),original)
fs.writeFileSync(out+'/cf.rsp',objects)
cp.execFileSync('c++.exe',['-mwindows','-s','@'+out+'/cf.rsp','-o',dir+'/preview/engine-probe/crossfeed.exe','@'+cmake+'linkLibs.rsp'],{windowsHide:true,stdio:'inherit'})
