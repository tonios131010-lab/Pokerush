#include <assert.h>
#include <stdio.h>
#include <eadk.h>
#include "platform/app.h"
#include "../src/game/play.c"
const char eadk_app_name[]="PokeRush";
const uint32_t eadk_api_level=0;
int main(void){
  app_begin();
  dex_load();dex.tuto=1;settings_apply();
  input_title_prompt(ask_exit);
  rng=151254;
  run_stats.seed=rng;
  run.battle=1;run.team.count=1;
  run.team.mon[0]=trainer_build(SPECIES_CHARIZARD,ARCH_BALANCED,10,false,&rng);
  run.seed=rng;run.money=400;
  assert(save_all());
  run.battle=9;run.money=5000;
  run.trainer_seed=trainer_stage_seed(10,run_stats.seed);
  Trainer t;unsigned seed=run.trainer_seed;
  trainer_make(&t,10,&run.team,&seed);
  draft(9,-1,&t,980,NULL,0);
  assert(quit && input_take_title());
  Run got;RunStats st;Preparation pr;
  assert(save_read(&got,&st) && got.battle==1 && got.money==400);
  assert(resume_read(&got,&st,&pr) && got.battle==10 && got.money==5000);
  assert(pr.open && pr.won==9 && pr.gain==980);
  assert(!memcmp(&got,&run,sizeof got));
  puts("Draft 9 -> 10 OK");
  return app_end();
}
