#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "data.h"
#include "game/ai.h"
#include "game/trainer.h"
#include "core/rng.h"
int main(void){
  for(int mode=0;mode<4;mode++){
    int seen[NUM_SPECIES]={0},count=0;
    for(int seed=1;seed<=1024;seed++){
      Pokemon trio[3]={0},again[3]={0};
      power_starters(seed,mode,trio);
      power_starters(seed,mode,again);
      assert(!memcmp(trio,again,sizeof trio));
      for(int j=0;j<3;j++){
        Pokemon p=trio[j];int sp=p.species;
        assert(sp!=trio[(j+1)%3].species && !p.gmax);
        if(!seen[sp]++)count++;
        if(mode==POWER_MEGA)assert(mega_form(sp,species_stone(sp))>=0);
        if(mode==POWER_Z)assert(starter_signature(sp)&&z_usable(&p,starter_signature(sp)));
        if(mode==POWER_MAX){
          assert(p.starter_g && giant_id(sp));
          p.gmax=1;int ok=0;
          for(int k=0;k<4;k++){
            int id=pokemon_move(&p,k);
            if(id && !move_is_status(&move_info[id]) && giant_move(&p,move_info[id].type))ok++;
          }
          if(!ok)printf("No G move %s\n",species_name(sp));
          assert(ok);
        }
        if(mode==POWER_TERA)assert(tera_type(&p)!=species_info[sp].type1 && tera_type(&p)!=species_info[sp].type2);
      }
    }
    printf("path %d: %d distinct starters\n",mode,count);
  }
  trainer_difficulty=DIFF_NORMAL;
  uint32_t r=421;
  Team me={.count=3};
  power_starters(r,POWER_MAX,me.mon);
  for(int n=1;n<=260;n++){
    Trainer base;trainer_stage(&base,n,&me,r);
    for(int mode=0;mode<4;mode++){
      Trainer t=base;trainer_power(&t,mode);
      int g=0,z=0;
      for(int i=0;i<t.team.count;i++){
        Pokemon p=t.team.mon[i];
        g+=p.gmax;z+=z_usable(&p,p.item);
        assert(training_sum(&p)<=66);
      }
      assert(g<=1 && (!g || (mode==POWER_MAX && n>10)));
      assert(z<=(t.boss?2:1));
      if(n>10 && mode==POWER_MEGA && t.boss && !t.mega)printf("No Mega boss %d\n",n);
      if(t.team.count<2)continue;
      static Battle b;Action a[4]={0};
      battle_start_ex(&b,&me,&t.team,"T",r,1,t.mega,1);
      b.power=mode;b.foe_skill=t.skill;
      ai_pair(&b,1,a);
      assert(!a[1].mega || !a[3].mega);
    }
    Pokemon offers[5];
    trainer_offers(offers,1000,-1,&me,&r);
    int legends=0;for(int j=0;j<5;j++)legends+=species_info[offers[j].species].legendary;
    assert(legends<=3);
    Run run={.flags=POWER_MAX<<5,.team=me};
    path_offers(&run,offers,15,r);
    int on=0;for(int j=0;j<5;j++)on+=offers[j].gmax;
    assert(on);
  }
  puts("paths OK");
}
