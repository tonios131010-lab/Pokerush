/* Version PC : montre directement les écrans hors combat et un combat avec Méga-Évolution, pour les
 * captures (SIM_SCRIPT) sans avoir à gagner les combats. Compilé à la place de src/main.c. */
#include <eadk.h>
#include <stdlib.h>
#include <string.h>
#include "core/rng.h"
#include "data.h"
#include "game/battle.h"
#include "game/fight.h"
#include "game/screens.h"
#include "game/trainer.h"
#include "game/meta.h"
#include "core/dex.h"
#include "gfx/menu.h"
#include "platform/app.h"

const char eadk_app_name[] = "PokeRush";
const uint32_t eadk_api_level = 0;

int main(void) {
  app_begin();
  bool quit = false;
  uint32_t rng = 1234;
  Team team = {0};
  uint16_t sp[6] = {SPECIES_CHARIZARD, SPECIES_GARDEVOIR, SPECIES_GARCHOMP, SPECIES_LUCARIO, SPECIES_FROSMOTH, SPECIES_CERULEDGE};
  for (int i = 0; i < 6; i++) team.mon[team.count++] = trainer_build(sp[i], 0, 9, true, &rng);
  team.mon[0].item = species_stone(SPECIES_CHARIZARD);
  team.mon[1].shiny = 1;
  Pokemon offers[5];
  const char *flags = getenv("DEMO");
  /* le POKéMON secret seulement sur demande (C) : les captures publiques ne le montrent pas */
  uint16_t offer_sp[5] = {SPECIES_RAYQUAZA, SPECIES_DRAGAPULT, SPECIES_GHOLDENGO, SPECIES_SALAMENCE,
                          flags && strchr(flags, 'C') ? SPECIES_CLAUDE_CODE : SPECIES_TINKATON};
  for (int i = 0; i < 5; i++) offers[i] = trainer_build(offer_sp[i], 0, 7, false, &rng);
  offers[1].shiny = 1;
  int cursor = 1;
  const char *demo = getenv("DEMO");
  dex_load();
  if (demo && strchr(demo, 'E')) lang = 1; /* les écrans en anglais */
  if (demo && strchr(demo, 'T')) {
    Run saved = {.battle = 37, .team = team};
    dex.best = 105;
    screen_title(strchr(demo, 'S') ? &saved : NULL, &quit);
  }
  if (demo && strchr(demo, 'P')) screen_starter(164, POWER_MEGA, (Pokemon[3]){0}, &quit);
  if (demo && strchr(demo, 'D')) {
    for (int i = 0; i < 32; i++) {
      if (i % 5) dex_see(i);
      if (i % 3) dex_own(i, i == 2);
    }
    screen_dex(&quit);
  }
  if (demo && strchr(demo, 'U')) tutorial(&quit);
  if (demo && strchr(demo, 'G')) seed_entry(&rng, &quit);
  if (demo && strchr(demo, 'Q')) {
    const char *names[] = {L("FACILE", "EASY"), L("NORMAL", "NORMAL"), L("DIFFICILE", "HARD")};
    const char *why[] = {"...", L("6 adversaires au combat 20. Difficulté classique.", "6 opponents by battle 20. Standard difficulty."), "..."};
    Menu m = {.title = L("Difficulté", "Difficulty"), .items = names, .descs = why, .n = 3, .cursor = 1};
    menu_run(&m, &quit);
  }
  if (demo && strchr(demo, 'r')) {
    static Trainer next;
    int cat = 0;
    trainer_make(&next, 21, &team, &rng);
    Run r = {.team=team,.battle=20,.money=9350};
    screen_reward(offers,&r,&next,2650,&cat,&quit);
  }
  if(demo && strchr(demo,'W')) {
    uint32_t cost=0;
    screen_training(&team.mon[0],4850,&cost,66,&quit);
  }
  if(demo && strchr(demo,'Y')) {
    Run run={.team=team,.battle=10,.money=9350};
    uint8_t stock[3];
    stone_draw(stock,10,42);
    int index=0;
    screen_shop(stock,3,&run,true,&index,&quit);
  }
  if(demo && strchr(demo,'L')) {
    uint16_t ids[128];
    const SpeciesInfo *s=pokemon_species(&team.mon[0]);
    for(int i=0;i<s->learn_cnt;i++) ids[i]=species_learnset(s,i);
    screen_learn(ids,s->learn_cnt,&quit);
  }
  if (demo && strchr(demo, 'a')) screen_achievements(&quit);
  if (demo && strchr(demo, 's')) screen_settings(&quit);
  if (demo && strchr(demo, 'h')) {
    Run r = {0};
    RunStats st = {1234, 56, 7, 2, 1, 0xC0FFEE42};
    r.battle = 100, r.team = team;
    hall_of_fame(&r, &st, "HALL OF FAME", &quit);
  }
  if (demo && strchr(demo, 'e')) ending(&team, &quit);
  if (!demo || strchr(demo, 'd')) {
    static Trainer next;
    trainer_make(&next, 21, &team, &rng);
    screen_draft(offers, 5, &team, &next, &cursor, &quit);
  }
  if (!demo || strchr(demo, 't')) screen_team("Votre équipe", &team, &quit);
  if (!demo || strchr(demo, 'm')) {
    const SpeciesInfo *s = &species_info[SPECIES_GARCHOMP];
    uint16_t ids[128];
    for (int i = 0; i < s->learn_cnt; i++) ids[i] = species_learnset(s, (uint8_t)i);
    screen_moves("Apprendre quelle attaque ?", ids, s->learn_cnt, &quit);
  }
  if (demo && strchr(demo, 'v')) { /* duo : l'écran avant le combat, puis le combat à 2 contre 2 */
    static Battle b;
    static Trainer t;
    trainer_make(&t, 60, &team, &rng);
    uint8_t pick[TEAM_MAX];
    int n = screen_preview(&team, &t, pick, &quit);
    if (n) {
      Team mine = team, theirs;
      mine.count = (uint8_t)n;
      for (int k = 0; k < n; k++) mine.mon[k] = team.mon[pick[k]];
      trainer_bring(&t, &mine, 4, &theirs);
      battle_start_ex(&b, &mine, &theirs, t.name, 5, true, t.mega, true);
      b.foe_skill = t.skill;
      fight_run(&b, &t, 60);
    }
  }
  if (demo && strchr(demo, 'f')) { /* formes à objet (Zacian, Giratina, Arceus) et animation de face */
    static Battle b;
    static Trainer t;
    Team me = {0};
    me.mon[me.count++] = trainer_build(SPECIES_ZACIAN_HERO, 0, 9, true, &rng);
    me.mon[me.count++] = trainer_build(SPECIES_KYOGRE, 0, 9, true, &rng);
    trainer_make(&t, 50, &me, &rng);
    t.team.count = 0;
    t.team.mon[t.team.count++] = trainer_build(SPECIES_GIRATINA_ALTERED, 0, 9, true, &rng);
    t.team.mon[t.team.count++] = trainer_build(SPECIES_ARCEUS_NORMAL, 0, 9, true, &rng);
    battle_start(&b, &me, &t.team, t.name, 7, false, false);
    b.foe_skill = t.skill;
    fight_run(&b, &t, 50);
  }
  if (!demo || strchr(demo, 'b')) {
    static Battle b;
    static Trainer t;
    trainer_make(&t, 96, &team, &rng);
    battle_start(&b, &team, &t.team, t.name, 99, true, t.mega);
    b.foe_skill = t.skill;
    fight_run(&b, &t, 96);
  }
  return app_end();
}
