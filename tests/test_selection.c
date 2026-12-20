#include <stdio.h>
#include "data.h"
#include "game/trainer.h"
#include "game/battle.h"
static int has(Team *t,int path){
 int k=0;
 for(int i=0;i<t->count;i++){
 Pokemon*p=t->mon+i;
 k+=path==POWER_Z?z_usable(p,p->item):path==POWER_MEGA?mega_form(p->species,p->item)>=0:path==POWER_MAX?p->gmax:p->tera_choice!=0;
 }
 return k;
}
int main(){
 int failed=0;
 trainer_difficulty=DIFF_NORMAL;
 Team me={.count=3};power_starters(421,POWER_MAX,me.mon);
 int yes[4][2]={0},miss[4][2]={0},zero[2]={0},total[2]={0};
 for(int seed=1;seed<=4;seed++)for(int n=11;n<=240;n++){
 Trainer a;trainer_stage(&a,n,&me,seed);
 if(a.wild)continue;
 int boss=a.boss;total[boss]++;
 for(int j=0;j<4;j++){
 Trainer t=a;trainer_power(&t,j);Team b={0};trainer_bring(&t,&me,4,&b);
 if(!has(&t.team,j)){if(j==POWER_Z)zero[boss]++;continue;}
 yes[j][boss]++;
 if(!has(&b,j) && ++miss[j][boss]<4)printf("absent power=%d boss=%d seed=%d n=%d %s\n",j,boss,seed,n,a.name);
 }}
 for(int k=0;k<2;k++){
 printf("boss=%d zeroZ=%d/%d\n",k,zero[k],total[k]);
 failed+=zero[k];for(int j=0;j<4;j++)failed+=miss[j][k];
 for(int j=0;j<4;j++)printf("power=%d lost=%d/%d\n",j,miss[j][k],yes[j][k]);}
return failed!=0;
}
