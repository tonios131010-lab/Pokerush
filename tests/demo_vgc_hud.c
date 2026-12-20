#include <eadk.h>
#include <stdlib.h>
#include "data.h"
#include "game/battle.h"
#include "gfx/ui.h"

int main(void) {
  BattleView view = {
    .doubles = true, .number = 18, .choosing = 0, .aim = 1,
    .tag = {255, 4, 255, 32}, .shown = -1,
    .text = "Choisissez une cible.",
    .mon = {
      {SPECIES_CHARIZARD, true, "DRACAUFEU", 137, 200, STATUS_BURN},
      {SPECIES_GARCHOMP, false, "CARCHACROK", 41, 200, STATUS_TOXIC},
      {SPECIES_GARDEVOIR, false, "GARDEVOIR", 178, 200, 0},
      {SPECIES_TINKATON, false, "FORGERETTE", 100, 200, STATUS_PARALYSIS},
    },
  };
  if (getenv("LONG_LABELS")) {
    view.mon[0].species=SPECIES_CHARIZARD_MEGA_X;
    view.moves_menu=true;
    view.moves[0] = (MoveSlot){"VAPEUR FÉÉRIQUE", "Peut rendre confus", 10, 10, TYPE_FAIRY, CATEGORY_SPECIAL, 100, 100, 16};
    view.moves[1] = (MoveSlot){"TYPHON HIVERNAL", NULL, 5, 5, TYPE_ICE, CATEGORY_SPECIAL, 100, 80, 16};
    view.moves[2] = (MoveSlot){"TEMPÊTE FLORALE", NULL, 10, 10, TYPE_GRASS, CATEGORY_PHYSICAL, 90, 100, 16};
    view.moves[3] = (MoveSlot){"RAFALE ÉCAILLES", NULL, 10, 10, TYPE_DRAGON, CATEGORY_PHYSICAL, 25, 90, 16};
  }
  ui_draw_battle(&view);
  (void)eadk_keyboard_scan(); /* SIM_SCRIPT=shot:vgc _ captures the rendered screen. */
  return 0;
}
