/* Launch twice per power and milestone, in distinct host processes. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "game/trainer.h"
#include "game/battle.h"
#include "core/save.h"
#include "platform/storage.h"
int main(int argc,char **argv){
 assert(argc==4);
 int power=atoi(argv[1]),won=atoi(argv[2]),write=atoi(argv[3]);
 for(int slot=0;slot<SAVE_SLOTS;slot++){
  save_select(slot);
  unsigned seed=151254+slot;
  trainer_difficulty=slot;
  Run r={.battle=next_round(won),.flags=(power<<5)|(slot<<RUN_DIFF_SHIFT)|RUN_MEGA|(slot==1?RUN_SPECIAL_SOLD:0)|(won>=100?RUN_CHAMPION_BEATEN:0),.money=934721};
  RunStats stats={.seed=seed,.damage=998127,.turns=60000,.taken=555666,.uses=212};
  r.trainer_seed=trainer_stage_seed(r.battle,seed);
  int species[]={SPECIES_CHARIZARD,SPECIES_PIKACHU,SPECIES_EEVEE,SPECIES_GENGAR,SPECIES_GARCHOMP,SPECIES_LUCARIO};
  r.team.count=6;
  for(int j=0;j<6;j++){
    Pokemon *p=&r.team.mon[j];
    *p=trainer_build(species[j],ARCH_BALANCED,10,false,&seed);
    p->shiny=j==slot;
    p->gmax=power==POWER_MAX&&giant_id(p->species);
    if(power==POWER_TERA)p->tera_choice=TYPE_WATER+1;
    p->item=power==POWER_Z?z_default(p):power==POWER_TERA?ITEM_LEFTOVERS:power==POWER_MAX?ITEM_MAX_SPD:j?ITEM_LEFTOVERS:ITEM_CHARIZARDITE_X;
    r.bag[j]=p->item;
  }
  r.seed=seed;
  r.reward=power==POWER_Z?25:1;
  if(power==POWER_MAX){r.team.mon[0].g_pause=1;r.team.mon[0].gmax=0;r.team.mon[0].starter_g=1;}
  if(write){assert(save_write(&r,&stats));continue;}
  Run got;RunStats st;
  assert(save_read(&got,&st));
  assert(!memcmp(&r,&got,sizeof r)&&!memcmp(&stats,&st,sizeof st));
  Trainer expected,loaded;
  trainer_stage(&expected,r.battle,&r.team,stats.seed);
  unsigned replay=got.trainer_seed;
  trainer_make(&loaded,got.battle,&got.team,&replay);
  assert(!memcmp(&expected.team,&loaded.team,sizeof expected.team));
  assert(expected.boss==loaded.boss&&expected.wild==loaded.wild);
  if(won==65535)assert(r.battle==65406);
 }
 return 0;
}
