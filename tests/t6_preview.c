#include <eadk.h>
#include "platform/app.h"
#include "../src/game/screens.c"
const char eadk_app_name[]="PokeRush";
const uint32_t eadk_api_level=0;
int main(void){
  app_begin();dex_load();settings_apply();
  bool q=false;
  Run r={.battle=20,.money=6410,.flags=POWER_TERA<<5};
  Pokemon p[4][3]={0};
  for(int j=0;j<4;j++){
    power_starters(421,j,p[j]);
    guide_show((Guide){.p=p[j],.path=j},&q);
    r.team.mon[j]=p[j][0];
  }
  r.team.count=4;
  guide_show((Guide){.p=p[1],.path=1,.page=1},&q);
  guide_compare_team(p[2],p[0],&q);
  Battle b={.weather=WEATHER_SUN,.weather_turns=3,.trick_room=2};
  b.side[0].count=b.side[1].count=1;b.side[0].team[0].max_turns=2;b.side[0].reflect=2;b.side[1].tailwind=3;b.side[1].veil=2;
  guide_combat(&b,&q);
  Trainer t;for(int i=1;i<100;i++){trainer_stage(&t,20,&r.team,i);trainer_power(&t,POWER_TERA);int done=0;for(int j=0;j<t.team.count;j++)done+=!!t.team.mon[j].tera_choice;if(done)break;}
  guide_show((Guide){.foe=&t,.run=&r},&q);
  recap_items[0]=ITEM_LEFTOVERS;
  guide_summary(&r,t.name,20,1720,1,2,&q);
  int c=0;
  uint16_t stock[]={starter_signature(p[3][0].species),ITEM_NORMALIUM_Z,ITEM_PIKANIUM_Z};
  r.flags=POWER_Z<<5;r.bag[0]=stock[0];
  screen_shop(stock,3,&r,true,&c,&q);
  screen_settings(&q);
  guide_path=POWER_MAX;
  screen_starter(421,POWER_MAX,p[2],&q);
  screen_team("ÉQUIPE",&r.team,&q);
  return 0;
}
