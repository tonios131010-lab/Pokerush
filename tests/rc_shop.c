#include "data.h"
#include "game/battle.h"
#include "game/trainer.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 int eligible=0;
 for(unsigned i=0;i<ROSTER_SIZE;i++){
  int sp=roster_species(i);
  unsigned seed=13;
  Team team={.count=1};
  Pokemon *p=&team.mon[0];
  *p=trainer_build(sp,ARCH_BALANCED,10,false,&seed);
  int mega=power_gift(&team,POWER_MEGA);
  int z=power_gift(&team,POWER_Z);
  int t=power_gift(&team,POWER_TERA);
  assert(power_gift(&team,POWER_MAX)==ITEM_MAX_ATK);
  assert(z_usable(p,z));
  assert(t==ITEM_NONE);
  if(!mega)continue;
  eligible++;
  assert(mega_form(sp,mega)>=0);
  for(int n=10;n<=130;n++){
   uint16_t stock[NUM_ITEMS];
   power_stock(stock,POWER_MEGA,n,seed);
   team_stones(stock,&team,n,seed);
   assert(stock[0]!=stock[1] && stock[1]!=stock[2] && stock[0]!=stock[2]);
   assert(mega_form(sp,stock[0])>=0 || mega_form(sp,stock[1])>=0 || mega_form(sp,stock[2])>=0);
  }
 }
 printf("%d eligible species %d roster tested\n",eligible,ROSTER_SIZE);
}
