#include <stdio.h>
#include "data.h"
int main(void){
 for(lang=0;lang<2;lang++){
  for(int j=0;j<NUM_MOVES;j++)puts(move_name(j));
  for(int j=0;j<NUM_SPECIES;j++){
   const SpeciesInfo *s=&species_info[j];
   printf("%s;",species_name(j));
   for(int k=0;k<s->learn_cnt;k++)printf("%d,",species_learnset(s,k));
   puts("");
  }
 }
}
