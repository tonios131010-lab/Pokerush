/* Tests des dresseurs et de l'IA (make test) : équipes générées valides à tous les stades de la
 * partie, combats fixes (starter, Champions, Conseil 4, Maître), méga-gemmes, butin, et une IA
 * experte qui bat nettement une IA débutante à équipes égales. */
#include <stdio.h>
#include <string.h>
#include "assets.h"
#include "core/rng.h"
#include "data.h"
#include "game/ai.h"
#include "game/battle.h"
#include "game/trainer.h"

static int failures;
#define CHECK(c)                                                        \
  do {                                                                  \
    if (!(c)) printf("ECHEC ligne %d : %s\n", __LINE__, #c), failures++; \
  } while (0)

static bool learns(uint16_t sp, uint16_t move) {
  const SpeciesInfo *s = &species_info[sp];
  for (uint8_t i = 0; i < s->learn_cnt; i++)
    if (species_learnset(s, i) == move) return true;
  return false;
}

static bool is_type(uint16_t sp, uint8_t t) { return species_info[sp].type1 == t || species_info[sp].type2 == t; }

static void test_decisions(void) {
  static Battle bt;
  Team one = {.count = 1, .mon = {{.species = SPECIES_VICTINI}}};
  pokemon_set_move(&one.mon[0], 0, MOVE_V_CREATE);
  Team two = {.count = 2, .mon = {{.species = SPECIES_SNORLAX}, {.species = SPECIES_SCIZOR}}};
  pokemon_set_move(&two.mon[1], 0, MOVE_PROTECT);
  battle_start(&bt, &one, &two, "J2", 7, false, false);
  battle_active(&bt, 1)->hp = 0;
  /* L'unique remplaçant est très vulnérable (score inférieur à -9999). */
  CHECK(battle_must_replace(&bt, 1));
  CHECK(ai_replacement(&bt, 1) == 1);
  battle_send(&bt, 1, ai_replacement(&bt, 1));
  CHECK(!battle_must_replace(&bt, 1));

  Team a = {.count = 2, .mon = {{.species = SPECIES_SNORLAX}, {.species = SPECIES_BLASTOISE}}};
  pokemon_set_move(&a.mon[1], 0, MOVE_WATER_PLEDGE);
  Team b = {.count = 2, .mon = {{.species = SPECIES_CHARIZARD}, {.species = SPECIES_VENUSAUR}}};
  battle_start_ex(&bt, &a, &b, "J2", 7, false, false, true);
  bt.foe_skill = 10;
  CHECK(ai_choose(&bt, 2).aim == 1);
  battle_start_ex(&bt, &b, &a, "J2", 7, false, false, true);
  bt.foe_skill = 10;
  CHECK(ai_choose(&bt, 3).aim == 0);
  one.mon[0].species=SPECIES_SHEDINJA;
  pokemon_set_move(&two.mon[0],0,MOVE_WATER_GUN);
  pokemon_set_move(&two.mon[1],0,MOVE_FLAMETHROWER);
  battle_start(&bt,&one,&two,"J2",7,false,false);
  bt.foe_skill=10;
  Action answer=ai_choose(&bt,SIDE_FOE);
  CHECK(answer.kind==ACT_SWITCH && answer.index==1);
  pokemon_set_move(&two.mon[0],1,MOVE_TOXIC);
  battle_start(&bt,&one,&two,"J2",7,false,false);
  bt.foe_skill=10;
  answer=ai_choose(&bt,SIDE_FOE);
  CHECK(answer.kind==ACT_MOVE && answer.index==1);
  one.mon[0].species=SPECIES_VENUSAUR;
  pokemon_set_move(&two.mon[0],1,MOVE_SPORE);
  battle_start(&bt,&one,&two,"J2",7,false,false);
  bt.foe_skill=10;
  CHECK(ai_choose(&bt,SIDE_FOE).index==0);
  battle_active(&bt,0)->ability=ABILITY_MAGIC_BOUNCE;
  pokemon_set_move(&battle_active(&bt,1)->p,1,MOVE_TOXIC);
  CHECK(ai_choose(&bt,SIDE_FOE).index==0);
}

static void test_teams(void) {
  uint32_t rng = 99;
  static Trainer t;
  int bad_team = 0, bad_move = 0, early_legend = 0, bad_leader = 0, bad_champion = 0, no_attack = 0, bad_mega = 0;
  int megas = 0, shinies = 0, mons = 0;
  for (int seed = 0; seed < 40; seed++)
    for (uint16_t n = 1; n <= 120; n++) {
      trainer_make(&t, n, NULL, &rng);
      if (!t.team.count || t.team.count > TEAM_MAX || !t.name[0] || strlen(t.name) >= sizeof t.name) bad_team++;
      bad_team += t.pic >= TRAINER_PIC_COUNT;
      bool holds_stone = false;
      for (int i = 0; i < t.team.count; i++) {
        const Pokemon *p = &t.team.mon[i];
        bool attack = false;
        mons++, shinies += p->shiny;
        CHECK(training_sum(p)<=TRAIN_TOTAL && (n>=10 || !p->training));
        for (int j = 0; j < i; j++) bad_team += t.team.mon[j].species == p->species;
        if (p->species >= NUM_SPECIES || pre_evolution(p->species) || p->item >= NUM_ITEMS || p->nature >= NUM_NATURES) bad_team++;
        if (p->species == SPECIES_CLAUDE_CODE) bad_team++; /* le POKéMON secret n'est que dans le draft */
        for (uint8_t k = 0; k < MOVES_MAX; k++) {
          uint16_t mv = pokemon_move(p, k);
          if (mv && !learns(p->species, mv)) bad_move++;
          attack |= mv && !move_is_status(&move_info[mv]);
        }
        no_attack += !attack;
        if (item_info[p->item].effect == ITEM_EFFECT_MEGA_STONE) {
          holds_stone = true;
          bad_mega += mega_form(p->species, p->item) < 0 || !t.mega;
        }
        if (n < 50 && !t.wild && species_info[p->species].legendary) early_legend++;
        bool leader = (n % 10 == 0 && n <= 80) || (n >= 96 && n <= 99);
        if (leader && !is_type(p->species, t.type) && !species_info[p->species].legendary) { if (bad_leader++ < 5) printf("  %d %s type %d : %s\n", n, t.name, t.type, species_name(p->species)); }
        if (n == 100 && !species_info[p->species].legendary) bad_champion++;
      }
      if (t.mega && !holds_stone) bad_mega++;
      megas += t.mega;
      if (n == 100 && t.team.count != 6) bad_champion++;
    }
  printf("dresseurs : %d équipes invalides, %d attaques non apprises, %d sans attaque, %d légendaires trop tôt, "
         "%d hors type chez les Champions, %d défauts du Maître, %d méga-gemmes fausses (%d dresseurs méga), "
         "%d chromatiques sur %d\n",
         bad_team, bad_move, no_attack, early_legend, bad_leader, bad_champion, bad_mega, megas, shinies, mons);
  CHECK(!bad_team && !bad_move && !no_attack && !early_legend && !bad_leader && !bad_champion && !bad_mega && megas > 100);

  /* combat 1 : le starter que celui du joueur bat, pour les 27 starters */
  for (int i = 0; i < STARTER_COUNT; i++) {
    Team me;
    memset(&me, 0, sizeof me);
    me.count = 1, me.mon[0].species = starter_species[i];
    trainer_make(&t, 1, &me, &rng);
    const SpeciesInfo *mine = &species_info[starter_species[i]], *theirs = &species_info[t.team.mon[0].species];
    CHECK(t.team.count == 1 && type_effect((uint8_t)mine->type1, (uint8_t)theirs->type1) == EFF_SUPER);
  }
  trainer_make(&t, 100, NULL, &rng);
  printf("combat 100 : %s, ", t.name);
  for (int i = 0; i < t.team.count; i++) printf("%s%s", species_name(t.team.mon[i].species), i + 1 < t.team.count ? ", " : "\n");

  /* Boutique, gains, butin anticipé et tirages nationaux. */
  Team me;
  memset(&me, 0, sizeof me);
  me.count = 2, me.mon[0].species = SPECIES_GARDEVOIR, me.mon[1].species = SPECIES_SNORLAX;
  trainer_make(&t, 20, &me, &rng);
  for(int p=0;p<4;p++) {
    uint16_t stock[NUM_ITEMS];
    CHECK(!power_stock(stock,p,9,42));
    int count=power_stock(stock,p,10,42);
    CHECK(count==(p==POWER_MEGA?3:p==POWER_TERA?19:p==POWER_MAX?5:43));
    for(int j=0;j<count;j++){
      int id=stock[j];
      CHECK(shop_unlock(id)==99);
      CHECK(p==POWER_MEGA ? item_info[id].effect==ITEM_EFFECT_MEGA_STONE :
            p==POWER_TERA ? (j==18?id==ITEM_TM_TERA_BLAST:id==ITEM_NORMAL_TERA_SHARD+j) : p==POWER_MAX ? id==(ITEM_MAX_ATK+j) : id==ITEM_NORMALIUM_Z+j);
    }
  }
  for(int sp=0;sp<NUM_BASE_SPECIES;sp++)if(species_stone(sp)){
    Team t={.count=1};t.mon[0].species=sp;
    uint16_t stock[NUM_ITEMS];
    power_stock(stock,POWER_MEGA,10,42);
    team_stones(stock,&t,10,42);
    CHECK(mega_form(sp,stock[0])>=0 || mega_form(sp,stock[1])>=0 || mega_form(sp,stock[2])>=0);
    CHECK(stock[0]!=stock[1] && stock[0]!=stock[2] && stock[1]!=stock[2]);
  }
  int counts[15]={0};
  for(int id=1;id<NUM_ITEMS;id++) if(shop_unlock(id)<15) counts[shop_unlock(id)]++;
  for(int i=0;i<15;i++) CHECK(counts[i]>0);
  for(unsigned n=1;n<=110;n++) {
    trainer_stage(&t,n,&me,42);
    uint32_t cash=prize(&t,n,42);
    CHECK(cash==prize(&t,n,42) && cash>0);
    uint8_t stones[3], again[3], starters[3];
    stone_draw(stones,n,42);
    stone_draw(again,n,42);
    CHECK(memcmp(stones,again,3)==0);
    starter_draw(n,starters);
    for(int j=0;j<3;j++) {
      CHECK(starters[j]<STARTER_COUNT && starters[j]%3==j);
      if(n<10) CHECK(!stones[j]);
      else CHECK(stones[j]!=stones[(j+1)%3] && item_info[stones[j]].effect==ITEM_EFFECT_MEGA_STONE);
    }
    for(int k=0;k<60;k++) {
      int id=trainer_loot(&t,n,&me,n>=10,&rng);
      CHECK(!id || (shop_unlock(id)>shop_level(n) && shop_unlock(id)<=14));
    }
  }
  for(int n=10;n<=230;n++) {
    trainer_stage(&t,n,&me,42);
    if(!t.boss) continue;
    Trainer again;
    trainer_stage(&again,n,&me,12345);
    CHECK(!memcmp(&t.team,&again.team,sizeof(Team)) && t.archetype!=ARCH_BALANCED);
    Team four;
    trainer_bring(&t,&me,4,&four);
    CHECK(four.mon[0].species==t.team.mon[0].species && four.mon[four.count-1].species==t.team.mon[t.team.count-1].species);
    unsigned a=pokemon_ability(&four.mon[0]);
    CHECK(t.opening || a==ABILITY_DRIZZLE || a==ABILITY_SAND_STREAM || a==ABILITY_SNOW_WARNING || a==ABILITY_DROUGHT);
    if(n==70) {
      CHECK(t.opening==MOVE_TRICK_ROOM);
      Team fast={.count=1};
      fast.mon[0]=trainer_build(SPECIES_JOLTEON,ARCH_SPECIAL,9,false,&rng);
      static Battle battle;
      battle_start(&battle,&fast,&four,"X",123,false,false);
      battle.foe_opening=t.opening;
      Action chosen=ai_choose(&battle,SIDE_FOE);
      CHECK(pokemon_move(&four.mon[0],chosen.index)==MOVE_TRICK_ROOM);
    }
  }
  trainer_pre_evolutions=true;
  for(int i=0;i<3*STARTER_COUNT;i++) CHECK(pre_evolution(starter_at(i))==(i>=STARTER_COUNT));
  bool seen[NATIONAL_COUNT+1]={0};
  for(int i=0;i<1100;i++) {
    Team offers[12];
    duel_draw(offers,&rng);
    bool drawn[NATIONAL_COUNT+1]={0};
    for(int j=0;j<36;j++) {
      Pokemon *p=&offers[j/3].mon[j%3];
      int dex=pokemon_species(p)->dex;
      CHECK(dex>0 && dex<=NATIONAL_COUNT && !drawn[dex] && pokemon_move(p,0));
      seen[dex]=drawn[dex]=true;
    }
  }
  for(int i=1;i<=NATIONAL_COUNT;i++) CHECK(seen[i]);
  trainer_pre_evolutions=false;
  for(int n=0;n<100;n++){
    Team pools[12];
    duel_draw(pools,&rng);
    for(int j=0;j<36;j++) CHECK(!pre_evolution(pools[j/3].mon[j%3].species));
  }
}

/* La même équipe des deux côtés : l'IA de niveau `a` contre celle de niveau `b`. */
static int duel(uint8_t skill_a, uint8_t skill_b, int battles) {
  static Battle bt;
  static Trainer t;
  uint32_t rng = 4242;
  int wins = 0;
  for (int n = 0; n < battles; n++) {
    trainer_make(&t, (uint16_t)(30 + n % 40), NULL, &rng);
    battle_start(&bt, &t.team, &t.team, "X", rng_next(&rng), t.mega, t.mega);
    for (int turn = 0; turn < 500 && !bt.result; turn++) {
      for (int s = 0; s < 2; s++)
        if (battle_must_replace(&bt, s)) {
          bt.foe_skill=s?skill_b:skill_a;
          battle_send(&bt, s, ai_replacement(&bt, s));
        }
      if (bt.result) break;
      bt.foe_skill = skill_a;
      Action a = ai_choose(&bt, SIDE_PLAYER);
      bt.foe_skill = skill_b;
      Action c = ai_choose(&bt, SIDE_FOE);
      battle_turn(&bt, a, c);
    }
    wins += bt.result == BATTLE_WON;
  }
  return wins;
}

int main(void) {
  test_teams();
  for (int i = 2; i < 250; i++) {
    Trainer shown, resumed;
    uint32_t first = 1234567u * i, replay = first;
    trainer_make(&shown, i, NULL, &first);
    trainer_make(&resumed, i, NULL, &replay);
    CHECK(!memcmp(&shown, &resumed, sizeof shown) && first == replay);
  }
  test_decisions();
  int expert = duel(10, 0, 400), mirror = duel(10, 10, 400);
  printf("IA experte contre IA débutante : %d victoires sur 400 ; experte contre experte : %d sur 400\n", expert, mirror);
  CHECK(expert > 260);
  printf(failures ? "%d test(s) en échec\n" : "Tous les tests de dresseurs passent.\n", failures);
  return failures != 0;
}
