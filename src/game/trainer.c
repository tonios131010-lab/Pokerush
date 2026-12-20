#include "game/trainer.h"
#include <string.h>
#include "assets.h"
#include "core/rng.h"
#include "data.h"
#include "game/battle.h"

bool trainer_pre_evolutions;

const uint16_t starter_species[STARTER_COUNT] = {
    SPECIES_VENUSAUR,    SPECIES_CHARIZARD,  SPECIES_BLASTOISE, SPECIES_MEGANIUM,  SPECIES_TYPHLOSION, SPECIES_FERALIGATR,
    SPECIES_SCEPTILE,    SPECIES_BLAZIKEN,   SPECIES_SWAMPERT,  SPECIES_TORTERRA,  SPECIES_INFERNAPE,  SPECIES_EMPOLEON,
    SPECIES_SERPERIOR,   SPECIES_EMBOAR,     SPECIES_SAMUROTT,  SPECIES_CHESNAUGHT, SPECIES_DELPHOX,   SPECIES_GRENINJA,
    SPECIES_DECIDUEYE,   SPECIES_INCINEROAR, SPECIES_PRIMARINA, SPECIES_RILLABOOM, SPECIES_CINDERACE,  SPECIES_INTELEON,
    SPECIES_MEOWSCARADA, SPECIES_SKELEDIRGE, SPECIES_QUAQUAVAL,
};

/* ------------------------------------------------------------------------- archétypes */

typedef struct {
  uint8_t weather;   /* WEATHER_* recherchée */
  uint16_t moves[8]; /* attaques favorites */
  uint8_t items[4];  /* objets favoris */
} Style;

static const Style styles[NUM_ARCHETYPES] = {
    [ARCH_BALANCED] = {WEATHER_NONE, {0}, {ITEM_LEFTOVERS, ITEM_LIFE_ORB, ITEM_SITRUS_BERRY, ITEM_LUM_BERRY}},
    [ARCH_RAIN] = {WEATHER_RAIN, {MOVE_RAIN_DANCE, MOVE_SURF, MOVE_HYDRO_PUMP, MOVE_THUNDER, MOVE_WATERFALL, MOVE_HURRICANE},
                   {ITEM_MYSTIC_WATER, ITEM_LEFTOVERS, ITEM_LIFE_ORB}},
    [ARCH_SUN] = {WEATHER_SUN, {MOVE_SUNNY_DAY, MOVE_SOLAR_BEAM, MOVE_FIRE_BLAST, MOVE_FLAMETHROWER, MOVE_SYNTHESIS,
                                MOVE_MORNING_SUN, MOVE_ERUPTION, MOVE_GROWTH}, {ITEM_CHARCOAL, ITEM_MIRACLE_SEED, ITEM_LIFE_ORB}},
    [ARCH_SAND] = {WEATHER_SAND, {MOVE_SANDSTORM, MOVE_EARTHQUAKE, MOVE_ROCK_SLIDE, MOVE_STONE_EDGE},
                   {ITEM_LEFTOVERS, ITEM_SOFT_SAND, ITEM_HARD_STONE, ITEM_CHOICE_BAND}},
    [ARCH_SNOW] = {WEATHER_SNOW, {MOVE_SNOWSCAPE, MOVE_BLIZZARD, MOVE_ICE_BEAM, MOVE_FREEZE_DRY, MOVE_ICICLE_CRASH},
                   {ITEM_NEVER_MELT_ICE, ITEM_LEFTOVERS, ITEM_LIFE_ORB}},
    [ARCH_BATON] = {WEATHER_NONE, {MOVE_BATON_PASS, MOVE_SUBSTITUTE, MOVE_SWORDS_DANCE, MOVE_CALM_MIND, MOVE_AGILITY,
                                   MOVE_DRAGON_DANCE, MOVE_IRON_DEFENSE, MOVE_NASTY_PLOT}, {ITEM_LEFTOVERS, ITEM_LUM_BERRY}},
    [ARCH_STALL] = {WEATHER_NONE, {MOVE_TOXIC, MOVE_SPIKES, MOVE_LEECH_SEED, MOVE_RECOVER, MOVE_SOFT_BOILED, MOVE_ROAR,
                                   MOVE_WILL_O_WISP, MOVE_PROTECT}, {ITEM_LEFTOVERS, ITEM_ROCKY_HELMET, ITEM_BLACK_SLUDGE}},
    [ARCH_PHYSICAL] = {WEATHER_NONE, {MOVE_SWORDS_DANCE, MOVE_DRAGON_DANCE, MOVE_BULK_UP, MOVE_BELLY_DRUM, MOVE_SHELL_SMASH},
                       {ITEM_LIFE_ORB, ITEM_MUSCLE_BAND, ITEM_LUM_BERRY, ITEM_WEAKNESS_POLICY}},
    [ARCH_SPECIAL] = {WEATHER_NONE, {MOVE_CALM_MIND, MOVE_NASTY_PLOT, MOVE_QUIVER_DANCE},
                      {ITEM_LIFE_ORB, ITEM_WISE_GLASSES, ITEM_LEFTOVERS, ITEM_ASSAULT_VEST}},
    [ARCH_CHOICE] = {WEATHER_NONE, {MOVE_U_TURN, MOVE_VOLT_SWITCH, MOVE_FLIP_TURN},
                     {ITEM_CHOICE_BAND, ITEM_CHOICE_SPECS, ITEM_CHOICE_SCARF}},
    [ARCH_MONOTYPE] = {WEATHER_NONE, {0}, {ITEM_LEFTOVERS, ITEM_LIFE_ORB, ITEM_SITRUS_BERRY}},
    [ARCH_TRICK_ROOM] = {WEATHER_NONE, {MOVE_TRICK_ROOM, MOVE_BODY_PRESS, MOVE_GIGA_IMPACT}, {ITEM_LIFE_ORB, ITEM_SITRUS_BERRY}},
    [ARCH_TAILWIND] = {WEATHER_NONE, {MOVE_TAILWIND, MOVE_HURRICANE, MOVE_DRAGON_DANCE}, {ITEM_LIFE_ORB, ITEM_LEFTOVERS}},
    [ARCH_HAZARDS] = {WEATHER_NONE, {MOVE_STEALTH_ROCK, MOVE_SPIKES, MOVE_TOXIC_SPIKES, MOVE_DRAGON_TAIL, MOVE_ROAR,
                                     MOVE_WHIRLWIND, MOVE_RAPID_SPIN}, {ITEM_HEAVY_BOOTS, ITEM_ROCKY_HELMET, ITEM_LEFTOVERS}},
};

static const SpeciesInfo *sp_info(uint16_t sp) { return &species_info[sp]; }
static bool is_type(const SpeciesInfo *s, uint8_t t) { return s->type1 == t || s->type2 == t; }
static bool has_ability(const SpeciesInfo *s, uint16_t a) { return s->ability0 == a || s->ability1 == a; }
static unsigned bulk(const SpeciesInfo *s) { return s->base[STAT_HP] + s->base[STAT_DEF] + s->base[STAT_SPD]; }

static bool learns(const SpeciesInfo *s, uint16_t move) {
  for (uint8_t i = 0; i < s->learn_cnt; i++)
    if (species_learnset(s, i) == move) return true;
  return false;
}

static bool favorite(uint8_t arch, uint16_t move) {
  for (int i = 0; i < 8 && styles[arch].moves[i]; i++)
    if (styles[arch].moves[i] == move) return true;
  return false;
}

uint8_t species_stone(uint16_t species) {
  for (int i = NUM_BASE_SPECIES; i < DUEL_START; i++)
    if (species_info[i].is_mega && species_info[i].mega_base == species) return (uint8_t)species_info[i].stone;
  return ITEM_NONE;
}

static bool carrier(const Pokemon *p) {
  return p->gmax || p->tera_choice || z_usable(p,p->item) || mega_form(p->species,p->item)>=0;
}

/* Preserve the boss lead and ace, or replace the lowest ranked regular pick. */
static void keep_carrier(const Trainer *t, Team *out) {
  if (!t->mega || out->count!=4) return;
  for (int i=0;i<4;i++) if (carrier(&out->mon[i])) return;
  for (int i=0;i<t->team.count;i++) {
    if (!carrier(&t->team.mon[i])) continue;
    out->mon[t->boss ? 2 : 3]=t->team.mon[i];
    return;
  }
}

void trainer_bring(const Trainer *t, const Team *opponent, int n, Team *out) {
  if (t->boss) {
    /* Deux titulaires, un soutien et l'as, sans contre-sélection selon le joueur. */
    *out = t->team;
    if (out->count > n && n > 0) {
      if(n==4 && out->count==6 && (t->roll&1)){
        out->mon[1]=t->team.mon[3];
        out->mon[2]=t->team.mon[t->stage==100 && trainer_difficulty==DIFF_NORMAL?1:4];
      }
      out->mon[n-1] = out->mon[out->count-1];
      if(n==4 && t->stage==90 && trainer_difficulty!=DIFF_HARD && !carrier(&out->mon[0]))out->mon[0].item=0;
      if(n==4 && t->stage>=96 && t->stage<=100 && trainer_difficulty==DIFF_NORMAL)
        out->mon[1].training=0;
      if(n==4 && t->stage==100 && trainer_difficulty==DIFF_NORMAL)
        out->mon[0].training=out->mon[1].training=0;
      out->count = n;
      keep_carrier(t,out);
    }
    return;
  }
  int score[TEAM_MAX];
  for (int i = 0; i < t->team.count; i++) {
    const Pokemon *p = &t->team.mon[i];
    const SpeciesInfo *s = sp_info(p->species);
    score[i] = s->tier * 10 + ((item_info[p->item].effect == ITEM_EFFECT_MEGA_STONE || p->item>=ITEM_MAX_BAND) && t->mega ? 40 : 0);
    for (int j = 0; j < opponent->count; j++) { /* ses types contre ceux d'en face */
      const SpeciesInfo *o = sp_info(opponent->mon[j].species);
      for (int k = 0; k < (s->type1 == s->type2 ? 1 : 2); k++) {
        uint8_t a = (uint8_t)(k ? s->type2 : s->type1);
        static const uint8_t mult[] = {0, 1, 2, 4};
        int e = mult[type_effect(a, (uint8_t)o->type1)] * (o->type2 != o->type1 ? mult[type_effect(a, (uint8_t)o->type2)] : 2);
        score[i] += e > 4 ? 6 : e < 4 ? -3 : 0;
      }
    }
  }
  out->count = 0;
  bool used[TEAM_MAX] = {false};
  int take = n < t->team.count ? n : t->team.count;
  while (out->count < take) {
    int best = -1;
    for (int i = 0; i < t->team.count; i++)
      if (!used[i] && (best < 0 || score[i] > score[best])) best = i;
    used[best] = true;
    out->mon[out->count++] = t->team.mon[best];
  }
  keep_carrier(t,out);
}

uint8_t species_form_item(uint16_t species, uint32_t *rng) {
  uint8_t pick[24], n = 0;
  for (int i = NUM_BASE_SPECIES; i < DUEL_START && n < 24; i++)
    if (species_info[i].is_form && species_info[i].mega_base == species) pick[n++] = (uint8_t)species_info[i].stone;
  return n ? pick[rng ? rng_below(rng, n) : 0] : ITEM_NONE;
}

/* Ce que l'espèce apporte au style ; < 0 : à écarter. */
static int affinity(uint16_t sp, uint8_t arch, uint8_t type) {
  const SpeciesInfo *s = sp_info(sp);
  int a = 0;
  switch (arch) {
    case ARCH_RAIN:
      a = has_ability(s, ABILITY_DRIZZLE) * 8 + has_ability(s, ABILITY_SWIFT_SWIM) * 5 +
          has_ability(s, ABILITY_RAIN_DISH) * 3 + is_type(s, TYPE_WATER) * 2;
      break;
    case ARCH_SUN:
      a = has_ability(s, ABILITY_DROUGHT) * 8 + has_ability(s, ABILITY_CHLOROPHYLL) * 5 +
          has_ability(s, ABILITY_SOLAR_POWER) * 4 + is_type(s, TYPE_FIRE) * 2 + is_type(s, TYPE_GRASS);
      break;
    case ARCH_SAND:
      a = has_ability(s, ABILITY_SAND_STREAM) * 8 + (has_ability(s, ABILITY_SAND_RUSH) || has_ability(s, ABILITY_SAND_FORCE)) * 4 +
          (is_type(s, TYPE_ROCK) || is_type(s, TYPE_GROUND) || is_type(s, TYPE_STEEL)) * 3;
      break;
    case ARCH_SNOW: a = has_ability(s, ABILITY_SNOW_WARNING) * 8 + is_type(s, TYPE_ICE) * 5; break;
    case ARCH_STALL: a = (int)bulk(s) / 60 - 2; break;
    case ARCH_PHYSICAL: a = (s->base[STAT_ATK] >= 110) * 4 + (s->base[STAT_SPE] >= 90); break;
    case ARCH_SPECIAL: a = (s->base[STAT_SPA] >= 110) * 4 + (s->base[STAT_SPE] >= 90); break;
    case ARCH_CHOICE:
      a = (s->base[STAT_SPE] >= 95) * 2 + (s->base[STAT_ATK] >= 110 || s->base[STAT_SPA] >= 110) * 2;
      break;
    case ARCH_TRICK_ROOM:
      if (s->base[STAT_SPE] > 70) return -1;
      a = (s->base[STAT_SPE] <= 50) * 4 + (s->base[STAT_ATK] >= 110 || s->base[STAT_SPA] >= 110) * 3;
      break;
    case ARCH_HAZARDS: a = (int)bulk(s) / 80; break;
    case ARCH_MONOTYPE: return is_type(s, type) ? 6 : -1;
  }
  int fav = 0;
  for (int i = 0; i < 8 && styles[arch].moves[i]; i++) fav += learns(s, styles[arch].moves[i]);
  return a + (fav > 3 ? 3 : fav);
}

/* ------------------------------------------------------------------------- un Pokémon */

/* Valeur d'une attaque offensive pour cette espèce : puissance utile × précision × même type × stat. */
static uint32_t attack_value(const SpeciesInfo *s, uint16_t move) {
  const MoveInfo *m = &move_info[move];
  if (move_is_status(m)) return 0;
  uint32_t p = m->power;
  switch (m->effect) {
    case EFFECT_FIXED_LEVEL:
    case EFFECT_FIXED_40: p = 55; break;
    case EFFECT_MULTI_HIT: p *= 3; break;
    case EFFECT_DOUBLE_HIT: p *= 2; break;
    case EFFECT_RECHARGE:
    case EFFECT_SOLAR:
    case EFFECT_CHARGE: p = p * 2 / 3; break;
    case EFFECT_EXPLODE: p /= 3; break;
    case EFFECT_ERUPTION: p = 120; break;
    case EFFECT_U_SPA_DOWN2:
    case EFFECT_U_ATK_DEF_DOWN:
    case EFFECT_CRASH:
    case EFFECT_RAMPAGE: p = p * 5 / 6; break;
    case EFFECT_FAKE_OUT:
    case EFFECT_RAPID_SPIN: p = 35; break;
    case EFFECT_KNOCK_OFF: p = p * 5 / 4; break;
    case EFFECT_SUCKER_PUNCH: p = p * 3 / 4; break;
    case EFFECT_PIVOT: p = p * 6 / 5; break;
  }
  p = p * (m->accuracy ? m->accuracy : 100) / 100;
  if (is_type(s, m->type)) p = p * 3 / 2;
  uint16_t stat = m->effect == EFFECT_BODY_PRESS ? s->base[STAT_DEF] : m->special ? s->base[STAT_SPA] : s->base[STAT_ATK];
  /* Une petite puissance éditée doit rester sélectionnable. */
  return p * stat >= 100 ? p * stat / 100 : 1;
}

static bool is_setup(uint8_t e) {
  return (e >= EFFECT_U_ATK_UP2 && e <= EFFECT_SHELL_SMASH) || e == EFFECT_BELLY_DRUM || e == EFFECT_CURSE;
}

static uint32_t status_value(const SpeciesInfo *s, uint16_t move, uint8_t arch) {
  uint8_t e = move_info[move].effect;
  if (favorite(arch, move)) return 110;
  bool phys = s->base[STAT_ATK] >= 95, spec = s->base[STAT_SPA] >= 95;
  switch (e) {
    case EFFECT_U_ATK_UP2:
    case EFFECT_U_ATK_SPE_UP:
    case EFFECT_U_ATK_DEF_UP:
    case EFFECT_BELLY_DRUM:
    case EFFECT_CURSE: return phys ? 65 : 5;
    case EFFECT_U_SPA_SPD_UP:
    case EFFECT_U_SPA_UP2:
    case EFFECT_U_SPA_SPD_SPE_UP: return spec ? 65 : 5;
    case EFFECT_SHELL_SMASH:
    case EFFECT_U_ATK_SPA_UP: return phys || spec ? 55 : 5;
    case EFFECT_HEAL_HALF:
    case EFFECT_HEAL_WEATHER: return bulk(s) >= 260 ? 70 : 35;
    case EFFECT_SLEEP: return 70;
    case EFFECT_PARALYZE:
    case EFFECT_BADLY_POISON: return 45;
    case EFFECT_BURN: return 40;
    case EFFECT_STEALTH_ROCK: return 50;
    case EFFECT_SPIKES:
    case EFFECT_TOXIC_SPIKES:
    case EFFECT_LEECH_SEED: return 40;
    case EFFECT_CONFUSE:
    case EFFECT_REFLECT:
    case EFFECT_LIGHT_SCREEN:
    case EFFECT_SUBSTITUTE:
    case EFFECT_TAILWIND:
    case EFFECT_TAUNT: return 25;
    case EFFECT_REST:
    case EFFECT_ROAR:
    case EFFECT_HEAL_BELL: return 20;
    case EFFECT_TRICK_ROOM: return s->base[STAT_SPE] <= 50 ? 45 : 2;
    default: return 8;
  }
}

static uint8_t booster_for(uint8_t type) {
  for (int i = 1; i < NUM_ITEMS; i++)
    if (item_info[i].effect == ITEM_EFFECT_TYPE_BOOST && item_info[i].type == type) return i;
  return ITEM_LEFTOVERS;
}

Pokemon trainer_build(uint16_t species, uint8_t archetype, uint8_t skill, bool item, uint32_t *rng) {
  Pokemon p;
  memset(&p, 0, sizeof p);
  p.species = species;
  const SpeciesInfo *s = sp_info(species);
  uint32_t noise = 10u * (uint32_t)(10 - (skill > 10 ? 10 : skill)) + 5;
  uint16_t chosen[MOVES_MAX] = {0};
  int n = 0, statuses = 0, setups = 0;
  int max_status = archetype == ARCH_STALL || archetype == ARCH_BATON || archetype == ARCH_HAZARDS ? 3 :
                   archetype == ARCH_CHOICE ? 0 : 2;
  uint32_t best_attack = 0;
  bool special_main = false;

  while (n < MOVES_MAX) {
    uint32_t best = 0;
    uint16_t pick = 0;
    for (uint8_t i = 0; i < s->learn_cnt; i++) {
      uint16_t mv = species_learnset(s, i);
      if(mv==MOVE_TERA_BLAST)continue;
      const MoveInfo *m = &move_info[mv];
      bool dup = false, same_type = false;
      for (int k = 0; k < n; k++) {
        dup |= chosen[k] == mv;
        same_type |= !move_is_status(&move_info[chosen[k]]) && move_info[chosen[k]].type == m->type;
      }
      if (dup) continue;
      uint32_t v;
      if (move_is_status(m)) {
        if(m->effect>=EFFECT_FOLLOW_ME && m->effect<=EFFECT_QUICK_GUARD)continue; /* generic builds also fight singles */
        if (statuses >= max_status || n == 0 || (is_setup(m->effect) && setups)) continue;
        if (m->effect == EFFECT_PROTECT && archetype != ARCH_STALL) continue;
        v = status_value(s, mv, archetype);
      } else {
        v = attack_value(s, mv);
        if (same_type) v /= 3; /* une deuxième attaque du même type couvre peu */
        if (favorite(archetype, mv)) v = v * 3 / 2;
      }
      v = v * (100 + rng_below(rng, noise)) / 100;
      if (skill <= 2) v = 1 + rng_below(rng, 100) + (n == 0 ? v : 0); /* les débutants choisissent au hasard */
      if (!pick || v > best) best = v, pick = mv;
    }
    if (!pick) break;
    const MoveInfo *m = &move_info[pick];
    if (move_is_status(m)) statuses++, setups += is_setup(m->effect);
    else if (attack_value(s, pick) > best_attack) best_attack = attack_value(s, pick), special_main = m->special;
    chosen[n++] = pick;
  }
  for (int k = 0; k < n; k++) pokemon_set_move(&p, (uint8_t)k, chosen[k]);

  /* nature selon le rôle */
  bool fast = s->base[STAT_SPE] >= 90;
  if (skill < 4) p.nature = (uint8_t)rng_below(rng, NUM_NATURES);
  else if (archetype == ARCH_TRICK_ROOM) p.nature = special_main ? 17 : 2; /* Discret / Brave */
  else if (archetype == ARCH_STALL || (statuses >= 2 && bulk(s) >= 260))
    p.nature = special_main ? (s->base[STAT_DEF] > s->base[STAT_SPD] ? 5 : 20) : (s->base[STAT_DEF] > s->base[STAT_SPD] ? 8 : 23);
  else if (special_main) p.nature = fast ? 10 : 15; /* Timide / Modeste */
  else p.nature = fast ? 13 : 3;                   /* Jovial / Rigide */
  p.ability = s->ability1 && rng_percent(rng, 50);
  if (s->ability1 == ABILITY_IMPOSTER) p.ability = 1;

  if (item) {
    const Style *st = &styles[archetype];
    uint8_t it = ITEM_NONE;
    if (st->items[0] && rng_percent(rng, 60)) {
      int k = 0;
      while (k < 4 && st->items[k]) k++;
      it = st->items[rng_below(rng, (uint32_t)k)];
      if (it == ITEM_CHOICE_BAND && special_main) it = ITEM_CHOICE_SPECS;
      if (it == ITEM_CHOICE_SPECS && !special_main) it = ITEM_CHOICE_BAND;
      if (it == ITEM_BLACK_SLUDGE && !is_type(s, TYPE_POISON)) it = ITEM_LEFTOVERS;
      if (it == ITEM_ASSAULT_VEST && statuses) it = ITEM_LEFTOVERS;
    } else if (!statuses && skill >= 6) {
      it = rng_percent(rng, 30) ? ITEM_CHOICE_SCARF : special_main ? ITEM_CHOICE_SPECS : ITEM_CHOICE_BAND;
    } else if (statuses >= 2) {
      it = is_type(s, TYPE_POISON) ? ITEM_BLACK_SLUDGE : ITEM_LEFTOVERS;
    } else if (bulk(s) < 210 && fast) {
      it = ITEM_FOCUS_SASH;
    } else if (skill >= 6) {
      it = rng_percent(rng, 50) ? ITEM_LIFE_ORB : ITEM_EXPERT_BELT;
    } else {
      it = rng_percent(rng, 50) ? booster_for(chosen[0] ? (uint8_t)move_info[chosen[0]].type : (uint8_t)s->type1) : ITEM_SITRUS_BERRY;
    }
    p.item = it;
    /* Giratina, Zacian, Arceus… tiennent l'objet de leur forme */
    uint8_t form = species_form_item(species, rng);
    if (form) p.item = form;
  }
  p.shiny = rng_below(rng, PR_SHINY_FOE) == 0;
  return p;
}

/* ------------------------------------------------------------------------- une équipe */

typedef struct {
  uint8_t min_tier, max_tier, legend_pct, size, item_pct;
  bool legends_only;
} Rules;

/* Ces tirages sont exclusifs. Réutiliser la même mémoire économise la pile ARM. */
static union {
  uint8_t weights[NUM_SPECIES];
  uint16_t national[NATIONAL_COUNT];
} lottery;

/* Tire une espèce pas encore dans l'équipe, pondérée par son affinité avec le style. Faute de
 * candidate, les règles s'assouplissent dans l'ordre : rang minimal, puis tout le rang, puis le
 * style lui-même (un type sans assez d'espèces) ; jamais l'interdiction des légendaires. */
static uint16_t pick_species(const Trainer *t, const Rules *r, uint32_t *rng) {
  uint8_t *draft_weights = lottery.weights;
  uint32_t total = 0;
  for (int relax = 0; relax < 4 && !total; relax++) {
    for (int i = 0; i < ROSTER_SIZE; i++) {
      int sp = roster_species(i);
      if (!trainer_pre_evolutions && pre_evolution(sp)) continue;
      const SpeciesInfo *s = sp_info((uint16_t)sp);
      bool used = false;
      for (int k = 0; k < t->team.count; k++) used |= t->team.mon[k].species == sp;
      int a = relax >= 3 ? 0 : affinity((uint16_t)sp, t->archetype, t->type);
      bool tier_ok = relax >= 2 || (s->tier >= (relax ? 0 : r->min_tier) && s->tier <= r->max_tier);
      /* jamais de légendaire là où il n'est pas permis ; le Maître peut en manquer */
      bool legend_ok = r->legends_only ? s->legendary || relax >= 2 : !s->legendary;
      if (t->mega && a >= 0 && species_stone((uint16_t)sp)) a += 3;
      if (a >= 0 && t->archetype != ARCH_MONOTYPE && is_type(s, t->type)) a += 4; /* type favori */
      /* CLAUDE CODE, le POKéMON secret, n'apparaît que dans le draft */
      draft_weights[sp] = used || a < 0 || !tier_ok || !legend_ok || sp == SPECIES_CLAUDE_CODE ? 0 : (uint32_t)(2 + a);
      total += draft_weights[sp];
    }
  }
  uint32_t x = rng_below(rng, total);
  for (int i = 0; i < ROSTER_SIZE; i++) {
    int sp = roster_species(i);
    if (!trainer_pre_evolutions && pre_evolution(sp)) continue;
    if (x < draft_weights[sp]) return (uint16_t)sp;
    x -= draft_weights[sp];
  }
  return 0;
}

static void assign_mega(Trainer *t);

static void fill_team(Trainer *t, const Rules *r, uint32_t *rng) {
  t->team.count = 0;
  for (int i = 0; i < r->size; i++) {
    bool legend = r->legends_only || (r->legend_pct && rng_percent(rng, r->legend_pct));
    Rules one = *r;
    if (legend) one.legends_only = true, one.max_tier = 7, one.min_tier = 0;
    uint16_t sp = pick_species(t, &one, rng);
    t->team.mon[t->team.count++] = trainer_build(sp, t->archetype, t->skill, rng_percent(rng, r->item_pct), rng);
  }
  /* style météo : si personne n'a le talent, le premier lance la météo lui-même */
  uint8_t w = styles[t->archetype].weather;
  static const uint16_t weather_move[] = {0, MOVE_RAIN_DANCE, MOVE_SUNNY_DAY, MOVE_SANDSTORM, MOVE_SNOWSCAPE};
  static const uint8_t weather_ability[] = {0, ABILITY_DRIZZLE, ABILITY_DROUGHT, ABILITY_SAND_STREAM, ABILITY_SNOW_WARNING};
  if (w && t->skill >= 4) {
    bool setter = false;
    for (int i = 0; i < t->team.count; i++) setter |= pokemon_ability(&t->team.mon[i]) == weather_ability[w];
    for (int i = 0; i < t->team.count && !setter; i++) {
      Pokemon *p = &t->team.mon[i];
      for (int k = 0; k < MOVES_MAX; k++) setter |= pokemon_move(p, (uint8_t)k) == weather_move[w];
      if (!setter && learns(sp_info(p->species), weather_move[w])) {
        pokemon_set_move(p, 3, weather_move[w]);
        setter = true;
        if (i) { /* il passe en tête */
          Pokemon tmp = t->team.mon[0];
          t->team.mon[0] = *p, *p = tmp;
        }
      }
    }
  }
  if (t->mega) assign_mega(t);
}

/* ------------------------------------------------------------------------- noms, sprites, fonds */

static const char *const male_names[2][21] = {
    {"LÉO", "LUCAS", "HUGO", "NOAH", "ADAM", "LOUIS", "JULES", "TOM", "NATHAN", "PAUL", "ENZO", "THÉO", "SACHA", "YANIS",
     "NOÉ", "ROBIN", "ARTHUR", "GABIN", "AXEL", "MAËL", "BASILE"},
    {"JOEY", "LUKE", "HUGH", "NOAH", "ADAM", "LEWIS", "JACK", "TOM", "NATHAN", "PAUL", "OWEN", "THEO", "SAM", "RYAN",
     "BEN", "ROBIN", "ARTHUR", "GABE", "ALEX", "MILES", "BASIL"}};
static const char *const female_names[2][21] = {
    {"EMMA", "JADE", "LOUISE", "ALICE", "LÉA", "CHLOÉ", "INÈS", "MANON", "ZOÉ", "LOLA", "NINA", "ROSE", "ANNA", "LÉNA",
     "MILA", "ELSA", "IRIS", "CLARA", "CÉLIA", "JULIE", "SARAH"},
    {"EMMA", "JADE", "LUCY", "ALICE", "LEAH", "CHLOE", "IVY", "MAY", "ZOE", "LOLA", "NINA", "ROSE", "ANNA", "LENA",
     "MILA", "ELSA", "IRIS", "CLARA", "CELIA", "JULIE", "SARAH"}};
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* Un dresseur ordinaire au rang voulu : le sprite d'une classe d'Émeraude ou de RF/VF, et son nom
 * suivi d'un prénom du bon genre. */
static void dress(Trainer *t, int rank, uint32_t *rng) {
  uint8_t pick[TRAINER_CLASS_COUNT], n = 0;
  for (uint8_t i = 0; i < TRAINER_CLASS_COUNT; i++)
    if (trainer_classes[i].rank == rank) pick[n++] = i;
  uint8_t c = pick[rng_below(rng, n)];
  t->pic = c;
  char gender = trainer_classes[c].gender;
  const char *first = gender == 'm' ? male_names[lang][rng_below(rng, COUNT(male_names[0]))]
                                     : female_names[lang][rng_below(rng, COUNT(female_names[0]))];
  strcat(strcat(strcpy(t->name, L(trainer_classes[c].name, trainer_classes[c].name_en)), " "), first);
}

static uint8_t backdrop_for(uint8_t type, uint32_t *rng) {
  switch (type) {
    case TYPE_WATER: return rng_percent(rng, 50) ? BACKDROP_SEA : BACKDROP_WATER;
    case TYPE_GRASS:
    case TYPE_BUG: return rng_percent(rng, 50) ? BACKDROP_GRASS2 : BACKDROP_GRASS3;
    case TYPE_GROUND:
    case TYPE_ROCK: return rng_percent(rng, 50) ? BACKDROP_DESERT : BACKDROP_CAVE;
    case TYPE_POISON: return BACKDROP_SWAMP;
    default: {
      static const uint8_t plain[] = {BACKDROP_GRASS, BACKDROP_LAND, BACKDROP_LAND2, BACKDROP_GRASS2};
      return plain[rng_below(rng, sizeof plain)];
    }
  }
}

/* Un Boss tous les 10 combats (et le Conseil 4) : une équipe fixe, dans l'ordre, et la stratégie qui va
 * avec. Le premier membre ouvre ; on en garde plus ou moins selon le combat et la difficulté. */
typedef struct {
  const char *name, *name_en;
  uint8_t pic, type, archetype, backdrop, skill, mega, items;
  uint16_t team[6];
} Boss;

static const Boss bosses[] = {
#include "bosses.inc"
};
#define BOSS_COUNT (int)COUNT(bosses)

int trainer_difficulty = DIFF_NORMAL;

/* Le Boss du combat n, ou -1. */
static int boss_for(uint16_t n) {
  if (n % 10 == 0 && n <= 90) return n / 10 - 1;
  if (n >= 96 && n <= 100) return 9 + (n - 96);
  if (n > 100 && n % 10 == 0) return 14 + (n - 110) / 10 % 13;
  return -1;
}


/* Taille d'équipe : 6 au combat 30 (Facile), 20 (Normal) ou 10 (Difficile). */
static uint8_t team_size(uint16_t n) {
  static const uint8_t full_at[3] = {PR_FULL_EASY, PR_FULL_NORMAL, PR_FULL_HARD};
  uint8_t f = full_at[trainer_difficulty];
  if(trainer_difficulty==DIFF_NORMAL && n<13)return n<3?1:n<7?2:3;
  return (uint8_t)(n >= f ? 6 : 1 + 5 * (n - 1) / (f - 1));
}

static void character(Trainer *t, const char *name, uint8_t pic) {
  strcpy(t->name, name);
  t->pic = pic;
}

/* Méga-Évolution : le plus fort de ceux qui ont une forme Méga reçoit sa gemme et passe en dernier. */
static int matchup(int a,const SpeciesInfo *s){
  static const int mult[]={0,1,2,4};
  return mult[type_effect(a,s->type1)]*(s->type1==s->type2?2:mult[type_effect(a,s->type2)]);
}
static bool optional_item(const Pokemon *p){
  switch(item_info[p->item].effect){
    case ITEM_EFFECT_NONE:case ITEM_EFFECT_LEFTOVERS:case ITEM_EFFECT_SHELL_BELL:
    case ITEM_EFFECT_EXPERT_BELT:case ITEM_EFFECT_WISE_GLASSES:case ITEM_EFFECT_MUSCLE_BAND:
    case ITEM_EFFECT_LIFE_ORB:case ITEM_EFFECT_LUM_BERRY:return true;
    default:return false;
  }
}
void trainer_solo_adjust(Team *team,int stage){
  if(stage!=20 || trainer_difficulty!=DIFF_NORMAL)return;
  for(int j=0;j<team->count;j++){
    Pokemon *p=&team->mon[j];
    int e=item_info[p->item].effect;
    if((e>=ITEM_EFFECT_CHOICE_ATK && e<=ITEM_EFFECT_LIFE_ORB) ||
       (e>=ITEM_EFFECT_EXPERT_BELT && e<=ITEM_EFFECT_WISE_GLASSES)){p->item=0;return;}
  }
}
static void assign_mega(Trainer *t) {
  int ace = -1;
  for (int i = 0; i < t->team.count; i++) {
    uint16_t sp = t->team.mon[i].species;
    if ((!i && t->opening) || (!t->boss && !optional_item(&t->team.mon[i])) || item_info[t->team.mon[i].item].effect==ITEM_EFFECT_FORM_ITEM)continue;
    if (species_stone(sp) && (ace < 0 || sp_info(sp)->tier >= sp_info(t->team.mon[ace].species)->tier)) ace = i;
  }
  if (ace < 0) {
    t->mega = false;
    return;
  }
  Pokemon *p = &t->team.mon[ace];
  p->item = species_stone(p->species);
  if(t->boss) return;
  Pokemon tmp = t->team.mon[t->team.count - 1];
  t->team.mon[t->team.count - 1] = *p, *p = tmp;
}

static void specialize(Trainer *t, Pokemon *p, int slot) {
  const SpeciesInfo *s = sp_info(p->species);
  static const uint16_t talents[][3] = {
    {0}, {ABILITY_DRIZZLE, ABILITY_SWIFT_SWIM, ABILITY_RAIN_DISH},
    {ABILITY_DROUGHT, ABILITY_CHLOROPHYLL, ABILITY_SOLAR_POWER},
    {ABILITY_SAND_STREAM, ABILITY_SAND_RUSH, ABILITY_SAND_FORCE},
    {ABILITY_SNOW_WARNING, ABILITY_SLUSH_RUSH, ABILITY_SNOW_CLOAK}
  };
  unsigned weather = styles[t->archetype].weather;
  if (weather) {
    for (int j=0;j<3;j++) {
      uint16_t a=talents[weather][j];
      if (has_ability(s,a)) {
        p->ability = s->ability0 != a;
        if(!j) return; /* Le climat est déjà déclenché à l'entrée. */
        break;
      }
    }
  }
  if (slot && !(t->archetype==ARCH_TRICK_ROOM && slot==2)) return;
  static const uint16_t plans[NUM_ARCHETYPES][4] = {
    [ARCH_HAZARDS]={MOVE_STEALTH_ROCK,MOVE_SPIKES},
    [ARCH_PHYSICAL]={MOVE_DRAGON_DANCE,MOVE_BELLY_DRUM,MOVE_BULK_UP,MOVE_SWORDS_DANCE},
    [ARCH_SPECIAL]={MOVE_CALM_MIND,MOVE_NASTY_PLOT},
    [ARCH_STALL]={MOVE_WILL_O_WISP,MOVE_TOXIC},
    [ARCH_CHOICE]={MOVE_VOLT_SWITCH,MOVE_U_TURN},
    [ARCH_TRICK_ROOM]={MOVE_TRICK_ROOM}, [ARCH_TAILWIND]={MOVE_TAILWIND},
    [ARCH_RAIN]={MOVE_RAIN_DANCE}, [ARCH_SUN]={MOVE_SUNNY_DAY},
    [ARCH_SAND]={MOVE_SANDSTORM}, [ARCH_SNOW]={MOVE_SNOWSCAPE}
  };
  const uint16_t *plan=plans[t->archetype];
  for(int j=0;j<4 && plan[j];j++) {
    uint16_t move=plan[j];
    if(!learns(s,move)) continue;
    int pos=3;
    for(int k=0;k<4;k++) {
      uint16_t old=pokemon_move(p,k);
      if(old==move) {pos=k;break;}
      if(!old || move_is_status(&move_info[old])) pos=k;
    }
    pokemon_set_move(p,pos,move);
    if(!slot) t->opening=move;
    if(move_is_status(&move_info[move])) {
      p->item=move==MOVE_BELLY_DRUM ? ITEM_SITRUS_BERRY : ITEM_FOCUS_SASH;
    }
    return;
  }
}

static void make_boss(Trainer *t, int k, uint16_t n) {
  const Boss *b = &bosses[k];
  uint32_t brng = 0x9E3779B9u * (uint32_t)(k + 1); /* toujours la même équipe */
  character(t, L(b->name, b->name_en), b->pic);
  t->type = b->type, t->archetype = b->archetype, t->backdrop = b->backdrop;
  int mod = trainer_difficulty == DIFF_EASY ? -PR_BOSS_EASY : trainer_difficulty == DIFF_HARD ? PR_BOSS_HARD : 0;
  int skill = b->skill + mod;
  int items = b->items - (trainer_difficulty == DIFF_EASY ? PR_ITEMS_EASY : 0);
  t->skill = (uint8_t)(skill < 0 ? 0 : skill > 10 ? 10 : skill);
  t->loot_bonus = 1, t->boss = true;
  t->mega = b->mega;
  uint8_t size = n >= 96 ? 6 : (uint8_t)(team_size(n) + 1 > 6 ? 6 : team_size(n) + 1 < 3 ? 3 : team_size(n) + 1);
  /* on garde les premiers, mais le chef (le dernier de la liste) mène toujours la danse */
  t->team.count = 0;
  for (int i = 0; i < size; i++) {
    uint16_t sp = b->team[i == size - 1 ? 5 : i];
    if(n>230 && (i==2||i==4)){
      unsigned cycle=(n-101)/130;
      uint32_t pick=brng^cycle;
      int seen=0;
      for(int j=0;j<NUM_BASE_SPECIES;j++){
        const SpeciesInfo *candidate=sp_info(j);
        if(!is_type(candidate,t->type) || candidate->tier<3 || pre_evolution(j) || j==SPECIES_CLAUDE_CODE)continue;
        bool used=false;
        for(int q=0;q<6;q++)used|=b->team[q]==j;
        for(int q=0;q<i;q++)used|=t->team.mon[q].species==j;
        if(!used && !rng_below(&pick,++seen))sp=j;
      }
      brng^=cycle*0x981bc2u;
    }
    /* Équipement et attaques déterministes à taille égale. La difficulté modifie les
     * décisions et le nombre d'objets, sans relancer les dés sur le reste de l'équipe. */
    Pokemon member = trainer_build(sp, b->archetype, b->skill, i + b->items >= size, &brng);
    specialize(t,&member,i);
    if (i + items < size) member.item = 0;
    t->team.mon[t->team.count++] = member;
  }
  if (t->mega) assign_mega(t);
}

static void make_roster(Trainer *t, uint16_t battle, const Team *player, uint32_t *rng) {
  memset(t, 0, sizeof *t);
  uint16_t n = battle ? battle : 1;
  int diff = trainer_difficulty, tier_adj = diff - DIFF_NORMAL;
  int max_tier = 2 + n / PR_TIER_STEP + tier_adj, min_tier = n / 20;
  max_tier = max_tier < 1 ? 1 : max_tier > 7 ? 7 : max_tier;
  min_tier = min_tier > max_tier ? max_tier : min_tier;
  Rules r = {.min_tier = (uint8_t)min_tier, .max_tier = (uint8_t)max_tier,
             .legend_pct = (uint8_t)(n < 50 ? 0 : n < 80 ? 10 : 25),
             .item_pct = (uint8_t)(n < 5 ? 0 : 10 + 2 * n > 100 ? 100 : 10 + 2 * n)};
  if (diff == DIFF_EASY) r.item_pct /= 2;
  r.size = team_size(n);
  int skill = 1 + n / PR_SKILL_STEP + 2 * tier_adj;
  t->skill = (uint8_t)(skill < 0 ? 0 : skill > 10 ? 10 : skill);

  if (n == 1) { /* le starter que celui du joueur bat (Feu contre Plante…) */
    int counter = (int)rng_below(rng, STARTER_COUNT);
    for (int i = 0; i < 3*STARTER_COUNT && player && player->count; i++)
      if (starter_at(i) == player->mon[0].species) counter = i % 3 == 0 ? i + 2 : i - 1;
    if(player && player->count && diff!=DIFF_HARD){
      const SpeciesInfo *mine=sp_info(player->mon[0].species);
      int best=-999,offset=pre_evolution(player->mon[0].species)?2*STARTER_COUNT:0;
      for(int j=0;j<STARTER_COUNT;j++){
        const SpeciesInfo *o=sp_info(starter_at(j+offset));
        int score=0;
        for(int k=0;k<4;k++){
          int id=pokemon_move(&player->mon[0],k);
          const MoveInfo *m=&move_info[id];
          if(!id || move_is_status(m) || m->effect==EFFECT_EXPLODE)continue;
          int value=matchup(m->type,o)*20+m->power/10;
          if(value>score)score=value;
        }
        score+=matchup(mine->type1,o)-matchup(o->type1,mine);
        if(score>best){best=score;counter=j+offset;}
      }
    }
    t->archetype = ARCH_BALANCED, t->skill = PR_RIVAL_SKILL;
    character(t, L("RIVALE FLORA", "RIVAL MAY"), TRAINER_PIC_MAY);
    t->team.count = 1;
    t->team.mon[0] = trainer_build(starter_at(counter), ARCH_BALANCED, 5, false, rng);
    t->type = (uint8_t)species_info[t->team.mon[0].species].type1;
    /* Le premier duel enseigne les types. En facile, éviter une couverture qui éliminerait
     * le starter annoncé avant même sa première action. */
    if (diff != DIFF_HARD) {
      Pokemon *p = &t->team.mon[0];
      const SpeciesInfo *s = &species_info[p->species];
      uint16_t pick = 0;
      for (uint8_t i = 0; i < s->learn_cnt; i++) {
        uint16_t mv = species_learnset(s, i);
      if(mv==MOVE_TERA_BLAST)continue;
        const MoveInfo *m = &move_info[mv];
        if (m->type == t->type && m->power >= 40 && m->power <= (diff==DIFF_NORMAL?70:85) &&
            (!pick || m->power > move_info[pick].power)) pick = mv;
      }
      if(!pick || (player && player->count && matchup(t->type,sp_info(player->mon[0].species))>4))pick=MOVE_TACKLE;
      for (uint8_t k = 0; k < MOVES_MAX; k++) pokemon_set_move(p, k, k ? 0 : pick);
    }
    t->backdrop = BACKDROP_GRASS;
    return;
  }
  int k = boss_for(n);
  if (k >= 0) return make_boss(t, k, n);
  if (n >= PR_RAID_START && rng_percent(rng, PR_RAID_PCT)) { /* raid : un légendaire sauvage géant, au hasard */
    t->wild = true, t->archetype = ARCH_BALANCED, t->skill = 10;
    t->backdrop = rng_percent(rng, 50) ? BACKDROP_CAVE : BACKDROP_SEA;
    Rules one = r;
    one.legends_only = true, one.size = 1, one.item_pct = 100;
    fill_team(t, &one, rng);
    t->type = (uint8_t)species_info[t->team.mon[0].species].type1;
    strcpy(t->name, species_name(t->team.mon[0].species));
    return;
  }
  /* un style au hasard ; les plus élaborés n'arrivent qu'avec l'expérience ; toujours un type favori */
  static const uint8_t pool[] = {ARCH_BALANCED, ARCH_BALANCED, ARCH_MONOTYPE, ARCH_PHYSICAL, ARCH_SPECIAL,
                                 ARCH_RAIN,     ARCH_SUN,      ARCH_SAND,     ARCH_SNOW,     ARCH_STALL,
                                 ARCH_BATON,    ARCH_CHOICE,   ARCH_TRICK_ROOM, ARCH_HAZARDS};
  uint32_t span = n < 10 ? 3 : n < 25 ? 5 : n < 40 ? 12 : sizeof pool;
  t->archetype = pool[rng_below(rng, span)];
  static const uint8_t weather_type[] = {0, TYPE_WATER, TYPE_FIRE, TYPE_ROCK, TYPE_ICE};
  t->type = (uint8_t)rng_below(rng, NUM_TYPES);
  if (t->type == TYPE_MYSTERY) t->type = TYPE_FAIRY;
  if (styles[t->archetype].weather) t->type = weather_type[styles[t->archetype].weather];
  if (n > 100) r.legend_pct = 30, t->skill = 10;
  t->mega = n>10 && rng_percent(rng,n>=50?50:25);
  dress(t, t->skill < 4 ? 0 : t->skill < 8 ? 1 : 2, rng);
  t->backdrop = backdrop_for(t->type, rng);
  fill_team(t, &r, rng);
}

/* Même budget de 66 points que le joueur. Pas de nouveau tirage au rechargement. */
void trainer_make(Trainer *t,uint16_t battle,const Team *player,uint32_t *rng) {
  uint32_t roll=*rng;
  make_roster(t,battle,player,rng);
  t->stage=battle;t->roll=roll;
  if(t->wild){
    Pokemon *p=t->team.mon;
    const SpeciesInfo *sp=sp_info(p->species);
    int best=0;
    for(int j=0;j<sp->learn_cnt;j++){
      int id=species_learnset(sp,j);
      const MoveInfo *m=&move_info[id];
      if(id!=MOVE_TERA_BLAST && m->power>=40 && !move_is_status(m) &&
         (!m->accuracy || m->accuracy>=95) && m->effect!=EFFECT_EXPLODE && m->effect!=EFFECT_RECHARGE &&
         m->effect!=EFFECT_CHARGE && m->effect!=EFFECT_SOLAR && m->effect!=EFFECT_FAKE_OUT &&
         (!best || m->power>move_info[best].power))best=id;
    }
    if(!best)best=MOVE_TACKLE;
    int used=0;
    for(int k=0;k<4;k++){
      int id=pokemon_move(p,k);
      if(!id || id==best || id==MOVE_HELPING_HAND || id==MOVE_FOLLOW_ME || id==MOVE_RAGE_POWDER ||
         move_info[id].effect==EFFECT_EXPLODE || move_info[id].effect==EFFECT_BATON_PASS)continue;
      if(used<3)pokemon_set_move(p,used++,id);
    }
    pokemon_set_move(p,used++,best);
    while(used<4)pokemon_set_move(p,used++,0);
  }
  if(battle<10 || t->wild) return;
  static const uint8_t cap[]={40,60,66};
  unsigned budget=cap[trainer_difficulty]*(battle>100?100:battle)/100;
  /* Lisser la marche entre le dernier Conseil et les deux premiers combats de Ligue. */
  if (t->boss && battle>=96 && battle<=100) {
    static const int8_t adjustment[3][5]={
      {4, 4, -4, 2, 0}, {5, 6, -9, -5, 0}, {2, 2, -6, -3, 0}
    };
    budget+=adjustment[trainer_difficulty][battle-96];
  }
  if(!t->boss){
    budget=budget*3/4;
    if(battle>=15 && battle<=30 && trainer_difficulty!=DIFF_EASY)budget+=4;
  }
  if(battle>230){
    budget+=2*((battle-101)/130);
    if(budget>66)budget=66;
  }
  for(int i=0;i<t->team.count;i++) {
    Pokemon *p=&t->team.mon[i];
    int atk=pokemon_stat(p,STAT_SPA)>pokemon_stat(p,STAT_ATK)?STAT_SPA:STAT_ATK;
    int second=t->archetype==ARCH_TRICK_ROOM?STAT_HP:STAT_SPE;
    unsigned split=budget>64?32:budget/2;
    p->training=split*(training_unit(atk)+training_unit(second))+
      (budget-2*split)*training_unit(second==STAT_HP?STAT_DEF:STAT_HP);
  }
}

uint32_t trainer_stage_seed(uint16_t battle, uint32_t seed) {
  uint32_t local = seed ^ (0x9E3779B9u * battle);
  if (!local) local = 1;
  return rng_next(&local);
}

void trainer_stage(Trainer *t, uint16_t battle, const Team *player, uint32_t seed) {
  uint32_t local = trainer_stage_seed(battle, seed);
  trainer_make(t, battle, player, &local);
}

/* Les trois stades d'une famille de starters se suivent au Pokédex national. */
uint16_t starter_at(int index) {
  uint16_t final = starter_species[index % STARTER_COUNT];
  return index < STARTER_COUNT ? final : national_species[species_info[final].dex - 1 - index / STARTER_COUNT];
}

Pokemon trainer_starter(int index, uint32_t *rng) {
  Pokemon p = trainer_build(starter_at(index), ARCH_BALANCED, PR_STARTER_SKILL, false, rng);
  p.shiny = rng_below(rng, PR_SHINY_START) == 0;
  return p;
}

static bool contains(const Pokemon *members, int count, uint16_t species) {
  for (int i = 0; i < count; i++)
    if (members[i].species == species) return true;
  return false;
}

/* Tirage uniforme parmi les espèces admissibles. Même avec un profil très restrictif, on
 * termine en deux parcours, en relâchant seulement le rang maximal au second essai. */
static uint16_t recruit_species(const Team *team, const Pokemon *offers, int count, bool legend,
                                int cap, uint32_t *rng) {
  for (int pass = 0; pass < 2; pass++) {
    uint16_t pick = 0;
    unsigned seen = 0;
    for (int i = 0; i < ROSTER_SIZE; i++) {
      uint16_t sp = roster_species(i);
      if (!trainer_pre_evolutions && pre_evolution(sp)) continue;
      const SpeciesInfo *s = &species_info[sp];
      if (sp == SPECIES_CLAUDE_CODE || s->legendary != legend || (!pass && !legend && s->tier > cap)) continue;
      if (contains(team->mon, team->count, sp) || contains(offers, count, sp)) continue;
      if (!rng_below(rng, ++seen)) pick = sp;
    }
    if (seen) return pick; /* le générateur impose 12 espèces de chaque groupe */
  }
  return 0;
}

bool trainer_offers(Pokemon offers[DRAFT_COUNT], uint16_t won, int bonus, const Team *team, uint32_t *rng) {
  bool secret = !contains(team->mon, team->count, SPECIES_CLAUDE_CODE) &&
                (won == 100 || rng_below(rng, PR_SECRET_RATE) == 0);
  int cap = PR_DRAFT_TIER + won / PR_DRAFT_STEP;
  int special = won == 100 ? 0 : DRAFT_COUNT - 1;
  bool guaranteed = won == PR_LEGEND_AT; int legends=0;
  for (int i = 0; i < DRAFT_COUNT; i++) {
    bool rare = (secret && i == special) || (!i && bonus >= 0);
    uint16_t sp;
    if (rare) sp = secret && i == special ? SPECIES_CLAUDE_CODE : (uint16_t)bonus;
    else {
      bool legend = guaranteed || (legends<3-secret && won > PR_LEGEND_AT && rng_percent(rng, won>200?20:won/10));
      sp = recruit_species(team, offers, i, legend, cap, rng);
    }
    if (species_info[sp].legendary){guaranteed=false;legends++;}
    offers[i] = trainer_build(sp, ARCH_BALANCED, rare ? 8 : PR_DRAFT_SKILL, false, rng);
    offers[i].shiny = rng_below(rng, rare ? PR_SHINY_RARE : PR_SHINY_DRAFT) == 0;
  }
  return secret;
}

uint8_t trainer_gift(uint32_t *rng) {
  uint8_t gift = ITEM_NONE;
  unsigned count = 0;
  for (int i = 1; i < NUM_ITEMS; i++) {
    const ItemInfo *it = &item_info[i];
    if (it->rarity >= 2 && it->effect != ITEM_EFFECT_MEGA_STONE && it->effect != ITEM_EFFECT_FORM_ITEM &&
        !rng_below(rng, ++count)) gift = (uint8_t)i;
  }
  return gift;
}

/* Les tirages de l'intermission ont leurs propres flux. Feuilleter un menu ne relance rien. */
#include "game/starters.inc"

void starter_draw(uint32_t seed, uint8_t out[3]) {
  uint32_t r = trainer_stage_seed(1, seed ^ 0x4ab11u);
  for (int i=0; i<3; ++i) out[i] = 3 * rng_below(&r, trainer_pre_evolutions ? STARTER_COUNT : STARTER_COUNT/3) + i;
}

void duel_draw(Team offers[12], uint32_t *r) {
  /* Tirage sans remise dans une seule urne partagée entre les deux joueurs. */
  uint16_t *pool=lottery.national;
  unsigned n=0;
  for(int i=0;i<NATIONAL_COUNT;i++) {
    uint16_t sp=national_species[i];
    if(trainer_pre_evolutions || !pre_evolution(sp)) pool[n++]=sp;
  }
  memset(offers,0,12*sizeof(Team));
  for(int i=0;i<36;i++) {
    unsigned k=rng_below(r,n);
    uint16_t sp=pool[k];
    pool[k]=pool[--n];
    Team *t=&offers[i/3];
    t->mon[t->count++]=trainer_build(sp,ARCH_BALANCED,9,true,r);
  }
}

uint32_t prize(const Trainer *t, uint16_t won, uint32_t seed) {
  uint32_t r=trainer_stage_seed(won,seed ^ 0x981bc2u);
  unsigned base=PR_CASH_BASE + PR_CASH_STEP*(won>100?100:won) + 18*t->skill + 20*t->team.count;
  return (base + rng_below(&r,base/2+1)) * (t->boss?PR_BOSS_BONUS:t->wild?2:1);
}

int shop_level(uint16_t won) {
  return won>=100 ? 14 : won>=96 ? won-86 : won/10;
}

int shop_unlock(uint16_t id) {
  if (id==ITEM_TM_TERA_BLAST || id>=ITEM_MAX_BAND) return 99;
  const ItemInfo *it=&item_info[id];
  switch(it->effect) {
    case ITEM_EFFECT_MEGA_STONE: return 99;
    case ITEM_EFFECT_SITRUS_BERRY: case ITEM_EFFECT_JABOCA_BERRY:
    case ITEM_EFFECT_KEE_BERRY: case ITEM_EFFECT_PINCH_BERRY:
    case ITEM_EFFECT_RESIST_BERRY: return 0;
    case ITEM_EFFECT_FORM_ITEM: return 6 + id%9;
    case ITEM_EFFECT_LIFE_ORB: return 13;
    default: return 1 + 3*it->rarity + id%3;
  }
}

uint32_t shop_price(uint16_t id, uint16_t won) {
  if(id==ITEM_TM_TERA_BLAST)return 1200;
  if(id==ITEM_MAX_SOUP)return won>=80?8000:4500+50*(won>10?won-10:0);
  if(id>=ITEM_MAX_ATK)return 3500;
  if(id>=ITEM_NORMAL_TERA_SHARD)return 4000;
  if(z_spec(id))return 5000;
  if(id>=ITEM_MAX_BAND)return 3000;
  if(item_info[id].effect==ITEM_EFFECT_MEGA_STONE)return 4500;
  int level=shop_unlock(id);
  return level ? PR_ITEM_COST + PR_ITEM_STEP*level : PR_BERRY_COST;
}

int power_stock(uint16_t *stock, int power, uint16_t won, uint32_t seed) {
  if (won<10) return 0;
  int n=0;
  if(power==POWER_MEGA){
    uint8_t stones[3];
    stone_draw(stones,won,seed);
    for(int i=0;i<3;i++)stock[n++]=stones[i];
  }else if(power==POWER_TERA){
    for(int i=ITEM_NORMAL_TERA_SHARD;i<=ITEM_FAIRY_TERA_SHARD;i++)stock[n++]=i;
    stock[n++]=ITEM_TM_TERA_BLAST;
  }else if(power==POWER_MAX){
    for(int i=ITEM_MAX_ATK;i<=ITEM_MAX_SOUP;i++)stock[n++]=i;
  }else if(power==POWER_Z){
    for(int i=ITEM_NORMALIUM_Z;i<=ITEM_GARDE_Z;i++)stock[n++]=i;
  }
  return n;
}

/* Reserve a slot only when the draw has no new compatible stone.
 * Keep the same draw on reopening, and preserve the campaign RNG. */
void team_stones(uint16_t stock[3],const Team *party,uint16_t won,uint32_t seed){
  if(won<10)return;
  unsigned seen=0;
  uint32_t local=trainer_stage_seed(won,seed^0x47d5u);
  int pick=0;
  for(int i=NUM_BASE_SPECIES;i<DUEL_START;i++){
    const SpeciesInfo *form=&species_info[i];
    if(!form->is_mega || !form->stone)continue;
    for(int j=0;j<party->count;j++){
      const Pokemon *p=&party->mon[j];
      if(p->species!=form->mega_base || p->item==form->stone)continue;
      for(int k=0;k<3;k++)if(stock[k]==form->stone)return;
      if(!rng_below(&local,++seen))pick=form->stone;
      break;
    }
  }
  if(pick)stock[0]=pick;
}

uint16_t power_gift(const Team *party,int power) {
  if(!party->count)return ITEM_NONE;
  if(power==POWER_MAX)return ITEM_MAX_ATK;
  if(power==POWER_TERA)return ITEM_NONE;
  if(power==POWER_Z)return z_default(&party->mon[0]);
  for(int j=0;j<party->count;j++){
    int item=species_stone(party->mon[j].species);
    if(item)return item;
  }
  return ITEM_NONE;
}

#include "game/progression.inc"

void stone_draw(uint8_t stones[3], uint16_t won, uint32_t seed) {
  uint32_t r=trainer_stage_seed(won,seed ^ 0xe9a101u);
  unsigned count=0;
  memset(stones,0,3);
  if(won<10) return;
  for (int i=1;i<NUM_ITEMS;i++) if (item_info[i].effect==ITEM_EFFECT_MEGA_STONE) {
    unsigned place=count<3 ? count : rng_below(&r,count+1);
    if(place<3) stones[place]=(uint8_t)i;
    count++;
  }
}

uint8_t trainer_loot(const Trainer *t, uint16_t battle, const Team *player, bool mega, uint32_t *rng) {
  (void)mega;
  uint32_t pct = PR_DROP_MIN + battle / 2u;
  if (pct > PR_DROP_MAX) pct = PR_DROP_MAX;
  int level=shop_level(battle);
  if (t->wild || level==14 || (!t->boss && !rng_percent(rng,pct))) return ITEM_NONE;
  uint8_t pick=ITEM_NONE;
  unsigned count=0;
  for(int id=1; id<NUM_ITEMS; ++id) {
    int unlock=shop_unlock(id);
    if(unlock<=level || unlock>14 || unlock>level+3) continue;
    if(item_info[id].effect==ITEM_EFFECT_FORM_ITEM) {
      bool useful=false;
      for(int j=0;j<player->count;j++) useful |= item_form(player->mon[j].species,id)>=0;
      if(!useful) continue;
    }
    if(!rng_below(rng,++count)) pick=id;
  }
  return pick;
}
