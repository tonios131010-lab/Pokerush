/* Scénario d'intégration isolé. Le script de touches est fourni par tools/test_shop.py. */
#include <eadk.h>
#include <stdio.h>
#include "platform/app.h"
#include "../src/game/play.c"
const char eadk_app_name[]="PokeRush";
const uint32_t eadk_api_level=0;
#define CHECK(test) do { if(quit || !(test)) { printf("Erreur ligne %d\n",__LINE__);return 1; } } while(0)
int main(void) {
  app_begin();
  dex_load();dex.reserved[0]=255;
  settings_apply();
  run_stats.seed=42;
  run.battle=9;
  run.money=50000;
  run.team.count=1;
  uint32_t seed=run_stats.seed;
  run.team.mon[0]=trainer_starter(1,&seed);
  bool sold=false;
  shop(true,&sold);
  CHECK(!sold && run.money==50000);
  run.battle=10;
  uint8_t stock[3];
  stone_draw(stock,10,run_stats.seed);
  shop(true,&sold);
  CHECK(sold && run.bag[0]==stock[1] && run.money==50000-shop_price(stock[1],10));
  unsigned paid=run.money;
  shop(true,&sold);
  CHECK(!run.bag[1] && run.money==paid);
  run.battle++; sold=false;
  shop(true,&sold);
  CHECK(!sold && run.money==paid);
  for(int i=0;i<BAG_MAX;i++)run.bag[i]=ITEM_LEFTOVERS;
  shop(true,&sold);
  CHECK(!sold && run.money==paid && run.bag[0]==ITEM_LEFTOVERS);
  memset(run.bag,0,sizeof run.bag);
  train();
  CHECK(training_get(&run.team.mon[0],STAT_HP)==8 && run.money==paid-8*PR_STAT_COST);
  CHECK(save_write(&run,&run_stats));
  Run loaded;
  CHECK(save_read(&loaded,NULL) && !memcmp(&run,&loaded,sizeof run));
  puts("OK · verrou, limite, annulation, sac plein, entraînement et sauvegarde");
  return app_end();
}
