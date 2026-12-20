/* Isolated rule probes. Deliberately neutral stats and injected abilities to avoid confounding effects. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "data.h"
#include "game/battle.h"
static Battle b;
static Team a, c;
static Action acts[4];
static int failures, checks;
#define CHECK(t)                                                                                                       \
  do {                                                                                                                 \
    checks++;                                                                                                          \
    if (!(t)) {                                                                                                        \
      printf("FAIL %d %s\n", __LINE__, #t);                                                                            \
      failures++;                                                                                                      \
    }                                                                                                                  \
  } while (0)
#define F(s) battle_active(&b, s)
#define V(s) battle_vol(&b, s)
static void start(int mv, int doubles) {
  memset(&a, 0, sizeof a);
  a.count = doubles ? 3 : 2;
  for (int k = 0; k < a.count; k++) {
    a.mon[k].species = SPECIES_SNORLAX;
    a.mon[k].nature = 12;
    pokemon_set_move(&a.mon[k], 0, MOVE_SWORDS_DANCE);
    pokemon_set_move(&a.mon[k], 1, MOVE_PROTECT);
  }
  c = a;
  pokemon_set_move(&a.mon[0], 0, mv);
  battle_start_ex(&b, &a, &c, "Test", 42, false, false, doubles);
  for (int i = 0; i < battle_positions(&b); i++) {
    acts[i] = (Action){ACT_MOVE, 0, 0, false, i ^ 1};
    F(i)->hp = F(i)->max_hp = 1000;
    F(i)->ability = 0;
    for (int j = 1; j < NUM_STATS; j++)
      F(i)->stat[j] = 100;
    F(i)->stat[STAT_SPE] = 200 - i * 30;
  }
}
static void go(void) { battle_turn_all(&b, acts); }
static int estimate(int mv) {
  uint8_t e;
  return battle_estimate(&b, 0, mv, 100, &e);
}
static int first(void) {
  for (int i = 0; i < b.nevents; i++)
    if (b.events[i].kind == EV_MOVE) return b.events[i].side;
  return -1;
}
static void paired(int left,int right){
 start(left,1);
 pokemon_set_move(&F(2)->p,0,right);
 F(2)->pp[0]=10;
 go();
}
static void strategies(void){
 int count[8]={0};
 for(int s=0;s<NUM_BASE_SPECIES;s++)for(int k=0;k<species_info[s].learn_cnt;k++){
   unsigned move=species_learnset(&species_info[s],k);
   if(move>=512 && move<520)count[move-512]++;
 }
 for(int i=0;i<8;i++){printf("move ID %d: %d species\n",i+512,count[i]);CHECK(count[i]>0);}
 start(MOVE_TACKLE,0);F(1)->ability=ABILITY_AURA_GUARD;int contact=estimate(MOVE_TACKLE);
 F(1)->ability=0;CHECK(estimate(MOVE_TACKLE)==2*contact||estimate(MOVE_TACKLE)==2*contact+1);
 start(MOVE_TACKLE,0);F(1)->ability=ABILITY_WANDERING_SPIRIT;F(0)->ability=ABILITY_PRESSURE;go();
 CHECK(F(0)->ability==ABILITY_WANDERING_SPIRIT && F(1)->ability==ABILITY_PRESSURE);
 start(MOVE_TACKLE,0);F(1)->ability=ABILITY_WANDERING_SPIRIT;F(0)->ability=ABILITY_STANCE_CHANGE;go();
 CHECK(F(1)->ability==ABILITY_WANDERING_SPIRIT);
 start(MOVE_SURF,0);F(0)->p.species=SPECIES_CRAMORANT;F(0)->ability=ABILITY_GULP_MISSILE;
 pokemon_set_move(&F(1)->p,0,MOVE_TACKLE);go();CHECK(!F(0)->gulp && V(1)->stage[STAGE_DEF]==-1 && F(1)->hp<750);
 start(MOVE_SURF,0);F(0)->p.species=SPECIES_CRAMORANT;F(0)->ability=ABILITY_GULP_MISSILE;F(0)->hp=500;
 pokemon_set_move(&F(1)->p,0,MOVE_TACKLE);go();CHECK(F(1)->status==STATUS_PARALYSIS);
 start(MOVE_AURA_WHEEL,0);F(0)->p.species=SPECIES_MORPEKO_FULL_BELLY;F(0)->ability=ABILITY_HUNGER_SWITCH;
 V(1)->type[0]=V(1)->type[1]=TYPE_GROUND;go();CHECK(F(0)->hungry && F(1)->hp==1000);go();
 CHECK(!F(0)->hungry && F(1)->hp<1000 && V(0)->stage[STAGE_SPE]==1);
 start(MOVE_RAIN_DANCE,0);F(0)->p.species=SPECIES_CASTFORM_NORMAL;F(0)->ability=ABILITY_FORECAST;go();
 CHECK(V(0)->type[0]==TYPE_WATER);b.weather_turns=1;acts[0].index=1;go();CHECK(V(0)->type[0]==TYPE_NORMAL);
 start(MOVE_GRASSY_TERRAIN,0);F(1)->ability=ABILITY_MIMICRY;go();CHECK(V(1)->type[0]==TYPE_GRASS);
 b.terrain_turns=1;acts[0].index=1;go();CHECK(V(1)->type[0]==TYPE_NORMAL);
 start(MOVE_TACKLE,0);a.mon[0].species=SPECIES_TERAPAGOS_NORMAL;battle_start(&b,&a,&c,"Test",32,false,false);
 CHECK(F(0)->ability==ABILITY_TERA_SHELL && F(0)->max_hp==155 && F(0)->stat[STAT_DEF]==115);
 uint8_t eff;battle_estimate(&b,1,MOVE_TACKLE,100,&eff);CHECK(eff==8);
 F(0)->hp--;battle_estimate(&b,1,MOVE_TACKLE,100,&eff);CHECK(eff==16);
 start(MOVE_EARTHQUAKE,0);c.mon[0].species=SPECIES_ZOROARK;battle_start(&b,&a,&c,"Test",32,false,false);
 CHECK(F(1)->ability==ABILITY_ILLUSION && battle_appearance(&b,1)==SPECIES_SNORLAX);
 go();CHECK(battle_appearance(&b,1)==SPECIES_ZOROARK);
 start(MOVE_DRAGON_DANCE,0);F(1)->ability=ABILITY_DANCER;int pp=F(1)->pp[0];go();
 CHECK(V(1)->stage[STAGE_ATK]==3 && V(1)->stage[STAGE_SPE]==1 && F(1)->pp[0]==pp-1);
 start(MOVE_FIERY_DANCE,0);F(1)->ability=ABILITY_DANCER;go();CHECK(F(0)->hp<1000 && F(1)->hp<1000);
 start(MOVE_TACKLE,1);pokemon_set_move(&F(3)->p,0,MOVE_FOLLOW_ME);go();CHECK(F(1)->hp==1000 && F(3)->hp<1000);
 start(MOVE_TACKLE,1);pokemon_set_move(&F(3)->p,0,MOVE_RAGE_POWDER);F(0)->p.item=ITEM_SAFETY_GOGGLES;go();
 CHECK(F(1)->hp<1000 && F(3)->hp==1000);
 start(MOVE_SURF,1);pokemon_set_move(&F(3)->p,0,MOVE_WIDE_GUARD);go();
 CHECK(F(1)->hp==1000 && F(3)->hp==1000 && F(2)->hp<1000);
 start(MOVE_QUICK_ATTACK,1);pokemon_set_move(&F(3)->p,0,MOVE_QUICK_GUARD);go();
 CHECK(F(1)->hp==1000 && F(3)->hp==1000);
 paired(MOVE_TACKLE,MOVE_HELPING_HAND);CHECK(F(1)->hp<967);
 int pairs[3][2]={{MOVE_FIRE_PLEDGE,MOVE_GRASS_PLEDGE},{MOVE_WATER_PLEDGE,MOVE_GRASS_PLEDGE},{MOVE_WATER_PLEDGE,MOVE_FIRE_PLEDGE}};
 for(int j=0;j<3;j++)for(int r=0;r<2;r++){
   paired(pairs[j][r],pairs[j][1-r]);int hits=0;
   for(int k=0;k<b.nevents;k++) if(b.events[k].kind==EV_MOVE && !(b.events[k].side&1)) hits++;
   CHECK(hits==1 && F(2)->pp[0]==9 && F(3)->hp<920);
   if(!j)CHECK(b.side[1].sea==3 && F(1)->hp==875 && F(0)->hp==1000);
   if(j==1)CHECK(b.side[1].swamp==3 && battle_speed(&b,1)==42);
   if(j==2)CHECK(b.side[0].rainbow==3 && !b.side[1].rainbow);
 }
 start(MOVE_FIRE_PLEDGE,1);pokemon_set_move(&F(2)->p,0,MOVE_GRASS_PLEDGE);acts[3].index=1;go();
 CHECK(!b.side[1].sea && F(3)->hp==1000);
}
static void doubles_regressions(void) {
  uint8_t eff;
  start(MOVE_SURF, 1);
  int multi = estimate(MOVE_SURF);
  F(2)->hp = F(3)->hp = 0;
  CHECK(multi * 10 < estimate(MOVE_SURF) * 8);
  F(1)->ability = ABILITY_WATER_ABSORB;
  CHECK(!battle_estimate_at(&b, 0, 1, MOVE_SURF, 100, &eff) && !eff);
  F(0)->ability = ABILITY_MOLD_BREAKER;
  CHECK(battle_estimate_at(&b, 0, 1, MOVE_SURF, 100, &eff) && eff);
  start(MOVE_TACKLE, 1);
  F(3)->stat[STAT_SPE] = 220;
  pokemon_set_move(&F(1)->p, 0, MOVE_FOLLOW_ME);
  pokemon_set_move(&F(3)->p, 0, MOVE_FOLLOW_ME);
  go();
  CHECK(F(3)->hp < 1000 && F(1)->hp == 1000);
  start(MOVE_DRAGON_DARTS, 1);
  pokemon_set_move(&F(3)->p, 0, MOVE_FOLLOW_ME);
  go();
  CHECK(F(1)->hp == 1000 && F(3)->hp < 1000);
  start(MOVE_TACKLE, 1);
  V(0)->type[0] = V(0)->type[1] = TYPE_GRASS;
  pokemon_set_move(&F(3)->p, 0, MOVE_RAGE_POWDER);
  go();
  CHECK(F(1)->hp < 1000 && F(3)->hp == 1000);
  start(MOVE_SOLAR_BEAM, 1);
  acts[0].aim = 3;
  go();
  CHECK(V(0)->charging && F(3)->hp == 1000);
  int pp = F(0)->pp[0];
  acts[0].aim = 1;
  go();
  CHECK(F(1)->hp == 1000 && F(3)->hp < 1000 && F(0)->pp[0] == pp);
  start(MOVE_QUICK_ATTACK, 1);
  F(3)->ability = ABILITY_ARMOR_TAIL;
  CHECK(estimate(MOVE_QUICK_ATTACK) == 0);
  go();
  CHECK(F(1)->hp == 1000);
  start(MOVE_THUNDERBOLT, 1);
  F(1)->ability = ABILITY_LIGHTNING_ROD;
  pokemon_set_move(&F(3)->p, 0, MOVE_FOLLOW_ME);
  go();
  CHECK(F(3)->hp < 1000 && F(1)->hp == 1000 && V(1)->stage[STAGE_SPA] == 0);
  start(MOVE_DRAGON_DANCE, 1);
  for (int i = 1; i < 4; i++) pokemon_set_move(&F(i)->p, 0, MOVE_TACKLE);
  F(1)->ability = F(3)->ability = ABILITY_DANCER;
  go();
  CHECK(V(1)->stage[STAGE_SPE] == 1 && V(3)->stage[STAGE_SPE] == 1);
  CHECK(V(1)->stage[STAGE_ATK] == 1 && V(3)->stage[STAGE_ATK] == 1);
}
static void targeted(void) {
  start(MOVE_SWORDS_DANCE, 0);
  F(0)->ability = ABILITY_MYCELIUM_MIGHT;
  go();
  CHECK(first() == 1);
  start(MOVE_TACKLE, 0);
  F(0)->ability = ABILITY_MAGICIAN;
  F(1)->p.item = ITEM_LEFTOVERS;
  go();
  CHECK(!F(1)->p.item && F(0)->p.item == ITEM_LEFTOVERS);
  start(MOVE_TACKLE, 0);
  F(1)->hp = 501;
  F(1)->ability = ABILITY_EMERGENCY_EXIT;
  go();
  CHECK(b.side[1].active[0] == 1);
  int disabled = 0;
  for (unsigned k = 1; k <= 300; k++) {
    start(MOVE_TACKLE, 0);
    F(1)->ability = ABILITY_CURSED_BODY;
    b.rng = k * 2654435761u;
    go();
    disabled += !battle_can_move(&b, 0, 0);
  }
  CHECK(disabled > 55 && disabled < 125);

  start(MOVE_AVALANCHE, 0);
  pokemon_set_move(&F(1)->p, 0, MOVE_TACKLE);
  go();
  CHECK(F(1)->hp < 960 && V(0)->hit_by == 2);
  start(MOVE_INCINERATE, 0);
  F(1)->p.item = ITEM_SITRUS_BERRY;
  go();
  CHECK(!F(1)->p.item);
  start(MOVE_FLAME_BURST, 1);
  go();
  CHECK(F(3)->hp == 938 && F(2)->hp == 1000);
  start(MOVE_RAGE, 0);
  pokemon_set_move(&F(1)->p, 0, MOVE_TACKLE);
  go();
  CHECK(V(0)->stage[STAGE_ATK] == 1);
  start(MOVE_ECHOED_VOICE, 0);
  go();
  int first_hit = 1000 - F(1)->hp;
  go();
  CHECK(b.echo_power == 2 && 1000 - F(1)->hp > first_hit * 2);

  start(MOVE_ROLLOUT, 0);
  F(0)->ability = ABILITY_NO_GUARD;
  int pp = F(0)->pp[0];
  int roll = estimate(MOVE_ROLLOUT);
  go();
  CHECK(battle_forced_move(&b, 0) && estimate(MOVE_ROLLOUT) > roll);
  acts[1].index = 1;
  go();
  CHECK(!battle_forced_move(&b, 0) && !V(0)->locked_slot && F(0)->pp[0] == pp - 1);
  start(MOVE_EERIE_SPELL, 0);
  F(0)->stat[STAT_SPE] = 10;
  pp = F(1)->pp[0];
  go();
  CHECK(F(1)->pp[0] == pp - 4);
  start(MOVE_DARK_VOID, 1);
  F(0)->ability = ABILITY_NO_GUARD;
  go();
  CHECK(!F(1)->status && !F(3)->status);

  start(MOVE_SWORDS_DANCE, 0);
  F(1)->ability = F(0)->ability = ABILITY_OPPORTUNIST;
  go();
  CHECK(V(0)->stage[STAGE_ATK] == 4 && V(1)->stage[STAGE_ATK] == 4);
  start(MOVE_PROTECT, 0);
  F(0)->ability = ABILITY_MOODY;
  go();
  int sum = 0;
  for (int k = 0; k < 5; k++)
    sum += V(0)->stage[k];
  CHECK(sum == 1 && !V(0)->stage[STAGE_ACC] && !V(0)->stage[STAGE_EVA]);
  start(MOVE_TACKLE, 0);
  F(1)->ability = ABILITY_INNARDS_OUT;
  F(1)->hp = 13;
  go();
  CHECK(F(0)->hp == 987);
  start(MOVE_SPECTRAL_THIEF, 0);
  V(1)->type[0] = V(1)->type[1] = TYPE_PSYCHIC;
  V(1)->stage[STAGE_DEF] = 2;
  go();
  CHECK(V(0)->stage[STAGE_DEF] == 2 && !V(1)->stage[STAGE_DEF]);
  start(MOVE_PAYBACK, 0);
  int fast = estimate(MOVE_PAYBACK);
  F(0)->stat[STAT_SPE] = 50;
  CHECK(estimate(MOVE_PAYBACK) > fast);
  b.trick_room = 3;
  CHECK(estimate(MOVE_PAYBACK) == fast);

  start(MOVE_DRAGON_DARTS, 1);
  go();
  CHECK(F(1)->hp < 1000 && F(3)->hp < 1000 && F(2)->hp == 1000);
  start(MOVE_DRAGON_DARTS, 1);
  acts[1].index = 1;
  F(3)->p.item = ITEM_ROCKY_HELMET;
  go();
  CHECK(F(1)->hp == 1000 && F(3)->hp < 961 && F(0)->hp == 1000);
  start(MOVE_POLTERGEIST, 0);
  CHECK(!estimate(MOVE_POLTERGEIST));
  start(MOVE_METEOR_BEAM, 0);
  int predicted = estimate(MOVE_METEOR_BEAM);
  CHECK(!V(0)->stage[STAGE_SPA]);
  go();
  CHECK(V(0)->stage[STAGE_SPA] == 1 && estimate(MOVE_METEOR_BEAM) == predicted);
  start(MOVE_PHOTON_GEYSER, 0);
  int base = estimate(MOVE_PHOTON_GEYSER);
  V(0)->stage[STAGE_ATK] = 2;
  CHECK(estimate(MOVE_PHOTON_GEYSER) > base);

  start(MOVE_SHELL_SMASH, 0);
  F(0)->p.item = ITEM_WHITE_HERB;
  go();
  CHECK(!F(0)->p.item && V(0)->stage[STAGE_DEF] == 0 && V(0)->stage[STAGE_SPD] == 0 && V(0)->stage[STAGE_SPA] == 2);
  start(MOVE_SURGING_STRIKES, 0);
  F(1)->p.item = ITEM_ROCKY_HELMET;
  go();
  CHECK(F(0)->hp == 1000 - 3 * 166);
  CHECK(F(1)->hp < 965);
  start(MOVE_SURGING_STRIKES, 0);
  F(0)->p.item = ITEM_PROTECTIVE_PADS;
  F(1)->ability = ABILITY_ROUGH_SKIN;
  go();
  CHECK(F(0)->hp == 1000);
  start(MOVE_SURF, 1);
  F(0)->p.item = ITEM_LIFE_ORB;
  F(2)->ability = ABILITY_TELEPATHY;
  go();
  CHECK(F(0)->hp == 900 && F(2)->hp == 1000 && F(1)->hp < 1000 && F(3)->hp < 1000);
  start(MOVE_TAILWIND, 1);
  F(2)->stat[STAT_SPE] = 100;
  go();
  int seq = 0;
  for (int i = 0; i < b.nevents; i++)
    if (b.events[i].kind == EV_MOVE) seq = 10 * seq + b.events[i].side + 1;
  CHECK(seq == 1324);
  start(MOVE_SWORDS_DANCE, 0);
  F(1)->ability = ABILITY_PRESSURE;
  pp = F(0)->pp[0];
  go();
  CHECK(F(0)->pp[0] == pp - 1);
  start(MOVE_SURF, 1);
  F(1)->ability = F(3)->ability = ABILITY_PRESSURE;
  pp = F(0)->pp[0];
  go();
  CHECK(F(0)->pp[0] == pp - 3);
  start(MOVE_QUICK_ATTACK, 1);
  F(3)->ability = ABILITY_ARMOR_TAIL;
  go();
  CHECK(F(1)->hp == 1000);
  start(MOVE_THUNDERBOLT, 1);
  F(3)->ability = ABILITY_LIGHTNING_ROD;
  go();
  CHECK(F(1)->hp == 1000 && V(3)->stage[STAGE_SPA] == 1);
  start(MOVE_WATER_GUN, 1);
  F(2)->ability = ABILITY_STORM_DRAIN;
  go();
  CHECK(F(1)->hp == 1000 && V(2)->stage[STAGE_SPA] == 1);
  start(MOVE_POLLEN_PUFF, 1);
  acts[0].aim = 2;
  F(2)->hp = 100;
  go();
  CHECK(F(2)->hp == 600);
  start(MOVE_AURA_SPHERE, 0);
  F(1)->ability = ABILITY_BULLETPROOF;
  go();
  CHECK(F(1)->hp == 1000);
  F(0)->ability = ABILITY_MOLD_BREAKER;
  go();
  CHECK(F(1)->hp < 1000);
  start(MOVE_HYPER_VOICE, 0);
  V(1)->substitute = 200;
  go();
  CHECK(F(1)->hp < 1000 && V(1)->substitute == 200);
  start(MOVE_U_TURN, 0);
  V(1)->substitute = 200;
  go();
  CHECK(b.side[0].active[0] == 1 && F(1)->hp == 1000);
  start(MOVE_TACKLE, 0);
  F(1)->ability = ABILITY_DISGUISE;
  go();
  CHECK(F(1)->hp == 875);
  go();
  CHECK(F(1)->hp < 875);
  start(MOVE_GIGATON_HAMMER, 0);
  go();
  CHECK(!battle_can_move(&b, 0, 0));
  acts[0].index = 1;
  go();
  CHECK(battle_can_move(&b, 0, 0));
  start(MOVE_SALT_CURE, 0);
  go();
  CHECK(V(1)->salt && F(1)->hp < 875);
  start(MOVE_SALT_CURE, 0);
  F(1)->p.item = ITEM_COVERT_CLOAK;
  go();
  CHECK(!V(1)->salt && F(1)->hp > 875);
  start(MOVE_ICE_SPINNER, 0);
  b.terrain = TERRAIN_GRASSY;
  b.terrain_turns = 5;
  go();
  CHECK(!b.terrain);
  start(MOVE_TACKLE, 0);
  acts[1].index = 1;
  pokemon_set_move(&F(1)->p, 1, MOVE_SPIKY_SHIELD);
  go();
  CHECK(F(0)->hp == 875 && F(1)->hp == 1000);
  start(MOVE_TACKLE, 0);
  acts[1].index = 1;
  pokemon_set_move(&F(1)->p, 1, MOVE_KINGS_SHIELD);
  go();
  CHECK(V(0)->stage[STAGE_ATK] == -1);
  start(MOVE_TACKLE, 0);
  F(0)->ability = ABILITY_GORILLA_TACTICS;
  int no_item = estimate(MOVE_TACKLE);
  F(0)->p.item = ITEM_CHOICE_BAND;
  CHECK(estimate(MOVE_TACKLE) > no_item);
  start(MOVE_TACKLE, 0);
  int plain = estimate(MOVE_TACKLE);
  b.side[1].reflect = 5;
  CHECK(estimate(MOVE_TACKLE) == plain / 2);
  start(MOVE_TACKLE, 1);
  b.side[1].reflect = 5;
  CHECK(estimate(MOVE_TACKLE) > plain / 2 && estimate(MOVE_TACKLE) < plain);
  start(MOVE_TACKLE, 1);
  F(3)->ability = ABILITY_FRIEND_GUARD;
  CHECK(estimate(MOVE_TACKLE) < plain);
  start(MOVE_SACRED_SWORD, 0);
  plain = estimate(MOVE_SACRED_SWORD);
  V(1)->stage[STAGE_DEF] = 6;
  CHECK(estimate(MOVE_SACRED_SWORD) == plain);
  start(MOVE_DRAINING_KISS, 0);
  F(0)->hp = 500;
  go();
  CHECK(F(0)->hp == 500 + (3 * (1000 - F(1)->hp) + 2) / 4);
  start(MOVE_STEEL_BEAM, 0);
  acts[1].index = 1;
  go();
  CHECK(F(0)->hp == 500);
  start(MOVE_TACKLE, 0);
  F(0)->ability = ABILITY_SPEED_BOOST;
  go();
  CHECK(V(0)->stage[STAGE_SPE] == 1);
  start(MOVE_EXPANDING_FORCE, 1);
  b.terrain = TERRAIN_PSYCHIC;
  b.terrain_turns = 3;
  go();
  CHECK(F(3)->hp < 1000 && F(2)->hp == 1000);
  start(MOVE_TAUNT, 0);
  F(1)->ability = ABILITY_OBLIVIOUS;
  go();
  CHECK(!V(1)->taunt);
  start(MOVE_FALSE_SWIPE, 0);
  F(1)->hp = 2;
  go();
  CHECK(F(1)->hp == 1);
  start(MOVE_THUNDERBOLT, 0);
  F(0)->ability = ABILITY_PROTEAN;
  go();
  CHECK(V(0)->type[0] == TYPE_ELECTRIC);
  start(MOVE_SWORDS_DANCE, 0);
  F(0)->ability = ABILITY_SIMPLE;
  go();
  CHECK(V(0)->stage[STAGE_ATK] == 4);
  start(MOVE_CEASELESS_EDGE, 0);
  F(0)->ability = ABILITY_NO_GUARD;
  go();
  CHECK(b.side[1].spikes == 1);
  start(MOVE_VICTORY_DANCE, 0);
  go();
  CHECK(V(0)->stage[STAGE_SPE] == 1 && V(0)->stage[STAGE_DEF] == 1);
  start(MOVE_LOW_KICK, 0);
  plain = estimate(MOVE_LOW_KICK);
  F(1)->p.species = SPECIES_FLORGES_RED;
  CHECK(estimate(MOVE_LOW_KICK) < plain);
  start(MOVE_GYRO_BALL, 0);
  plain = estimate(MOVE_GYRO_BALL);
  F(0)->stat[STAT_SPE] = 10;
  CHECK(estimate(MOVE_GYRO_BALL) > plain);
  start(MOVE_ELECTRO_BALL, 0);
  plain = estimate(MOVE_ELECTRO_BALL);
  F(1)->stat[STAT_SPE] = 10;
  CHECK(estimate(MOVE_ELECTRO_BALL) > plain);
  start(MOVE_ELECTRO_SHOT, 0);
  b.weather = WEATHER_RAIN;
  b.weather_turns = 4;
  go();
  CHECK(F(1)->hp < 1000 && V(0)->stage[STAGE_SPA] == 1);
  start(MOVE_TACKLE, 0);
  F(0)->ability = ABILITY_STALL;
  go();
  CHECK(first() == 1);
  int wins = 0;
  for (unsigned i = 1; i <= 2000; i++) {
    start(MOVE_TACKLE, 0);
    b.rng = i * 2654435761u;
    F(0)->stat[STAT_SPE] = F(1)->stat[STAT_SPE];
    go();
    wins += first() == 0;
  }
  CHECK(wins > 900 && wins < 1100);
  printf("Equal speed, first player acted first %d / 2000\n", wins);
}
static void national_abilities(void) {
  start(MOVE_TACKLE,0);
  F(1)->ability=ABILITY_WIMP_OUT;
  F(1)->hp=501;
  go();
  CHECK(b.side[1].active[0]==1);

  start(MOVE_ICE_BEAM,1);
  int special=estimate(MOVE_ICE_BEAM),physical=estimate(MOVE_TACKLE);
  F(2)->ability=ABILITY_BATTERY;
  CHECK(estimate(MOVE_ICE_BEAM)>special && estimate(MOVE_TACKLE)==physical);
  F(2)->hp=0;
  CHECK(estimate(MOVE_ICE_BEAM)==special);

  start(MOVE_WATER_GUN,0);
  c.mon[0].species=SPECIES_SHEDINJA;
  c.mon[0].training=32*training_unit(STAT_HP);
  battle_start(&b,&a,&c,"Test",42,false,false);
  CHECK(F(1)->hp==1 && F(1)->ability==ABILITY_WONDER_GUARD);
  CHECK(!estimate(MOVE_WATER_GUN) && estimate(MOVE_FLAMETHROWER));
  go();
  CHECK(F(1)->hp==1);
  F(0)->ability=ABILITY_MOLD_BREAKER;
  CHECK(estimate(MOVE_WATER_GUN)>0);
  go();
  CHECK(!F(1)->hp);

  start(MOVE_TOXIC,0);
  c.mon[0].species=SPECIES_MINIOR_METEOR_RED;
  a.mon[0].species=SPECIES_CROBAT;
  battle_start(&b,&a,&c,"Test",42,false,false);
  go();
  CHECK(!F(1)->status && !V(1)->core);
  F(1)->hp=F(1)->max_hp/2;
  go();
  CHECK(V(1)->core && F(1)->stat[STAT_SPE]==125);
  go();
  CHECK(F(1)->status==STATUS_TOXIC);
  F(1)->hp=F(1)->max_hp;
  go();
  CHECK(!V(1)->core && F(1)->stat[STAT_SPE]==65);

  start(MOVE_TACKLE,0);
  a.mon[0].species=SPECIES_DITTO;
  a.mon[0].ability=1;
  a.mon[0].item=ITEM_LUM_BERRY;
  c.mon[0].species=SPECIES_CHARIZARD;
  pokemon_set_move(&c.mon[0],0,MOVE_FLAMETHROWER);
  battle_start(&b,&a,&c,"Test",42,true,true);
  CHECK(V(0)->transformed && F(0)->p.species==SPECIES_CHARIZARD && F(0)->ability==F(1)->ability);
  CHECK(F(0)->max_hp==108 && F(0)->p.item==ITEM_LUM_BERRY && F(0)->stat[STAT_SPA]==F(1)->stat[STAT_SPA]);
  CHECK(F(0)->pp[0]==5 && pokemon_move(&F(0)->p,0)==MOVE_FLAMETHROWER && !F(0)->pp[2]);
  F(0)->p.item=0;
  acts[0]=(Action){ACT_SWITCH,1,0,false,1};
  go();
  Fighter *bench=&b.side[0].team[0];
  CHECK(bench->p.species==SPECIES_DITTO && !bench->p.item && pokemon_move(&bench->p,0)==MOVE_TACKLE);
  CHECK(bench->pp[0]==move_info[MOVE_TACKLE].pp && bench->ability==ABILITY_IMPOSTER);
  V(1)->substitute=20;
  acts[0].index=0;
  go();
  CHECK(!V(0)->transformed && F(0)->p.species==SPECIES_DITTO);
}

static void chained_moves(void) {
  start(MOVE_STOMPING_TANTRUM, 0);
  int base = estimate(MOVE_STOMPING_TANTRUM);
  acts[1].index = 1;
  go();
  CHECK(estimate(MOVE_STOMPING_TANTRUM) == base); /* Protected target */
  acts[1].index = 0;
  go();
  CHECK(estimate(MOVE_STOMPING_TANTRUM) == base);

  start(MOVE_RECOVER,0);
  go();
  CHECK(estimate(MOVE_STOMPING_TANTRUM)>base*18/10);
  start(MOVE_SWORDS_DANCE,0);
  V(0)->stage[STAGE_ATK]=6;
  go();
  CHECK(V(0)->last_failed);
  start(MOVE_SPORE,0);
  V(1)->type[0]=TYPE_GRASS;
  CHECK(!battle_status_viable(&b,0,1,MOVE_SPORE));
  go();
  CHECK(!F(1)->status && V(0)->last_failed);
  start(MOVE_SPORE,0);
  F(1)->ability=ABILITY_MAGIC_BOUNCE;
  CHECK(!battle_status_viable(&b,0,1,MOVE_SPORE));
  go();
  CHECK(F(0)->status==STATUS_SLEEP && !F(1)->status);
  start(MOVE_PROTECT,0);
  F(0)->stat[STAT_SPE]=10;
  acts[1].index=1;
  go();
  CHECK(V(0)->last_failed);
  start(MOVE_INCINERATE,0);
  V(1)->type[0]=V(1)->type[1]=TYPE_GRASS;
  int full=estimate(MOVE_INCINERATE);
  F(1)->p.item=ITEM_OCCA_BERRY;
  CHECK(estimate(MOVE_INCINERATE)<=full/2+1);
  go();
  CHECK(!F(1)->p.item && F(1)->hp>1000-full);
  start(MOVE_DRAGON_DARTS,1);
  V(1)->type[0]=TYPE_FAIRY;
  go();
  CHECK(F(1)->hp==1000 && F(3)->hp<961);
  start(MOVE_DRAGON_DARTS,1);
  pokemon_set_move(&F(1)->p,0,MOVE_DIG);
  F(1)->stat[STAT_SPE]=300;
  go();
  CHECK(F(1)->hp==1000 && F(3)->hp<961);
  start(MOVE_SWORDS_DANCE,1);
  F(0)->ability=F(2)->ability=ABILITY_OPPORTUNIST;
  go();
  CHECK(V(0)->stage[STAGE_ATK]==6 && V(2)->stage[STAGE_ATK]==6);
  CHECK(V(1)->stage[STAGE_ATK]==2 && V(3)->stage[STAGE_ATK]==2);
  int cursed=0, interrupted=0;
  for(unsigned seed=1;seed<=300;seed++){
    start(MOVE_DOUBLE_KICK,0);
    F(1)->ability=ABILITY_CURSED_BODY;
    b.rng=seed*2654435761u;
    go();
    if(V(0)->disabled_move==MOVE_DOUBLE_KICK){
      cursed++;
      int hits=0;
      for(int i=0;i<b.nevents;i++)if(b.events[i].kind==EV_HP && b.events[i].side==1)hits++;
      if(hits!=2)interrupted++;
    }
  }
  CHECK(cursed>115 && cursed<190 && !interrupted);
  start(MOVE_ROUND, 1);
  pokemon_set_move(&F(2)->p, 0, MOVE_ROUND);
  go();
  int order[4], count = 0;
  for (int i = 0; i < b.nevents && count < 4; i++)
    if (b.events[i].kind == EV_MOVE) order[count++] = b.events[i].side;
  CHECK(count == 4 && order[0] == 0 && order[1] == 2);
  CHECK(1000 - F(3)->hp > (1000 - F(1)->hp) * 3 / 2);

  start(MOVE_UPROAR, 0);
  F(1)->status = STATUS_SLEEP;
  F(1)->status_turns = 5;
  pokemon_set_move(&F(1)->p, 0, MOVE_REST);
  int pp = F(0)->pp[0];
  go();
  CHECK(!F(1)->status && battle_forced_move(&b, 0));
  acts[0].index = 1;
  go();
  CHECK(!F(1)->status && battle_forced_move(&b, 0));
  go();
  CHECK(!F(1)->status && !battle_forced_move(&b, 0) && F(0)->pp[0] == pp - 1);
  go();
  CHECK(F(1)->status == STATUS_SLEEP);

  start(MOVE_UPROAR, 0);
  go();
  V(0)->silenced = 2;
  go();
  CHECK(!battle_forced_move(&b, 0) && !V(0)->locked_slot);
}

static void berry_moves(void) {
  start(MOVE_BUG_BITE, 0);
  F(0)->hp = 500;
  F(0)->p.item = ITEM_LUM_BERRY;
  F(1)->hp = 501;
  F(1)->p.item = ITEM_SITRUS_BERRY;
  go();
  CHECK(F(0)->hp == 750 && F(0)->p.item == ITEM_LUM_BERRY);
  CHECK(!F(1)->p.item && F(1)->hp < 500);
  start(MOVE_PLUCK, 0);
  F(1)->p.item = ITEM_LIECHI_BERRY;
  F(0)->ability = ABILITY_RIPEN;
  go();
  CHECK(V(0)->stage[STAGE_ATK] == 2 && !F(1)->p.item);
  start(MOVE_PLUCK, 0);
  F(1)->p.item = ITEM_LUM_BERRY;
  F(0)->status = STATUS_BURN;
  go();
  CHECK(!F(0)->status && !F(1)->p.item);
  start(MOVE_INCINERATE, 0);
  F(0)->hp = 500;
  F(1)->hp = 501;
  F(1)->p.item = ITEM_SITRUS_BERRY;
  go();
  CHECK(!F(1)->p.item && F(1)->hp < 500 && F(0)->hp == 500);
  start(MOVE_PLUCK, 0);
  F(1)->p.item = ITEM_SITRUS_BERRY;
  V(1)->substitute = 100;
  go();
  CHECK(F(1)->p.item == ITEM_SITRUS_BERRY && V(1)->substitute < 100);
  start(MOVE_BUG_BITE, 0);
  F(1)->p.item = ITEM_SITRUS_BERRY;
  F(1)->ability = ABILITY_STICKY_HOLD;
  go();
  CHECK(F(1)->p.item == ITEM_SITRUS_BERRY);
}

static void turn_effects(void) {
  start(MOVE_PLASMA_FISTS, 0);
  V(0)->type[0] = V(0)->type[1] = TYPE_GROUND;
  pokemon_set_move(&F(1)->p, 0, MOVE_TACKLE);
  go();
  CHECK(F(1)->hp < 1000 && F(0)->hp == 1000);
  pokemon_set_move(&F(0)->p, 0, MOVE_SWORDS_DANCE);
  go();
  CHECK(F(0)->hp < 1000);

  start(MOVE_PLASMA_FISTS, 0);
  V(0)->type[0] = V(0)->type[1] = V(1)->type[0] = V(1)->type[1] = TYPE_GROUND;
  pokemon_set_move(&F(1)->p, 0, MOVE_TACKLE);
  go();
  CHECK(F(1)->hp == 1000 && F(0)->hp < 1000);

  start(MOVE_BEAK_BLAST, 0);
  pokemon_set_move(&F(1)->p, 0, MOVE_TACKLE);
  go();
  CHECK(F(1)->status == STATUS_BURN);
  start(MOVE_BEAK_BLAST, 0);
  pokemon_set_move(&F(1)->p, 0, MOVE_WATER_PULSE);
  go();
  CHECK(F(0)->hp < 1000 && F(1)->status != STATUS_BURN);
  start(MOVE_BEAK_BLAST, 0);
  pokemon_set_move(&F(1)->p, 0, MOVE_TACKLE);
  F(1)->p.item = ITEM_PROTECTIVE_PADS;
  go();
  CHECK(F(0)->hp < 1000 && F(1)->status != STATUS_BURN);
}

/* Each Max hit follows the move announcement, even after the transformation turn. */
static void check_max_animation(int transformation, int hits) {
  int powers = 0, impacts = 0;
  for (int i = 0; i < b.nevents; ++i) {
    const BattleEvent *event = &b.events[i];
    if (event->side != 0) continue;
    if (event->kind == EV_POWER && event->value == POWER_MAX) ++powers;
    if (event->kind != EV_MOVE) continue;
    CHECK(powers == transformation);
    CHECK(i > 0 && b.events[i-1].kind == EV_TEXT && b.events[i-1].side == 0);
    CHECK(event->text[0] == '1' && event->text[1] == TYPE_NORMAL + 1);
    ++impacts;
  }
  CHECK(powers == transformation && impacts == hits);
}

static void power_tests(void) {
  start(MOVE_TACKLE,0);
  int cannon=estimate(MOVE_DYNAMAX_CANNON);
  F(1)->max_turns=2;
  CHECK(estimate(MOVE_DYNAMAX_CANNON)>cannon*18/10);
  start(MOVE_TERA_BLAST,0);
  F(0)->tera=TYPE_ELECTRIC+1;
  V(1)->type[0]=V(1)->type[1]=TYPE_GROUND;
  CHECK(estimate(MOVE_TERA_BLAST)==0);
  start(MOVE_TACKLE,0);
  F(0)->ability=ABILITY_MAGICIAN;
  F(0)->hp=400;
  F(1)->p.item=ITEM_SITRUS_BERRY;
  go();
  CHECK(!F(1)->p.item && !F(0)->p.item && F(0)->hp==650);
  start(MOVE_TACKLE,1);
  F(3)->stat[STAT_SPE]=240;
  pokemon_set_move(&F(1)->p,0,MOVE_FOLLOW_ME);
  pokemon_set_move(&F(3)->p,0,MOVE_RAGE_POWDER);
  go();
  CHECK(F(3)->hp<1000 && F(1)->hp==1000);
  start(MOVE_DRAGON_DANCE,1);
  F(1)->ability=F(3)->ability=ABILITY_DANCER;
  go();
  int copied[2]={-1,-1}, copies=0;
  for (int i=0;i<b.nevents && copies<2;i++)
    if(b.events[i].kind==EV_MOVE && b.events[i].value==MOVE_DRAGON_DANCE && b.events[i].side)
      copied[copies++]=b.events[i].side;
  CHECK(copied[0]==3 && copied[1]==1);
  int healed=0;
  for (int seed=1;seed<=100;seed++) {
    start(MOVE_SWORDS_DANCE,1);
    b.rng=seed;
    F(0)->ability=F(2)->ability=ABILITY_HEALER;
    F(0)->status=F(2)->status=STATUS_POISON;
    go();
    if(!F(0)->status && !F(2)->status) healed++;
  }
  CHECK(healed>0 && healed<100);
  start(MOVE_TERA_STARSTORM,1);
  a.mon[0].species=SPECIES_TERAPAGOS_NORMAL;
  battle_start_ex(&b,&a,&c,"Test",32,true,false,true);
  b.power=POWER_TERA;acts[0].mega=true;
  go();
  CHECK(F(1)->hp<F(1)->max_hp && F(3)->hp<F(3)->max_hp && F(2)->hp==F(2)->max_hp);
  start(MOVE_TERA_BLAST,0);
  a.mon[0].species=SPECIES_TERAPAGOS_NORMAL;
  battle_start(&b,&a,&c,"Test",32,true,false);
  b.power=POWER_TERA;acts[0].mega=true;go();
  CHECK(V(0)->stage[STAGE_ATK]==-1 && V(0)->stage[STAGE_SPA]==-1);
  start(MOVE_TERA_STARSTORM,0);
  a.mon[0].species=SPECIES_TERAPAGOS_NORMAL;
  battle_start(&b,&a,&c,"Test",32,true,false);
  b.power=POWER_TERA;b.weather=WEATHER_SUN;b.terrain=TERRAIN_GRASSY;
  int shell_hp=F(0)->max_hp;
  acts[0].mega=true;go();
  CHECK(F(0)->tera==TYPE_MYSTERY+1 && F(0)->max_hp>shell_hp && !b.weather && !b.terrain);
  CHECK(V(0)->type[0]==TYPE_NORMAL);
  for(int j=0;j<4;j++){
    start(MOVE_TACKLE,0);
    a.mon[0].species=(int[]){SPECIES_OGERPON_TEAL,SPECIES_OGERPON_WELLSPRING,SPECIES_OGERPON_HEARTHFLAME,SPECIES_OGERPON_CORNERSTONE}[j];
    battle_start(&b,&a,&c,"Test",32,true,false);
    b.power=POWER_TERA; acts[0].mega=true;go();
    int stage=(int[]){STAGE_SPE,STAGE_SPD,STAGE_ATK,STAGE_DEF}[j];
    int type=(int[]){TYPE_GRASS,TYPE_WATER,TYPE_FIRE,TYPE_ROCK}[j];
    CHECK(F(0)->tera==type+1 && V(0)->stage[stage]==1);
  }
  start(MOVE_TACKLE,0);
  b.power=POWER_TERA;
  b.side[0].mega_allowed=true;
  F(0)->p.item=ITEM_NONE;
  acts[0].mega=true;
  int original=estimate(MOVE_TACKLE);
  go();
  CHECK(F(0)->tera==TYPE_NORMAL+1 && b.side[0].mega_used);
  CHECK(estimate(MOVE_TACKLE)>original && battle_can_mega(&b,0)<0);
  start(MOVE_TACKLE,0);
  b.power=POWER_TERA;
  b.side[0].mega_allowed=true;
  F(0)->p.item=ITEM_LEFTOVERS; F(0)->p.tera_choice=TYPE_WATER+1;
  acts[0].mega=true;
  go();
  CHECK(V(0)->type[0]==TYPE_WATER && V(0)->type[1]==TYPE_WATER);
  acts[0]=(Action){.kind=ACT_SWITCH,.index=1};
  go();
  acts[0].index=0;
  go();
  CHECK(!F(0)->tera && V(0)->type[0]==TYPE_NORMAL && battle_can_mega(&b,0)<0);

  start(MOVE_TACKLE,0);
  b.power=POWER_MAX;
  b.side[0].mega_allowed=true;
  F(0)->p.item=ITEM_NONE;
  acts[0].mega=true;
  go();
  check_max_animation(1, 1);
  CHECK(F(0)->max_hp==2000 && F(0)->max_turns==2 && V(1)->stage[STAGE_SPE]==-1);
  acts[0].mega=false;
  acts[0].index=1;
  pokemon_set_move(&F(1)->p,0,MOVE_TACKLE);
  go();
  check_max_animation(0, 0);
  CHECK(F(0)->hp==2000 && F(0)->max_turns==1);
  acts[0].index=0;
  go();
  check_max_animation(0, 1);
  CHECK(F(0)->max_hp==1000 && F(0)->hp<1000 && !F(0)->max_turns);
  CHECK(battle_can_mega(&b,0)<0);
  start(MOVE_TACKLE,0);b.power=POWER_MAX;b.side[0].mega_allowed=true;
  F(0)->p.item=ITEM_LEFTOVERS;acts[0].mega=true;go();
  CHECK(F(0)->max_turns==2);
  acts[0]=(Action){.kind=ACT_SWITCH,.index=1};go();
  CHECK(!b.side[0].team[0].max_turns && b.side[0].team[0].max_hp==1000);
  acts[0].index=0;go();CHECK(!F(0)->max_turns && battle_can_mega(&b,0)<0);

  start(MOVE_TACKLE,0);
  b.power=POWER_Z;
  for(int q=0;q<2;q++){
    pokemon_set_move(&F(q)->p,0,MOVE_TACKLE);
    b.side[q].mega_allowed=true;
    F(q)->p.item=ITEM_NORMALIUM_Z;
    acts[q].mega=true;
  }
  go();
  CHECK(b.side[0].mega_used && b.side[1].mega_used);
  CHECK(1000-F(1)->hp>original*2 && 1000-F(0)->hp>original*2);
  CHECK(battle_can_mega(&b,0)<0 && battle_can_mega(&b,1)<0);
  start(MOVE_TACKLE,0);
  F(0)->ability=ABILITY_MAGICIAN;
  F(1)->p.item=ITEM_LEFTOVERS;
  F(1)->hp=1;
  go();
  CHECK(F(0)->p.item==ITEM_LEFTOVERS && !F(1)->p.item);
  start(MOVE_SWORDS_DANCE,0);
  F(0)->ability=ABILITY_EMERGENCY_EXIT;
  F(0)->status=STATUS_POISON;
  F(0)->hp=501;
  go();
  CHECK(b.side[0].active[0]==1);
}

static void check_restore_hp(void) {
  const int cases[][4] = {
    {MOVE_RECOVER, WEATHER_NONE, 167, 84}, {MOVE_RECOVER, WEATHER_SUN, 168, 84},
    {MOVE_SHORE_UP, WEATHER_SAND, 167, 112}, {MOVE_SHORE_UP, WEATHER_NONE, 167, 84},
    {MOVE_SYNTHESIS, WEATHER_SUN, 167, 112}, {MOVE_MOONLIGHT, WEATHER_RAIN, 167, 42}
  };
  for (unsigned i=0;i<sizeof cases/sizeof *cases;i++){
    start(cases[i][0],0);
    F(0)->hp=10; F(0)->max_hp=cases[i][2];
    F(0)->p.item=ITEM_SAFETY_GOGGLES;
    b.weather=cases[i][1]; b.weather_turns=5;
    go();
    CHECK(F(0)->hp==10+cases[i][3]);
  }
}
int main(void) {
  check_restore_hp();
  power_tests();
  chained_moves();
  berry_moves();
  turn_effects();
  national_abilities();
  strategies();
  doubles_regressions();
  targeted();
  printf("%d assertions, %d failures\n", checks, failures);
  for (int kind = 0; kind < 3; kind++) {
    int count = kind == 0 ? NUM_MOVES : kind == 1 ? NUM_ABILITYS : NUM_ITEMS;
    for (int id = 1; id < count; id++)
      for (int duo = 0; duo < 2; duo++)
        for (int side = 0; side < 2; side++) {
          start(kind == 0 ? id : MOVE_BODY_SLAM, duo);
          if (kind == 1) F(side)->ability = id;
          if (kind == 2) F(side)->p.item = id;
          if (kind == 0 && side) F(0)->ability = ABILITY_SHEER_FORCE;
          for (int t = 0; t < 3 && !b.result; t++)
            go();
          for (int j = 0; j < battle_positions(&b); j++)
            if (F(j)->hp > F(j)->max_hp) failures++;
        }
    printf("%d %s exercised in singles and doubles\n", count - 1,
           kind == 0   ? "moves"
           : kind == 1 ? "abilities"
                       : "items");
  }
  return failures != 0;
}
