// Optional ordered checkpoints and extraction for regular Studio missions.
#include "fs.h"
#include <stdio.h>
static struct {int exit,x,y,z,room;} studioEvent[128];
static bool studioUsed[128];
static int studioTotal,studioSwitches;
static int studioCount,studioNext,studioNotice;
static void studioLoad(int stage){
 memset(studioUsed,0,sizeof studioUsed);studioSwitches=studioTotal=studioCount=studioNext=0;studioNotice=-1000;
 const char *key=customLevelsKey(stage);
 if(!key)return;
 char path[128];
 snprintf(path,sizeof path,"$E/mods/mod_ravine2/files/%s.cfg",key);
 if(fsFileSize(path)>0)modSpawnConfigUse(stage,"Studio");
 else if(modSpawnConfigChosenName(stage)&&!strcmp(modSpawnConfigChosenName(stage),"Studio"))modSpawnConfigOff(stage);
 snprintf(path,sizeof path,"$E/mods/mod_ravine2/files/%s.events",key);
 if(fsFileSize(path)<=0)return;
 FILE *f=fsFileOpenRead(path);
 if(!f)return;
 while(studioTotal<128){
  int i=studioTotal;
  if(fscanf(f,"%d%d%d%d%d",&studioEvent[i].exit,&studioEvent[i].x,&studioEvent[i].y,&studioEvent[i].z,&studioEvent[i].room)!=5)break;
  if(studioEvent[i].exit<=1)studioCount++;
  studioTotal++;
 }
 fclose(f);
 sysLogPrintf(0,"Studio mission loaded %d events",studioTotal);
}
// A door's model origin can be displaced along the opening. Match the
// doorway plane and floor, keeping separate floors independent.
bool studioDoorLocked(struct doorobj *door){
 if(!door||!door->base.prop)return false;
 struct coord p=door->base.prop->pos;
 for(int i=studioCount;i<studioTotal;i++){
  int type=studioEvent[i].exit;
  if(type<9||type>13||(type>9&&(studioSwitches&(1<<(type-10)))))continue;
  float dx=fabsf(p.x-studioEvent[i].x),dz=fabsf(p.z-studioEvent[i].z),dy=p.y-studioEvent[i].y;
  if(dy>=0&&dy<390&&(studioEvent[i].room?dx<35&&dz<145:dz<35&&dx<145))return true;
 }
 return false;
}
static void studioZones(void){
 if(!g_Vars.bond||g_Vars.currentplayer!=g_Vars.bond||!g_Vars.bond->prop||g_Vars.bond->isdead||g_InCutscene||lvIsPaused())return;
 struct coord p=g_Vars.bond->prop->pos;
 for(int i=studioCount;i<studioTotal;i++){
  int type=studioEvent[i].exit;
  if(studioUsed[i]||type<2||type>7)continue;
  float dx=p.x-studioEvent[i].x,dz=p.z-studioEvent[i].z,dy=p.y-studioEvent[i].y;
  if(dx*dx+dz*dz>10000||dy<0||dy>220)continue;
  const char *notice;
  if(type==2){
   float shield=playerGetShieldFrac();
   if(shield>=1)continue;
   playerSetShieldFrac(shield>.5f?1:shield+.5f);
   notice="Shield restored\n";
  }else if(type==3){
   int weapon=bgunGetWeaponNum(0);
   if(weapon<=0)continue;
   int ammo=bgunGetAmmoTypeForWeapon(weapon,FUNC_PRIMARY);
   if(ammo<=0||ammo>AMMOTYPE_PSYCHOSIS_KNIFE)continue;
   int cap=bgunGetCapacityByAmmotype(ammo);
   if(cap<=0||bgunGetAmmoCount(ammo)>=cap)continue;
   bgunSetAmmoQuantity(ammo,cap);
   notice="Ammo replenished\n";
  }else{
   studioSwitches|=1<<(type-4);
   notice="Doors unlocked\n";
  }
  studioUsed[i]=true;
  sysLogPrintf(0,"Studio trigger %d activated",type);
  hudmsgCreateWithFlags((char *)notice,HUDMSGTYPE_DEFAULT,HUDMSGFLAG_ONLYIFALIVE|HUDMSGFLAG_ALLOWDUPES);
 }
}
static bool studioReady(bool cleared){
 if(studioNext>=studioCount)return cleared;
 struct prop *player=g_Vars.bond->prop;
 if(!player)return false;
 const int i=studioNext;
 if(studioEvent[i].exit&&!cleared)return false;
 float dx=studioEvent[i].x-player->pos.x,dz=studioEvent[i].z-player->pos.z,dy=player->pos.y-studioEvent[i].y;
 if(dx*dx+dz*dz<=150*150&&dy>=-10&&dy<=220){
  studioNext++;studioNotice=-1000;
  hudmsgCreateWithFlags(studioEvent[i].exit?"Extraction reached\n":"Checkpoint reached\n",HUDMSGTYPE_DEFAULT,HUDMSGFLAG_ONLYIFALIVE|HUDMSGFLAG_ALLOWDUPES);
 }else if(g_Vars.lvframe60-studioNotice>TICKS(240)){
  char notice[96];
  snprintf(notice,sizeof notice,"%s  %dm %s  %dm %s  Y %d cm\n",studioEvent[i].exit?"Extract":"Checkpoint",(int)(fabsf(dx)/100+.5f),dx<0?"W":"E",(int)(fabsf(dz)/100+.5f),dz<0?"N":"S",studioEvent[i].y);
  hudmsgCreateWithFlags(notice,HUDMSGTYPE_DEFAULT,HUDMSGFLAG_ONLYIFALIVE|HUDMSGFLAG_ALLOWDUPES);
  studioNotice=g_Vars.lvframe60;
 }
 return cleared&&studioNext==studioCount;
}
