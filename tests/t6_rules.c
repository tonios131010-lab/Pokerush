#include <stdio.h>
#include <assert.h>
#include "data.h"
#include "game/trainer.h"
#include "game/battle.h"
#include "core/save.h"
int main(void){
  trainer_difficulty=DIFF_NORMAL;
  for(int mode=0;mode<4;mode++){
    Trainer t;trainer_stage(&t,20,NULL,421);trainer_power(&t,mode);
    Team old=t.team;
    trainer_solo_adjust(&t.team,20);
    int removed=0;
    for(int i=0;i<t.team.count;i++){
      assert(old.mon[i].species==t.team.mon[i].species);
      if(old.mon[i].item!=t.team.mon[i].item){
        assert(!z_usable(&old.mon[i],old.mon[i].item));
        assert(mega_form(old.mon[i].species,old.mon[i].item)<0);
        removed++;
      }
    }
    assert(removed==1);
    Run r={.battle=100,.team=t.team,.flags=(mode<<5)|RUN_MEGA,.reward=mode==POWER_Z?31:16};
    RunStats stats={.seed=421};
    int berry=ITEM_SITRUS_BERRY;
    assert(voucher(&r)==2000);
    int cost=shop_price(berry,100);
    assert(cost>0 && cost<2000 && !path_price(&r,berry));
    spend_voucher(&r,berry);
    assert(voucher(&r)+r.money==2000-cost);
    assert(save_write(&r,&stats));
    Run saved;assert(save_read(&saved,NULL));
    assert(voucher(&saved)==voucher(&r));
    assert(path_price(&saved,ITEM_MAX_SOUP)==shop_price(ITEM_MAX_SOUP,100)-voucher(&saved));
    spend_voucher(&saved,ITEM_MAX_SOUP);
    assert(!voucher(&saved));
    printf("path %d, stage 20 one removal, voucher %u + %u P after %d P, reload OK\n",mode,voucher(&r),r.money,cost);
  }
}
