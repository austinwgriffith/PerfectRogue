static int readStudio(int n){
 for(int i=0;i<n;i++){
  StudioRoom *s=&studio[i];
  if(scanf("%d%d%d%d%d%d%d%d%d%d%d",&s->power,&s->ambient,&s->radius,&s->rgb[0],&s->rgb[1],&s->rgb[2],&s->material[0],&s->material[1],&s->material[2],&s->numLights,&s->flight)!=11||s->numLights<0||s->numLights>12)return 0;
  for(int j=0;j<s->numLights;j++){
   int *c=s->light[j];
   if(scanf("%d%d%d%d%d%d%d",s->lights[j],s->lights[j]+1,c,c+1,c+2,c+3,c+4)!=7)return 0;
  }
  for(int j=0;j<PAINT_MAX;j++){
   Paint *p=s->paint+j;
   if(scanf("%d%d%d%d%d",&p->id,&p->scale,&p->turn,&p->u,&p->v)!=5||p->id<0||p->id>160)return 0;
  }
 }
 if(scanf("%d",&shapeCount)!=1||shapeCount<0||shapeCount>256)return 0;
 for(int i=0;i<shapeCount;i++){
  StudioShape *s=shapes+i;
  if(scanf("%d%d%d%d",&s->area,&s->n,&s->top,&s->base)!=4||s->area<0||s->area>=n||s->n<3||s->n>32)return 0;
  for(int j=0;j<3;j++)if(scanf("%d",s->paint+j)!=1||s->paint[j]<-1||s->paint[j]>=PAINT_MAX)return 0;
  for(int j=0;j<s->n;j++)if(scanf("%d%d%d",s->x+j,s->z+j,s->y+j)!=3)return 0;
  for(int j=0;j<s->n-2;j++)for(int k=0;k<3;k++){
   int *v=&s->tri[j][k];if(scanf("%d",v)!=1||*v<0||*v>=s->n)return 0;
  }
 }
 return 1;
}
