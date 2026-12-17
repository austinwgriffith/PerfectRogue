#include <stdlib.h>
// Only used in the standalone Spillway build. Open both sides of the
// transverse pipes and connect the branch to the existing east access tunnel.
static int swCut(int r,int x){
 return ((r==40||r==22)&&abs(x+2140)<7)||(r==40&&abs(x+900)<7)||(r==69&&abs(x+100)<7);
}
#ifdef CF_DRAW
static uintptr_t swShift;
static int swPortals(int n){
 if(g_Vars.stagenum!=STAGE_MP_PIPES)return n;
 int first=(n+1)*sizeof(struct bgportal),end=first,groups=0;
 u8 *old=(u8*)g_BgPortals;
 while(old[end]){end+=4+12*old[end];groups++;}
 const int count=2,bytes=count*sizeof(struct bgportal);
 u8 *b=mempAlloc(ALIGN16(end+bytes+count*52+4),MEMPOOL_STAGE);
 memcpy(b,old,first);
 memcpy(b+first+bytes,old+first,end-first);
 swShift=(uintptr_t)(b+bytes)-(uintptr_t)old;
 g_BgPortals=(struct bgportal*)b;
 memset(g_BgPortals+n,0,(count+1)*sizeof(struct bgportal));
 // Normal points toward room 2. Maintain original vertex indices.
 const int cuts[2][2]={ {40,22},{40,69} };
 const s16 xyz[2][4][3]={
  {{-3470,-134,602},{-3470,149,602},{-3210,149,602},{-3210,-134,602}},
  {{-900,-134,-198},{-900,-134,2},{-900,149,2},{-900,149,-198}}
 };
 for(int i=0;i<count;i++){
  g_BgPortals[n+i]=(struct bgportal){groups+i+1,cuts[i][0],cuts[i][1],0,0};
  struct portalvertices *v=(struct portalvertices*)(b+end+bytes+52*i);
  v->count=4;
  struct coord *q=(struct coord*)((u8*)v+4);
  for(int j=0;j<4;j++)for(int k=0;k<3;k++)q[j].f[k]=xyz[i][j][k];
 }
 memset(b+end+bytes+52*count,0,4);
 sysLogPrintf(0,"Spillway: extended %d portals to %d",n,n+count);
 return n+count;
}
static void swOpen(int r){
 if(g_Vars.stagenum!=STAGE_MP_PIPES||(r!=40&&r!=22&&r!=69))return;
 int removed=0;
 for(int layer=0;layer<2;layer++){
  int type=layer?VTXBATCHTYPE_XLU:VTXBATCHTYPE_OPA;
  for(Gfx *dl=bgGetNextGdlInLayer(r,NULL,type);dl;dl=bgGetNextGdlInLayer(r,dl,type)){
   Vtx *base=bgFindVerticesForGdl(r,dl);
   if(!base)continue;
   int x[16]={0};
   for(Gfx *it=dl;it->dma.cmd!=G_ENDDL;it++){
    if(it->dma.cmd==G_VTX){
     int n=(it->bytes[GFX_W0_BYTE(1)]>>4)+1,v0=it->bytes[GFX_W0_BYTE(1)]&15;
     Vtx *v=(Vtx*)((uintptr_t)base+(UNSEGADDR(it->words.w1)&0xffffff));
     for(int j=0;j<n&&v0+j<16;j++)x[v0+j]=g_BgRooms[r].pos.x+v[j].x;
    }else if(it->dma.cmd==G_TRI1){
     int a=it->tri.tri.v[GFX_TRI_VTX(0)]/10,b=it->tri.tri.v[GFX_TRI_VTX(1)]/10,c=it->tri.tri.v[GFX_TRI_VTX(2)]/10;
     if(swCut(r,x[a])&&x[a]==x[b]&&x[a]==x[c]){
      for(int j=0;j<3;j++)it->tri.tri.v[GFX_TRI_VTX(j)]=0;
      removed++;
     }
    }else if(it->dma.cmd==G_TRI4){
     #define SW_CLEAR(i) do {int a=it->tri4.x##i,b=it->tri4.y##i,c=it->tri4.z##i; if(swCut(r,x[a])&&x[a]==x[b]&&x[a]==x[c]){it->tri4.x##i=it->tri4.y##i=it->tri4.z##i=0;removed++;}}while(0)
     SW_CLEAR(1);SW_CLEAR(2);SW_CLEAR(3);SW_CLEAR(4);
     #undef SW_CLEAR
    }
   }
  }
 }
 sysLogPrintf(0,"Spillway: opened sector %d, %d triangles",r,removed);
}
#endif
#include "cfdata.h"
#ifdef CF_DRAW
static Gfx *cfDraw(Gfx *gdl,int room){
 if(g_Vars.stagenum!=STAGE_MP_PIPES)return gdl;
 int active=-1;
 const struct coord *o=roomGetPosPtr(room);
 for(int i=0;i<ARRAYCOUNT(cfFaces);i++){
  const struct CfFace *q=cfFaces+i;
  if(q->room!=room || q->kind==3)continue;
  if(active<0){
   gDPPipeSync(gdl++);
   gSPClearGeometryMode(gdl++,G_CULL_BOTH|G_LIGHTING);
   gSPSetGeometryMode(gdl++,G_ZBUFFER|G_SHADE);
   gDPSetCycleType(gdl++,G_CYC_2CYCLE);
   gDPSetTexturePersp(gdl++,G_TP_PERSP);
   gDPSetTextureFilter(gdl++,G_TF_BILERP);
   gDPSetTextureLOD(gdl++,G_TL_LOD);
   gDPSetAlphaCompare(gdl++,G_AC_NONE);
   gDPSetCombineMode(gdl++,G_CC_TRILERP,G_CC_MODULATEIA2);
   gDPSetRenderMode(gdl++,G_RM_PASS,G_RM_AA_ZB_OPA_SURF2);
  }
  if(q->tex!=active){
   Gfx tex[]={gsSPTexture(0xffff,0xffff,0,G_TX_RENDERTILE,G_ON),{.words={0xc0080002,0}}};
   tex[1].words.w1=active=q->tex;
   gdl+=texLoadFromGdl(tex,sizeof(tex),gdl,NULL,NULL)/sizeof(Gfx);
  }
  Vtx *v=gfxAllocateVertices(4);
  Col *c=gfxAllocateColours(1);
  c->word=PD_BE32(q->ink);
  for(int j=0;j<4;j++)v[j]=(Vtx){.x=q->v[j][0]-o->x,.y=q->v[j][1]-o->y,.z=q->v[j][2]-o->z,
    .s=(j==1||j==2)?q->s:0,.t=j>=2?q->t:0};
  gSPColor(gdl++,osVirtualToPhysical(c),1);
  gSPVertex(gdl++,osVirtualToPhysical(v),4,0);
  gSPTri2(gdl++,0,1,2,0,2,3);
 }
 if(active>=0){gDPPipeSync(gdl++);gSPSetGeometryMode(gdl++,G_CULL_BACK);}
 return gdl;
}
#endif
#ifdef CF_TILES
static void cfTiles(void){
 if(g_Vars.stagenum!=STAGE_MP_PIPES)return;
 const int stride=offsetof(struct geotilei,vertices)+sizeof(s16[4][3]);
 // Repack all affected rooms in one stage allocation.
 u32 off=g_TileRooms[0],end=g_TileRooms[g_TileNumRooms];
 u8 *data=mempAlloc(ALIGN16(end+ARRAYCOUNT(cfFaces)*stride),MEMPOOL_STAGE);
 if(!data)return;
 memcpy(data,g_TileFileData.u8,off);
 u32 *index=(u32*)data+1;
 int k=0;
 for(int r=0;r<g_TileNumRooms;r++){
  for(u32 cur=g_TileRooms[r];cur<g_TileRooms[r+1];){
   struct geotilei *t=(struct geotilei*)(g_TileFileData.u8+cur);
   int len=14+6*t->header.numvertices;
   int remove=(t->header.flags&GEOFLAG_WALL)&&swCut(r,t->vertices[0][0]);
   for(int v=1;v<t->header.numvertices&&remove;v++)if(t->vertices[v][0]!=t->vertices[0][0])remove=0;
   if(!remove){memcpy(data+off,t,len);off+=len;}
   cur+=len;
  }
  for(;k<ARRAYCOUNT(cfFaces)&&cfFaces[k].room==r;k++){
   const struct CfFace *q=cfFaces+k;
   if(q->kind==4)continue;
   struct geotilei t={.header={GEOTYPE_TILE_I,4,q->kind==3?GEOFLAG_LADDER_PLAYERONLY:q->kind==0?27:q->kind==1?24:28},
    .floorcol=0x765,.floortype=FLOORTYPE_METAL};
   memcpy(t.vertices,q->v,sizeof(q->v));
   u8 *mins[3]={&t.xmin,&t.ymin,&t.zmin},*maxs[3]={&t.xmax,&t.ymax,&t.zmax};
   for(int j=0;j<3;j++)for(int h=1;h<4;h++){
    if(q->v[h][j]<q->v[*mins[j]][j])*mins[j]=h;
    if(q->v[h][j]>q->v[*maxs[j]][j])*maxs[j]=h;
   }
   memcpy(data+off,&t,stride);
   off+=stride;
  }
  index[r+1]=off;
 }
 g_TileFileData.u8=data;g_TileRooms=index;
 sysLogPrintf(0,"Spillway: applied %d authored faces to Pipes",k);
}
#endif
#ifdef CF_CLIP
static void cfClip(int room,struct clipmesh *m){
 if(g_Vars.stagenum!=STAGE_MP_PIPES)return;
 for(int i=0;i<ARRAYCOUNT(cfFaces);i++){
  const struct CfFace *q=cfFaces+i;
  if(q->room!=room||q->kind>2)continue;
  f32 v[4][3];
  for(int j=0;j<4;j++)for(int k=0;k<3;k++)v[j][k]=q->v[j][k];
  clipMeshAddTri(m+q->kind,v[0],v[1],v[2]);
  clipMeshAddTri(m+q->kind,v[0],v[2],v[3]);
 }
}
#endif
