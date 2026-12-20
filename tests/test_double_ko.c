/* SIM_SCRIPT="_*400 home _*400 home". Link with --wrap=menu_run and --wrap=menu_confirm. */
#include "game/fight.h"
#include "game/play.h"
#include "game/battle.h"
#include "core/dex.h"
#include "gfx/menu.h"
#include <assert.h>
#include <stdio.h>
RunStats run_stats;
static int asks, picks;
bool __wrap_menu_confirm(const char *msg,bool *stop){asks++;return false;}
int __wrap_menu_run(Menu *m,bool *stop){picks++;return m->cursor;}
int main(void){
 static Battle b;
 Trainer t={0};
 unsigned seed=42;
 dex.choice=1;
 t.team.count=3;
 for(int k=0;k<3;k++)t.team.mon[k]=trainer_starter(k,&seed);
 for(int both=0;both<=1;both++){
   battle_start(&b,&t.team,&t.team,"Test",seed,false,false);
   b.nevents=0;
   battle_active(&b,1)->hp=0;
   if(both)battle_active(&b,0)->hp=0;
   asks=picks=0;
   fight_run(&b,&t,1);
   printf("both=%d asks=%d mandatory=%d\n",both,asks,picks);
   assert(asks==1-both && picks==both);
 }
}
