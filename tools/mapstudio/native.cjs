// Compile an editor-only version of the native writer, leaving the game build untouched.
const fs=require('fs')
let writer=fs.readFileSync('../../src/game/modlevelgenfile.c','utf8').replaceAll('\r','')
writer=writer.replace('a->layer ? a->floorlo : (a->floor < 0 ? a->floor : 0)','a->floorlo')
writer=writer.replaceAll('(a->layer ? a->floorlo : 0)','a->floorlo')
writer=writer.replace(/const float lo = \(lg->areas\[p->a\].layer[^;]+;/, 'const float lo = (float)(lg->areas[p->a].floorlo > lg->areas[p->b].floorlo ? lg->areas[p->a].floorlo : lg->areas[p->b].floorlo);')
writer=writer.replace('pad->y = a->glassDeckY ? a->glassDeckY : a->floor;', 'pad->y = a->glassDeckY == -32768 ? 0 : a->glassDeckY ? a->glassDeckY : a->floor;')
function insert(anchor,code){
 if(writer.split(anchor).length!==2)throw Error('Writer changed at '+anchor)
 writer=writer.replace(anchor,code+'\n'+anchor)
}
// A glass room shares its perimeter between two levels. Cut only the
// upper landing out of its wall, retaining the wall below the deck.
insert('const int landing = lglCrossLayerNeighbour(lg, ai, side, cx, cz);',`
 if (a->glassDeckY && !open) {
  for (int k=0;k<lg->numportals;k++){
   const LgPortal *p=&lg->portals[k];
   int other=p->a==ai?p->b:p->b==ai?p->a:-1;
   if(other<0 || lg->areas[other].layer!=a->layer+1)continue;
   if((side&1) ? (p->z0==p->z1 && p->z0==cz+(side==1) && cx>=p->x0 && cx<p->x1)
               : (p->x0==p->x1 && p->x0==cx+(side==2) && cz>=p->z0 && cz<p->z1)){
    const LgArea *up=&lg->areas[other];
    if(up->ceil>=a->ceil)e->top=up->floorlo;
    else {e->holelo=up->floorlo;e->holehi=up->ceil;}
    break;
   }
  }
 }
`)
insert('#define SEG_BG','#include "studio.h"')
insert('#define LGL_MAXLIGHTS',`
static LgTexSet studioMaterials(const LgLayout *lg,const LgBoxParams *th,int ai){
 LgTexSet t=lglTheme(lg,th,lg->areas[ai].theme);
 for(int j=0;j<3;j++)if(studio[ai].material[j]>=0){
  LgTexSet s=lglTheme(lg,th,studio[ai].material[j]);
  t.tex[j]=s.tex[j];t.word[j]=s.word[j];t.grey[j]=s.grey[j];t.uv[j]=s.uv[j];
 }
 return t;
}`)
for(const [theme,ai] of [['a->theme','ai'],['lg->areas[r].theme','r'],['lg->areas[r - 1].theme','r - 1']]){
 let params=ai==='r - 1'?'&dflt':'th'
 writer=writer.replace('const LgTexSet T = lglTheme(lg, '+params+', '+theme+');','const LgTexSet T = studioMaterials(lg, '+params+', '+ai+');')
}
insert('nx = nx < 1 ? 1 : (nx > 4',`if(studio[ai].numLights){
  if(pos)for(int j=0;j<studio[ai].numLights;j++){
   pos[j][0]=X0+studio[ai].lights[j][0];pos[j][1]=Z0+studio[ai].lights[j][1];
  }
  return studio[ai].numLights;
 }
 `)
insert('lc.lg = lg;',`uint8_t tint[3];
 for(int channel=0;channel<3;channel++)tint[channel]=lc.tint[channel]*studio[ai].rgb[channel]/255;
 lc.tint=tint;
 lc.factor=lc.factor*studio[ai].power/100;
 if(studio[ai].ambient>=0)lc.ambient=studio[ai].ambient*10;
 if(studio[ai].radius)lc.reach=studio[ai].radius;
 `)
insert('return a->ramp && !a->open && !a->special', 'if (studio[ai].flight) return a->ramp && studio[ai].flight == 2;')
insert('static int lglRoom(const LgLayout',fs.readFileSync('paint.h','utf8')+fs.readFileSync('solid.h','utf8'))
insert('for (i = 0; i < lg->numobst; i++) {\n\t\tconst LgObstacle *o = &lg->obst[i];\n\t\tconst int32_t top', 'studioSolids(ai,a,lists,&T,NULL,th);')
insert("/* the pillars' and the cover's faces: walls too;",'studioSolids(ai,&lg->areas[ai],NULL,NULL,&body,th);')
insert('|| (flags == (LGF_WALL_FLAGS | LGF_LADDER)', '|| flags == STUDIO_UNDERSIDE')
require('./surfaces.cjs')(insert,(from,to)=>{
 if(!writer.includes(from))throw Error('Missing surface hook '+from)
 writer=writer.replaceAll(from,to)
})
fs.writeFileSync('preview/writer.c',writer)
