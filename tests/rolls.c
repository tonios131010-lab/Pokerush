#include <stdio.h>
#include "game/battle.h"
#include "data.h"
int main(void) {
  static Battle b;
  int pairs[][2] = {
      {SPECIES_CHARIZARD, SPECIES_VENUSAUR}, {SPECIES_SNORLAX, SPECIES_BLASTOISE}, {SPECIES_GARCHOMP, SPECIES_ZAPDOS}};
  int items[] = {0, ITEM_LIFE_ORB, ITEM_CHOICE_BAND, ITEM_CHOICE_SPECS, ITEM_EXPERT_BELT};
  for (int p = 0; p < 3; p++)
    for (int i = 0; i < 20; i++) {
      Team x = {.count = 1}, y = {.count = 1};
      x.mon[0].species = pairs[p][0];
      y.mon[0].species = pairs[p][1];
      x.mon[0].item = items[i<5?i:(i==17||i==18?1:0)];
      battle_start(&b, &x, &y, "ref", 42, 0, 0);
      battle_active(&b, 0)->ability = battle_active(&b, 1)->ability = 0;
      if(i>=5 && i<=8)b.weather=i-4,b.weather_turns=5;
      if(i>=9 && i<=12)b.terrain=i-8,b.terrain_turns=5;
      if(i==13 || i==17)b.side[1].reflect=b.side[1].light_screen=5;
      if(i==14 || i==18)battle_active(&b,1)->ability=ABILITY_MULTISCALE;
      if(i==15)battle_active(&b,0)->ability=ABILITY_ADAPTABILITY;
      if(i==16)battle_active(&b,0)->ability=ABILITY_TECHNICIAN;
      if(i==19)battle_active(&b,1)->ability=ABILITY_FILTER;
      for (int m = 1; m < NUM_MOVES; m++)
        if (move_info[m].power) {
          printf("%d %d %d", p, i, m);
          for (int r = 85; r <= 100; r++) {
            uint8_t e;
            printf(" %d", battle_estimate(&b, 0, m, r, &e));
          }
          puts("");
        }
    }
}
