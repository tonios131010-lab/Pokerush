#define main lab_main
#include "lab.c"
#undef main
int main(void){
 trainer_difficulty=1;
 for(power=0;power<4;power++){
  int count=0,used=0;
  for(int n=11;n<=110;n++){
   Trainer user={0},t;
   unsigned seed=421+n;
   user.team.count=4;
   for(int j=0;j<4;j++)user.team.mon[j]=trainer_starter(j,&seed);
   trainer_stage(&t,n,&user.team,seed);
   if(t.wild)continue;
   trainer_power(&t,power);
   play(&user.team,&t.team,false,false,false,t.mega,8,t.skill,seed,false,t.opening);
   count++;used+=battle.side[1].mega_used;
  }
  printf("power %d: %d / %d\n",power,used,count);
 }
 return errors!=0;
}
