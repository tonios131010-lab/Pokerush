#include "data.h"
#include "gfx/widgets.h"
#include "game/movetext.h"
#include "game/battle.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
int main(void){
 for(lang=0;lang<2;lang++){
  int count=0,labels=0;
  for(int m=1;m<NUM_MOVES;m++){
   char desc[MOVETEXT_BYTES];
   move_description(m,desc);
   assert(strlen(desc)<MOVETEXT_BYTES);
   if(text_width(&font_small,desc)>152){printf("%s: %s\n",move_name(m),desc);count++;}
   if(text_width(&font_small,move_name(m))>90)labels++;
  }
  printf("lang %d wide=%d labels=%d\n",lang,count,labels);
  for(int j=1;j<=33;j++)assert(strlen(giant_name(j,1))+3<=MOVETEXT_BYTES);
 }
}
