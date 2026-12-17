// Extrusions share their vertices across the display list and collision tiles.
#define STUDIO_UNDERSIDE 0x0018 /* sight and shot blocking, never a floor */
static void studioSolids(int ai,const LgArea *room,LgBatchList *lists,const LgTexSet *T,Buf *body,const LgBoxParams *th){
 for(int k=0;k<shapeCount;k++){
  const StudioShape *s=shapes+k;
  if(s->area!=ai)continue;
  int floor=room->floor,y=floor+s->base;
  for(int j=0;j<s->n;j++){
   int l=(j+1)%s->n,x=s->x[j],z=s->z[j],u=s->x[l],v=s->z[l];
   int h=floor+s->y[j],t=floor+s->y[l];
   if(h==y&&t==y)continue;
   int32_t q[4][3]={{x,y,z},{u,y,v},{u,t,v},{x,h,z}};
   int span=(int)hypot(u-x,v-z);
   int32_t normal[]={v-z,0,x-u},a[]={0,span,span,0},b[]={0,0,y-t,y-h};
   // At a wedge tip the wall is a triangle. Keep the first three vertices distinct.
   if(t==y){memcpy(q[2],q[3],sizeof q[2]);a[2]=0;b[2]=b[3];}
   if(body){
    if(!s->base&&h>y&&t>y)q[0][1]=q[1][1]=y-LGF_WALL_BELOW;
    emitTile(body,(h==y||t==y)?3:4,q,LGF_WALL_FLAGS,0,0x0fff);
   }else if(!painted(ai,s->paint[1],lists,q,a,b,normal))lglQuad(&lists[LGSURF_WALL],q,a,b,T->uv[LGSURF_WALL],normal);
  }
  for(int under=0;under<=!!s->base;under++){
   if(!under&&!s->top&&!room->open&&s->y[0]==s->y[1]&&s->y[1]==s->y[2])continue;
   int surf=under?LGSURF_CEIL:LGSURF_FLOOR;
   for(int j=0;j<s->n-2;j++){
    int32_t q[4][3],a[4],b[4],normal[]={0,under?-1:1,0};
    for(int v=0;v<4;v++){
     int idx=s->tri[j][under?v%3:2-v%3];
     a[v]=q[v][0]=s->x[idx];q[v][1]=under?y:floor+s->y[idx];b[v]=q[v][2]=s->z[idx];
    }
    if(body)emitTile(body,3,q,under?STUDIO_UNDERSIDE:LGF_FLOOR_FLAGS,th->floortype,th->floorcolour);
    else if(!painted(ai,s->paint[under?2:0],lists,q,a,b,normal))lglQuad(&lists[surf],q,a,b,T->uv[surf],normal);
   }
  }
 }
}
