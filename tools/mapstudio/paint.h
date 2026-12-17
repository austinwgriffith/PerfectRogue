static int painted(int ai,int slot,LgBatchList *lists,const int32_t c[4][3],const int32_t a[4],const int32_t b[4],const int32_t normal[3]){
 if(slot<0)return 0;
 Paint p=studio[ai].paint[slot];
 if(!p.id)return 0;
 int32_t u[4],v[4];
 for(int i=0;i<4;i++){
  int x=a[i],z=b[i];
  for(int j=0;j<p.turn;j++){int t=x;x=-z;z=t;}
  u[i]=x+p.u;v[i]=z+p.v;
 }
 lglQuad(&lists[10+slot],c,u,v,204800/p.scale,normal);
 return 1;
}
static int paintedWall(int ai,LgBatchList *lists,const int32_t c[4][3],const int32_t a[4],const int32_t normal[3]){
 int32_t b[4];
 for(int i=0;i<4;i++)b[i]=-c[i][1];
 return painted(ai,normal[0]?normal[0]>0?2:3:normal[2]>0?4:5,lists,c,a,b,normal);
}
static int paintedTexture(int ai,int tex){
 for(int i=0;i<PAINT_MAX;i++)if(studio[ai].paint[i].id&&tex==LGTEX_FIRST-1+studio[ai].paint[i].id)return 1;
 return 0;
}
