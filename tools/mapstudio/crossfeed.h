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
  u32 len=g_TileRooms[r+1]-g_TileRooms[r];
  memcpy(data+off,g_TileFileData.u8+g_TileRooms[r],len);
  off+=len;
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
 sysLogPrintf(0,"Crossfeed: applied %d authored faces to Pipes",k);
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
