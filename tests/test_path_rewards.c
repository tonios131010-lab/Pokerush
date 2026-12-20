#include <assert.h>
#include <stdio.h>
#include <eadk.h>
#include "platform/app.h"
#include "../src/game/play.c"
const char eadk_app_name[]="PokeRush";
const uint32_t eadk_api_level=0;
int main(void){
  app_begin();
  dex_load();settings_apply();
  run_stats.seed=rng=421;
  for(int mode=0;mode<4;mode++){
    run=(Run){.flags=mode<<5,.battle=10,.team.count=3};
    power_starters(rng,mode,run.team.mon);
    int id=starter_signature(run.team.mon[0].species);
    if(mode==POWER_Z)run.reward=id-ITEM_PIKANIUM_Z+1;
    unlock_path();
    assert(!quit && (run.flags&RUN_MEGA));
    if(mode==POWER_MEGA)assert(!run.reward && run.bag[0] && item_info[run.bag[0]].effect==ITEM_EFFECT_MEGA_STONE);
    if(mode==POWER_TERA)assert(path_price(&run,ITEM_NORMAL_TERA_SHARD)==2000);
    if(mode==POWER_MAX){
      assert(run.team.mon[0].gmax && run.bag[0]==ITEM_MAX_ATK);
      toggle_factor();
      assert(run.team.mon[0].g_pause && !run.team.mon[0].gmax);
      toggle_factor();assert(run.team.mon[0].gmax);
    }
    if(mode==POWER_Z)assert(run.bag[0]==id && z_usable(run.team.mon,id));
    assert(save_write(&run,&run_stats));
    Run saved;assert(save_read(&saved,NULL) && !memcmp(&saved,&run,sizeof run));
    printf("reward %d OK\n",mode);
  }
  trainer_pre_evolutions=true;
  run=(Run){.team.count=1};
  run.team.mon[0]=trainer_build(SPECIES_CHARMANDER,0,8,false,&rng);
  evolve_team();assert(run.team.mon[0].species==SPECIES_CHARMELEON);
  evolve_team();assert(run.team.mon[0].species==SPECIES_CHARIZARD);
  puts("evolution OK");return app_end();
}
