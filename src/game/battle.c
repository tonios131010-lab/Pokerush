#include "game/battle.h"
#include <string.h>
#include "core/rng.h"
#include "data.h"
#include "game/giant.h"

static Side *side_of(Battle *b, int s) { return &b->side[POS_SIDE(s)]; }
static Fighter *mon(Battle *b, int s) { return battle_active(b, s); }
static Volatile *vol(Battle *b, int s) { return battle_vol(b, s); }
static int npos(const Battle *b) { return battle_positions(b); }
static bool foes(int p, int q) { return ((p ^ q) & 1) != 0; }

/* Celui d'en face pour la position p : la cible de l'action en cours (ou son auteur), sinon
 * l'adversaire du même emplacement, ou l'autre s'il est K.O. */
static int vs(Battle *b, int p) {
  if (b->acting >= 0) {
    if (p == b->acting && b->target >= 0) return b->target;
    if (p == b->target) return b->acting;
  }
  int f = (p ^ 1) & (npos(b) - 1);
  if (b->doubles && !mon(b, f)->hp && mon(b, f ^ 2)->hp) f ^= 2;
  return f;
}

/* Un adversaire debout de p a-t-il ce talent ? */
static bool foe_has(Battle *b, int p, uint16_t ability) {
  for (int q = 0; q < npos(b); q++)
    if (foes(p, q) && mon(b, q)->hp && mon(b, q)->ability == ability) return true;
  return false;
}
static uint8_t item_effect(const Fighter *f) { unsigned ie=item_info[f->p.item].effect;
  return f->max_turns && ie>=ITEM_EFFECT_CHOICE_ATK && ie<=ITEM_EFFECT_CHOICE_SPE ? 0 : ie; }
static uint16_t frac(const Fighter *f, uint16_t d) { return f->max_hp / d ? f->max_hp / d : 1; }
static uint16_t clamp16(uint32_t v) { return (uint16_t)(v > 0xFFFF ? 0xFFFF : v); }

/* Le camp dont l'attaque en cours ignore les talents adverses (Brise Moule, Téra-Voltage,
 * Turbo-Brasier), ou -1. */
#include "flags.h"
static int mold = -1;
static bool partner(Battle *b, int s, uint16_t ability) {
  return b->doubles && mon(b, s ^ 2)->hp && mon(b, s ^ 2)->ability == ability;
}
static bool field_has(Battle *b, uint16_t ability) {
  for (int p = 0; p < npos(b); p++)
    if (mon(b, p)->hp && mon(b, p)->ability == ability) return true;
  return false;
}
static unsigned mass(Fighter *f) {
  unsigned w = weights[f->p.species];
  if (f->ability == ABILITY_HEAVY_METAL) return w * 2;
  return f->ability == ABILITY_LIGHT_METAL && w > 1 ? w / 2 : w;
}
static bool bypasses(uint16_t x, uint16_t move) {
  return (x == ABILITY_MYCELIUM_MIGHT && move && move_is_status(&move_info[move])) || x == ABILITY_MOLD_BREAKER ||
         x == ABILITY_TERAVOLT || x == ABILITY_TURBOBLAZE || move == MOVE_MOONGEIST_BEAM ||
         move == MOVE_SUNSTEEL_STRIKE || move == MOVE_PHOTON_GEYSER;
}

static bool has_type(Battle *b, int s, uint8_t t) { return vol(b, s)->type[0] == t || vol(b, s)->type[1] == t; }

/* Talent du Pokémon actif du côté s, tel que le voit l'attaque en cours. */
static uint16_t ab(Battle *b, int s) {
  uint16_t a = mon(b, s)->ability;
  if (mold >= 0 && mold != s && breakable[a]) return ABILITY_NONE;
  return a;
}

static bool grounded(Battle *b, int s);

static bool magic_guard(Battle *b, int s) { return mon(b, s)->ability == ABILITY_MAGIC_GUARD; }

/* ------------------------------------------------------------------------- événements */

static BattleEvent *push(Battle *b, uint8_t kind, int s, uint16_t value) {
  if (b->nevents == BATTLE_EVENTS) return NULL;
  BattleEvent *e = &b->events[b->nevents++];
  e->kind = kind, e->side = (uint8_t)s, e->value = value, e->text[1] = e->text[0] = 0;
  return e;
}

static void append(char *dst, size_t *n, const char *s) {
  while (*s && *n < BATTLE_TEXT - 1)
    dst[(*n)++] = *s++;
}

/* Message : {A} = le Pokémon du côté s (« X ennemi », « Foe X » chez l'adversaire), {B} = celui d'en face,
 * {X} = arg. */
uint16_t battle_appearance(Battle *b,int s){
  unsigned slot=vol(b,s)->disguise;
  return slot?side_of(b,s)->team[slot-1].p.species:mon(b,s)->p.species;
}
static void illusion(Battle *b,int s){
  Side *sd=side_of(b,s);
  if(mon(b,s)->ability!=ABILITY_ILLUSION)return;
  for(int j=sd->count-1;j>=0;j--) if(sd->team[j].hp){
    if(&sd->team[j]!=mon(b,s))vol(b,s)->disguise=j+1;
    return;
  }
}
static void send_out(Battle *b,int s,unsigned slot){
  BattleEvent *event=push(b,EV_SWITCH,s,slot);
  if(event)event->text[0]=vol(b,s)->disguise;
}
static void say(Battle *b, int s, const char *tpl, const char *arg) {
  BattleEvent *e = push(b, EV_TEXT, s, 0);
  if (!e) return;
  size_t n = 0;
  for (const char *p = tpl; *p; p++) {
    if (p[0] == '{' && p[1] && p[2] == '}') {
      if (p[1] == 'X') {
        append(e->text, &n, arg);
      } else {
        int who = p[1] == 'A' ? s : vs(b, s);
        if (lang && POS_SIDE(who) == SIDE_FOE) append(e->text, &n, "Foe "); /* « Foe CHARIZARD » comme sur GBA */
        append(e->text, &n, species_name(battle_appearance(b,who)));
        if (!lang && POS_SIDE(who) == SIDE_FOE) append(e->text, &n, " ennemi");
      }
      p += 2;
    } else if (n < BATTLE_TEXT - 1) {
      e->text[n++] = *p;
    }
  }
  e->text[n] = 0;
}

static void fail(Battle *b, int s) {
  vol(b, s)->last_failed = true;
  say(b, s, L("Mais cela échoue !", "But it failed!"), "");
}
static void ability_says(Battle *b, int s, const char *tpl) { say(b, s, tpl, ability_names[mon(b, s)->ability]); }

/* ------------------------------------------------------------------------- PV */

static void release_weather(Battle *b, int s) {
  if (!b->weather || b->weather_turns) return;
  unsigned a = b->weather == WEATHER_RAIN ? ABILITY_PRIMORDIAL_SEA : ABILITY_DESOLATE_LAND;
  if (mon(b, s)->ability != a) return;
  for (int q = 0; q < npos(b); q++)
    if (q != s && mon(b, q)->hp && mon(b, q)->ability == a) return;
  b->weather = WEATHER_NONE;
}
static void lose_item(Battle *b, int s) {
  Volatile *v = vol(b, s);
  if (!v->rollout && !v->rampage && !v->uproar && mon(b, s)->ability != ABILITY_GORILLA_TACTICS) v->locked_slot = 0;
  mon(b, s)->p.item = ITEM_NONE;
  mon(b, s)->item_lost = true;
}

static void heal(Battle *b, int s, uint16_t amount) {
  Fighter *f = mon(b, s);
  if (!f->hp || f->hp == f->max_hp) return;
  f->hp = (uint16_t)(f->hp + amount > f->max_hp ? f->max_hp : f->hp + amount);
  push(b, EV_HP, s, f->hp);
}

static bool change_stage(Battle *b, int s, int stage, int delta, bool by_foe);
static bool confuse(Battle *b, int s);

static void check_berry(Battle *b, int s) {
  Fighter *f = mon(b, s);
  if (f->hp && f->hp * 2 <= f->max_hp && item_effect(f) == ITEM_EFFECT_SITRUS_BERRY &&
      !foe_has(b, s, ABILITY_UNNERVE)) {
    say(b, s, L("{A} mange sa\n{X} !", "{A} ate its\n{X}!"), item_names[f->p.item]);
    mon(b,s)->berry=mon(b,s)->p.item; lose_item(b, s);
    heal(b, s, frac(f, 4) * (f->ability == ABILITY_RIPEN ? 2 : 1));
    if (f->ability == ABILITY_CHEEK_POUCH) heal(b, s, frac(f, 3));
  }
  if (f->hp && f->hp * (f->ability == ABILITY_GLUTTONY ? 2 : 4) <= f->max_hp &&
      item_effect(f) == ITEM_EFFECT_PINCH_BERRY && !foe_has(b, s, ABILITY_UNNERVE)) {
    uint8_t stat = (uint8_t)item_info[f->p.item].type; /* STAT_ATK..STAT_SPD */
    say(b, s, L("{A} mange sa\n{X} !", "{A} ate its\n{X}!"), item_names[f->p.item]);
    mon(b,s)->berry=mon(b,s)->p.item; lose_item(b, s);
    change_stage(b, s, stat - 1, f->ability == ABILITY_RIPEN ? 2 : 1, false);
    if (f->ability == ABILITY_CHEEK_POUCH) heal(b, s, frac(f, 3));
  }
}

/* Perte de PV directe (pas le clone) ; renvoie les PV vraiment perdus. */
static uint16_t hurt(Battle *b, int s, uint16_t dmg) {
  Fighter *f = mon(b, s);
  uint16_t before = f->hp;
  if (dmg > f->hp) dmg = f->hp;
  if (dmg) vol(b, s)->damaged = true;
  f->hp = (uint16_t)(f->hp - dmg);
  push(b, EV_HP, s, f->hp);
  check_berry(b, s);
  if (before*2>f->max_hp && f->hp && f->hp*2<=f->max_hp &&
      (f->ability==ABILITY_WIMP_OUT || f->ability==ABILITY_EMERGENCY_EXIT)) vol(b,s)->retreat=true;
  /* Colérique, Courroupace : passer sous la moitié des PV */
  if ((f->ability == ABILITY_BERSERK || f->ability == ABILITY_ANGER_SHELL) && f->hp && before * 2 > f->max_hp &&
      f->hp * 2 <= f->max_hp)
    vol(b, s)->berserk = true;
  return dmg;
}

/* Annonce le K.O. une seule fois ; vrai si le Pokémon est K.O. */
static bool fainted(Battle *b, int s) {
  Volatile *v = vol(b, s);
  if (mon(b, s)->hp) return false;
  if (!v->fainted) {
    v->fainted = true;
    side_of(b, s)->ally_fell = true;
    release_weather(b, s);
    say(b, s, L("{A}\nest K.O. !", "{A}\nfainted!"), "");
    push(b, EV_FAINT, s, 0);
    for (int q = 0; q < npos(b); q++) {
      if (mon(b, q)->hp && mon(b, q)->ability == ABILITY_SOUL_HEART) change_stage(b, q, STAGE_SPA, 1, false);
      {
      if(vol(b,q)->love==s+1)vol(b,q)->love=0;
      if (vol(b, q)->source == s) vol(b, q)->pinned = false, vol(b, q)->bind = 0;
    }
    }
  }
  return true;
}

static bool team_down(const Side *sd) {
  for (int i = 0; i < sd->count; i++)
    if (sd->team[i].hp) return false;
  return true;
}

bool battle_draw(const Battle *b) {
  return team_down(&b->side[0]) && team_down(&b->side[1]);
}

static void update_result(Battle *b) {
  if (b->result) return;
  if (team_down(&b->side[SIDE_PLAYER]))
    b->result = BATTLE_LOST;
  else if (team_down(&b->side[SIDE_FOE]))
    b->result = BATTLE_WON;
}

/* ------------------------------------------------------------------------- météo, statuts, stats */

static uint8_t weather(Battle *b) {
  for (int s = 0; s < npos(b); s++) {
    uint16_t a = mon(b, s)->ability;
    if (mon(b, s)->hp && (a == ABILITY_CLOUD_NINE || a == ABILITY_AIR_LOCK)) return WEATHER_NONE;
  }
  return b->weather;
}

/* La météo telle que la vit le Pokémon s (Méga Soleil : toujours au soleil pour ses attaques). */
static uint8_t weather_for(Battle *b, int s) {
  return mon(b, s)->ability == ABILITY_MEGA_SOL ? WEATHER_SUN : weather(b);
}

static const char *const weather_start[2][5] = {
    {"", "Il commence à pleuvoir !", "Le soleil brille !", "Une tempête de sable\nse lève !", "Il commence à neiger !"},
    {"", "It started to rain!", "The sunlight got bright!", "A sandstorm\nbrewed!", "It started to snow!"}};
static const char *const weather_end[2][5] = {
    {"", "La pluie s'arrête.", "Le soleil s'affaiblit.", "La tempête de sable\ns'arrête.", "La neige s'arrête."},
    {"", "The rain stopped.", "The sunlight faded.", "The sandstorm\nsubsided.", "The snow stopped."}};

static bool set_weather(Battle *b, int s, uint8_t w) {
  static const uint8_t rock[] = {0, TYPE_WATER, TYPE_FIRE, TYPE_ROCK, TYPE_ICE}; /* Roche Humide, Chaude… */
  if (b->weather == w) return false;
  if (b->weather && !b->weather_turns && mon(b, s)->ability != ABILITY_PRIMORDIAL_SEA &&
      mon(b, s)->ability != ABILITY_DESOLATE_LAND)
    return false;
  const Fighter *f = mon(b, s);
  b->weather = w,
  b->weather_turns = item_effect(f) == ITEM_EFFECT_WEATHER_ROCK && item_info[f->p.item].type == rock[w] ? 8 : 5;
  say(b, s, weather_start[lang][w], "");
  return true;
}

static const char *const status_given[2][7] = {
    {"", "{A} s'endort !", "{A}\nest empoisonné !", "{A} est brûlé !", "{A} est gelé !",
     "{A} est paralysé !\nIl aura du mal à attaquer !", "{A} est gravement\nempoisonné !"},
    {"", "{A} fell asleep!", "{A}\nwas poisoned!", "{A} was burned!", "{A} was frozen solid!",
     "{A} is paralyzed!\nIt may be unable to move!", "{A} was badly\npoisoned!"}};

static void set_status(Battle *b, int s, uint8_t st) {
  mon(b, s)->status = st;
  if (!st) mon(b,s)->status_turns=0;
  push(b, EV_STATUS, s, st);
}

static bool hears_uproar(Battle *b, int s) {
  if (mon(b, s)->ability == ABILITY_SOUNDPROOF) return false;
  for (int q = 0; q < npos(b); q++)
    if (mon(b, q)->hp && vol(b, q)->uproar) return true;
  return false;
}

/* Le statut st peut-il toucher le Pokémon du côté s ? from : le côté qui l'inflige. */
static bool status_allowed(Battle *b, int s, uint8_t st, int from) {
  Fighter *f = mon(b, s);
  uint16_t a = ab(b, s);
  if (f->status || !f->hp) return false;
  if (a == ABILITY_PURIFYING_SALT || a == ABILITY_COMATOSE) return false;
  if (a == ABILITY_SHIELDS_DOWN && f->p.species==SPECIES_MINIOR_METEOR_RED && !vol(b,s)->core) return false;
  if (a == ABILITY_LEAF_GUARD && weather(b) == WEATHER_SUN) return false;
  if (b->terrain == TERRAIN_MISTY && grounded(b, s)) return false;
  switch (st) {
  case STATUS_SLEEP:
    return !hears_uproar(b, s) && a != ABILITY_INSOMNIA && a != ABILITY_VITAL_SPIRIT && a != ABILITY_SWEET_VEIL &&
           !partner(b, s, ABILITY_SWEET_VEIL) && !(b->terrain == TERRAIN_ELECTRIC && grounded(b, s));
  case STATUS_POISON:
  case STATUS_TOXIC:
    return a != ABILITY_IMMUNITY && a != ABILITY_PASTEL_VEIL && !partner(b, s, ABILITY_PASTEL_VEIL) &&
           ((!has_type(b, s, TYPE_POISON) && !has_type(b, s, TYPE_STEEL)) ||
            (from != s && mon(b, from)->ability == ABILITY_CORROSION));
  case STATUS_BURN:
    return !has_type(b, s, TYPE_FIRE) && a != ABILITY_THERMAL_EXCHANGE && a != ABILITY_WATER_VEIL &&
           a != ABILITY_WATER_BUBBLE;
  case STATUS_FREEZE:
    return !has_type(b, s, TYPE_ICE) && weather(b) != WEATHER_SUN && a != ABILITY_MAGMA_ARMOR;
  case STATUS_PARALYSIS:
    return !has_type(b, s, TYPE_ELECTRIC) && a != ABILITY_LIMBER;
  }
  return false;
}

static void cure_with_lum(Battle *b, int s) {
  Fighter *f = mon(b, s);
  if (item_effect(f) != ITEM_EFFECT_LUM_BERRY || (!f->status && !vol(b, s)->confused)) return;
  if (foe_has(b, s, ABILITY_UNNERVE)) return;
  say(b, s, L("{A} mange sa\n{X} et guérit !", "{A} ate its\n{X} and was cured!"), item_names[f->p.item]);
  mon(b,s)->berry=mon(b,s)->p.item; lose_item(b, s);
  set_status(b, s, STATUS_NONE);
  vol(b, s)->confused = 0;
}

static bool give_status(Battle *b, int s, uint8_t st, int from) {
  if (!status_allowed(b, s, st, from)) return false;
  Fighter *f = mon(b, s);
  set_status(b, s, st);
  /* sommeil : décompté avant d'agir, 2..4 donne 1 à 3 tours endormi */
  f->status_turns = st == STATUS_SLEEP ? (uint8_t)(2 + rng_below(&b->rng, 3)) : st == STATUS_TOXIC ? 1 : 0;
  say(b, s, status_given[lang][st], "");
  if (from != s && mon(b, from)->ability == ABILITY_POISON_PUPPETEER && (st == STATUS_POISON || st == STATUS_TOXIC))
    confuse(b, s);
  /* Synchro renvoie brûlure, paralysie et poison */
  if (from != s && f->ability == ABILITY_SYNCHRONIZE && st != STATUS_SLEEP && st != STATUS_FREEZE)
    give_status(b, from, st == STATUS_TOXIC ? STATUS_POISON : st, s);
  cure_with_lum(b, s);
  return true;
}

static bool confuse(Battle *b, int s) {
  Volatile *v = vol(b, s);
  if (v->confused || !mon(b, s)->hp || ab(b, s) == ABILITY_OWN_TEMPO) return false;
  v->confused = (uint8_t)(2 + rng_below(&b->rng, 4));
  say(b, s, L("{A} est confus !", "{A} became confused!"), "");
  cure_with_lum(b, s);
  return true;
}

static const char *const stage_names[2][NUM_STAGES] = {
    {"L'ATTAQUE", "La DÉFENSE", "La VITESSE", "L'ATQ. SPÉ.", "La DÉF. SPÉ.", "La PRÉCISION", "L'ESQUIVE"},
    {"ATTACK", "DEFENSE", "SPEED", "SP. ATK", "SP. DEF", "accuracy", "evasiveness"}};

/* Change un niveau de stat ; by_foe : imposé par l'adversaire (Corps Sain, Miroir Armure…). */
static bool change_stage(Battle *b, int s, int stage, int delta, bool by_foe) {
  Fighter *f = mon(b, s);
  Volatile *v = vol(b, s);
  if (!f->hp || !delta) return false;
  uint16_t a = by_foe ? ab(b, s) : f->ability;
  if (a == ABILITY_CONTRARY) delta = -delta;
  if (a == ABILITY_SIMPLE) delta *= 2;
  if (by_foe && delta < 0) {
    if (v->substitute && !b->through_sub) return false;
    if (item_effect(f) == ITEM_EFFECT_CLEAR_AMULET) {
      say(b, s, L("{X} de {A}\nempêche la baisse !", "{A}'s {X}\nprevents stat loss!"), item_names[f->p.item]);
      return false;
    }
    if (a == ABILITY_CLEAR_BODY || a == ABILITY_FULL_METAL_BODY || a == ABILITY_WHITE_SMOKE ||
        (a == ABILITY_HYPER_CUTTER && stage == STAGE_ATK) ||
        ((a == ABILITY_FLOWER_VEIL || partner(b, s, ABILITY_FLOWER_VEIL)) && has_type(b, s, TYPE_GRASS)) ||
        (a == ABILITY_BIG_PECKS && stage == STAGE_DEF) ||
        ((a == ABILITY_KEEN_EYE || a == ABILITY_ILLUMINATE) && stage == STAGE_ACC)) {
      say(b, s, L("{X} de {A}\nempêche la baisse !", "{A}'s {X}\nprevents stat loss!"), ability_names[a]);
      return false;
    }
    if (a == ABILITY_MIRROR_ARMOR) {
      say(b, s, L("MIROIR ARMURE de {A}\nrenvoie la baisse !", "{A}'s MIRROR ARMOR\nreflected the stat drop!"), "");
      return change_stage(b, vs(b, s), stage, delta, false);
    }
  }
  int old = v->stage[stage], now = old + delta;
  now = now > 6 ? 6 : now < -6 ? -6 : now;
  if (now == old) {
    say(b, s,
        delta > 0 ? L("{X} de {A}\nne peut plus monter !", "{A}'s {X}\nwon't go higher!")
                  : L("{X} de {A}\nne peut plus baisser !", "{A}'s {X}\nwon't go lower!"),
        stage_names[lang][stage]);
    return false;
  }
  v->stage[stage] = (int8_t)now;
  say(b, s,
      delta >= 3    ? L("{X} de {A}\naugmente énormément !", "{A}'s {X}\nrose drastically!")
      : delta >= 2  ? L("{X} de {A}\naugmente beaucoup !", "{A}'s {X}\nrose sharply!")
      : delta > 0   ? L("{X} de {A}\naugmente !", "{A}'s {X}\nrose!")
      : delta <= -2 ? L("{X} de {A}\nbaisse beaucoup !", "{A}'s {X}\nharshly fell!")
                    : L("{X} de {A}\nbaisse !", "{A}'s {X}\nfell!"),
      stage_names[lang][stage]);
  if (delta < 0 && by_foe && (f->ability == ABILITY_DEFIANT || f->ability == ABILITY_COMPETITIVE)) {
    ability_says(b, s, L("{X} de {A}\ns'active !", "{A}'s\n{X} activated!"));
    change_stage(b, s, f->ability == ABILITY_DEFIANT ? STAGE_ATK : STAGE_SPA, 2, false);
  }
  if (now > old && !b->copying_boost) {
    b->copying_boost = true;
    for (int q = 0; q < npos(b); q++)
      if (foes(s, q) && mon(b, q)->hp && mon(b, q)->ability == ABILITY_OPPORTUNIST)
        change_stage(b, q, stage, now - old, false);
    b->copying_boost = false;
  }
  if (now < old) v->dropped = true;
  if (!b->batching && now < 0 && delta < 0 && item_effect(f) == ITEM_EFFECT_WHITE_HERB) {
    for (int k = 0; k < NUM_STAGES; k++)
      if (v->stage[k] < 0) v->stage[k] = 0;
    say(b, s, L("{A} retrouve ses stats\ngrâce à {X} !", "{A} restored its\nstats with its {X}!"),
        item_names[f->p.item]);
    lose_item(b, s);
  }
  return true;
}

/* Changements de stats de plusieurs stats d'un coup : ATQ, DÉF, VIT, ATQ.SPÉ, DÉF.SPÉ. */
typedef struct {
  uint8_t effect;
  int8_t d[5];
} Boost;
static const Boost boosts[] = {
    {EFFECT_U_ATK_UP, {1, 0, 0, 0, 0}},         {EFFECT_U_DEF_UP, {0, 1, 0, 0, 0}},
    {EFFECT_U_SPA_UP, {0, 0, 0, 1, 0}},         {EFFECT_U_SPE_UP, {0, 0, 1, 0, 0}},
    {EFFECT_U_ATK_UP2, {2, 0, 0, 0, 0}},        {EFFECT_U_DEF_UP2, {0, 2, 0, 0, 0}},
    {EFFECT_U_SPA_UP2, {0, 0, 0, 2, 0}},        {EFFECT_U_SPD_UP2, {0, 0, 0, 0, 2}},
    {EFFECT_U_SPE_UP2, {0, 0, 2, 0, 0}},        {EFFECT_U_ATK_SPE_UP, {1, 0, 1, 0, 0}},
    {EFFECT_U_SPA_SPD_UP, {0, 0, 0, 1, 1}},     {EFFECT_U_ATK_DEF_UP, {1, 1, 0, 0, 0}},
    {EFFECT_U_DEF_SPD_UP, {0, 1, 0, 0, 1}},     {EFFECT_U_ATK_SPA_UP, {1, 0, 0, 1, 0}},
    {EFFECT_U_SPA_SPD_SPE_UP, {0, 0, 1, 1, 1}}, {EFFECT_U_ALL_UP, {1, 1, 1, 1, 1}},
    {EFFECT_SHELL_SMASH, {2, -1, 2, 2, -1}},    {EFFECT_U_SPA_DOWN, {0, 0, 0, -1, 0}},
    {EFFECT_U_SPA_DOWN2, {0, 0, 0, -2, 0}},     {EFFECT_U_SPE_DOWN, {0, 0, -1, 0, 0}},
    {EFFECT_U_ATK_DEF_DOWN, {-1, -1, 0, 0, 0}}, {EFFECT_U_DEF_SPD_DOWN, {0, -1, 0, 0, -1}},
    {EFFECT_U_DEF_DOWN, {0, -1, 0, 0, 0}},
};

static const Boost *boost_of(uint8_t e) {
  for (unsigned i = 0; i < sizeof boosts / sizeof boosts[0]; i++)
    if (boosts[i].effect == e) return &boosts[i];
  return NULL;
}

static bool apply_boost(Battle *b, int s, const Boost *bo, int scale) {
  bool any = false;
  b->batching = true;
  /* les baisses d'abord (Exuviation) : Herbe Blanche les annule ensuite */
  for (int pass = 0; pass < 2; pass++)
    for (int k = 0; k < 5; k++)
      if ((pass == 0) == (bo->d[k] < 0) && bo->d[k]) any |= change_stage(b, s, k, bo->d[k] * scale, false);
  b->batching = false;
  if (any && item_effect(mon(b, s)) == ITEM_EFFECT_WHITE_HERB) {
    for (int k = 0; k < NUM_STAGES; k++)
      if (vol(b, s)->stage[k] < 0) {
        vol(b, s)->stage[k] = 0;
        if (mon(b, s)->p.item) lose_item(b, s);
      }
  }
  return any;
}

/* Baisses de stats de la cible : effet -> (niveau, delta). */
static bool target_drop(uint8_t e, int *stage, int *delta) {
  static const uint8_t list[][3] = {
      {EFFECT_T_ATK_DOWN, STAGE_ATK, 1},  {EFFECT_T_DEF_DOWN, STAGE_DEF, 1},  {EFFECT_T_SPA_DOWN, STAGE_SPA, 1},
      {EFFECT_T_SPD_DOWN, STAGE_SPD, 1},  {EFFECT_T_SPE_DOWN, STAGE_SPE, 1},  {EFFECT_T_ACC_DOWN, STAGE_ACC, 1},
      {EFFECT_T_ATK_DOWN2, STAGE_ATK, 2}, {EFFECT_T_DEF_DOWN2, STAGE_DEF, 2}, {EFFECT_T_SPD_DOWN2, STAGE_SPD, 2},
      {EFFECT_T_SPE_DOWN2, STAGE_SPE, 2}, {EFFECT_T_SPA_DOWN2, STAGE_SPA, 2},
  };
  for (unsigned i = 0; i < sizeof list / sizeof list[0]; i++)
    if (list[i][0] == e) return *stage = list[i][1], *delta = -list[i][2], true;
  return false;
}

/* ------------------------------------------------------------------------- calculs */

static uint32_t staged(uint32_t v, int stage) { return stage >= 0 ? v * (2 + stage) / 2 : v * 2 / (2 - stage); }

static int best_stat(const Fighter *f) {
  int best = STAT_ATK;
  for (int k = STAT_ATK; k < NUM_STATS; k++)
    if (f->stat[k] > f->stat[best]) best = k;
  return best;
}

/* Paléosynthèse au soleil, Charge Quantique sur Champ Électrifié : la meilleure stat monte. */
static bool paradox(Battle *b, int s) {
  uint16_t x = mon(b, s)->ability;
  return (x == ABILITY_PROTOSYNTHESIS && weather(b) == WEATHER_SUN) ||
         (x == ABILITY_QUARK_DRIVE && b->terrain == TERRAIN_ELECTRIC);
}

uint32_t battle_speed(Battle *b, int s) {
  Fighter *f = mon(b, s);
  uint32_t v = staged(f->stat[STAT_SPE], vol(b, s)->stage[STAGE_SPE]);
  uint8_t w = weather(b);
  uint16_t a = f->ability;
  if (f->status == STATUS_PARALYSIS && a != ABILITY_QUICK_FEET) v /= 2;
  if (f->status && a == ABILITY_QUICK_FEET) v = v * 3 / 2;
  if (a == ABILITY_SLOW_START && vol(b, s)->on_field < 5) v /= 2;
  if (item_effect(f) == ITEM_EFFECT_CHOICE_SPE) v = v * 3 / 2;
  if ((w == WEATHER_RAIN && a == ABILITY_SWIFT_SWIM) || (w == WEATHER_SUN && a == ABILITY_CHLOROPHYLL) ||
      (w == WEATHER_SAND && a == ABILITY_SAND_RUSH) || (a == ABILITY_UNBURDEN && f->item_lost) ||
      (w == WEATHER_SNOW && a == ABILITY_SLUSH_RUSH) || (b->terrain == TERRAIN_ELECTRIC && a == ABILITY_SURGE_SURFER))
    v *= 2;
  if (paradox(b, s) && best_stat(f) == STAT_SPE) v = v * 3 / 2;
  if (side_of(b, s)->tailwind) v *= 2;
  if(side_of(b,s)->swamp)v/=4;
  return v ? v : 1;
}

/* Efficacité ×16 du type t contre les types (t1, t2) : 0, 4, 8, 16, 32 ou 64. */
static uint8_t type_mult(uint8_t t, uint8_t t1, uint8_t t2) {
  static const uint8_t mult[4] = {0, 2, 4, 8};
  return (uint8_t)(mult[type_effect(t, t1)] * (t2 == t1 ? 4 : mult[type_effect(t, t2)]));
}

uint8_t battle_effectiveness(uint8_t type, const Fighter *f) {
  const SpeciesInfo *sp = &species_info[f->p.species];
  return type_mult(type, (uint8_t)sp->type1, (uint8_t)sp->type2);
}

static bool grounded(Battle *b, int s) {
  uint16_t a = ab(b, s);
  if (b->gravity || vol(b, s)->grounded) return true;
  return !has_type(b, s, TYPE_FLYING) && a != ABILITY_LEVITATE && a != ABILITY_EELEVATE &&
         item_effect(mon(b, s)) != ITEM_EFFECT_AIR_BALLOON;
}

#include "game/power_rules.inc"
const char *z_status_text(int move){
  static const char *const labels[]={"Z","Z Atk +1","Z Def +1","Z Speed +1","Z SpA +1","Z SpD +1","Z Acc +1","Z Eva +1","Z SpD +2","Z Reset -","Z PV Max","Z Crit +2"};
  return labels[z_rules[move]<12?z_rules[move]:0];
}
static void z_status(Battle *b,int a,int move){
  Volatile *v=vol(b,a);
  int rule=z_rules[move];
  if(rule>=1 && rule<=7) change_stage(b,a,rule-1,1,false);
  if(rule==8)change_stage(b,a,STAGE_SPD,2,false);
  if(rule==9)for(int j=0;j<NUM_STAGES;j++)if(v->stage[j]<0)v->stage[j]=0;
  if(rule==10)heal(b,a,mon(b,a)->max_hp);
  if(rule==11 && !v->chi)v->chi=2;
}
uint8_t power_damage(const MoveInfo *m, int power) {
  unsigned p=m->power;
  if (!p) return 0;
  if (power==POWER_Z)
    return p>=140?200:p>=130?195:p>=120?190:p>=110?185:p>=100?180:p>=90?175:p>=80?160:p>=70?140:p>=60?120:100;
  if (power!=POWER_MAX) return p;
  bool low=m->type==TYPE_FIGHTING || m->type==TYPE_POISON;
  return low ? (p>=150?100:p>=110?95:p>=75?90:p>=65?85:p>=55?80:p>=45?75:70)
             : (p>=150?150:p>=110?140:p>=75?130:p>=65?120:p>=55?110:p>=45?100:90);
}

static const ZSpec signatures[]={
#include "game/zlist.inc"
};
_Static_assert(sizeof signatures/sizeof *signatures==ITEM_GARDE_Z-ITEM_PIKANIUM_Z+1,"Z list");
const ZSpec *z_spec(int item){
  return item>=ITEM_PIKANIUM_Z && item<=ITEM_GARDE_Z ? signatures+item-ITEM_PIKANIUM_Z : NULL;
}
bool z_match(const Pokemon *p,int item,int move){
  if(!move)return false;
  const ZSpec *z=z_spec(item);
  if(!z)return item>=ITEM_NORMALIUM_Z && item<=ITEM_FAIRIUM_Z && move_info[move].type==item_info[item].type;
  if(move!=z->move)return false;
  return p->species==z->species || (item==ITEM_LYCANIUM_Z && p->species==SPECIES_LYCANROC_MIDNIGHT) ||
    (item==ITEM_TAPUNIUM_Z && (p->species==SPECIES_TAPU_LELE || p->species==SPECIES_TAPU_BULU || p->species==SPECIES_TAPU_FINI));
}
bool z_usable(const Pokemon *p,int item){
  for(int k=0;k<4;k++)if(z_match(p,item,pokemon_move(p,k)))return true;
  return false;
}
int z_default(const Pokemon *p){
  for(int j=0;j<2;j++)for(int k=0;k<4;k++){
    int m=pokemon_move(p,k);
    if(!m || (!j && move_is_status(&move_info[m])))continue;
    int t=move_info[m].type;
    if(t!=TYPE_MYSTERY)return ITEM_NORMALIUM_Z+t-(t>TYPE_MYSTERY);
  }
  return ITEM_NORMALIUM_Z;
}
static int mask_type(unsigned sp){
  switch(sp){
    case SPECIES_OGERPON_TEAL:return TYPE_GRASS;
    case SPECIES_OGERPON_HEARTHFLAME:return TYPE_FIRE;
    case SPECIES_OGERPON_WELLSPRING:return TYPE_WATER;
    case SPECIES_OGERPON_CORNERSTONE:return TYPE_ROCK;
    default:return -1;
  }
}
static unsigned tera_species(const Pokemon *p){
  if(p->species==SPECIES_OGERPON_TEAL){
    int form=item_form(p->species,p->item);
    if(form>=0)return form;
  }
  return p->species;
}
bool tera_locked(const Pokemon *p){
  return p->species==SPECIES_TERAPAGOS_NORMAL || mask_type(tera_species(p))>=0;
}
int tera_type(const Pokemon *p){
  if(p->species==SPECIES_TERAPAGOS_NORMAL)return TYPE_MYSTERY;
  int mask=mask_type(tera_species(p));
  if(mask>=0)return mask;
  if(p->tera_choice)return p->tera_choice-1;
  if(p->item>=ITEM_NORMAL_TERA_SHARD && p->item<=ITEM_FAIRY_TERA_SHARD)return item_info[p->item].type;
  return species_info[p->species].type1;
}
static bool stellar(const Fighter *f){return f->tera==TYPE_MYSTERY+1 && f->p.species==SPECIES_TERAPAGOS_NORMAL;}
uint8_t boost_power(const Pokemon *p,const MoveInfo *m,int mode){
  const ZSpec *z=mode==POWER_Z?z_spec(p->item):NULL;
  if(z)return z->power;
  if(mode==POWER_MAX && !move_is_status(m) && ignores(giant_move(p,m->type)))return 160;
  unsigned v=power_damage(m,mode);
  int i=m-move_info;
  if(mode==POWER_MAX && max_rules[i])v=max_rules[i];
  if(mode==POWER_Z && z_rules[i]>=100)v=z_rules[i];
  return mode==POWER_MAX && p->item==ITEM_MAX_ATK?v*11/10:v;
}

static const MoveInfo struggle = {
    .power = 50, .accuracy = 0, .type = TYPE_MYSTERY, .pp = 1, .priority = 8, .contact = 1};

/* Le type réel de l'attaque (Peau Céleste, Peau Féerique, Draconisation, Hydrovoix). */
static uint8_t move_type(Battle *b, int a, const MoveInfo *m, bool *boosted) {
  uint8_t t = m->type;
  const Fighter *f = mon(b, a);
  uint16_t x = f->ability;
  *boosted = false;
  if(b->combo)t=b->combo;
  if(b->power==POWER_Z && (b->preview || b->z_user[POS_SIDE(a)]==a) && m->effect==EFFECT_HIT && m->power && !m->accuracy && m!=&struggle)return t;
  if(m==&move_info[MOVE_IVY_CUDGEL] && mask_type(f->p.species)>=0)return mask_type(f->p.species);
  if(stellar(f) && m==&move_info[MOVE_TERA_STARSTORM])return TYPE_MYSTERY;
  if (f->tera && m == &move_info[MOVE_TERA_BLAST]) t = f->tera - 1;
  if(m==&move_info[MOVE_AURA_WHEEL] && f->hungry) t=TYPE_DARK;
  if(m==&move_info[MOVE_REVELATION_DANCE]) t=vol(b,a)->type[0];
  if(m==&move_info[MOVE_WEATHER_BALL]){
    static const uint8_t by_weather[]={TYPE_NORMAL,TYPE_WATER,TYPE_FIRE,TYPE_ROCK,TYPE_ICE};
    t=by_weather[weather(b)];
  }
  if (m->effect == EFFECT_JUDGMENT && f->p.item) { /* Jugement, Techno-Buster, Massue Liane… : le type de l'objet */
    const ItemInfo *it = &item_info[f->p.item];
    if ((it->effect == ITEM_EFFECT_FORM_ITEM || it->effect == ITEM_EFFECT_TYPE_BOOST) && it->type != TYPE_MYSTERY)
      t = (uint8_t)it->type;
  }
  if(f->tera && m==&move_info[MOVE_TERA_BLAST])return t;
  if (x == ABILITY_NORMALIZE && m != &struggle) {
    *boosted = true;
    return TYPE_NORMAL;
  }
  if (t == TYPE_NORMAL && m != &struggle) {
    uint8_t to = x == ABILITY_AERILATE      ? TYPE_FLYING
                 : x == ABILITY_PIXILATE    ? TYPE_FAIRY
                 : x == ABILITY_DRAGONIZE   ? TYPE_DRAGON
                 : x == ABILITY_REFRIGERATE ? TYPE_ICE
                 : x == ABILITY_GALVANIZE   ? TYPE_ELECTRIC
                                            : t;
    if (to != t) t = to, *boosted = true;
  }
  if (m->sound && x == ABILITY_LIQUID_VOICE) t = TYPE_WATER;
  if (b->ion_deluge && t == TYPE_NORMAL && m != &struggle) t = TYPE_ELECTRIC;
  return t;
}

/* Efficacité de l'attaque contre le Pokémon actif d, talents compris. */
static uint8_t effectiveness(Battle *b, int a, uint8_t type, const MoveInfo *m) {
  int d = vs(b, a);
  Volatile *vd = vol(b, d);
  uint8_t e;
  if (type == TYPE_MYSTERY) return 16;
  uint8_t t1 = vd->type[0], t2 = vd->type[1];
  if (mon(b, a)->ability == ABILITY_SCRAPPY && (type == TYPE_NORMAL || type == TYPE_FIGHTING)) {
    if (t1 == TYPE_GHOST) t1 = t2;
    if (t2 == TYPE_GHOST) t2 = t1;
    if (t1 == TYPE_GHOST) return 16;
  }
  if (type == TYPE_GROUND && (b->gravity || vd->grounded || m == &move_info[MOVE_THOUSAND_ARROWS])) {
    if (!b->gravity && !vd->grounded && (t1 == TYPE_FLYING || t2 == TYPE_FLYING)) return 16;
    if (t1 == TYPE_FLYING) t1 = t2;
    if (t2 == TYPE_FLYING) t2 = t1;
    if (t1 == TYPE_FLYING) return 16;
  }
  e = type_mult(type, t1, t2);
  if (m == &move_info[MOVE_FLYING_PRESS]) e = (uint8_t)((unsigned)e * type_mult(TYPE_FLYING, t1, t2) / 16);
  if (m->effect == EFFECT_FREEZE_DRY && (t1 == TYPE_WATER || t2 == TYPE_WATER))
    e = (uint8_t)(e * 4); /* l'Eau devient faible */
  if (type == TYPE_GROUND && m != &move_info[MOVE_THOUSAND_ARROWS] && !grounded(b, d)) e = 0;
  return e > 64 ? 64 : e;
}

static bool special_move(Battle *b, int a, const MoveInfo *m) {
  if (!(mon(b,a)->tera && m==&move_info[MOVE_TERA_BLAST]) && m != &move_info[MOVE_PHOTON_GEYSER] && m != &move_info[MOVE_SHELL_SIDE_ARM]) return m->special;
  int d = vs(b, a);
  uint32_t physical = staged(mon(b, a)->stat[STAT_ATK], vol(b, a)->stage[STAGE_ATK]);
  uint32_t special = staged(mon(b, a)->stat[STAT_SPA], vol(b, a)->stage[STAGE_SPA]);
  if (m == &move_info[MOVE_SHELL_SIDE_ARM]) {
    physical *= staged(mon(b, d)->stat[STAT_SPD], vol(b, d)->stage[STAGE_SPD]);
    special *= staged(mon(b, d)->stat[STAT_DEF], vol(b, d)->stage[STAGE_DEF]);
  }
  return physical <= special;
}

static bool is_contact(Battle *b, int a, const MoveInfo *m) {
  return (m->contact || (m == &move_info[MOVE_SHELL_SIDE_ARM] && !special_move(b, a, m))) &&
         mon(b, a)->ability != ABILITY_LONG_REACH && item_effect(mon(b, a)) != ITEM_EFFECT_PROTECTIVE_PADS &&
         !(m->punch && item_effect(mon(b, a)) == ITEM_EFFECT_PUNCHING_GLOVE);
}

/* Dégâts fixes : ni coup critique, ni Amour Filial. */
static bool fixed_damage(uint8_t e) {
  return e == EFFECT_FIXED_LEVEL || e == EFFECT_FIXED_40 || e == EFFECT_SUPER_FANG;
}

/* Baie qui divise par deux un coup super efficace de son type (Baie Zalis : tout coup Normal). */
static bool resist_berry(Battle *b, int d, uint8_t type, uint8_t eff) {
  const Fighter *D = mon(b, d);
  return item_effect(D) == ITEM_EFFECT_RESIST_BERRY && item_info[D->p.item].type == type &&
         (eff > 16 || type == TYPE_NORMAL) && !foe_has(b, d, ABILITY_UNNERVE);
}

/* Effets « secondaires » (que Sans Limite supprime et que Sérénité double) : statuts, peur, baisses
 * de la cible, hausses du lanceur. */

static bool sheer(Battle *b, int a, const MoveInfo *m) {
  return mon(b, a)->ability == ABILITY_SHEER_FORCE && m != &struggle && m->pp && force_boost[m - move_info];
}

static int fainted_allies(Battle *b, int s) {
  int n = 0;
  for (int i = 0; i < side_of(b, s)->count; i++)
    n += !side_of(b, s)->team[i].hp;
  return n > 5 ? 5 : n;
}

static bool can_lose_item(Battle *b, int s) {
  Fighter *f = mon(b, s);
  if (item_effect(f) == ITEM_EFFECT_FORM_ITEM &&
      (species_info[f->p.species].is_form || item_form(f->p.species, f->p.item) >= 0))
    return false;
  return f->p.item && f->p.item<ITEM_MAX_BAND && item_effect(f) != ITEM_EFFECT_MEGA_STONE;
}

int battle_move_type(Battle *b,int a,int move){
  bool boost;
  return move_type(b,a,&move_info[move],&boost);
}
static unsigned chain_modifier(unsigned value,unsigned factor){return (value*factor+2048)>>12;}
static uint16_t damage(Battle *b, int a, const MoveInfo *m, bool crit, uint8_t roll, uint8_t *eff) {
  int d = vs(b, a);
  Fighter *A = mon(b, a), *D = mon(b, d);
  Volatile *va = vol(b, a), *vd = vol(b, d);
  uint8_t ie = item_effect(A), w = weather_for(b, a), e = m->effect;
  uint16_t aa = A->ability, da = ab(b, d);
  bool boosted, spec_atk = special_move(b, a, m); /* Choc Psy : attaque spéciale contre la DÉFENSE */
  uint8_t type = move_type(b, a, m, &boosted);
  *eff = effectiveness(b, a, type, m);
  if(stellar(A) && type==TYPE_MYSTERY && m!=&struggle)*eff=D->tera?32:16;
  if (da==ABILITY_WONDER_GUARD && m!=&struggle && *eff<=16) *eff=0;
  if (!*eff) return 0;
  if(b->power==POWER_Z && A->p.item==ITEM_TAPUNIUM_Z && m->power==1 && m->effect==EFFECT_HIT)
    return D->hp>1?D->hp*3/4:1;
  if(da==ABILITY_TERA_SHELL && D->hp==D->max_hp && *eff>8)*eff=8;
  if (e == EFFECT_FIXED_LEVEL) return 50;
  if (e == EFFECT_FIXED_40) return 40;
  if (e == EFFECT_SUPER_FANG) return (uint16_t)(D->hp / 2 ? D->hp / 2 : 1);

  /* puissance */
  uint32_t power = b->combo?150:m->power;
  if(stellar(A) && m==&move_info[MOVE_TERA_BLAST])power=100;
  if(D->max_turns && (m==&move_info[MOVE_LOW_KICK]||m==&move_info[MOVE_GRASS_KNOT]||
     m==&move_info[MOVE_HEAVY_SLAM]||m==&move_info[MOVE_HEAT_CRASH]))return *eff=0;
  if ((m == &move_info[MOVE_DYNAMAX_CANNON] || m==&move_info[MOVE_BEHEMOTH_BLADE] ||
       m==&move_info[MOVE_BEHEMOTH_BASH]) && D->max_turns) power *= 2;
  if (m == &move_info[MOVE_ROUND] && b->round_started) power *= 2;
  if (m == &move_info[MOVE_STOMPING_TANTRUM] && va->last_failed) power *= 2;
  if(m==&move_info[MOVE_WEATHER_BALL] && weather(b))power*=2;
  if (vd->charging) {
    unsigned charging = pokemon_move(&D->p, vd->charging - 1);
    if ((charging == MOVE_DIG && (m == &move_info[MOVE_EARTHQUAKE] || m == &move_info[MOVE_MAGNITUDE])) ||
        (charging == MOVE_DIVE && (m == &move_info[MOVE_SURF] || m == &move_info[MOVE_WHIRLPOOL])))
      power *= 2;
  }
  if (m == &move_info[MOVE_FURY_CUTTER]) power = power << (va->streak > 2 ? 2 : va->streak);
  if (e == EFFECT_FACADE && (A->status == STATUS_BURN || A->status == STATUS_PARALYSIS || A->status == STATUS_POISON ||
                             A->status == STATUS_TOXIC))
    power *= 2;
  if (m == &move_info[MOVE_LOW_KICK] || m == &move_info[MOVE_GRASS_KNOT]) {
    unsigned wgt = mass(D);
    power = wgt < 100 ? 20 : wgt < 250 ? 40 : wgt < 500 ? 60 : wgt < 1000 ? 80 : wgt < 2000 ? 100 : 120;
  }
  if (m == &move_info[MOVE_HEAVY_SLAM] || m == &move_info[MOVE_HEAT_CRASH]) {
    unsigned ratio = mass(A) / mass(D);
    power = ratio >= 5 ? 120 : ratio == 4 ? 100 : ratio == 3 ? 80 : ratio == 2 ? 60 : 40;
  }
  if (m == &move_info[MOVE_GYRO_BALL] || m == &move_info[MOVE_ELECTRO_BALL]) {
    unsigned own = battle_speed(b, a), foe = battle_speed(b, d);
    if (!own) own = 1;
    if (!foe) foe = 1;
    if (m == &move_info[MOVE_GYRO_BALL]) {
      power = 25 * foe / own + 1;
      if (power > 150) power = 150;
    } else
      power = own >= 4 * foe ? 150 : own >= 3 * foe ? 120 : own >= 2 * foe ? 80 : own >= foe ? 60 : 40;
  }
  if (m == &move_info[MOVE_BRINE] && D->hp * 2 <= D->max_hp) power *= 2;
  if ((m == &move_info[MOVE_AVALANCHE] || m == &move_info[MOVE_REVENGE]) && (va->hit_by & (1u << d))) power *= 2;
  if (m == &move_info[MOVE_RETALIATE] && side_of(b, a)->retaliate) power *= 2;
  if (m == &move_info[MOVE_ECHOED_VOICE] && b->echo_power) power *= b->echo_power;
  if ((m == &move_info[MOVE_FUSION_FLARE] && b->previous_attack == MOVE_FUSION_BOLT) ||
      (m == &move_info[MOVE_FUSION_BOLT] && b->previous_attack == MOVE_FUSION_FLARE))
    power *= 2;
  if (m == &move_info[MOVE_ASSURANCE] && vd->damaged) power *= 2;
  if (m == &move_info[MOVE_LASH_OUT] && va->dropped) power *= 2;
  if (m == &move_info[MOVE_PAYBACK]) {
    /* Only the preview assumes equal priorities. Resolution uses actual action history. */
    bool last = vd->moved && !vd->joined;
    if (!va->moved && !vd->moved)
      last = b->trick_room ? battle_speed(b, a) > battle_speed(b, d) : battle_speed(b, a) < battle_speed(b, d);
    if (last) power *= 2;
  }
  if (m == &move_info[MOVE_FISHIOUS_REND] && (!vd->moved || vd->joined)) power *= 2;
  if (m == &move_info[MOVE_ROLLOUT]) power <<= (va->rollout + va->curled);
  if (m == &move_info[MOVE_PUNISHMENT]) {
    power = 60;
    for (int j = 0; j < NUM_STAGES; j++)
      if (vd->stage[j] > 0) power += 20 * vd->stage[j];
    if (power > 200) power = 200;
  }
  if (m == &move_info[MOVE_EXPANDING_FORCE] && b->terrain == TERRAIN_PSYCHIC && grounded(b, a)) power = power * 3 / 2;
  if (m == &move_info[MOVE_RISING_VOLTAGE] && b->terrain == TERRAIN_ELECTRIC && grounded(b, d)) power *= 2;
  if (m == &move_info[MOVE_PSYBLADE] && b->terrain == TERRAIN_ELECTRIC) power = power * 3 / 2;
  if (m == &move_info[MOVE_MISTY_EXPLOSION] && b->terrain == TERRAIN_MISTY && grounded(b, a)) power = power * 3 / 2;
  if (partner(b, a, ABILITY_POWER_SPOT)) power = power * 13 / 10;
  if (e == EFFECT_ERUPTION) power = 150u * A->hp / A->max_hp ? 150u * A->hp / A->max_hp : 1;
  if (e == EFFECT_SOLAR && w != WEATHER_NONE && w != WEATHER_SUN) power /= 2;
  if (e == EFFECT_HEX && D->status) power *= 2;
  if (e == EFFECT_ACROBATICS && !A->p.item) power *= 2;
  if (e == EFFECT_KNOCK_OFF && can_lose_item(b, d)) power = power * 3 / 2;
  if (e == EFFECT_COLLISION && *eff > 16) power = power * 4 / 3;
  if (A->hp * 3 <= A->max_hp &&
      ((type == TYPE_GRASS && aa == ABILITY_OVERGROW) || (type == TYPE_FIRE && aa == ABILITY_BLAZE) ||
       (type == TYPE_WATER && aa == ABILITY_TORRENT) || (type == TYPE_BUG && aa == ABILITY_SWARM)))
    power = power * 3 / 2;
  if (aa == ABILITY_TECHNICIAN && power <= 60) power = power * 3 / 2;
  if (spec_atk && partner(b,a,ABILITY_BATTERY)) power=(power*5325u+2047u)/4096u;
  if ((aa == ABILITY_IRON_FIST && m->punch) || boosted) power = power * 6 / 5;
  if ((aa == ABILITY_STRONG_JAW && m->bite) || (aa == ABILITY_MEGA_LAUNCHER && m->pulse) ||
      (aa == ABILITY_SHARPNESS && m->slice) || (aa == ABILITY_FIRE_MANE && type == TYPE_FIRE))
    power = power * 3 / 2;
  if (aa == ABILITY_TOUGH_CLAWS && is_contact(b, a, m)) power = power * 13 / 10;
  if (((aa == ABILITY_STEELWORKER || aa == ABILITY_STEELY_SPIRIT) && type == TYPE_STEEL) ||
      (aa == ABILITY_DRAGONS_MAW && type == TYPE_DRAGON) || (aa == ABILITY_ROCKY_PAYLOAD && type == TYPE_ROCK) ||
      (aa == ABILITY_TOXIC_BOOST && !spec_atk && (A->status == STATUS_POISON || A->status == STATUS_TOXIC)) ||
      (aa == ABILITY_FLARE_BOOST && spec_atk && A->status == STATUS_BURN))
    power = power * 3 / 2;
  if ((aa == ABILITY_TRANSISTOR && type == TYPE_ELECTRIC) || (aa == ABILITY_PUNK_ROCK && m->sound))
    power = power * 13 / 10;
  if (aa == ABILITY_WATER_BUBBLE && type == TYPE_WATER) power *= 2;
  if (m->punch && ie == ITEM_EFFECT_PUNCHING_GLOVE) power = power * 11 / 10;
  /* Champs : +30 % pour le lanceur au sol ; Brumeux : Dragon /2 ; Herbu : Séisme /2 */
  if (grounded(b, a) &&
      ((b->terrain == TERRAIN_ELECTRIC && type == TYPE_ELECTRIC) ||
       (b->terrain == TERRAIN_GRASSY && type == TYPE_GRASS) || (b->terrain == TERRAIN_PSYCHIC && type == TYPE_PSYCHIC)))
    power = (power*5325u+2047)>>12;
  if (grounded(b, d) && b->terrain == TERRAIN_MISTY && type == TYPE_DRAGON) power /= 2;
  if (b->terrain == TERRAIN_GRASSY && (m == &move_info[MOVE_EARTHQUAKE] || m == &move_info[MOVE_BULLDOZE])) power /= 2;
  if (aa == ABILITY_RECKLESS && (e >= EFFECT_RECOIL4 && e <= EFFECT_CRASH)) power = power * 6 / 5;
  if (sheer(b, a, m)) power = power * 13 / 10;
  if (aa == ABILITY_SAND_FORCE && weather(b) == WEATHER_SAND &&
      (type == TYPE_ROCK || type == TYPE_GROUND || type == TYPE_STEEL))
    power = power * 13 / 10;
  if(va->helping)power=power*3/2;
  if (aa == ABILITY_ANALYTIC && vd->moved) power = power * 13 / 10;
  for (int s = 0; s < npos(b); s++) {
    uint16_t x = mon(b, s)->ability;
    if (mon(b, s)->hp &&
        ((x == ABILITY_DARK_AURA && type == TYPE_DARK) || (x == ABILITY_FAIRY_AURA && type == TYPE_FAIRY))) {
      power = field_has(b, ABILITY_AURA_BREAK) ? power * 3 / 4 : power * 4 / 3;
      break;
    }
  }
  if (aa == ABILITY_SUPREME_OVERLORD) power = power * (10 + (uint32_t)fainted_allies(b, a)) / 10;
  if ((ie == ITEM_EFFECT_TYPE_BOOST || ie == ITEM_EFFECT_FORM_ITEM) && item_info[A->p.item].type == type)
    power = power * 6 / 5;
  if (ie == ITEM_EFFECT_METRONOME && va->streak) power = power * (10u + 2u * (va->streak > 5 ? 5u : va->streak)) / 10;
  if ((ie == ITEM_EFFECT_MUSCLE_BAND && !spec_atk) || (ie == ITEM_EFFECT_WISE_GLASSES && spec_atk))
    power = power * 11 / 10;
  if (da == ABILITY_PURIFYING_SALT && type == TYPE_GHOST) power /= 2;

  /* attaque et défense */
  const Fighter *src = e == EFFECT_FOUL_PLAY ? D : A;
  int sa, sd;
  uint32_t atk;
  if (e == EFFECT_BODY_PRESS)
    atk = A->stat[STAT_DEF], sa = va->stage[STAGE_DEF];
  else
    atk = src->stat[spec_atk ? STAT_SPA : STAT_ATK],
    sa = (e == EFFECT_FOUL_PLAY ? vd : va)->stage[spec_atk ? STAGE_SPA : STAGE_ATK];
  bool phys_def = !spec_atk || e == EFFECT_PSYSHOCK;
  uint32_t def = D->stat[phys_def ? STAT_DEF : STAT_SPD];
  sd = vd->stage[phys_def ? STAGE_DEF : STAGE_SPD];
  if (da == ABILITY_UNAWARE) sa = 0;
  if (aa == ABILITY_UNAWARE || m == &move_info[MOVE_SACRED_SWORD] || m == &move_info[MOVE_DARKEST_LARIAT] ||
      m == &move_info[MOVE_CHIP_AWAY])
    sd = 0;
  if (crit) sa = sa < 0 ? 0 : sa, sd = sd > 0 ? 0 : sd;
  atk = staged(atk, sa);
  def = staged(def, sd);
  if (!spec_atk) {
    if (aa == ABILITY_HUGE_POWER || aa == ABILITY_PURE_POWER) atk *= 2;
    if ((aa == ABILITY_GUTS && A->status) || aa == ABILITY_HUSTLE) atk = atk * 3 / 2;
    if (ie == ITEM_EFFECT_CHOICE_ATK) atk = atk * 3 / 2;
    if (aa == ABILITY_GORILLA_TACTICS) atk = atk * 3 / 2;
    if (aa == ABILITY_ORICHALCUM_PULSE && weather(b) == WEATHER_SUN) atk = atk * 4 / 3;
    if (aa == ABILITY_FLOWER_GIFT && w == WEATHER_SUN) atk = atk * 3 / 2;
    if (aa == ABILITY_SLOW_START && va->on_field < 5) atk /= 2;
  } else {
    if (ie == ITEM_EFFECT_CHOICE_SPA) atk = atk * 3 / 2;
    if (aa == ABILITY_SOLAR_POWER && w == WEATHER_SUN) atk = atk * 3 / 2;
    if ((aa == ABILITY_PLUS || aa == ABILITY_MINUS) && (partner(b, a, ABILITY_PLUS) || partner(b, a, ABILITY_MINUS)))
      atk = atk * 3 / 2;
    if (aa == ABILITY_HADRON_ENGINE && b->terrain == TERRAIN_ELECTRIC) atk = atk * 4 / 3;
  }
  if (paradox(b, a) && best_stat(A) == (spec_atk ? STAT_SPA : STAT_ATK)) atk = atk * 13 / 10;
  if (aa == ABILITY_STAKEOUT && vd->joined) atk *= 2;
  if (aa == ABILITY_DEFEATIST && A->hp * 2 <= A->max_hp) atk /= 2;
  /* talents du Fléau : la stat de l'autre baisse */
  if ((!spec_atk && aa != ABILITY_TABLETS_OF_RUIN && field_has(b, ABILITY_TABLETS_OF_RUIN)) ||
      (spec_atk && aa != ABILITY_VESSEL_OF_RUIN && field_has(b, ABILITY_VESSEL_OF_RUIN)))
    atk = atk * 3 / 4;
  if (da == ABILITY_THICK_FAT && (type == TYPE_FIRE || type == TYPE_ICE)) atk /= 2;
  if (type == TYPE_FIRE && va->flash_fire) atk = atk * 3 / 2;
  if (phys_def) {
    if (da == ABILITY_MARVEL_SCALE && D->status) def = def * 3 / 2;
    if (weather(b) == WEATHER_SNOW && has_type(b, d, TYPE_ICE)) def = def * 3 / 2;
    if (da == ABILITY_FUR_COAT) def *= 2;
    if (da == ABILITY_GRASS_PELT && b->terrain == TERRAIN_GRASSY) def = def * 3 / 2;
  } else {
    if (da == ABILITY_FLOWER_GIFT && weather(b) == WEATHER_SUN) def = def * 3 / 2;
    if (weather(b) == WEATHER_SAND && has_type(b, d, TYPE_ROCK)) def = def * 3 / 2;
    if (item_effect(D) == ITEM_EFFECT_ASSAULT_VEST) def = def * 3 / 2;
  }
  if (paradox(b, d) && best_stat(D) == (phys_def ? STAT_DEF : STAT_SPD)) def = def * 13 / 10;
  if ((phys_def && D->ability != ABILITY_SWORD_OF_RUIN && field_has(b, ABILITY_SWORD_OF_RUIN)) ||
      (!phys_def && D->ability != ABILITY_BEADS_OF_RUIN && field_has(b, ABILITY_BEADS_OF_RUIN)))
    def = def * 3 / 4;

  if (!def) def = 1;

  if(type+1==A->tera && power<60 && m->power>1 && move_priority(m)<=0 &&
     e!=EFFECT_DOUBLE_HIT && e!=EFFECT_MULTI_HIT && e!=EFFECT_ERUPTION &&
     m!=&move_info[MOVE_SURGING_STRIKES])power=60;
  uint32_t dmg = 22 * power * atk / def / 50 + 2;
  if (b->spread) dmg = (dmg * 3 + 1) / 4;
  const Side *ds = side_of(b, d);

  uint8_t ww = ie == ITEM_EFFECT_UTILITY_UMBRELLA || item_effect(D) == ITEM_EFFECT_UTILITY_UMBRELLA ? WEATHER_NONE : w;
  if (ww == WEATHER_SUN && m == &move_info[MOVE_HYDRO_STEAM])
    dmg = dmg * 3 / 2;
  else if ((ww == WEATHER_RAIN && type == TYPE_WATER) || (ww == WEATHER_SUN && type == TYPE_FIRE))
    dmg = dmg * 3 / 2;
  else if ((ww == WEATHER_RAIN && type == TYPE_FIRE) || (ww == WEATHER_SUN && type == TYPE_WATER))
    dmg /= 2;

  if (crit) dmg = (aa == ABILITY_SNIPER ? dmg * 9 / 4 : dmg * 3 / 2);
  dmg = dmg * roll / 100;
  if(stellar(A) && m!=&struggle) dmg=type==TYPE_NORMAL?dmg*2:dmg*6/5;
  else if (A->tera) {
    const SpeciesInfo *sp = &species_info[A->p.species];
    bool native = type == sp->type1 || type == sp->type2;
    if (type + 1 == A->tera)
      dmg = native ? dmg * (aa == ABILITY_ADAPTABILITY ? 9 : 8) / 4 : dmg * (aa == ABILITY_ADAPTABILITY ? 4 : 3) / 2;
    else if (native) dmg = dmg * 3 / 2;
  } else if (b->combo || type == va->type[0] || type == va->type[1]) dmg = aa == ABILITY_ADAPTABILITY && has_type(b,a,type) ? dmg * 2 : dmg * 3 / 2;
  dmg = dmg * *eff / 16;
  if (A->status == STATUS_BURN && !spec_atk && aa != ABILITY_GUTS && e != EFFECT_FACADE) dmg /= 2;
  /* Chain final modifiers in Q12, rounding ties up while chaining and down for the damage. */
  unsigned final=4096;
  if(!crit && e!=EFFECT_BRICK_BREAK && aa!=ABILITY_INFILTRATOR && (ds->veil || (spec_atk?ds->light_screen:ds->reflect)))
    final=b->doubles?2732:2048;
  if(aa==ABILITY_TINTED_LENS && *eff<16)final*=2;
  if((da==ABILITY_MULTISCALE || da==ABILITY_SHADOW_SHIELD) && D->hp==D->max_hp)final=chain_modifier(final,2048);
  if(((da==ABILITY_FLUFFY || da==ABILITY_AURA_GUARD) && is_contact(b,a,m)) ||
      (da==ABILITY_ICE_SCALES && spec_atk) || (da==ABILITY_PUNK_ROCK && m->sound))final=chain_modifier(final,2048);
  if((da==ABILITY_FILTER || da==ABILITY_SOLID_ROCK || D->ability==ABILITY_PRISM_ARMOR) && *eff>16)
    final=chain_modifier(final,3072);
  if(partner(b,d,ABILITY_FRIEND_GUARD) && mold<0)final=chain_modifier(final,3072);
  if(type==TYPE_FIRE && (da==ABILITY_HEATPROOF || da==ABILITY_WATER_BUBBLE))final=chain_modifier(final,2048);
  if(type==TYPE_FIRE && da==ABILITY_FLUFFY)final*=2;
  if(type==TYPE_FIRE && da==ABILITY_DRY_SKIN)final=chain_modifier(final,5120);
  if(ie==ITEM_EFFECT_EXPERT_BELT && *eff>16)final=chain_modifier(final,4915);
  if(ie==ITEM_EFFECT_LIFE_ORB)final=chain_modifier(final,5324);
  if(resist_berry(b,d,type,*eff) && (!vd->substitute || b->through_sub))
    final=chain_modifier(final,da==ABILITY_RIPEN?1024:2048);
  dmg=(dmg*final+2047)>>12;
  if (!dmg) dmg = 1;
  return clamp16(dmg);
}

static bool absorbs_type(uint16_t ability, uint8_t type) {
  switch (type) {
    case TYPE_ELECTRIC: return ability == ABILITY_LIGHTNING_ROD || ability == ABILITY_VOLT_ABSORB || ability == ABILITY_MOTOR_DRIVE;
    case TYPE_WATER: return ability == ABILITY_STORM_DRAIN || ability == ABILITY_WATER_ABSORB || ability == ABILITY_DRY_SKIN;
    case TYPE_GROUND: return ability == ABILITY_EARTH_EATER;
    case TYPE_GRASS: return ability == ABILITY_SAP_SIPPER;
    case TYPE_FIRE: return ability == ABILITY_WELL_BAKED_BODY || ability == ABILITY_FLASH_FIRE;
    default: return false;
  }
}

uint16_t battle_estimate_at(const Battle *b, int attacker, int target, uint16_t move, uint8_t roll, uint8_t *effect) {
  Battle *bb = (Battle *)b;
  int saved = mold, acting = bb->acting, aimed = bb->target, spread = bb->spread;
  uint16_t x = mon(bb, attacker)->ability;
  mold = bypasses(x, move) ? attacker : -1;
  bb->acting = (int8_t)attacker, bb->target = (int8_t)target, bb->spread = 0;
  Volatile *v = vol(bb, attacker);
  int8_t old = v->stage[STAGE_SPA];
  bool powered = (bb->preview || mon(bb,attacker)->max_turns) && (b->power==POWER_MAX || b->power==POWER_Z);
  if (!powered && !v->charging && (move == MOVE_METEOR_BEAM || move == MOVE_ELECTRO_SHOT)) {
    int stage = old + (x == ABILITY_CONTRARY ? -1 : x == ABILITY_SIMPLE ? 2 : 1);
    v->stage[STAGE_SPA] = stage > 6 ? 6 : stage < -6 ? -6 : stage;
  }
  const MoveInfo *m = &move_info[move];
  MoveInfo special;
  if (powered && !move_is_status(m)) {
    const Pokemon *p=&mon(bb,attacker)->p;
    if(b->power==POWER_Z && p->item>=ITEM_SOLGANIUM_Z && p->item<=ITEM_ULTRANECROZIUM_Z)mold=attacker;
    int type=b->power==POWER_MAX?battle_move_type(bb,attacker,move):m->type;
    if(b->power==POWER_MAX && ignores(giant_move(p,type)))mold=attacker;
    special=(MoveInfo){.power=boost_power(p,m,b->power),.type=type,.special=m->special,.priority=8,.effect=EFFECT_HIT};
    m=&special;
    move=0;
  }
  if (bb->doubles && (m->spread || (move==MOVE_TERA_STARSTORM && stellar(mon(bb,attacker))) || (move == MOVE_EXPANDING_FORCE && bb->terrain == TERRAIN_PSYCHIC && grounded(bb, attacker)))) {
    int count = 0;
    for (int q = 0; q < npos(bb); q++)
      if (q != attacker && mon(bb, q)->hp && (m->spread == 2 || foes(attacker, q))) count++;
    bb->spread = count > 1;
  }
  uint16_t d = damage(bb, attacker, m, false, roll, effect);
  if(powered && b->power==POWER_Z && mon(bb,attacker)->p.item==ITEM_EEVIUM_Z)d=0;
  bool boost;
  uint16_t da = ab(bb, target);
  if (absorbs_type(da, move_type(bb, attacker, m, &boost)) || (da == ABILITY_SOUNDPROOF && m->sound) ||
      (da == ABILITY_BULLETPROOF && bullet[move]) || (da == ABILITY_WIND_RIDER && wind[move]) ||
      (da == ABILITY_TELEPATHY && !foes(attacker, target)) ||
      (m->effect == EFFECT_EXPLODE && mold < 0 && field_has(bb, ABILITY_DAMP))) d = *effect = 0;
  v->stage[STAGE_SPA] = old;
  if(foes(attacker,target) && move_priority(m)>0 &&
      ((mold < 0 && (partner(bb,target,ABILITY_ARMOR_TAIL) || partner(bb,target,ABILITY_DAZZLING) ||
                    partner(bb,target,ABILITY_QUEENLY_MAJESTY))) ||
       (bb->terrain==TERRAIN_PSYCHIC && grounded(bb,target)) || ab(bb,target)==ABILITY_ARMOR_TAIL ||
       ab(bb,target)==ABILITY_DAZZLING || ab(bb,target)==ABILITY_QUEENLY_MAJESTY)) d=*effect=0;
  if (move == MOVE_POLTERGEIST && !mon(bb, target)->p.item) d = *effect = 0;
  mold = saved, bb->acting = (int8_t)acting, bb->target = (int8_t)aimed, bb->spread = (uint8_t)spread;
  return d;
}

uint16_t power_estimate(Battle *b,int a,int d,uint16_t move,uint8_t roll,uint8_t *eff,bool activate) {
  Fighter *f=mon(b,a);
  uint8_t old=f->tera;
  if(activate && b->power==POWER_TERA && tera_type(&f->p)>=0)f->tera=1+tera_type(&f->p);
  if(b->power==POWER_Z && !z_match(&f->p,f->p.item,move))activate=false;
  b->preview=activate;
  uint16_t result=battle_estimate_at(b,a,d,move,roll,eff);
  b->preview=false;
  f->tera=old;
  return result;
}

uint16_t battle_estimate(const Battle *b, int attacker, uint16_t move, uint8_t roll, uint8_t *effect) {
  Battle *bb = (Battle *)b;
  int acting = bb->acting;
  bb->acting = -1;
  int target = vs(bb, attacker);
  bb->acting = (int8_t)acting;
  return battle_estimate_at(b, attacker, target, move, roll, effect);
}

static bool accurate(Battle *b, int a, const MoveInfo *m, uint16_t move) {
  int d = vs(b, a);
  uint8_t w = weather(b);
  if (!m->accuracy || mon(b, a)->ability == ABILITY_NO_GUARD || mon(b, d)->ability == ABILITY_NO_GUARD) return true;
  if ((move == MOVE_THUNDER || move == MOVE_HURRICANE) && w == WEATHER_RAIN) return true;
  if (move == MOVE_BLIZZARD && w == WEATHER_SNOW) return true;
  int eva = vol(b, d)->stage[STAGE_EVA];
  if (move == MOVE_SACRED_SWORD || move == MOVE_CHIP_AWAY || move == MOVE_DARKEST_LARIAT ||
      (eva > 0 && (mon(b, a)->ability == ABILITY_KEEN_EYE || mon(b, a)->ability == ABILITY_ILLUMINATE)))
    eva = 0;
  int st = vol(b, a)->stage[STAGE_ACC] - eva;
  st = st > 6 ? 6 : st < -6 ? -6 : st;
  uint32_t acc = (move == MOVE_THUNDER || move == MOVE_HURRICANE) && w == WEATHER_SUN ? 50 : m->accuracy;
  if(b->gravity)acc=acc*5/3;
  if (move_is_status(m) && ab(b, d) == ABILITY_WONDER_SKIN && acc > 50) acc = 50;
  if (ab(b, d) == ABILITY_TANGLED_FEET && vol(b, d)->confused) acc /= 2;
  acc = st >= 0 ? acc * (3u + (uint32_t)st) / 3 : acc * 3u / (3u - (uint32_t)st);
  if (mon(b, a)->ability == ABILITY_HUSTLE && !special_move(b, a, m) && m->power) acc = acc * 4 / 5;
  if (mon(b, a)->ability == ABILITY_COMPOUND_EYES) acc = acc * 13 / 10;
  if (mon(b, a)->ability == ABILITY_VICTORY_STAR || partner(b, a, ABILITY_VICTORY_STAR)) acc = acc * 11 / 10;
  if (item_effect(mon(b, a)) == ITEM_EFFECT_WIDE_LENS) acc = acc * 11 / 10;
  if (item_effect(mon(b, d)) == ITEM_EFFECT_BRIGHT_POWDER) acc = acc * 9 / 10;
  if (item_effect(mon(b, a)) == ITEM_EFFECT_ZOOM_LENS && vol(b, d)->moved) acc = acc * 6 / 5;
  uint16_t da = ab(b, d);
  if ((w == WEATHER_SAND && da == ABILITY_SAND_VEIL) || (w == WEATHER_SNOW && da == ABILITY_SNOW_CLOAK))
    acc = acc * 4 / 5;
  return rng_below(&b->rng, 100) < acc;
}

/* ------------------------------------------------------------------------- entrées et sorties */

/* Un Pokémon de l'équipe qui peut entrer : debout et pas déjà sur le terrain. */
static bool can_enter(const Side *sd, uint8_t index) {
  return index < sd->count && !battle_on_field(sd, index) && sd->team[index].hp;
}

static void reset_types(Battle *b, int s) {
  const SpeciesInfo *sp = &species_info[mon(b, s)->p.species];
  if (mon(b,s)->tera && !stellar(mon(b,s))) {
    vol(b,s)->type[0] = vol(b,s)->type[1] = mon(b,s)->tera - 1;
    return;
  }
  vol(b, s)->type[0] = (uint8_t)sp->type1, vol(b, s)->type[1] = (uint8_t)sp->type2;
}

static void field_types(Battle *b){
  static const uint8_t by_terrain[]={TYPE_NORMAL,TYPE_ELECTRIC,TYPE_GRASS,TYPE_FAIRY,TYPE_PSYCHIC};
  for(int q=0;q<npos(b);q++){
    Fighter *f=mon(b,q);
    Volatile *v=vol(b,q);
    if(!f->hp)continue;
    int type=-1;
    if (f->tera) { reset_types(b,q); continue; }
    if(f->ability==ABILITY_MIMICRY && b->terrain)type=by_terrain[b->terrain];
    if(f->ability==ABILITY_FORECAST && f->p.species==SPECIES_CASTFORM_NORMAL){
      unsigned w=weather(b);
      type=w==WEATHER_RAIN?TYPE_WATER:w==WEATHER_SUN?TYPE_FIRE:w==WEATHER_SNOW?TYPE_ICE:TYPE_NORMAL;
    }
    if(type<0){
      if(v->field_type)reset_types(b,q);
      v->field_type=false;
    }else{
      if(v->type[0]!=type || v->type[1]!=type)
        say(b,q,L("{A} devient de type\n{X} !","{A} became\n{X} type!"),type_names[type]);
      v->type[0]=v->type[1]=type;
      v->field_type=true;
    }
  }
}

static const char *const terrain_start[2][5] = {
    {"", "Le sol se couvre\nd'électricité !", "Le sol se couvre\nd'herbe !", "Le sol se couvre\nde brume !",
     "Le sol se couvre\nd'énergie psychique !"},
    {"", "An electric current\nruns across the field!", "Grass grew to cover\nthe field!",
     "Mist swirled around\nthe field!", "The field got\nweird!"}};

/* Graine Électrik, Herbe, Brume, Psy : consommée sur le champ de son type. */
static void seed(Battle *b, int s) {
  static const uint8_t type[] = {0, TYPE_ELECTRIC, TYPE_GRASS, TYPE_FAIRY, TYPE_PSYCHIC};
  Fighter *f = mon(b, s);
  if (!f->hp || !b->terrain || item_effect(f) != ITEM_EFFECT_TERRAIN_SEED ||
      item_info[f->p.item].type != type[b->terrain])
    return;
  say(b, s, L("{A} utilise sa\n{X} !", "{A} used its\n{X}!"), item_names[f->p.item]);
  lose_item(b, s);
  change_stage(b, s, b->terrain <= TERRAIN_GRASSY ? STAGE_DEF : STAGE_SPD, 1, false);
}

static bool set_terrain(Battle *b, int s, uint8_t t) {
  if (b->terrain == t) return false;
  b->terrain = t;
  b->terrain_turns = item_effect(mon(b, s)) == ITEM_EFFECT_TERRAIN_EXTENDER ? 8 : 5;
  push(b, EV_TERRAIN, s, t);
  say(b, s, terrain_start[lang][t], "");
  for (int k = 0; k < npos(b); k++)
    seed(b, k);
  return true;
}

/* Les pièges du côté s blessent le Pokémon qui entre ; vrai s'il est K.O. */
static bool hazards(Battle *b, int s) {
  Side *sd = side_of(b, s);
  Fighter *f = mon(b, s);
  if (item_effect(f) == ITEM_EFFECT_HEAVY_BOOTS) return false;
  if(sd->steel && !magic_guard(b,s)){
    int eff=type_mult(TYPE_STEEL,vol(b,s)->type[0],vol(b,s)->type[1]);
    hurt(b,s,clamp16(1+(f->max_hp*eff-1)/128));
    if(fainted(b,s))return true;
  }
  if (sd->stealth_rock && !magic_guard(b, s)) {
    uint8_t e = type_mult(TYPE_ROCK, vol(b, s)->type[0], vol(b, s)->type[1]);
    say(b, s, L("Des pierres pointues\nblessent {A} !", "Pointed stones dug\ninto {A}!"), "");
    hurt(b, s, clamp16((uint32_t)f->max_hp * e / 128 ? (uint32_t)f->max_hp * e / 128 : 1));
    if (fainted(b, s)) return true;
  }
  if (!grounded(b, s)) return false;
  if (sd->spikes && !magic_guard(b, s)) {
    static const uint8_t div[4] = {0, 8, 6, 4};
    say(b, s, L("{A} est blessé\npar les PICOTS !", "{A} is hurt\nby SPIKES!"), "");
    hurt(b, s, frac(f, div[sd->spikes]));
    if (fainted(b, s)) return true;
  }
  if (sd->toxic_spikes) {
    if (has_type(b, s, TYPE_POISON)) {
      sd->toxic_spikes = 0;
      say(b, s, L("{A} absorbe les\nPICS TOXIK !", "{A} absorbed the\nTOXIC SPIKES!"), "");
    } else {
      give_status(b, s, sd->toxic_spikes >= 2 ? STATUS_TOXIC : STATUS_POISON, s);
    }
  }
  return false;
}

/* Talents qui agissent à l'entrée. */
static void entry_ability(Battle *b, int s) {
  Fighter *f = mon(b, s), *foe = mon(b, vs(b, s));
  switch (f->ability) {
  case ABILITY_IMPOSTER: {
    Volatile *v=vol(b,s), *other=vol(b,vs(b,s));
    if(v->transformed || other->transformed || other->substitute || other->disguise || !foe->hp) break;
    v->transformed=true;
    v->original=f->p;
    memcpy(v->original_pp,f->pp,sizeof f->pp);
    f->p.species=foe->p.species;
    f->p.shiny=foe->p.shiny;
    for(int k=0;k<MOVES_MAX;k++) {
      uint16_t move=pokemon_move(&foe->p,k);
      pokemon_set_move(&f->p,k,move);
      f->pp[k]=move?5:0;
    }
    for(int k=STAT_ATK;k<NUM_STATS;k++) f->stat[k]=foe->stat[k];
    memcpy(v->stage,other->stage,sizeof v->stage);
    memcpy(v->type,other->type,sizeof v->type);
    v->core=other->core;
    f->ability=foe->ability;
    push(b,EV_REVEAL,s,f->p.species);
    say(b,s,L("Imposteur copie\n{B} !","Imposter copied\n{B}!"),"");
    if(f->ability!=ABILITY_IMPOSTER) entry_ability(b,s);
    break;
  }
  case ABILITY_TERA_SHIFT:
    if(f->p.species==SPECIES_TERAPAGOS_NORMAL){
      static const SpeciesInfo shell={.base={95,95,110,85,105,110}};
      if(!f->terastal){
        int factor=b->raid && s==SIDE_FOE?4:1;
        int missing=f->max_hp-f->hp;
        for(int k=0;k<NUM_STATS;k++){
          f->stat[k]=trained_stat(&f->p,&shell,k);
          if(factor==4 && k)f->stat[k]=f->stat[k]*5/4;
        }
        f->terastal=true;
        f->max_hp=f->stat[STAT_HP]*factor;
        f->hp=f->max_hp-missing;
        BattleEvent *size=push(b,EV_SIZE,s,f->max_hp);
        if(size)memcpy(size->text,&f->hp,sizeof f->hp);
        say(b,s,L("{A} change de forme !","{A} changed form!"),"");
      }
      f->ability=ABILITY_TERA_SHELL;
    }
    break;
  case ABILITY_FRISK:
    for (int q = 0; q < npos(b); q++)
      if (foes(s, q) && mon(b, q)->hp && mon(b, q)->p.item)
        say(b, q, L("FOUILLE : {A} tient\n{X} !", "FRISK: {A} holds\n{X}!"), item_names[mon(b, q)->p.item]);
    break;
  case ABILITY_HOSPITALITY:
    if (b->doubles && mon(b, s ^ 2)->hp) heal(b, s ^ 2, frac(mon(b, s ^ 2), 4));
    break;
  case ABILITY_COSTAR:
    if (b->doubles && mon(b, s ^ 2)->hp) memcpy(vol(b, s)->stage, vol(b, s ^ 2)->stage, NUM_STAGES);
    break;
  case ABILITY_CURIOUS_MEDICINE:
    if (b->doubles && mon(b, s ^ 2)->hp) memset(vol(b, s ^ 2)->stage, 0, NUM_STAGES);
    break;
  case ABILITY_INTIMIDATE:
    for (int q = 0; q < npos(b); q++) {
      if (!foes(s, q) || !mon(b, q)->hp) continue;
      b->acting = (int8_t)s, b->target = (int8_t)q; /* {B} : celui-ci */
      say(b, s, L("L'INTIMIDATION de {A}\neffraie {B} !", "{A}'s INTIMIDATE\ncuts {B}'s ATTACK!"), "");
      uint16_t fa = mon(b, q)->ability;
      if (fa == ABILITY_GUARD_DOG)
        change_stage(b, q, STAGE_ATK, 1, false);
      else if (fa == ABILITY_OBLIVIOUS || fa == ABILITY_INNER_FOCUS || fa == ABILITY_OWN_TEMPO || fa == ABILITY_SCRAPPY)
        say(b, q, L("{X} de {A}\nempêche la baisse !", "{A}'s {X}\nprevents stat loss!"), ability_names[fa]);
      else
        change_stage(b, q, STAGE_ATK, -1, true);
      if (fa == ABILITY_RATTLED && !vol(b, q)->substitute) change_stage(b, q, STAGE_SPE, 1, false);
      b->acting = b->target = -1;
    }
    break;
  case ABILITY_DRIZZLE:
    set_weather(b, s, WEATHER_RAIN);
    break;
  case ABILITY_PRIMORDIAL_SEA:
  case ABILITY_DESOLATE_LAND: /* la météo ne s'arrête plus */
    set_weather(b, s, f->ability == ABILITY_PRIMORDIAL_SEA ? WEATHER_RAIN : WEATHER_SUN);
    b->weather_turns = 0;
    break;
  case ABILITY_SCREEN_CLEANER:
    if (b->side[0].reflect || b->side[0].light_screen || b->side[1].reflect || b->side[1].light_screen)
      ability_says(b, s, L("{X} de {A}\nefface les protections !", "{A}'s {X}\nremoved all screens!"));
    for (int k = 0; k < 2; k++)
      b->side[k].reflect = b->side[k].light_screen = 0;
    break;
  case ABILITY_SLOW_START:
    say(b, s, L("{A} ne trouve\npas son rythme !", "{A} can't\nget it going!"), "");
    break;
  case ABILITY_SUPERSWEET_SYRUP:
    for (int q = 0; q < npos(b); q++)
      if (foes(s, q) && mon(b, q)->hp)
        say(b, q, L("Un parfum sucré\nenveloppe {A} !", "A supersweet aroma\nwafts around {A}!"), ""),
            change_stage(b, q, STAGE_EVA, -1, true);
    break;
  case ABILITY_DROUGHT:
  case ABILITY_ORICHALCUM_PULSE:
    set_weather(b, s, WEATHER_SUN);
    break;
  case ABILITY_SAND_STREAM:
    set_weather(b, s, WEATHER_SAND);
    break;
  case ABILITY_SNOW_WARNING:
    set_weather(b, s, WEATHER_SNOW);
    break;
  case ABILITY_ELECTRIC_SURGE:
  case ABILITY_HADRON_ENGINE:
    set_terrain(b, s, TERRAIN_ELECTRIC);
    break;
  case ABILITY_GRASSY_SURGE:
    set_terrain(b, s, TERRAIN_GRASSY);
    break;
  case ABILITY_MISTY_SURGE:
    set_terrain(b, s, TERRAIN_MISTY);
    break;
  case ABILITY_PSYCHIC_SURGE:
    set_terrain(b, s, TERRAIN_PSYCHIC);
    break;
  case ABILITY_TRACE:
    if (foe->hp && foe->ability != ABILITY_TRACE && foe->ability != ABILITY_IMPOSTER &&
        foe->ability != ABILITY_SHIELDS_DOWN && foe->ability) {
      f->ability = foe->ability;
      say(b, s, L("{A} copie le talent\n{X} !", "{A} traced\nthe ability {X}!"), ability_names[f->ability]);
      entry_ability(b, s);
    }
    break;
  case ABILITY_DOWNLOAD:
    if (foe->hp) {
      uint32_t def = staged(foe->stat[STAT_DEF], vol(b, vs(b, s))->stage[STAGE_DEF]);
      uint32_t spd = staged(foe->stat[STAT_SPD], vol(b, vs(b, s))->stage[STAGE_SPD]);
      change_stage(b, s, def < spd ? STAGE_ATK : STAGE_SPA, 1, false);
    }
    break;
  case ABILITY_INTREPID_SWORD:
    if (!f->once) change_stage(b, s, STAGE_ATK, 1, false);
    f->once = true;
    break;
  case ABILITY_DAUNTLESS_SHIELD:
    if (!f->once) change_stage(b, s, STAGE_DEF, 1, false);
    f->once = true;
    break;
  case ABILITY_PRESSURE:
    say(b, s, L("{A} exerce\nune PRESSION !", "{A} is exerting\nits PRESSURE!"), "");
    break;
  case ABILITY_UNNERVE:
    say(b, vs(b, s), L("{A} est tendu et\nne peut plus manger de baies !", "{A} is too nervous\nto eat Berries!"), "");
    break;
  case ABILITY_MOLD_BREAKER:
  case ABILITY_TERAVOLT:
  case ABILITY_TURBOBLAZE:
    ability_says(b, s, L("{A} utilise\n{X} !", "{A} used\n{X}!"));
    break;
  case ABILITY_AIR_LOCK:
  case ABILITY_CLOUD_NINE:
    say(b, s, L("Les effets de la météo\ndisparaissent.", "The effects of weather\ndisappeared."), "");
    break;
  case ABILITY_DARK_AURA:
  case ABILITY_FAIRY_AURA:
  case ABILITY_SWORD_OF_RUIN:
  case ABILITY_BEADS_OF_RUIN:
  case ABILITY_TABLETS_OF_RUIN:
  case ABILITY_VESSEL_OF_RUIN:
  case ABILITY_MEGA_SOL:
    ability_says(b, s, L("{X} de {A}\nentre en action !", "{A}'s\n{X} kicks in!"));
    break;
  case ABILITY_SUPREME_OVERLORD:
    if (fainted_allies(b, s))
      say(b, s, L("{A} puise dans la force\nde ses alliés tombés !", "{A} gained strength\nfrom its fallen allies!"),
          "");
    break;
  }
  if (item_effect(f) == ITEM_EFFECT_AIR_BALLOON)
    say(b, s, L("{A} flotte grâce\nà son BALLON !", "{A} floats in the air\nwith its AIR BALLOON!"), "");
}

/* Le Pokémon qui quitte le terrain (vivant) : Médic Nature, Régé-Force. */
static void resize_max(Battle *b, int s, bool on) {
  Fighter *f=mon(b,s);
  f->max_turns = on ? 3 : 0;
  if(f->p.species!=SPECIES_SHEDINJA){
  f->max_hp = on ? f->max_hp*2 : f->max_hp/2;
  f->hp = on ? f->hp*2 : (f->hp+1)/2;
  }
  BattleEvent *ev=push(b, EV_SIZE, s, f->max_hp);
  if (ev){memcpy(ev->text,&f->hp,sizeof f->hp);ev->text[2]=!on;}
}

static void stellar_form(Battle *b,int s,bool on){
  Fighter *f=mon(b,s);
  static const SpeciesInfo shell={.base={95,95,110,85,105,110}};
  static const SpeciesInfo star={.base={160,105,110,85,130,110}};
  int factor=(b->raid && s==SIDE_FOE)?4:1;
  int missing=f->max_hp-f->hp;
  for(int k=0;k<NUM_STATS;k++){
    f->stat[k]=trained_stat(&f->p,on?&star:&shell,k);
    if(factor==4 && k)f->stat[k]=f->stat[k]*5/4;
  }
  f->max_hp=f->stat[STAT_HP]*factor;
  if(f->hp)f->hp=missing>=f->max_hp?1:f->max_hp-missing;
  f->ability=on?0:ABILITY_TERA_SHELL;
  BattleEvent *ev=push(b,EV_SIZE,s,f->max_hp);
  if(ev)memcpy(ev->text,&f->hp,sizeof f->hp);
  if(on){
    b->weather=b->weather_turns=b->terrain=b->terrain_turns=0;
    field_types(b);push(b,EV_TERRAIN,s,0);
    say(b,s,L("Téraformation Zéro !","Teraform Zero!"),"");
  }
}

static void leave(Battle *b, int s) {
  if(mon(b,s)->tera || mon(b,s)->max_turns) {
    push(b,EV_REVERT,s,mon(b,s)->tera);
    if(stellar(mon(b,s)))stellar_form(b,s,false);
    mon(b,s)->tera=0;
    if(mon(b,s)->max_turns)resize_max(b,s,false);
  }
  Fighter *out = mon(b, s);
  if (!out->hp) return;
  release_weather(b, s);
  out->item_lost = false;
  out->entered = true;
  for (int q = 0; q < npos(b); q++)
    {
      if(vol(b,q)->love==s+1)vol(b,q)->love=0;
      if (vol(b, q)->source == s) vol(b, q)->pinned = false, vol(b, q)->bind = 0;
    }
  if (out->ability == ABILITY_NATURAL_CURE && out->status) set_status(b, s, STATUS_NONE);
  if (out->ability == ABILITY_REGENERATOR) {
    out->hp = (uint16_t)(out->hp + out->max_hp / 3 > out->max_hp ? out->max_hp : out->hp + out->max_hp / 3);
    push(b, EV_HP, s, out->hp);
  }
  if (out->status == STATUS_TOXIC) out->status_turns = 1;
}

static void form_change(Battle *b, int s);

/* Banc : les deux formes ont les mêmes PV. Les stats sont celles de l'expansion. */
static void battle_form(Fighter *f, bool blade) {
  static const SpeciesInfo sword = {.base = {60, 140, 50, 60, 140, 50}};
  static const SpeciesInfo dolphin = {.base = {100, 70, 72, 100, 53, 62}};
  const SpeciesInfo *form = pokemon_species(&f->p);
  if (f->p.species == SPECIES_AEGISLASH_SHIELD && f->ability == ABILITY_STANCE_CHANGE) {
    if (blade) form = &sword;
  } else if (f->p.species == SPECIES_PALAFIN_HERO && f->ability == ABILITY_ZERO_TO_HERO) {
    if (!f->entered) form = &dolphin;
  } else
    return;
  for (int k = STAT_ATK; k < NUM_STATS; k++)
    f->stat[k] = trained_stat(&f->p, form, k);
}

static void hp_form(Battle *b, int s) {
  Fighter *f = mon(b, s);
  if (!f->hp || vol(b,s)->transformed) return;
  if (f->p.species==SPECIES_MINIOR_METEOR_RED && f->ability==ABILITY_SHIELDS_DOWN) {
    static const SpeciesInfo core={.base={60,100,60,120,100,60}};
    bool exposed=f->hp*2<=f->max_hp;
    const SpeciesInfo *form=exposed ? &core : pokemon_species(&f->p);
    for(int k=STAT_ATK;k<NUM_STATS;k++) f->stat[k]=trained_stat(&f->p,form,k);
    if(vol(b,s)->core!=exposed)
      say(b,s,exposed?L("{A} perd sa coque !","{A} lost its shell!"):
                      L("{A} reforme sa coque !","{A} restored its shell!"),"");
    vol(b,s)->core=exposed;
    return;
  }
  if (f->p.species != SPECIES_WISHIWASHI_SOLO) return;
  static const SpeciesInfo school = {.base = {45, 140, 130, 30, 140, 135}};
  bool grouped = f->ability == ABILITY_SCHOOLING && f->hp * 4 > f->max_hp;
  const SpeciesInfo *form = grouped ? &school : &species_info[f->p.species];
  uint16_t old = f->stat[STAT_ATK];
  for (int k = STAT_ATK; k < NUM_STATS; k++)
    f->stat[k] = trained_stat(&f->p, form, k);
  if (old != f->stat[STAT_ATK])
    say(b, s, grouped ? L("{A} forme un banc !", "{A} formed a school!") : L("{A} se disperse !", "{A} scattered!"),
        "");
}

static void enter(Battle *b, int s, uint8_t index, bool baton, bool first) {
  Side *sd = side_of(b, s);
  if (!first && mon(b, s)->hp) {
    say(b, s,
        POS_SIDE(s) == SIDE_PLAYER ? L("{A}, reviens !", "{A}, come back!")
                                   : L("{X} rappelle\n{A} !", "{X} withdrew\n{A}!"),
        b->foe_name);
    leave(b, s);
  }
  Volatile *v = vol(b, s), keep = *v;
  if(v->transformed) {
    Fighter *out=mon(b,s);
    uint16_t item=out->p.item;
    out->p=v->original;
    out->p.item=item;
    memcpy(out->pp,v->original_pp,sizeof out->pp);
    out->ability=pokemon_ability(&out->p);
    for(int k=STAT_ATK;k<NUM_STATS;k++) out->stat[k]=pokemon_stat(&out->p,k);
  }
  memset(v, 0, sizeof *v);
  if (baton) {
    memcpy(v->stage, keep.stage, sizeof keep.stage);
    v->substitute = keep.substitute, v->confused = keep.confused;
    v->seeded = keep.seeded, v->cursed = keep.cursed;
  }
  sd->active[POS_SLOT(s)] = index;
  v->fresh = true;
  v->joined = !first;
  reset_types(b, s);
  Fighter *f = mon(b, s);
  f->ability = pokemon_ability(&f->p); /* oublie un talent copié (Calque) */
  illusion(b,s);
  say(b, s, POS_SIDE(s) == SIDE_PLAYER ? L("Vas-y ! {A} !", "Go! {A}!") : L("{X} envoie\n{A} !", "{X} sent\nout {A}!"),
      b->foe_name);
  send_out(b,s,index);
  push(b, EV_HP, s, f->hp);
  form_change(b, s);
  if (hazards(b, s)) return;
  battle_form(f, false);
  hp_form(b, s);
  seed(b, s);
  entry_ability(b, s);
  field_types(b);
}

/* Le Pokémon de la position s est-il retenu par le talent d'un adversaire ? */
static bool trapped(const Battle *cb, int s) {
  Battle *b = (Battle *)cb;
  const Fighter *f = mon(b, s);
  const Volatile *me = vol(b, s);
  if (me->type[0] == TYPE_GHOST || me->type[1] == TYPE_GHOST) return false;
  if (me->bind || me->pinned) return true;
  bool ground = grounded(b, s);
  for (int q = 0; q < npos(b); q++) {
    const Fighter *foe = mon(b, q);
    if (!foes(s, q) || !foe->hp) continue;
    if ((foe->ability == ABILITY_SHADOW_TAG && f->ability != ABILITY_SHADOW_TAG) ||
        (foe->ability == ABILITY_ARENA_TRAP && ground) ||
        (foe->ability == ABILITY_MAGNET_PULL && (me->type[0] == TYPE_STEEL || me->type[1] == TYPE_STEEL)))
      return true;
  }
  return false;
}

static int other_alive(Battle *b, int s, int prefer) {
  Side *sd = side_of(b, s);
  if (prefer >= 0 && can_enter(sd, (uint8_t)prefer)) return prefer;
  for (int i = 0; i < sd->count; i++)
    if (can_enter(sd, (uint8_t)i)) return i;
  return -1;
}

/* Hurlement, Draco-Queue : un Pokémon au hasard prend la place de celui du côté d. */
static void force_out(Battle *b, int d) {
  Side *ds = side_of(b, d);
  int n = 0, pick[TEAM_MAX];
  for (int i = 0; i < ds->count; i++)
    if (can_enter(ds, (uint8_t)i)) pick[n++] = i;
  if (!n || !mon(b, d)->hp) return;
  if (ab(b, d) == ABILITY_SUCTION_CUPS) return say(b, d, L("{A} s'accroche\nau sol !", "{A} anchors\nitself!"), "");
  say(b, d, L("{A} est chassé !", "{A} was dragged out!"), "");
  leave(b, d);
  enter(b, d, (uint8_t)pick[rng_below(&b->rng, (uint32_t)n)], false, true);
  vol(b, d)->moved = true;
}

/* ------------------------------------------------------------------------- formes à objet */

int item_form(uint16_t species, uint16_t item) {
  if (!item || item_info[item].effect != ITEM_EFFECT_FORM_ITEM) return -1;
  for (int i = NUM_BASE_SPECIES; i < DUEL_START; i++)
    if (species_info[i].is_form && species_info[i].mega_base == species && species_info[i].stone == item) return i;
  return -1;
}

/* Giratina et l'Orbe Platiné, Zacian et l'Épée Rouillée, Arceus et ses Plaques… : la forme change
 * dès l'entrée sur le terrain, sans compter comme une Méga-Évolution. */
static void form_change(Battle *b, int s) {
  Fighter *f = mon(b, s);
  int form = item_form((uint16_t)f->p.species, f->p.item);
  if (form < 0 || !f->hp) return;
  say(b, s, L("{X} de {A}\nréagit !", "{A}'s\n{X} is reacting!"), item_names[f->p.item]);
  f->p.species = (uint16_t)form;
  for (int k = STAT_ATK; k < NUM_STATS; k++) {
    f->stat[k] = trained_stat(&f->p, &species_info[form], (uint8_t)k);
    if (b->raid && s == SIDE_FOE) f->stat[k] = (uint16_t)(f->stat[k] * 5 / 4);
  }
  f->ability = pokemon_ability(&f->p);
  reset_types(b, s);
  push(b, EV_FORM, s, (uint16_t)form);
  say(b, s, L("{A} change\nde forme !", "{A} changed\nits form!"), "");
}

/* ------------------------------------------------------------------------- Méga-Évolution */

int mega_form(uint16_t species, uint16_t item) {
  if (!item || item_info[item].effect != ITEM_EFFECT_MEGA_STONE) return -1;
  for (int i = NUM_BASE_SPECIES; i < DUEL_START; i++)
    if (species_info[i].mega_base == species && species_info[i].stone == item) return i;
  return -1;
}

int battle_can_mega(const Battle *b, int s) {
  const Side *sd = &b->side[POS_SIDE(s)];
  const Fighter *f = battle_active((Battle *)b, s);
  if (!sd->mega_allowed || sd->mega_used || !f->hp || battle_vol((Battle *)b,s)->transformed) return -1;
  unsigned it = f->p.item;
  if (b->power == POWER_TERA)
    return tera_type(&f->p)>=0?0:-1;
  if (b->power == POWER_MAX){
    return 0;
  }
  if (b->power == POWER_Z){
    for(int k=0;k<4;k++)if(f->pp[k] && z_match(&f->p,it,pokemon_move(&f->p,k)))return 0;
    return -1;
  }
  return mega_form((uint16_t)f->p.species, f->p.item);
}

static void mega_evolve(Battle *b, int s) {
  int form = battle_can_mega(b, s);
  if (form < 0) return;
  Fighter *f = mon(b, s);
  if (b->power == POWER_Z) {
    unsigned slot=b->act[s].index;
    if (slot>=MOVES_MAX || !z_match(&f->p,f->p.item,pokemon_move(&f->p,slot)) || !battle_can_move(b,s,slot) || b->z_user[POS_SIDE(s)]>=0) return;
    b->z_user[POS_SIDE(s)]=s;
    return;
  }
  side_of(b, s)->mega_used = true;
  if (b->power == POWER_TERA) {
    f->tera = 1 + tera_type(&f->p);
    reset_types(b,s);
    say(b,s,L("{A} : Téra {X} !","{A}: Tera {X}!"),stellar(f)?L("Stellaire","Stellar"):type_names[f->tera-1]);
    BattleEvent *event=push(b,EV_POWER,s,POWER_TERA);
    if (event) event->text[0]=f->tera;
    if(stellar(f))stellar_form(b,s,true);
    int mask=mask_type(f->p.species);
    if(mask>=0){
      f->ability=0;
      say(b,s,L("Force Mémorielle !","Embody Aspect!"),"");
      change_stage(b,s,mask==TYPE_FIRE?STAGE_ATK:mask==TYPE_WATER?STAGE_SPD:mask==TYPE_ROCK?STAGE_DEF:STAGE_SPE,1,false);
    }
    return;
  }
  if (b->power == POWER_MAX) {
    resize_max(b,s,true);
    if(f->p.gmax && giant_id(f->p.species))say(b,s,"{A} : Gigamax !","");
    else say(b,s,L("{A} passe en Dynamax !","{A} Dynamaxed!"),"");
    push(b,EV_POWER,s,POWER_MAX);
    if(f->p.item>=ITEM_MAX_DEF && f->p.item<=ITEM_MAX_SPD)
      change_stage(b,s,f->p.item==ITEM_MAX_DEF?STAGE_DEF:f->p.item==ITEM_MAX_SPD?STAGE_SPD:STAGE_SPE,1,false);
    return;
  }
  say(b, s, L("{X} de {A}\nréagit au MÉGA-ANNEAU !", "{A}'s {X} reacts\nto the MEGA RING!"), item_names[f->p.item]);
  f->p.species = (uint16_t)form;
  for (int k = STAT_ATK; k < NUM_STATS; k++)
    f->stat[k] = trained_stat(&f->p, &species_info[form], (uint8_t)k);
  f->ability = (uint16_t)species_info[form].ability0;
  reset_types(b, s);
  push(b, EV_MEGA, s, (uint16_t)form);
  say(b, s, L("{A} méga-évolue !", "{A} Mega Evolved!"), "");
  entry_ability(b, s);
  field_types(b);
}

/* ------------------------------------------------------------------------- attaques de statut */

static bool blocked_by_substitute(Battle *b, int a) {
  if (b->through_sub || !vol(b, vs(b, a))->substitute || mon(b, a)->ability == ABILITY_INFILTRATOR) return false;
  fail(b, a);
  return true;
}

static bool is_powder(uint16_t move) { return powder[move]; }

/* Attaque de statut visant l'adversaire (et que Miroir Magik renvoie). */
static bool targets_foe(uint8_t e) {
  return (e >= EFFECT_BURN && e <= EFFECT_T_SPA_DOWN2) || e == EFFECT_LEECH_SEED || e == EFFECT_TAUNT ||
         e == EFFECT_ROAR;
}
bool battle_ally_target(uint16_t move) { return allow_partner[move] && battle_move_targets_foe(move); }
bool battle_move_targets_foe(uint16_t move) {
  const MoveInfo *m = &move_info[move];
  return !m->spread && (!move_is_status(m) || targets_foe(m->effect));
}

static bool is_hazard(uint8_t e) { return e == EFFECT_SPIKES || e == EFFECT_TOXIC_SPIKES || e == EFFECT_STEALTH_ROCK; }

static const uint8_t ailments[] = {STATUS_BURN, STATUS_PARALYSIS, STATUS_POISON, STATUS_TOXIC, STATUS_SLEEP, STATUS_FREEZE};

/* Pure query for the AI. Use the same immunities as the battle engine. */
bool battle_status_viable(Battle *b,int a,int d,uint16_t move) {
  const MoveInfo *m=&move_info[move];
  int e=m->effect;
  if(!targets_foe(e) && !is_hazard(e)) return true;
  if(ab(b,d)==ABILITY_MAGIC_BOUNCE) return false;
  if(is_hazard(e)) return true;
  if(m->type==TYPE_ELECTRIC && has_type(b,d,TYPE_GROUND))return false;
  if(ab(b,d)==ABILITY_GOOD_AS_GOLD || (m->sound && ab(b,d)==ABILITY_SOUNDPROOF)) return false;
  if(is_powder(move) && (has_type(b,d,TYPE_GRASS) || ab(b,d)==ABILITY_OVERCOAT ||
      item_effect(mon(b,d))==ITEM_EFFECT_SAFETY_GOGGLES)) return false;
  if(mon(b,a)->ability==ABILITY_PRANKSTER && has_type(b,d,TYPE_DARK)) return false;
  return e<EFFECT_BURN || e>EFFECT_FREEZE || status_allowed(b,d,ailments[e-EFFECT_BURN],a);
}

static void status_move(Battle *b, int a, uint16_t move, const MoveInfo *m, uint8_t bp_target, bool bounced) {
  int d = vs(b, a);
  Fighter *A = mon(b, a), *D = mon(b, d);
  Volatile *va = vol(b, a), *vd = vol(b, d);
  Side *as = side_of(b, a), *ds = side_of(b, d);
  uint8_t e = m->effect;

  if(e==EFFECT_FOLLOW_ME || e==EFFECT_RAGE_POWDER){
    if(!b->doubles)return fail(b,a);
    va->redirect=e==EFFECT_RAGE_POWDER?2:1;
    say(b,a,L("{A} attire les coups !","{A} drew attention!"),"");
    return;
  }
  if(e==EFFECT_HELPING_HAND){
    if(!b->doubles || !mon(b,a^2)->hp || vol(b,a^2)->moved)return fail(b,a);
    vol(b,a^2)->helping=true;
    say(b,a^2,L("{A} reçoit de l'aide !","{A} got help!"),"");return;
  }
  if(e==EFFECT_WIDE_GUARD || e==EFFECT_QUICK_GUARD){
    if(e==EFFECT_WIDE_GUARD)as->wide=true;else as->quick=true;
    say(b,a,L("{A} protège son camp !","{A} guards its team!"),"");return;
  }
  if(ds->wide && m->spread && a!=d)return fail(b,a);
  if (targets_foe(e) || is_hazard(e)) {
    if (!bounced && ab(b, d) == ABILITY_MAGIC_BOUNCE && D->hp) {
      say(b, d, L("MIROIR MAGIK de {A}\nrenvoie l'attaque !", "{A}'s MAGIC BOUNCE\nbounced the move back!"), "");
      /* A reflection must not overwrite the reflector's previous action. */
      bool previous=vd->last_failed;
      status_move(b, d, move, m, bp_target, true);
      vd->last_failed=previous;
      return;
    }
  }
  if (targets_foe(e)) {
    if (!D->hp) return fail(b, a);
    if (vd->protecting && vd->last_move != MOVE_KINGS_SHIELD)
      return say(b, d, L("{A} se protège !", "{A} protected itself!"), "");
    if (foes(a, d) && A->ability == ABILITY_PRANKSTER && has_type(b, d, TYPE_DARK) && !bounced)
      return va->last_failed=true, say(b, a, L("Ça n'affecte pas\n{B}…", "It doesn't affect\n{B}…"), "");
    if (ab(b, d) == ABILITY_GOOD_AS_GOLD)
      return va->last_failed=true, say(b, d, L("CORPS EN OR protège\n{A} !", "GOOD AS GOLD\nprotects {A}!"), "");
    if (m->sound && ab(b, d) == ABILITY_SOUNDPROOF)
      return va->last_failed=true, say(b, d, L("{A} n'est pas affecté\npar le son !", "{A} is unaffected\nby sound!"), "");
    if (is_powder(move) &&
        (has_type(b, d, TYPE_GRASS) || ab(b, d) == ABILITY_OVERCOAT || item_effect(D) == ITEM_EFFECT_SAFETY_GOGGLES))
      return va->last_failed=true, say(b, a, L("Ça n'affecte pas\n{B}…", "It doesn't affect\n{B}…"), "");
    if (!accurate(b, a, m, move)) return va->last_failed=true, say(b, d, L("{A} évite l'attaque !", "{A} avoided the attack!"), "");
    if (m->type == TYPE_ELECTRIC && !type_mult(TYPE_ELECTRIC, vd->type[0], vd->type[1]))
      return va->last_failed=true, say(b, a, L("Ça n'affecte pas\n{B}…", "It doesn't affect\n{B}…"), "");
  }
  int stage, delta;
  if (target_drop(e, &stage, &delta)) {
    if (!blocked_by_substitute(b, a) && change_stage(b,d,stage,delta,true)) b->connected=true;
    return;
  }
  const Boost *bo = boost_of(e);
  if (bo) {
    int scale = move == MOVE_GROWTH && weather(b) == WEATHER_SUN ? 2 : 1;
    int8_t old[NUM_STAGES];memcpy(old,va->stage,sizeof old);
    apply_boost(b, a, bo, scale);
    if (move == MOVE_VICTORY_DANCE) change_stage(b, a, STAGE_SPE, 1, false);
    if(memcmp(old,va->stage,sizeof old))b->connected=true;
    else va->last_failed=true;
    return;
  }
  switch (e) {
  case EFFECT_BURN:
  case EFFECT_PARALYZE:
  case EFFECT_POISON:
  case EFFECT_BADLY_POISON:
  case EFFECT_SLEEP:
  case EFFECT_FREEZE: {

    if (blocked_by_substitute(b, a)) return;
    if (!give_status(b, d, ailments[e - EFFECT_BURN], a)) fail(b, a);
    return;
  }
  case EFFECT_CONFUSE:
    if (blocked_by_substitute(b, a)) return;
    if (!confuse(b,d))fail(b,a);else b->connected=true;
    return;
  case EFFECT_BELLY_DRUM:
    if (A->hp <= A->max_hp / 2 || va->stage[STAGE_ATK] == 6) return fail(b, a);
    hurt(b, a, A->max_hp / 2);
    va->stage[STAGE_ATK] = 6;
    return say(
        b, a, L("{A} sacrifie des PV\net monte son ATTAQUE à fond !", "{A} cut its own HP\nand maximized ATTACK!"), "");
  case EFFECT_CURSE:
    if (has_type(b, a, TYPE_GHOST)) {
      if (vd->cursed || !D->hp) return fail(b, a);
      hurt(b, a, A->max_hp / 2);
      vd->cursed = true;
      say(b, a, L("{A} maudit {B} !", "{A} laid a curse\non {B}!"), "");
      fainted(b, a);
    } else {
      change_stage(b, a, STAGE_ATK, 1, false), change_stage(b, a, STAGE_DEF, 1, false);
      change_stage(b, a, STAGE_SPE, -1, false);
    }
    return;
  case EFFECT_HEAL_HALF:
  case EFFECT_HEAL_WEATHER: {
    if (A->hp == A->max_hp) return va->last_failed=true, say(b, a, L("Les PV de {A}\nsont au maximum !", "{A}'s HP\nis full!"), "");
    uint8_t w = weather_for(b, a);
    /* Expansion Gen 9, GetMaxHpWithRounding. Only these healing moves round up. */
    unsigned base = (unsigned)A->max_hp + 1;
    uint16_t amount = base / 2;
    if (move == MOVE_SHORE_UP && w == WEATHER_SAND)
      amount = base * 2 / 3;
    else if (e == EFFECT_HEAL_WEATHER && w != WEATHER_NONE)
      amount = w == WEATHER_SUN ? base * 2 / 3 : base / 4;
    heal(b, a, amount);
    return say(b, a, L("{A} récupère des PV !", "{A} regained health!"), "");
  }
  case EFFECT_REST:
    if (hears_uproar(b, a) || A->status == STATUS_SLEEP || partner(b, a, ABILITY_SWEET_VEIL) || A->ability == ABILITY_SWEET_VEIL ||
        (grounded(b, a) && (b->terrain == TERRAIN_ELECTRIC || b->terrain == TERRAIN_MISTY)) || A->hp == A->max_hp ||
        A->ability == ABILITY_INSOMNIA || A->ability == ABILITY_VITAL_SPIRIT || A->ability == ABILITY_PURIFYING_SALT)
      return fail(b, a);
    set_status(b, a, STATUS_SLEEP);
    A->status_turns = 3; /* décompté avant d'agir : 2 tours endormi */
    heal(b, a, A->max_hp);
    cure_with_lum(b, a);
    return say(b, a, L("{A} s'endort et\nrécupère tous ses PV !", "{A} slept and\nbecame healthy!"), "");
  case EFFECT_PROTECT:
    /* échoue si l'adversaire a déjà agi, et de plus en plus souvent d'affilée */
    {
      unsigned odds = 1;
      for (int i = 0; i < va->protect_chain && i < 6; i++)
        odds *= 3;
      bool pending = false;
      for (int q = 0; q < npos(b); q++)
        if (q != a && mon(b, q)->hp && !vol(b, q)->moved) pending = true;
      if (rng_below(&b->rng, odds) || !pending) {
        va->protect_chain = 0;
        return fail(b, a);
      }
    }
    va->protect_chain++, va->protecting = true;
    return say(b, a, L("{A} se protège !", "{A} protected itself!"), "");
  case EFFECT_SUBSTITUTE:
    if (va->substitute) return va->last_failed=true, say(b, a, L("{A} a déjà\nun clone !", "{A} already\nhas a substitute!"), "");
    if (A->hp <= A->max_hp / 4)
      return va->last_failed=true, say(b, a, L("Trop faible pour\ncréer un clone !", "Too weak to make\na substitute!"), "");
    hurt(b, a, frac(A, 4));
    va->substitute = frac(A, 4);
    return say(b, a, L("{A} crée un clone !", "{A} made a substitute!"), "");
  case EFFECT_LEECH_SEED:
    if (has_type(b, d, TYPE_GRASS)) return say(b, a, L("Ça n'affecte pas\n{B}…", "It doesn't affect\n{B}…"), "");
    if (vd->seeded || blocked_by_substitute(b, a)) return vd->seeded ? fail(b, a) : (void)0;
    vd->seeded = true;
    return say(b, d, L("{A} est infecté !", "{A} was seeded!"), "");
  case EFFECT_REFLECT:
    if (as->reflect) return fail(b, a);
    as->reflect = item_effect(A) == ITEM_EFFECT_LIGHT_CLAY ? 8 : 5;
    return say(b, a,
               a == SIDE_PLAYER
                   ? L("PROTECTION renforce\nvotre équipe !", "REFLECT raised\nyour team's DEFENSE!")
                   : L("PROTECTION renforce\nl'équipe ennemie !", "REFLECT raised the\nfoe team's DEFENSE!"),
               "");
  case EFFECT_LIGHT_SCREEN:
    if (as->light_screen) return fail(b, a);
    as->light_screen = item_effect(A) == ITEM_EFFECT_LIGHT_CLAY ? 8 : 5;
    return say(b, a,
               a == SIDE_PLAYER
                   ? L("MUR LUMIÈRE renforce\nvotre équipe !", "LIGHT SCREEN raised\nyour team's SP. DEF!")
                   : L("MUR LUMIÈRE renforce\nl'équipe ennemie !", "LIGHT SCREEN raised the\nfoe team's SP. DEF!"),
               "");
  case EFFECT_SPIKES:
    if (ds->spikes == 3) return fail(b, a);
    ds->spikes++;
    return say(b, a,
               d == SIDE_FOE
                   ? L("Des PICOTS entourent\nl'équipe ennemie !", "SPIKES were scattered\naround the foe team!")
                   : L("Des PICOTS entourent\nvotre équipe !", "SPIKES were scattered\naround your team!"),
               "");
  case EFFECT_TOXIC_SPIKES:
    if (ds->toxic_spikes == 2) return fail(b, a);
    ds->toxic_spikes++;
    return say(
        b, a,
        d == SIDE_FOE
            ? L("Des PICS TOXIK entourent\nl'équipe ennemie !", "TOXIC SPIKES were scattered\naround the foe team!")
            : L("Des PICS TOXIK entourent\nvotre équipe !", "TOXIC SPIKES were scattered\naround your team!"),
        "");
  case EFFECT_STEALTH_ROCK:
    if (ds->stealth_rock) return fail(b, a);
    ds->stealth_rock = true;
    return say(
        b, a,
        d == SIDE_FOE
            ? L("Des pierres flottent autour\nde l'équipe ennemie !", "Pointed stones float\naround the foe team!")
            : L("Des pierres flottent autour\nde votre équipe !", "Pointed stones float\naround your team!"),
        "");
  case EFFECT_RAIN:
  case EFFECT_SUN:
  case EFFECT_SAND:
  case EFFECT_HAIL:
    if (!set_weather(b, a, (uint8_t)(WEATHER_RAIN + (e - EFFECT_RAIN)))) fail(b, a);
    return;
  case EFFECT_BATON_PASS: {
    int next = other_alive(b, a, bp_target);
    if (next < 0) return fail(b, a);
    enter(b, a, (uint8_t)next, true, false);
    vol(b, a)->moved = true;
    return;
  }
  case EFFECT_ROAR:
    if (D->max_turns || other_alive(b, d, -1) < 0) return fail(b, a);
    return force_out(b, d);
  case EFFECT_HAZE:
    memset(va->stage, 0, sizeof va->stage), memset(vd->stage, 0, sizeof vd->stage);
    return say(b, a, L("Les changements de stats\nsont annulés !", "All stat changes\nwere eliminated!"), "");
  case EFFECT_HEAL_BELL:
    for (int i = 0; i < as->count; i++)
      as->team[i].status = STATUS_NONE;
    push(b, EV_STATUS, a, STATUS_NONE);
    return say(b, a, L("Un carillon apaisant\nretentit !", "A bell chimed!"), "");
  case EFFECT_TAUNT:
    if (vd->taunt || ab(b, d) == ABILITY_OBLIVIOUS) return fail(b, a);
    vd->taunt = vd->moved ? 4 : 3;
    say(b, d, L("{A} tombe dans\nle piège de PROVOC !", "{A} fell for\nthe TAUNT!"), "");
    if (item_effect(D) == ITEM_EFFECT_MENTAL_HERB) {
      say(b, d, L("{X} de {A}\nla guérit de la PROVOC !", "{A}'s\n{X} cured its TAUNT!"), item_names[D->p.item]);
      lose_item(b, d);
      vd->taunt = 0;
    }
    return;
  case EFFECT_ELECTRIC_TERRAIN:
  case EFFECT_GRASSY_TERRAIN:
  case EFFECT_MISTY_TERRAIN:
  case EFFECT_PSYCHIC_TERRAIN:
    if (!set_terrain(b, a, (uint8_t)(TERRAIN_ELECTRIC + (e - EFFECT_ELECTRIC_TERRAIN)))) fail(b, a);
    return;
  case EFFECT_TRICK_ROOM:
    if (b->trick_room) {
      b->trick_room = 0;
      return say(b, a,
                 L("Les dimensions tordues\nredeviennent normales !", "The twisted dimensions\nreturned to normal!"),
                 "");
    }
    b->trick_room = 5;
    return say(b, a, L("{A} tord\nles dimensions !", "{A} twisted\nthe dimensions!"), "");
  case EFFECT_TAILWIND:
    if (as->tailwind) return fail(b, a);
    as->tailwind = 4;
    for (int q = POS_SIDE(a); q < npos(b); q += 2)
      if (mon(b, q)->ability == ABILITY_WIND_RIDER) change_stage(b, q, STAGE_ATK, 1, false);
    return say(
        b, a,
        a == SIDE_PLAYER
            ? L("Un VENT ARRIÈRE souffle\nderrière votre équipe !", "A TAILWIND blew from\nbehind your team!")
            : L("Un VENT ARRIÈRE souffle\nderrière l'équipe ennemie !", "A TAILWIND blew from\nbehind the foe team!"),
        "");
  }
  fail(b, a);
}

/* ------------------------------------------------------------------------- attaques offensives */

/* Talents et objets du défenseur touché par une attaque de contact. */
static const uint8_t fixed_ability[NUM_ABILITYS]={[ABILITY_PROTOSYNTHESIS]=1,[ABILITY_QUARK_DRIVE]=1,[ABILITY_ILLUSION]=1,[ABILITY_ZEN_MODE]=1,[ABILITY_STANCE_CHANGE]=1,[ABILITY_DISGUISE]=1,[ABILITY_NEUTRALIZING_GAS]=1,[ABILITY_MULTITYPE]=1,[ABILITY_RKS_SYSTEM]=1,[ABILITY_COMATOSE]=1,[ABILITY_ICE_FACE]=1,[ABILITY_POISON_PUPPETEER]=1,[ABILITY_HUNGER_SWITCH]=1,[ABILITY_ZERO_TO_HERO]=1,[ABILITY_SHIELDS_DOWN]=1,[ABILITY_WONDER_GUARD]=1,[ABILITY_SCHOOLING]=1,[ABILITY_COMMANDER]=1,[ABILITY_TERA_SHIFT]=1,[ABILITY_TERA_SHELL]=1};
static void contact_effects(Battle *b, int a) {
  int d = vs(b, a);
  Fighter *A = mon(b, a), *D = mon(b, d);
  uint16_t x = D->ability;
  if (!A->hp) return;
  if (vol(b, d)->heating_beak) give_status(b, a, STATUS_BURN, d);
  if(x==ABILITY_WANDERING_SPIRIT && A->ability!=x && !fixed_ability[A->ability] && !fixed_ability[x]){
    D->ability=A->ability;A->ability=x;
    say(b,d,L("{A} échange les talents !","{A} swapped abilities!"),"");
    if(D->hp)entry_ability(b,d);
  }
  if ((x == ABILITY_ROUGH_SKIN || x == ABILITY_IRON_BARBS) && !magic_guard(b, a)) {
    say(b, a, L("{A} est blessé par\n{X} !", "{A} was hurt by\n{X}!"), ability_names[x]);
    hurt(b, a, frac(A, 8));
    if (fainted(b, a)) return;
  }
  if (item_effect(D) == ITEM_EFFECT_ROCKY_HELMET && !magic_guard(b, a)) {
    say(b, a, L("{A} est blessé par\nle CASQUE BRUT !", "{A} was hurt by\nthe ROCKY HELMET!"), "");
    hurt(b, a, frac(A, 6));
    if (fainted(b, a)) return;
  }
  if (x == ABILITY_GOOEY || x == ABILITY_TANGLING_HAIR) change_stage(b, a, STAGE_SPE, -1, true);
  if (x == ABILITY_MUMMY && A->ability != ABILITY_STANCE_CHANGE && A->ability != ABILITY_DISGUISE &&
      A->ability != ABILITY_ZERO_TO_HERO && A->ability != ABILITY_MULTITYPE && A->ability != ABILITY_RKS_SYSTEM)
    A->ability = ABILITY_MUMMY;
  if (x == ABILITY_LINGERING_AROMA && A->ability != ABILITY_LINGERING_AROMA) {
    A->ability = ABILITY_LINGERING_AROMA;
    say(b, a, L("L'ODEUR TENACE s'imprègne\nsur {A} !", "A lingering aroma\nclings to {A}!"), "");
  }
  if (x == ABILITY_AFTERMATH && !D->hp && !magic_guard(b, a)) {
    say(b, a, L("{A} est pris dans\nle BOOM FINAL !", "{A} was caught\nin the AFTERMATH!"), "");
    hurt(b, a, frac(A, 4));
    if (fainted(b, a)) return;
  }
  if (A->ability == ABILITY_POISON_TOUCH && ab(b, d) != ABILITY_SHIELD_DUST &&
      item_effect(D) != ITEM_EFFECT_COVERT_CLOAK && D->hp && rng_percent(&b->rng, 30))
    give_status(b, d, STATUS_POISON, a);
  if (!rng_percent(&b->rng, 30)) return;
  if (x == ABILITY_STATIC)
    give_status(b, a, STATUS_PARALYSIS, d);
  else if (x == ABILITY_FLAME_BODY)
    give_status(b, a, STATUS_BURN, d);
  else if (x == ABILITY_POISON_POINT)
    give_status(b, a, STATUS_POISON, d);
  else if (x == ABILITY_EFFECT_SPORE && !has_type(b, a, TYPE_GRASS) && A->ability != ABILITY_OVERCOAT) {
    static const uint8_t st[3] = {STATUS_POISON, STATUS_PARALYSIS, STATUS_SLEEP};
    give_status(b, a, st[rng_below(&b->rng, 3)], d);
  }
}

/* Talents et objets du défenseur touché (sans clone), encore en vie ou non. */
static void hit_effects(Battle *b, int a, uint8_t type, const MoveInfo *m, bool crit, uint8_t eff) {
  int d = vs(b, a);
  Fighter *D = mon(b, d);
  uint16_t x = D->ability;
  if (item_effect(D) == ITEM_EFFECT_AIR_BALLOON) {
    say(b, d, L("Le BALLON de {A}\néclate !", "{A}'s AIR BALLOON\npopped!"), "");
    lose_item(b, d);
  }
  if (x == ABILITY_TOXIC_DEBRIS && !special_move(b, a, m) && side_of(b, a)->toxic_spikes < 2) {
    side_of(b, a)->toxic_spikes++;
    say(b, a, L("Des PICS TOXIK se répandent\nautour de {A} !", "TOXIC SPIKES were scattered\naround {A}!"), "");
  }
  if (x == ABILITY_COTTON_DOWN && mon(b, a)->hp) change_stage(b, a, STAGE_SPE, -1, true);
  if (x == ABILITY_SAND_SPIT) set_weather(b, d, WEATHER_SAND);
  if (x == ABILITY_RATTLED && (type == TYPE_GHOST || type == TYPE_DARK || type == TYPE_BUG))
    change_stage(b, d, STAGE_SPE, 1, false);
  if (x == ABILITY_SEED_SOWER) set_terrain(b, d, TERRAIN_GRASSY);
  if (!D->hp) return;
  if (x == ABILITY_COLOR_CHANGE && type != TYPE_MYSTERY && !has_type(b, d, type)) {
    vol(b, d)->type[0] = vol(b, d)->type[1] = type;
    say(b, d, L("{A} devient\nde type {X} !", "{A} transformed\ninto the {X} type!"), type_names[type]);
  }
  if (!foe_has(b, d, ABILITY_UNNERVE) && item_effect(D) == ITEM_EFFECT_KEE_BERRY &&
      item_info[D->p.item].type == special_move(b, a, m)) {
    say(b, d, L("{A} mange sa\n{X} !", "{A} ate its\n{X}!"), item_names[D->p.item]);
    mon(b,d)->berry=mon(b,d)->p.item; lose_item(b, d);
    change_stage(b, d, special_move(b, a, m) ? STAGE_SPD : STAGE_DEF, 1, false);
  }
  if (crit && x == ABILITY_ANGER_POINT) {
    vol(b, d)->stage[STAGE_ATK] = 6;
    say(b, d, L("COLÈRE de {A}\nmonte son ATTAQUE à fond !", "{A}'s ANGER POINT\nmaxed its ATTACK!"), "");
  }
  if (x == ABILITY_WEAK_ARMOR && !special_move(b, a, m))
    change_stage(b, d, STAGE_DEF, -1, false), change_stage(b, d, STAGE_SPE, 2, false);
  if (x == ABILITY_JUSTIFIED && type == TYPE_DARK) change_stage(b, d, STAGE_ATK, 1, false);
  if (x == ABILITY_THERMAL_EXCHANGE && type == TYPE_FIRE) change_stage(b, d, STAGE_ATK, 1, false);
  if (x == ABILITY_STAMINA) change_stage(b, d, STAGE_DEF, 1, false);
  if (x == ABILITY_WATER_COMPACTION && type == TYPE_WATER) change_stage(b, d, STAGE_DEF, 2, false);
  if (x == ABILITY_STEAM_ENGINE && (type == TYPE_WATER || type == TYPE_FIRE)) change_stage(b, d, STAGE_SPE, 6, false);
  if (x == ABILITY_SPICY_SPRAY) give_status(b, a, STATUS_BURN, d);
  if (vol(b, d)->berserk && x == ABILITY_BERSERK) {
    vol(b, d)->berserk = false;
    change_stage(b, d, STAGE_SPA, 1, false);
  }
  if (vol(b, d)->berserk && x == ABILITY_ANGER_SHELL) {
    static const Boost shell = {0, {1, -1, 1, 1, -1}};
    vol(b, d)->berserk = false;
    ability_says(b, d, L("{X} de {A}\ns'active !", "{A}'s\n{X} activated!"));
    apply_boost(b, d, &shell, 1);
  }
  if (eff > 16 && item_effect(D) == ITEM_EFFECT_WEAKNESS_POLICY) {
    say(b, d, L("{X} de {A}\ns'active !", "{A}'s\n{X} activated!"), item_names[D->p.item]);
    lose_item(b, d);
    change_stage(b, d, STAGE_ATK, 2, false), change_stage(b, d, STAGE_SPA, 2, false);
  }
  if (D->status == STATUS_FREEZE && (type == TYPE_FIRE || m == &move_info[MOVE_SCALD])) {
    set_status(b, d, STATUS_NONE);
    say(b, d, L("{A} dégèle !", "{A} thawed out!"), "");
  }
}

/* Effet secondaire d'une attaque offensive qui a touché (hit_target : pas arrêtée par un clone). */
static void secondary(Battle *b, int a, const MoveInfo *m, bool hit_target) {
  int d = vs(b, a);
  uint8_t e = m->effect;
  const Boost *bo = boost_of(e);
  if (bo && bo->d[0] + bo->d[1] + bo->d[2] + bo->d[3] + bo->d[4] < 0) { /* baisses du lanceur : toujours */
    apply_boost(b, a, bo, 1);
    return;
  }
  if (sheer(b, a, m)) return;
  uint32_t chance = m->effect_chance ? m->effect_chance : 100;
  bool serene=mon(b,a)->ability==ABILITY_SERENE_GRACE;
  if(serene)chance*=2;
  if(side_of(b,a)->rainbow && (!serene || e!=EFFECT_FLINCH))chance*=2;
  bool lucky = rng_percent(&b->rng, chance);
  if (bo) {
    if (lucky) apply_boost(b, a, bo, 1);
    return;
  }
  if (!hit_target || !mon(b, d)->hp || !lucky) return;
  if (ab(b, d) == ABILITY_SHIELD_DUST || item_effect(mon(b, d)) == ITEM_EFFECT_COVERT_CLOAK) return;
  int stage, delta;
  if (target_drop(e, &stage, &delta)) {
    change_stage(b, d, stage, delta, true);
    return;
  }
  switch (e) {
  case EFFECT_BURN:
    give_status(b, d, STATUS_BURN, a);
    break;
  case EFFECT_PARALYZE:
    give_status(b, d, STATUS_PARALYSIS, a);
    break;
  case EFFECT_POISON:
    give_status(b, d, STATUS_POISON, a);
    break;
  case EFFECT_BADLY_POISON:
    give_status(b, d, STATUS_TOXIC, a);
    break;
  case EFFECT_SLEEP:
    give_status(b, d, STATUS_SLEEP, a);
    break;
  case EFFECT_FREEZE:
    give_status(b, d, STATUS_FREEZE, a);
    break;
  case EFFECT_TRI: {
    static const uint8_t st[3] = {STATUS_BURN, STATUS_PARALYSIS, STATUS_FREEZE};
    give_status(b, d, st[rng_below(&b->rng, 3)], a);
    break;
  }
  case EFFECT_CONFUSE:
    confuse(b, d);
    break;
  case EFFECT_FLINCH:
  case EFFECT_FAKE_OUT:
    if (!vol(b, d)->moved && ab(b, d) != ABILITY_INNER_FOCUS) vol(b, d)->flinch = true;
    break;
  }
}

/* Retirer la baie avant que la perte de PV ne la déclenche chez la cible. */
static void take_berry(Battle *b, int a, int d, uint16_t move) {
  Fighter *A = mon(b, a), *D = mon(b, d);
  unsigned effect = item_effect(D);
  if (effect != ITEM_EFFECT_LUM_BERRY && effect != ITEM_EFFECT_SITRUS_BERRY &&
      effect != ITEM_EFFECT_JABOCA_BERRY && effect != ITEM_EFFECT_KEE_BERRY &&
      effect != ITEM_EFFECT_PINCH_BERRY && effect != ITEM_EFFECT_RESIST_BERRY) return;
  if (ab(b, d) == ABILITY_STICKY_HOLD) return;
  unsigned item = D->p.item;
  lose_item(b, d);
  if (move == MOVE_INCINERATE) return;
  say(b, a, L("{A} mange la\nbaie adverse !", "{A} ate the\nfoe's berry!"), "");
  int boost = A->ability == ABILITY_RIPEN ? 2 : 1;
  if (effect == ITEM_EFFECT_SITRUS_BERRY) heal(b, a, frac(A, 4) * boost);
  if (effect == ITEM_EFFECT_LUM_BERRY) {
    if (A->status) set_status(b, a, STATUS_NONE);
    vol(b, a)->confused = 0;
  }
  if (effect == ITEM_EFFECT_PINCH_BERRY)
    change_stage(b, a, item_info[item].type - 1, boost, false);
  if (effect == ITEM_EFFECT_KEE_BERRY)
    change_stage(b, a, item_info[item].type ? STAGE_SPD : STAGE_DEF, boost, false);
  if (A->ability == ABILITY_CHEEK_POUCH) heal(b, a, frac(A, 3));
}

/* Une frappe sur le Pokémon d'en face (ou son clone) ; renvoie les PV qu'il a vraiment perdus. */
static uint16_t strike(Battle *b, int a, uint16_t dmg, bool *hit_target, uint16_t move) {
  int d = vs(b, a);
  Volatile *vd = vol(b, d);
  Fighter *D = mon(b, d);
  if (!b->through_sub && vd->substitute && mon(b, a)->ability != ABILITY_INFILTRATOR) {
    *hit_target = false;
    uint16_t lost = dmg < vd->substitute ? dmg : vd->substitute;
    if (dmg >= vd->substitute) {
      vd->substitute = 0;
      say(b, d, L("Le clone de {A}\ndisparaît !", "{A}'s substitute\nfaded!"), "");
    } else {
      vd->substitute = (uint16_t)(vd->substitute - dmg);
      say(b, d, L("Le clone encaisse\nles dégâts !", "The substitute took\nthe damage!"), "");
    }
    return lost;
  }
  *hit_target = true;
  if (dmg && (move == MOVE_INCINERATE || move == MOVE_PLUCK || move == MOVE_BUG_BITE) &&
      !(D->hp == 1 && D->max_hp == 1 && ab(b, d) == ABILITY_STURDY))
    take_berry(b, a, d, move);
  if (dmg >= D->hp) {
    uint8_t ie = item_effect(D);
    bool full = D->hp == D->max_hp;
    if (full && ab(b, d) == ABILITY_STURDY) {
      dmg = (uint16_t)(D->hp - 1);
      hurt(b, d, dmg);
      say(b, d, L("{A} tient bon\ngrâce à FERMETÉ !", "{A} endured the hit\nthanks to STURDY!"), "");
      return dmg;
    }
    if ((ie == ITEM_EFFECT_FOCUS_SASH && full) || (ie == ITEM_EFFECT_FOCUS_BAND && rng_percent(&b->rng, 10))) {
      dmg = (uint16_t)(D->hp - 1);
      hurt(b, d, dmg);
      say(b, d, L("{A} tient bon grâce\nà {X} !", "{A} hung on\nusing its {X}!"), item_names[D->p.item]);
      if (ie == ITEM_EFFECT_FOCUS_SASH) lose_item(b, d);
      return dmg;
    }
  }
  return hurt(b, d, dmg);
}

/* L'attaque s'écrase (Pied Voltige) : le lanceur perd la moitié de ses PV. */
static void crash(Battle *b, int a, const MoveInfo *m) {
  if (m->effect != EFFECT_CRASH || magic_guard(b, a)) return;
  say(b, a, L("{A} s'écrase au sol !", "{A} kept going\nand crashed!"), "");
  hurt(b, a, frac(mon(b, a), 2));
  fainted(b, a);
}

/* Talent qui absorbe l'attaque ; vrai si elle est absorbée. */
static bool absorb(Battle *b, int a, uint8_t type) {
  int d = vs(b, a);
  Fighter *D = mon(b, d);
  uint16_t x = ab(b, d);
  if (!absorbs_type(x, type)) return false;
  if (type == TYPE_ELECTRIC && (x == ABILITY_VOLT_ABSORB || x == ABILITY_LIGHTNING_ROD || x == ABILITY_MOTOR_DRIVE)) {
    say(b, d, L("{X} de {A}\nabsorbe l'attaque !", "{A}'s\n{X} absorbed the attack!"), ability_names[x]);
    if (x == ABILITY_VOLT_ABSORB)
      heal(b, d, frac(D, 4));
    else
      change_stage(b, d, x == ABILITY_LIGHTNING_ROD ? STAGE_SPA : STAGE_SPE, 1, false);
    return true;
  }
  if ((type == TYPE_WATER && x == ABILITY_STORM_DRAIN)) {
    say(b, d, L("{X} de {A}\nabsorbe l'attaque !", "{A}'s\n{X} absorbed the attack!"), ability_names[x]);
    change_stage(b, d, STAGE_SPA, 1, false);
    return true;
  }
  if ((type == TYPE_WATER && x == ABILITY_DRY_SKIN) || (type == TYPE_GROUND && x == ABILITY_EARTH_EATER)) {
    say(b, d, L("{X} de {A}\nabsorbe l'attaque !", "{A}'s\n{X} absorbed the attack!"), ability_names[x]);
    heal(b, d, frac(D, 4));
    return true;
  }
  if (type == TYPE_WATER && x == ABILITY_WATER_ABSORB) {
    say(b, d, L("{X} de {A}\nabsorbe l'attaque !", "{A}'s\n{X} absorbed the attack!"), ability_names[x]);
    heal(b, d, frac(D, 4));
    return true;
  }
  if (type == TYPE_GRASS && x == ABILITY_SAP_SIPPER) {
    say(b, d, L("{X} de {A}\nabsorbe l'attaque !", "{A}'s\n{X} absorbed the attack!"), ability_names[x]);
    change_stage(b, d, STAGE_ATK, 1, false);
    return true;
  }
  if (type == TYPE_FIRE && x == ABILITY_WELL_BAKED_BODY) {
    say(b, d, L("{X} de {A}\nabsorbe l'attaque !", "{A}'s\n{X} absorbed the attack!"), ability_names[x]);
    change_stage(b, d, STAGE_DEF, 2, false);
    return true;
  }
  if (type == TYPE_FIRE && x == ABILITY_FLASH_FIRE) {
    vol(b, d)->flash_fire = true;
    say(b, d, L("TORCHE renforce les\nattaques Feu de {A} !", "FLASH FIRE powered up\n{A}'s Fire moves!"), "");
    return true;
  }
  return false;
}

static bool unreachable(Battle *b,int a,int d,unsigned move){
  Fighter *A=mon(b,a), *D=mon(b,d);
  Volatile *vd=vol(b,d);
  if (vd->charging && A->ability != ABILITY_NO_GUARD && D->ability != ABILITY_NO_GUARD) {
    unsigned charging = pokemon_move(&D->p, vd->charging - 1);
    if ((charging == MOVE_DIG && move != MOVE_EARTHQUAKE && move != MOVE_MAGNITUDE) ||
        (charging == MOVE_DIVE && move != MOVE_SURF && move != MOVE_WHIRLPOOL) || charging == MOVE_PHANTOM_FORCE ||
        charging == MOVE_SHADOW_FORCE ||
        ((charging == MOVE_FLY || charging == MOVE_BOUNCE) && move != MOVE_THUNDER && move != MOVE_HURRICANE &&
         move != MOVE_SMACK_DOWN && move != MOVE_THOUSAND_ARROWS && move != MOVE_SKY_UPPERCUT))
      return true;
  }
  return false;
}

/* Probe each target once, before committing either dart. */
static bool dart_target(Battle *b,int a,int d,int type,const MoveInfo *m){
  b->target=d;
  return mon(b,d)->hp && !vol(b,d)->protecting && !unreachable(b,a,d,MOVE_DRAGON_DARTS) &&
         !absorbs_type(ab(b,d),type) && effectiveness(b,a,type,m)>(ab(b,d)==ABILITY_WONDER_GUARD?16:0);
}

static void attack(Battle *b, int a, uint16_t move, const MoveInfo *m, uint8_t pivot_target) {
  int d = vs(b, a);
  Fighter *A = mon(b, a), *D = mon(b, d);
  Volatile *va = vol(b, a), *vd = vol(b, d);
  uint8_t e = m->effect;
  bool boosted;
  uint8_t type = move_type(b, a, m, &boosted);

  if (!D->hp) return fail(b, a);
  if (!b->weather_turns &&
      ((weather(b) == WEATHER_SUN && type == TYPE_WATER) || (weather(b) == WEATHER_RAIN && type == TYPE_FIRE)))
    return fail(b, a);
  if (e == EFFECT_EXPLODE && (ab(b, d) == ABILITY_DAMP || A->ability == ABILITY_DAMP))
    return say(b, a, L("MOITEUR empêche\nl'explosion !", "DAMP prevents\nthe explosion!"), "");
  if (unreachable(b,a,d,move)) return fail(b,a);
  if (e == EFFECT_FAKE_OUT && !va->fresh) return fail(b, a);
  if (e == EFFECT_SUCKER_PUNCH) {
    const Action *t = &b->act[d];
    uint16_t tm = t->kind == ACT_MOVE && t->index < MOVES_MAX ? pokemon_move(&D->p, t->index) : 0;
    if (vd->moved || t->kind != ACT_MOVE || !tm || move_is_status(&move_info[tm])) return fail(b, a);
  }
  bool pierce = (A->ability == ABILITY_UNSEEN_FIST || A->ability == ABILITY_PIERCING_DRILL) && is_contact(b, a, m);
  if (!D->max_turns && (move == MOVE_PHANTOM_FORCE || move == MOVE_SHADOW_FORCE || move == MOVE_HYPER_DRILL)) vd->protecting = false;
  if(side_of(b,d)->wide && (m->spread || (move==MOVE_TERA_STARSTORM && stellar(A)) || (move==MOVE_EXPANDING_FORCE && b->terrain==TERRAIN_PSYCHIC && grounded(b,a))))
    return say(b,d,L("GARDE LARGE protège {A} !","WIDE GUARD protected {A}!"),"");
  bool powered = !move && m != &struggle;
  int gm=powered&&A->max_turns?giant_move(&A->p,m->type):0;
  bool guardBreak=gm==G_ONE_BLOW || gm==G_RAPID_FLOW;
  if (vd->protecting && !guardBreak && (!pierce||D->max_turns) && (!powered || mon(b,d)->max_turns)) {
    b->guarded=true;
    if (is_contact(b, a, m)) {
      if (vd->last_move == MOVE_KINGS_SHIELD) change_stage(b, a, STAGE_ATK, -1, true);
      if (vd->last_move == MOVE_SPIKY_SHIELD && !magic_guard(b, a)) {
        hurt(b, a, frac(A, 8));
        fainted(b, a);
      }
    }
    say(b, d, L("{A} se protège !", "{A} protected itself!"), "");

    crash(b, a, m);
    va->rampage = 0;
    return;
  }
  if (!b->darts_checked && !accurate(b, a, m, move)) {
    say(b, d, L("{A} évite l'attaque !", "{A} avoided the attack!"), "");

    crash(b, a, m);
    va->rampage = 0;
    if (A->hp && item_effect(A) == ITEM_EFFECT_BLUNDER_POLICY) {
      say(b, a, L("{X} de {A}\ns'active !", "{A}'s\n{X} activated!"), item_names[A->p.item]);
      lose_item(b, a);
      change_stage(b, a, STAGE_SPE, 2, false);
    }
    return;
  }
  if (move == MOVE_POLLEN_PUFF && !foes(a, d)) {
    if (D->hp == D->max_hp) return fail(b, a);
    heal(b, d, frac(D, 2));
    return;
  }
  if (move == MOVE_POLTERGEIST && !D->p.item) return fail(b, a);
  if ((ab(b, d) == ABILITY_BULLETPROOF && bullet[move]) || (!foes(a, d) && ab(b, d) == ABILITY_TELEPATHY))
    return ability_says(b, d, L("{X} protège {A} !", "{X} protected {A}!"));
  if (ab(b, d) == ABILITY_WIND_RIDER && wind[move]) {
    change_stage(b, d, STAGE_ATK, 1, false);
    return;
  }
  if (absorb(b, a, type)) return crash(b, a, m);
  if (m->sound && ab(b, d) == ABILITY_SOUNDPROOF)
    return say(b, d, L("{A} n'est pas affecté\npar le son !", "{A} is unaffected\nby sound!"), "");
  if (ab(b,d)==ABILITY_WONDER_GUARD && m!=&struggle && effectiveness(b,a,type,m)<=16) {
    ability_says(b,d,L("{X} protège {A} !","{X} protected {A}!"));
    va->rampage=0;
    return crash(b,a,m);
  }
  if (e == EFFECT_BRICK_BREAK && (side_of(b,d)->veil || side_of(b, d)->reflect || side_of(b, d)->light_screen)) {
    side_of(b,d)->veil = side_of(b, d)->reflect = side_of(b, d)->light_screen = 0;
    say(b, a, L("{A} brise les murs !", "{A} shattered\nthe barriers!"), "");
  }
  if (move == MOVE_SPECTRAL_THIEF && effectiveness(b, a, type, m)) {
    for (int k = 0; k < NUM_STAGES; k++)
      if (vd->stage[k] > 0) {
        int gain = vd->stage[k];
        vd->stage[k] = 0;
        change_stage(b, a, k, gain, false);
      }
  }
  bool above_half = D->hp * 2 > D->max_hp;
  int hits = b->split_darts ? 1 : move == MOVE_SURGING_STRIKES ? 3 : e == EFFECT_DOUBLE_HIT ? 2 : 1;
  if (e == EFFECT_MULTI_HIT) {
    static const uint8_t table[20] = {2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 5, 5, 5};
    hits = A->ability == ABILITY_SKILL_LINK            ? 5
           : item_effect(A) == ITEM_EFFECT_LOADED_DICE ? 4 + (int)rng_below(&b->rng, 2)
                                                       : table[rng_below(&b->rng, 20)];
  }
  bool parental = !powered && !b->split_darts && !b->spread && A->ability == ABILITY_PARENTAL_BOND && hits == 1 &&
                  e != EFFECT_EXPLODE && !fixed_damage(e);
  if (parental) hits = 2;
  uint32_t dealt = 0;
  bool hit_target = true, crit_any = false;
  uint8_t eff = 16;
  int done = 0;
  for (; done < hits && D->hp && A->hp; done++) {
    uint16_t da = ab(b, d);
    int stage = va->chi + m->high_crit + (item_effect(A) == ITEM_EFFECT_SCOPE_LENS) + (A->ability == ABILITY_SUPER_LUCK);
    if(powered && A->p.item==ITEM_PIKASHUNIUM_Z)stage+=2;
    if (stage > 3) stage = 3;
    static const uint8_t odds[3] = {24, 8, 2};
    bool crit = da != ABILITY_SHELL_ARMOR && da != ABILITY_BATTLE_ARMOR && !fixed_damage(e) &&
                (e == EFFECT_ALWAYS_CRIT ||
                 (A->ability == ABILITY_MERCILESS && (D->status == STATUS_POISON || D->status == STATUS_TOXIC)) ||
                 stage >= 3 || !rng_below(&b->rng, odds[stage]));
    uint16_t dmg = damage(b, a, m, crit, (uint8_t)(85 + rng_below(&b->rng, 16)), &eff);
    if (!eff) {
      va->rampage = 0;
      say(b, a, L("Ça n'affecte pas\n{B}…", "It doesn't affect\n{B}…"), "");
      return crash(b, a, m);
    }
    if (powered && !guardBreak && vd->protecting) dmg=(dmg+3)/4;
    if (parental && done == 1) dmg = (uint16_t)(dmg / 4 ? dmg / 4 : 1);
    b->connected = true;
    if(move==MOVE_SURF && A->ability==ABILITY_GULP_MISSILE && A->p.species==SPECIES_CRAMORANT && !A->gulp)
      A->gulp=A->hp*2>A->max_hp?1:2;
    if (da == ABILITY_DISGUISE && !D->disguised_broken && (!vd->substitute || b->through_sub)) {
      D->disguised_broken = true;
      say(b, d, L("DÉGUISEMENT de {A}\nse brise !", "{A} lost its disguise!"), "");
      hurt(b, d, frac(D, 8));
      if (is_contact(b, a, m)) contact_effects(b, a);
      continue;
    }
    if (move == MOVE_FALSE_SWIPE && dmg >= D->hp && !vd->substitute) dmg = D->hp - 1;
    if (da == ABILITY_ICE_FACE && !D->ice_broken && !special_move(b, a, m) && !vd->substitute) {
      D->ice_broken = true, dmg = 0;
      say(b, d, L("TÊTE DE GEL protège\n{A} !", "ICE FACE\nprotects {A}!"), "");
    }
    if (resist_berry(b, d, type, eff) && (!vd->substitute || b->through_sub)) {
      say(b, d, L("{X} réduit les\ndégâts sur {A} !", "{X} weakened the\ndamage to {A}!"), item_names[D->p.item]);
      mon(b,d)->berry=mon(b,d)->p.item; lose_item(b, d);
    }
    uint16_t lost = strike(b, a, dmg, &hit_target, move);
    dealt += lost;
    if (hit_target && lost) {
      if (da == ABILITY_CURSED_BODY && move && !va->disable_turns && A->hp && A->ability != ABILITY_AROMA_VEIL &&
          !partner(b, a, ABILITY_AROMA_VEIL) && rng_percent(&b->rng, 30)) {
        say(b, a, L("CORPS MAUDIT bloque\n{X} !", "CURSED BODY disabled\n{X}!"), move_name(move));
        if (item_effect(A) == ITEM_EFFECT_MENTAL_HERB)
          lose_item(b, a);
        else
          va->disable_turns = 4, va->disabled_move = move;
      }
      if(vd->disguise){
        vd->disguise=0;
        push(b,EV_REVEAL,d,D->p.species);
        say(b,d,L("Fin de l'ILLUSION\nde {A} !","{A}'s ILLUSION ended!"),"");
      }
      if(da==ABILITY_GULP_MISSILE && D->gulp && A->hp){
        unsigned load=D->gulp;D->gulp=0;
        ability_says(b,d,L("{A} utilise {X} !","{A} used {X}!"));
        if(!magic_guard(b,a))hurt(b,a,frac(A,4));
        if(A->hp){
          if(load==1)change_stage(b,a,STAGE_DEF,-1,true);
          else give_status(b,a,STATUS_PARALYSIS,d);
        }
      }
      vd->hit_by |= 1u << a;
      if (vd->raging && D->hp && foes(a, d)) change_stage(b, d, STAGE_ATK, 1, false);
    }
    if (hit_target && lost && !D->hp && da == ABILITY_INNARDS_OUT && A->hp && !magic_guard(b, a)) hurt(b, a, lost);
    if (crit) crit_any = true, say(b, a, L("Coup critique !", "A critical hit!"), "");
    if (hit_target) {
      hit_effects(b, a, type, m, crit, eff);
      if (is_contact(b, a, m)) contact_effects(b, a);
      if (move == MOVE_DOUBLE_IRON_BASH && D->hp && !vd->moved && da != ABILITY_INNER_FOCUS &&
          da != ABILITY_SHIELD_DUST && item_effect(D) != ITEM_EFFECT_COVERT_CLOAK && !sheer(b, a, m) &&
          rng_percent(&b->rng, 30))
        vd->flinch = true;
    }
  }
  if (eff > 16)
    say(b, a, L("C'est super efficace !", "It's super effective!"), "");
  else if (eff < 16)
    say(b, a, L("Ce n'est pas très\nefficace…", "It's not very\neffective…"), "");
  if (hits > 1) {
    char n[2] = {(char)('0' + done), 0};
    say(b, a, L("Touché {X} fois !", "Hit {X} time(s)!"), n);
  }
  (void)crit_any;

  /* conséquences pour le lanceur */
  bool guard = magic_guard(b, a);
  if (dealt) {
    if (e == EFFECT_DRAIN) {
      uint16_t amount =
          (move == MOVE_DRAINING_KISS || move == MOVE_OBLIVION_WING) ? (3 * dealt + 2) / 4 : (dealt + 1) / 2;
      if (item_effect(A) == ITEM_EFFECT_BIG_ROOT) amount = (uint16_t)(amount * 13 / 10);
      if (D->ability == ABILITY_LIQUID_OOZE) {
        say(b, a, L("{A} aspire du\nSUINTEMENT !", "{A} sucked up\nthe LIQUID OOZE!"), "");
        hurt(b, a, amount);
      } else {
        heal(b, a, amount);
        say(b, d, L("L'énergie de {A}\nest drainée !", "{A} had its\nenergy drained!"), "");
      }
    }
    static const uint8_t recoil_div[3] = {4, 3, 2};
    if (move != MOVE_STEEL_BEAM && e >= EFFECT_RECOIL4 && e <= EFFECT_RECOIL2 && A->ability != ABILITY_ROCK_HEAD &&
        !guard && A->hp) {
      unsigned div = recoil_div[e - EFFECT_RECOIL4];
      uint32_t r = (dealt + div / 2) / div;
      say(b, a, L("{A} se blesse\nau contrecoup !", "{A} is hit\nwith recoil!"), "");
      hurt(b, a, (uint16_t)(r ? r : 1));
    }
    if (item_effect(A) == ITEM_EFFECT_SHELL_BELL) heal(b, a, (uint16_t)(dealt / 8 ? dealt / 8 : 1));
    if ((A->ability == ABILITY_STENCH || item_effect(A) == ITEM_EFFECT_KINGS_ROCK) && move != MOVE_DOUBLE_IRON_BASH &&
        ab(b, d) != ABILITY_INNER_FOCUS && ab(b, d) != ABILITY_SHIELD_DUST &&
        item_effect(D) != ITEM_EFFECT_COVERT_CLOAK && hit_target && e != EFFECT_FLINCH && D->hp && !vd->moved &&
        !sheer(b, a, m) && rng_percent(&b->rng, 10))
      vd->flinch = true;
  }
  if (m == &struggle) {
    say(b, a, L("{A} se blesse\nau contrecoup !", "{A} is hit\nwith recoil!"), "");
    hurt(b, a, frac(A, 4));
  }
  if (dealt && item_effect(A) == ITEM_EFFECT_LIFE_ORB && !guard && !sheer(b, a, m)) b->orb_due = true;
  if (hit_target && dealt && A->hp && !foe_has(b, d, ABILITY_UNNERVE) && item_effect(D) == ITEM_EFFECT_JABOCA_BERRY &&
      item_info[D->p.item].type == special_move(b, a, m) && !magic_guard(b, a)) {
    say(b, d, L("{A} mange sa\n{X} !", "{A} ate its\n{X}!"), item_names[D->p.item]);
    mon(b,d)->berry=mon(b,d)->p.item; lose_item(b, d);
    hurt(b, a, frac(A, 8));
  }
  if ((dealt || !hit_target) && !(b->spread > 1 && boost_of(e))) secondary(b, a, m, hit_target);
  if(dealt && stellar(A) && move==MOVE_TERA_BLAST){
    change_stage(b,a,STAGE_ATK,-1,false);
    change_stage(b,a,STAGE_SPA,-1,false);
  }
  if (dealt && move == MOVE_PLASMA_FISTS) b->ion_deluge = true;
  if (dealt && A->hp) {
    if (move == MOVE_SCALE_SHOT) {
      change_stage(b, a, STAGE_DEF, -1, false);
      change_stage(b, a, STAGE_SPE, 1, false);
    }
    if (move == MOVE_V_CREATE) change_stage(b, a, STAGE_SPE, -1, false);
    if (move == MOVE_VICTORY_DANCE) change_stage(b, a, STAGE_SPE, 1, false);
    if (move == MOVE_CEASELESS_EDGE && side_of(b, d)->spikes < 3) side_of(b, d)->spikes++;
    if (move == MOVE_ICE_SPINNER && b->terrain) {
      b->terrain = b->terrain_turns = 0;
      push(b, EV_TERRAIN, a, TERRAIN_NONE);
    }
  }
  if (dealt && hit_target && move == MOVE_FLAME_BURST && b->doubles && mon(b, d ^ 2)->hp && !magic_guard(b, d ^ 2)) {
    hurt(b, d ^ 2, frac(mon(b, d ^ 2), 16));
    fainted(b, d ^ 2);
  }
  if (dealt && hit_target && (move==MOVE_THIEF || move==MOVE_COVET || A->ability==ABILITY_MAGICIAN) &&
      A->hp && !A->p.item && can_lose_item(b,d) && (!D->hp || ab(b,d)!=ABILITY_STICKY_HOLD)) {
    A->p.item=D->p.item;
    A->item_lost=false;
    lose_item(b,d);
    check_berry(b,a);
    cure_with_lum(b,a);
  }
  if (dealt && hit_target && D->hp) {
    if (move == MOVE_SPIRIT_SHACKLE || move == MOVE_ANCHOR_SHOT || move == MOVE_THOUSAND_WAVES || move == MOVE_JAW_LOCK)
      vd->pinned = true, vd->source = a;
    if (move == MOVE_JAW_LOCK) va->pinned = true, va->source = d;
    if (move == MOVE_SMACK_DOWN || move == MOVE_THOUSAND_ARROWS) vd->grounded = true;
    if (move == MOVE_CLAMP || move == MOVE_WHIRLPOOL || move == MOVE_MAGMA_STORM || move == MOVE_THUNDER_CAGE ||
        move == MOVE_SNAP_TRAP)
      vd->bind = 4 + rng_below(&b->rng, 2), vd->source = a;
    if (ab(b, d) != ABILITY_SHIELD_DUST && item_effect(D) != ITEM_EFFECT_COVERT_CLOAK && !sheer(b, a, m)) {
      if (move == MOVE_EERIE_SPELL && vd->last_move) {
        for (int k = 0; k < MOVES_MAX; k++)
          if (pokemon_move(&D->p, k) == vd->last_move) {
            D->pp[k] = D->pp[k] > 3 ? D->pp[k] - 3 : 0;
            break;
          }
      }
      if (move == MOVE_SALT_CURE) vd->salt = true;
      if (move == MOVE_THROAT_CHOP) vd->silenced = 3;
      if (move == MOVE_SPARKLING_ARIA && D->status == STATUS_BURN) set_status(b, d, STATUS_NONE);
      if (move == MOVE_FREEZE_DRY && rng_percent(&b->rng, 10)) give_status(b, d, STATUS_FREEZE, a);
      if (move == MOVE_MATCHA_GOTCHA && rng_percent(&b->rng, 20)) give_status(b, d, STATUS_BURN, a);
    }
  }
  if (A->ability == ABILITY_TOXIC_CHAIN && dealt && hit_target && D->hp && rng_percent(&b->rng, 30))
    give_status(b, d, STATUS_TOXIC, a);
  if (e == EFFECT_KNOCK_OFF && hit_target && D->hp && can_lose_item(b, d) && ab(b, d) != ABILITY_STICKY_HOLD) {
    say(b, a, L("{A} fait tomber\nl'objet de {B} !", "{A} knocked off\n{B}'s item!"), "");
    lose_item(b, d);
  }
  if (e == EFFECT_RAPID_SPIN && A->hp) {
    Side *as = side_of(b, a);
    if (as->spikes || as->toxic_spikes || as->stealth_rock || va->seeded)
      say(b, a, L("{A} se libère !", "{A} got free!"), "");
    as->spikes = as->toxic_spikes = va->bind = 0, as->steel = as->stealth_rock = false, va->seeded = false;
    change_stage(b, a, STAGE_SPE, 1, false);
  }
  if (e == EFFECT_RECHARGE) va->recharge = true;

  bool foe_down = fainted(b, d);
  fainted(b, a);
  if (foe_down && A->hp) {
    if (A->ability == ABILITY_MOXIE) change_stage(b, a, STAGE_ATK, 1, false);
    if (A->ability == ABILITY_CHILLING_NEIGH) change_stage(b, a, STAGE_ATK, 1, false);
    if (A->ability == ABILITY_GRIM_NEIGH) change_stage(b, a, STAGE_SPA, 1, false);
    if (A->ability == ABILITY_EELEVATE || A->ability == ABILITY_BEAST_BOOST) { /* la meilleure stat monte */
      int best = STAT_ATK;
      for (int k = STAT_ATK; k < NUM_STATS; k++)
        if (A->stat[k] > A->stat[best]) best = k;
      change_stage(b, a, best - 1, 1, false);
    }
  }
  if (e == EFFECT_DRAG_OUT && !D->max_turns && hit_target && D->hp && A->hp) force_out(b, d);
  if (hit_target && dealt && D->hp && A->hp && item_effect(D) == ITEM_EFFECT_RED_CARD && other_alive(b, a, -1) >= 0) {
    say(b, d, L("{A} brandit le\n{X} !", "{A} held up\nits {X}!"), item_names[D->p.item]);
    lose_item(b, d);
    force_out(b, a);
    return;
  }
  if (hit_target && dealt && D->hp && item_effect(D) == ITEM_EFFECT_EJECT_BUTTON && other_alive(b, d, -1) >= 0) {
    say(b, d, L("{X} de {A}\ns'active !", "{A}'s\n{X} activated!"), item_names[D->p.item]);
    lose_item(b, d);
    enter(b, d, (uint8_t)other_alive(b, d, -1), false, false);
    vol(b, d)->moved = true;
    return;
  }
  if (hit_target && dealt && D == mon(b, d) && (D->ability == ABILITY_EMERGENCY_EXIT || D->ability == ABILITY_WIMP_OUT) && above_half && D->hp &&
      D->hp * 2 <= D->max_hp && other_alive(b, d, -1) >= 0) {
    ability_says(b, d, L("{X} de {A}\ns'active !", "{A}'s {X}\nactivated!"));
    enter(b, d, (uint8_t)other_alive(b, d, -1), false, false);
    vol(b, d)->moved = true;
    return;
  }
  if (e == EFFECT_PIVOT && A->hp && dealt) {
    if (b->orb_due) {
      hurt(b, a, frac(A, 10));
      b->orb_due = false;
      if (fainted(b, a)) return;
    }
    int next = other_alive(b, a, pivot_target);
    if (next >= 0 && !b->result) {
      update_result(b);
      if (!b->result) enter(b, a, (uint8_t)next, false, false), vol(b, a)->moved = true;
    }
  }
}

/* ------------------------------------------------------------------------- un tour */

static uint8_t forced_slot(const Battle *b, int s, uint8_t slot) {
  const Volatile *v = battle_vol((Battle *)b, s);
  if (v->charging) return (uint8_t)(v->charging - 1);
  if (v->locked_slot) return (uint8_t)(v->locked_slot - 1);
  return slot;
}

/* Ce qui peut empêcher d'agir (ou y mettre fin) ; vrai si le Pokémon agit. */
static bool can_act(Battle *b, int s, const MoveInfo *m) {
  Fighter *f = mon(b, s);
  Volatile *v = vol(b, s);
  if (v->recharge) {
    v->recharge = false;
    say(b, s, L("{A} doit se\nrecharger !", "{A} must\nrecharge!"), "");
    return false;
  }
  if (f->status == STATUS_SLEEP) {
    uint8_t steps = f->ability == ABILITY_EARLY_BIRD ? 2 : 1;
    f->status_turns = f->status_turns > steps ? (uint8_t)(f->status_turns - steps) : 0;
    if (f->status_turns) {
      say(b, s, L("{A} dort\nprofondément…", "{A} is fast\nasleep…"), "");
      return false;
    }
    set_status(b, s, STATUS_NONE);
    say(b, s, L("{A} se réveille !", "{A} woke up!"), "");
  }
  if (f->status == STATUS_FREEZE) {
    bool thaw = m && (m->type == TYPE_FIRE && !move_is_status(m) && m->power >= 80);
    if (!thaw && !rng_percent(&b->rng, 20)) {
      say(b, s, L("{A} est gelé !", "{A} was frozen solid!"), "");
      return false;
    }
    set_status(b, s, STATUS_NONE);
    say(b, s, L("{A} dégèle !", "{A} thawed out!"), "");
  }
  if (f->ability == ABILITY_TRUANT) {
    v->truant = !v->truant;
    if (!v->truant) {
      say(b, s, L("{A} paresse !", "{A} is loafing around!"), "");
      return false;
    }
  }
  if(v->love && rng_below(&b->rng,2))return say(b,s,L("{A} est amoureux !","{A} is in love!"),""),false;
  if (v->flinch && !f->max_turns) {
    say(b, s, L("{A} a peur et\nn'attaque pas !", "{A} flinched!"), "");
    if (f->ability == ABILITY_STEADFAST) change_stage(b, s, STAGE_SPE, 1, false);
    return false;
  }
  if (v->confused) {
    if (!--v->confused) {
      say(b, s, L("{A} n'est plus confus !", "{A} snapped out\nof confusion!"), "");
    } else {
      say(b, s, L("{A} est confus !", "{A} became confused!"), "");
      if (rng_percent(&b->rng, 33)) {
        uint32_t atk = staged(f->stat[STAT_ATK], v->stage[STAGE_ATK]),
                 def = staged(f->stat[STAT_DEF], v->stage[STAGE_DEF]);
        say(b, s, L("Il se blesse dans\nsa confusion !", "It hurt itself in\nits confusion!"), "");
        hurt(b, s, (uint16_t)(22 * 40 * atk / (def ? def : 1) / 50 + 2));
        fainted(b, s);
        return false;
      }
    }
  }
  if (f->status == STATUS_PARALYSIS && rng_percent(&b->rng, 25)) {
    say(b, s, L("{A} est paralysé !\nIl ne peut pas attaquer !", "{A} is paralyzed!\nIt can't move!"), "");
    return false;
  }
  return true;
}

static int priority(Battle *b, int s, const Action *act);

/* La cible d'une attaque à cible unique : celle choisie, ou l'autre adversaire si elle est tombée. */
static int aim_of(Battle *b, int a) {
  if (!b->doubles) return a ^ 1;
  int d = vol(b, a)->charging ? vol(b, a)->charge_aim : b->act[a].aim;
  if (d == (a ^ 2) && b->act[a].index < MOVES_MAX && battle_ally_target(pokemon_move(&mon(b, a)->p, b->act[a].index)))
    return d;
  if (d >= npos(b) || !foes(a, d)) d = a ^ 1;
  if (!mon(b, d)->hp && mon(b, d ^ 2)->hp) d ^= 2;
  return d;
}

/* A copied dance never consumes the dancer's selected action, PP or choice lock. */
static void dance_copies(Battle *b,int source,int original,uint16_t move){
  const MoveInfo *m=&move_info[move];
  int list[POSITIONS],n=0;
  for(int q=0;q<npos(b);q++)if(q!=source && mon(b,q)->hp && mon(b,q)->ability==ABILITY_DANCER){
    int i=n++;
    while(i>0 && mon(b,list[i-1])->stat[STAT_SPE]>mon(b,q)->stat[STAT_SPE]){
      list[i]=list[i-1];i--;
    }
    list[i]=q;
  }
  for(int j=0;j<n;j++){
    int q=list[j];
    Fighter *copy=mon(b,q);
    if(!copy->hp || copy->ability!=ABILITY_DANCER || vol(b,q)->charging)continue;
    int d=!foes(q,source)&&foes(q,original)?original:source;
    if(!mon(b,d)->hp)d=vs(b,q);
    if(!mon(b,d)->hp || !can_act(b,q,m))continue;
    ability_says(b,q,L("{X} de {A} !","{A}'s {X}!"));
    BattleEvent *event=push(b,EV_MOVE,q,move);
    if(event)event->text[0]='0'+(m->spread && b->doubles?9:d);
    b->acting=q;b->target=d;b->orb_due=b->connected=false;
    if(move_is_status(m)){
      if(m->spread && b->doubles){
        for(int p=0;p<4;p++)if(p!=q && mon(b,p)->hp){b->target=p;status_move(b,q,move,m,0,false);}
      }else status_move(b,q,move,m,0,false);
    }else attack(b,q,move,m,0);
    b->acting=b->target=-1;
    if(b->orb_due && copy==mon(b,q) && copy->hp)hurt(b,q,frac(copy,10));
    fainted(b,q);update_result(b);if(b->result)break;
  }
}
static uint8_t pledge_type(uint16_t move){
  return move==MOVE_FIRE_PLEDGE?TYPE_FIRE:move==MOVE_GRASS_PLEDGE?TYPE_GRASS:move==MOVE_WATER_PLEDGE?TYPE_WATER:0;
}
/* Les effets Dynamax touchent le terrain ou tout un camp, y compris en duo. */
#include "game/power_names.h"
static void z_effect(Battle *b,int a,int d,int bonus){
  if(!mon(b,a)->hp)return;
  switch(bonus){
    case 2: if(mon(b,d)->hp)give_status(b,d,STATUS_PARALYSIS,a);break;
    case 3: case 6:
      for(int k=0;k<STAGE_ACC;k++)change_stage(b,a,k,bonus==3?2:1,false);
      break;
    case 4:set_terrain(b,a,TERRAIN_PSYCHIC);break;
    case 5:b->terrain=0;break;
    case 9:set_weather(b,a,WEATHER_SUN);break;
    case 10:set_weather(b,a,WEATHER_RAIN);break;
    case 11:heal(b,a,frac(mon(b,a),4));break;
    case 12:change_stage(b,a,STAGE_SPA,1,false);break;
    case 13:if(mon(b,d)->hp)change_stage(b,d,STAGE_SPD,-1,true);break;
    case 14:if(mon(b,d)->hp)change_stage(b,d,STAGE_DEF,-1,true);break;
    case 15:change_stage(b,a,STAGE_SPE,1,false);break;
    case 16:change_stage(b,a,STAGE_SPD,1,false);break;
  }
}

#include "game/giant_effects.h"
static void max_effect(Battle *b,int a,int type) {
  int stage,delta=1;
  switch(type) {
    case TYPE_FIRE: set_weather(b,a,WEATHER_SUN); return;
    case TYPE_WATER: set_weather(b,a,WEATHER_RAIN); return;
    case TYPE_ROCK: set_weather(b,a,WEATHER_SAND); return;
    case TYPE_ICE: set_weather(b,a,WEATHER_SNOW); return;
    case TYPE_ELECTRIC: set_terrain(b,a,TERRAIN_ELECTRIC); return;
    case TYPE_GRASS: set_terrain(b,a,TERRAIN_GRASSY); return;
    case TYPE_PSYCHIC: set_terrain(b,a,TERRAIN_PSYCHIC); return;
    case TYPE_FAIRY: set_terrain(b,a,TERRAIN_MISTY); return;
    case TYPE_FIGHTING: stage=STAGE_ATK; break;
    case TYPE_STEEL: stage=STAGE_DEF; break;
    case TYPE_GROUND: stage=STAGE_SPD; break;
    case TYPE_FLYING: stage=STAGE_SPE; break;
    case TYPE_POISON: stage=STAGE_SPA; break;
    case TYPE_NORMAL: stage=STAGE_SPE; delta=-1; break;
    case TYPE_GHOST: stage=STAGE_DEF; delta=-1; break;
    case TYPE_DRAGON: stage=STAGE_ATK; delta=-1; break;
    case TYPE_DARK: stage=STAGE_SPD; delta=-1; break;
    case TYPE_BUG: stage=STAGE_SPA; delta=-1; break;
    default: return;
  }
  for(int q=0;q<npos(b);q++)
    if (mon(b,q)->hp && foes(a,q)==(delta<0)) change_stage(b,q,stage,delta,delta<0);
}

static void run_move(Battle *b, int a, uint8_t slot, uint8_t bp_target) {
  Fighter *A = mon(b, a);
  Volatile *va = vol(b, a);
  slot = forced_slot(b, a, slot);
  va->moved = true;
  va->heating_beak = false;
  va->raging = false;
  uint16_t move = pokemon_move(&A->p, slot);
  const MoveInfo *m = &move_info[move];
  b->through_sub = false;
  if (move != MOVE_STOMPING_TANTRUM) va->last_failed = false;
  if (!can_act(b, a, move ? m : NULL)) {
    va->last_failed = true;
    va->uproar = 0;
    va->protect_chain = 0;
    va->charging = 0, va->rampage = 0, va->rollout = 0;
    uint8_t ie = item_effect(A);
    if (!va->locked_slot ||
        ((ie < ITEM_EFFECT_CHOICE_ATK || ie > ITEM_EFFECT_CHOICE_SPE) && A->ability != ABILITY_GORILLA_TACTICS))
      va->locked_slot = 0;
    return;
  }
  bool continuing = va->charging || va->rampage || va->rollout || va->uproar;
  /* Aucune attaque utilisable (plus de PP, Provoc, Choix bloqué sur une attaque vide) : Lutte. */
  bool usable = false;
  for (uint8_t k = 0; k < MOVES_MAX; k++)
    usable |= battle_can_move(b, a, k);
  uint16_t x = A->ability;
  mold = bypasses(x, move) ? a : -1;
  if (!continuing && !usable) {
    va->last_move = 0;
    say(b, a, L("{A} n'a plus d'attaque !\nIl utilise LUTTE !", "{A} has no moves left!\nIt used STRUGGLE!"), "");
    attack(b, a, 0, &struggle, 0);
    mold = -1;
    return;
  }
  if (!continuing && (!move || !A->pp[slot])) return mold = -1, fail(b, a);
  if (va->taunt && move_is_status(m))
    return mold = -1, say(b, a, L("{A} ne peut pas\nutiliser {X} !", "{A} can't use\n{X}!"), move_name(move));
  if (!A->max_turns && va->disable_turns && va->disabled_move == move && !continuing) return mold = -1, fail(b, a);
  if (!A->max_turns && va->silenced && m->sound) {
    if (va->uproar) {
      va->uproar = 0;
      unsigned it = item_effect(A);
      if (A->ability != ABILITY_GORILLA_TACTICS && !(it >= ITEM_EFFECT_CHOICE_ATK && it <= ITEM_EFFECT_CHOICE_SPE))
        va->locked_slot = 0;
    }
    mold = -1;
    return fail(b, a);
  }
  if (m->effect != EFFECT_PROTECT && !(A->max_turns && move_is_status(m))) va->protect_chain = 0;
  if (!move_is_status(m) || move == MOVE_KINGS_SHIELD) battle_form(A, !move_is_status(m));
  bool boosted;
  uint8_t type = move_type(b, a, m, &boosted);
  /* Protéen, Libéro : le lanceur prend le type de son attaque (une fois par entrée) */
  if (!A->tera && (A->ability == ABILITY_PROTEAN || A->ability == ABILITY_LIBERO) && !va->typed && type != TYPE_MYSTERY &&
      (va->type[0] != type || va->type[1] != type)) {
    va->type[0] = va->type[1] = type, va->typed = true;
    say(b, a, L("{A} devient\nde type {X} !", "{A} transformed\ninto the {X} type!"), type_names[type]);
  }

  bool z = b->power==POWER_Z && b->z_user[POS_SIDE(a)]==a;
  const ZSpec *signature=z?z_spec(A->p.item):NULL;
  if(z)type=m->type;
  if(signature && signature->bonus==8)mold=a;
  bool max = A->max_turns!=0;
  bool spread = !max && !z && (m->spread || (move==MOVE_TERA_STARSTORM && stellar(A)) || (move == MOVE_EXPANDING_FORCE && grounded(b, a) && b->terrain == TERRAIN_PSYCHIC));
  int d = aim_of(b, a);
  bool direct = (!move_is_status(m) || targets_foe(m->effect));
  bool pulled=false;
  if(b->doubles && direct && !spread && foes(a,d) && move!=MOVE_SNIPE_SHOT && x!=ABILITY_STALWART && x!=ABILITY_PROPELLER_TAIL){
    for(int q=(a^1)&1;q<4;q+=2){
      uint8_t pull=vol(b,q)->redirect;
      if(!pull||!mon(b,q)->hp)continue;
      if(pull==2 && (has_type(b,a,TYPE_GRASS)||x==ABILITY_OVERCOAT||item_effect(A)==ITEM_EFFECT_SAFETY_GOGGLES))continue;
      if (!pulled || battle_speed(b, q) > battle_speed(b, d)) d = q;
      pulled = true;
    }
  }
  if (!pulled && b->doubles && direct && !spread && move != MOVE_SNIPE_SHOT && x != ABILITY_STALWART &&
      x != ABILITY_PROPELLER_TAIL && (type == TYPE_WATER || type == TYPE_ELECTRIC)) {
    uint16_t redirect = type == TYPE_WATER ? ABILITY_STORM_DRAIN : ABILITY_LIGHTNING_ROD;
    if (ab(b, d) != redirect) {
      int best = -1;
      for (int q = 0; q < 4; q++)
        if (q != a && mon(b, q)->hp && ab(b, q) == redirect && (best < 0 || battle_speed(b, q) > battle_speed(b, best)))
          best = q;
      if (best >= 0) d = best;
    }
  }

  /* les PP partent au premier tour (charge comprise), deux par deux face à Pression */
  if (!continuing) {
    uint8_t cost = 1;
    if (direct)
      for (int q = 0; q < npos(b); q++)
        if (foes(a, q) && mon(b, q)->hp && (spread || q == d) && mon(b, q)->ability == ABILITY_PRESSURE) cost++;
    A->pp[slot] = (uint8_t)(A->pp[slot] > cost ? A->pp[slot] - cost : 0);
  }
  if (z) {
    side_of(b,a)->mega_used=true;
    push(b,EV_POWER,a,POWER_Z);
    say(b,a,L("{A} : attaque Z !","{A} uses Z-Power!"),"");
    if(signature && signature->bonus==3){
      say(b,a,"{A} : {X} !",L(signature->fr,signature->en));
      z_effect(b,a,d,3);
      va->last_move=move;
      mold=-1;
      return;
    }
    if (move_is_status(m)) z_status(b,a,move);
  }
  if (max && move_is_status(m)) {
    say(b,a,L("{A} utilise Gardomax !","{A} used Max Guard!"),"");
    va->last_move=MOVE_PROTECT;
    status_move(b,a,MOVE_PROTECT,&move_info[MOVE_PROTECT],0,false);
    mold=-1;
    return;
  }
  if ((z || max) && !move_is_status(m)) {
    MoveInfo powered={.power=boost_power(&A->p,m,b->power),.type=type,.special=m->special,.priority=8,.effect=EFFECT_HIT};
    b->acting=a; b->target=d; b->connected=b->orb_due=false;
    /* Annoncer la capacité Max avant son impact, après la transformation. */
    int g=max?giant_move(&A->p,type):0;
    if(ignores(g))mold=a;
    if (max) say(b,a,"{A} : {X} !",g?giant_name(g,0):powered_name(POWER_MAX,type,0));
    if (z && !max) say(b,a,"{A} : {X} !",signature?L(signature->fr,signature->en):powered_name(POWER_Z,type,0));
    BattleEvent *event=push(b,EV_MOVE,a,move);
    if(event){event->text[0]='0'+d;event->text[1]=max?type+1:0;}
    attack(b,a,0,&powered,TEAM_MAX);
    if (max && b->connected){if(g)giant_effect(b,a,g);else max_effect(b,a,type);}
    if(signature && b->connected && mon(b,a)==A)z_effect(b,a,d,signature->bonus);
    va->last_move=move;
    va->last_failed=!b->connected;
    b->previous_attack=0;
    b->acting=b->target=-1;
    mold=-1;
    return;
  }
  if(b->doubles && pledge_type(move) && !b->combo && mon(b,a^2)->hp && !vol(b,a^2)->moved && b->act[a^2].kind==ACT_MOVE){
    int q=a^2;
    unsigned slot2=forced_slot(b,q,b->act[q].index);
    if(slot2<MOVES_MAX && battle_can_move(b,q,slot2)){
      unsigned other=pokemon_move(&mon(b,q)->p,slot2);
      if(pledge_type(other) && other!=move){
        b->waiting=pledge_type(move);
        say(b,a,L("{A} attend son allié !","{A} awaits its ally!"),"");
        mold=-1;
        return;
      }
    }
  }
  if(move==MOVE_AURA_WHEEL && A->p.species!=SPECIES_MORPEKO_FULL_BELLY)return mold=-1,fail(b,a);
  if(move==MOVE_DIVE && !va->charging && x==ABILITY_GULP_MISSILE && A->p.species==SPECIES_CRAMORANT && !A->gulp)
    A->gulp=A->hp*2>A->max_hp?1:2;
  if (move == MOVE_DARK_VOID && A->p.species != SPECIES_DARKRAI && A->p.species != SPECIES_DARKRAI_MEGA) {
    mold = -1;
    return fail(b, a);
  }
  if (move == MOVE_DEFENSE_CURL) va->curled = true;
  if (!va->charging && (move == MOVE_METEOR_BEAM || move == MOVE_ELECTRO_SHOT)) change_stage(b, a, STAGE_SPA, 1, false);
  if (!va->charging && move == MOVE_SKULL_BASH) change_stage(b, a, STAGE_DEF, 1, false);
  if (!va->charging && ((m->effect == EFFECT_CHARGE && !(move == MOVE_ELECTRO_SHOT && weather(b) == WEATHER_RAIN)) ||
                        (m->effect == EFFECT_SOLAR && weather_for(b, a) != WEATHER_SUN))) {
    say(b, a,
        m->effect == EFFECT_SOLAR
            ? L("{A} absorbe\nla lumière !", "{A} took\nin sunlight!")
            : L("{A} s'entoure d'une\nlumière intense !", "{A} became cloaked\nin a harsh light!"),
        "");
    if (item_effect(A) == ITEM_EFFECT_POWER_HERB) {
      say(b, a, L("{A} est chargé grâce\nà {X} !", "{A} became fully\ncharged due to its {X}!"), item_names[A->p.item]);
      lose_item(b, a);
    } else {
      va->charge_aim = (uint8_t)d;
      va->charging = (uint8_t)(slot + 1);
      mold = -1;
      return;
    }
  }
  va->charging = 0;
  uint8_t ie = item_effect(A);
  if (((ie >= ITEM_EFFECT_CHOICE_ATK && ie <= ITEM_EFFECT_CHOICE_SPE) || A->ability == ABILITY_GORILLA_TACTICS) &&
      !va->locked_slot)
    va->locked_slot = (uint8_t)(slot + 1);
  va->streak = va->last_move == move ? (uint8_t)(va->streak + 1) : 0, va->last_move = move;
  if (m->effect == EFFECT_RAMPAGE && !va->rampage) {
    va->rampage = (uint8_t)(2 + rng_below(&b->rng, 2)), va->locked_slot = (uint8_t)(slot + 1);
  }

  if (move == MOVE_ECHOED_VOICE && !b->echoed) {
    b->echoed = true;
    if (b->echo_power < 5) b->echo_power++;
  }
  b->guarded = b->orb_due = b->connected = false;
  b->through_sub = bypass[move] || A->ability == ABILITY_INFILTRATOR;
  say(b, a, L("{A} utilise\n{X} !", "{A} used\n{X}!"), move_name(move));
  BattleEvent *ev = push(b, EV_MOVE, a, move);
  if (ev) ev->text[0] = (char)('0' + (spread && b->doubles ? 9 : d)); /* la cible, pour l'animation */
  b->acting = (int8_t)a, b->target = (int8_t)d;
  if (foes(a, d) && priority(b, a, &b->act[a]) > 0 && (!move_is_status(m) || targets_foe(m->effect)) && mon(b, d)->hp) {
    uint16_t da = ab(b, d);
    if (side_of(b,d)->quick || (mold < 0 && (partner(b, d, ABILITY_ARMOR_TAIL) || partner(b, d, ABILITY_DAZZLING) ||
                      partner(b, d, ABILITY_QUEENLY_MAJESTY))) ||
        da == ABILITY_ARMOR_TAIL || da == ABILITY_QUEENLY_MAJESTY || da == ABILITY_DAZZLING ||
        (b->terrain == TERRAIN_PSYCHIC && grounded(b, d))) {
      mold = -1;
      va->last_failed = true;
      say(b, d, L("{A} est protégé\ndes attaques rapides !", "{A} is protected from\npriority moves!"), "");
      b->acting = b->target = -1;
      b->through_sub = false;
      return;
    }
  }
  if (m->effect == EFFECT_EXPLODE && mold < 0 && field_has(b, ABILITY_DAMP))
    fail(b, a);
  else if (move_is_status(m) && !spread) {
    if (!(targets_foe(m->effect) && type == TYPE_ELECTRIC && absorb(b, a, type)))
      status_move(b, a, move, m, bp_target, false);
  } else if (b->doubles && !pulled && move == MOVE_DRAGON_DARTS && foes(a, d)) {
    int other = d ^ 2;
    bool valid=dart_target(b,a,d,type,m);
    bool second=dart_target(b,a,other,type,m);
    bool any=valid || second;
    b->target=d;
    if(valid)valid=accurate(b,a,m,move);
    b->target=other;
    if(second)second=accurate(b,a,m,move);
    if(any && !valid && !second){
      b->target=d;
      fail(b,a);
    }else{
      b->target=valid || !second ? d : other;
      b->split_darts=valid && second;
      b->darts_checked=any;
      attack(b,a,move,m,bp_target);
      if(b->split_darts && A->hp && !b->result && mon(b,other)->hp){
        b->target=other;
        attack(b,a,move,m,bp_target);
      }
      b->darts_checked=false;
    }
    b->split_darts = false;
  } else if (b->doubles && spread) { /* attaque de zone : chaque Pokémon visé, à 75 % */
    int list[3], n = 0;
    for (int q = 0; q < npos(b); q++)
      if (q != a && mon(b, q)->hp && (m->spread == 2 || foes(a, q))) list[n++] = q;
    if (!n) fail(b, a);
    for (int k = 0; k < n && mon(b, a)->hp && !b->result; k++) {
      b->target = (int8_t)list[k], b->spread = (uint8_t)(n > 1 ? n - k : 0);
      if (move_is_status(m))
        status_move(b, a, move, m, bp_target, false);
      else
        attack(b, a, move, m, bp_target);
    }
    b->spread = 0;
  } else if (move_is_status(m))
    status_move(b, a, move, m, bp_target, false);
  else {
    attack(b, a, move, m, bp_target);
  }
  mold = -1;
  b->acting = b->target = -1;
  b->through_sub = false;
  if (A->hp && mon(b, a) == A) {
    if (m->effect == EFFECT_EXPLODE && (bypasses(x, move) || !field_has(b, ABILITY_DAMP))) hurt(b, a, A->hp);
    if (move == MOVE_STEEL_BEAM && !magic_guard(b, a)) hurt(b, a, (A->max_hp + 1) / 2);
    if (b->orb_due && A->hp) hurt(b, a, frac(A, 10));
    fainted(b, a);
  }
  if (m->sound && b->connected && A->hp && item_effect(A) == ITEM_EFFECT_THROAT_SPRAY && mon(b, a) == A) {
    say(b, a, L("{X} de {A}\ns'active !", "{A}'s\n{X} activated!"), item_names[A->p.item]);
    lose_item(b, a);
    change_stage(b, a, STAGE_SPA, 1, false);
  }

  if(b->combo && b->connected){
    if(b->combo==TYPE_FIRE){
      if(!side_of(b,d)->sea)side_of(b,d)->sea=4;
      say(b,d,L("Une mer de feu entoure\nle camp de {A} !","A sea of fire appeared!"),"");
    }else if(b->combo==TYPE_GRASS){
      if(!side_of(b,d)->swamp)side_of(b,d)->swamp=4;
      say(b,d,L("Le marécage ralentit\nle camp de {A} !","A swamp appeared!"),"");
    }else{
      if(!side_of(b,a)->rainbow)side_of(b,a)->rainbow=4;
      say(b,a,L("Un arc-en-ciel apparaît !","A rainbow appeared!"),"");
    }
  }
  if (move == MOVE_RAGE && mon(b, a) == A && b->connected) va->raging = true;
  if (move == MOVE_ROUND) b->round_started = true;
  if (!move_is_status(m) && mon(b, a) == A) va->last_failed = !b->connected && !b->guarded;
  b->previous_attack = b->connected ? move : 0;
  bool choice = (item_effect(A) >= ITEM_EFFECT_CHOICE_ATK && item_effect(A) <= ITEM_EFFECT_CHOICE_SPE) ||
                A->ability == ABILITY_GORILLA_TACTICS;
  if (move == MOVE_UPROAR && mon(b, a) == A && A->hp) {
    if (b->connected) {
      if (!va->uproar) va->uproar = 3;
      va->locked_slot = slot + 1;
      for (int q = 0; q < npos(b); q++) {
        Fighter *f = mon(b, q);
        if (f->hp && f->status == STATUS_SLEEP && hears_uproar(b, q)) {
          set_status(b, q, STATUS_NONE);
          f->status_turns = 0;
        }
      }
    } else {
      va->uproar = 0;
      if (!choice) va->locked_slot = 0;
    }
  }
  if (move == MOVE_ROLLOUT && mon(b, a) == A) {
    if (b->connected && A->hp && va->rollout < 4) {
      va->rollout++;
      va->locked_slot = slot + 1;
    } else {
      va->rollout = 0;
      if (!choice) va->locked_slot = 0;
    }
  }
  if (m->effect == EFFECT_RAMPAGE && !va->rampage && !choice) va->locked_slot = 0;
  if (va->rampage && !--va->rampage) {
    if (!choice) va->locked_slot = 0;
    if (A->hp) {
      say(b, a, L("{A} est épuisé\npar sa colère !", "{A} became confused\ndue to fatigue!"), "");
      confuse(b, a);
    }
  }
  if(b->connected && (move==MOVE_SWORDS_DANCE || move==MOVE_QUIVER_DANCE || move==MOVE_AQUA_STEP ||
    move==MOVE_DRAGON_DANCE || move==MOVE_FIERY_DANCE || move==MOVE_VICTORY_DANCE || move==MOVE_FEATHER_DANCE ||
    move==MOVE_TEETER_DANCE || move==MOVE_PETAL_DANCE || move==MOVE_REVELATION_DANCE))dance_copies(b,a,d,move);
}

static int priority(Battle *b, int s, const Action *act) {
  if (act->kind != ACT_MOVE && !battle_forced_move(b, s)) return 0;
  Fighter *f = mon(b, s);
  uint16_t move = pokemon_move(&f->p, forced_slot(b, s, act->index));
  if (!move) return 0;
  const MoveInfo *m = &move_info[move];
  if (f->max_turns) return move_is_status(m) ? 4 : 0;
  if (b->power==POWER_Z && b->z_user[POS_SIDE(s)]==s && !move_is_status(m)) return 0;
  int p = move_priority(m);
  if (f->ability == ABILITY_PRANKSTER && move_is_status(m)) p++;
  if (f->ability == ABILITY_GALE_WINGS && m->type == TYPE_FLYING && f->hp == f->max_hp) p++;
  if (f->ability == ABILITY_TRIAGE &&
      (m->effect == EFFECT_HEAL_HALF || m->effect == EFFECT_HEAL_WEATHER || m->effect == EFFECT_DRAIN))
    p += 3;
  return p;
}

/* Resolve the bracket and random activations once. Re-read Speed after every action. */
typedef struct {
  int bracket[POSITIONS];
  uint8_t tie[POSITIONS];
} Initiative;
static void prepare_order(Battle *b, const Action *act, Initiative *key) {
  for (int p = 0; p < npos(b); p++) {
    Fighter *f = mon(b, p);
    int priority_value = 0;
    if (act && act[p].kind == ACT_MOVE && f->hp) {
      priority_value = 4 * priority(b, p, &act[p]);
      uint16_t move = pokemon_move(&f->p, forced_slot(b, p, act[p].index));
      bool quick = (item_effect(f) == ITEM_EFFECT_QUICK_CLAW && rng_percent(&b->rng, 20)) ||
                   (f->ability == ABILITY_QUICK_DRAW && !move_is_status(&move_info[move]) && rng_percent(&b->rng, 30));
      bool slow = f->ability == ABILITY_STALL ||
                  (f->ability == ABILITY_MYCELIUM_MIGHT && move && move_is_status(&move_info[move]));
      priority_value += quick ? 1 : slow ? -1 : 0;
    }
    key->bracket[p] = priority_value;
    int j = rng_below(&b->rng, p + 1);
    if (j != p) key->tie[p] = key->tie[j];
    key->tie[j] = p;
  }
}
static bool earlier(Battle *b, const Initiative *key, int p, int q) {
  if (key->bracket[p] != key->bracket[q]) return key->bracket[p] > key->bracket[q];
  unsigned x = battle_speed(b, p), y = battle_speed(b, q);
  return x == y ? key->tie[p] < key->tie[q] : (x > y) != (b->trick_room != 0);
}
static void next_actor(Battle *b, const Initiative *key, uint8_t *ord, int k) {
  int best = k;
  for (int j = k + 1; j < npos(b); j++)
    if (earlier(b, key, ord[j], ord[best])) best = j;
  uint8_t tmp = ord[k];
  ord[k] = ord[best];
  ord[best] = tmp;
}
static void order(Battle *b, const Action *act, uint8_t out[POSITIONS]) {
  Initiative key;
  prepare_order(b, act, &key);
  for (int k = 0; k < npos(b); k++)
    out[k] = k;
  for (int k = 0; k < npos(b); k++)
    next_actor(b, &key, out, k);
}

static void end_of_turn(Battle *b, const uint8_t *ord) {
  uint8_t w = weather(b);
  for (int k = 0; k < npos(b); k++) {
    int s = ord[k];
    Fighter *f = mon(b, s);
    Volatile *v = vol(b, s);
    uint16_t x = f->ability;
    if (!f->hp) continue;
    if(v->yawn && !--v->yawn && !f->status)give_status(b,s,STATUS_SLEEP,s^1);
    for(int j=0;j<4 && f->hp;j++){
      static const uint8_t types[]={TYPE_GRASS,TYPE_WATER,TYPE_FIRE,TYPE_ROCK};
      if(side_of(b,s)->residual[j] && !has_type(b,s,types[j]) && !magic_guard(b,s)){
        hurt(b,s,frac(f,6));fainted(b,s);
      }
    }
    if(!f->hp)continue;
    if(side_of(b,s)->sea && !has_type(b,s,TYPE_FIRE) && !magic_guard(b,s)){
      hurt(b,s,frac(f,8));if(fainted(b,s))continue;
    }
    if (w == WEATHER_SAND && !has_type(b, s, TYPE_ROCK) && !has_type(b, s, TYPE_GROUND) &&
        !has_type(b, s, TYPE_STEEL) && x != ABILITY_SAND_VEIL && x != ABILITY_SAND_RUSH && x != ABILITY_SAND_FORCE &&
        x != ABILITY_OVERCOAT && item_effect(f) != ITEM_EFFECT_SAFETY_GOGGLES && !magic_guard(b, s)) {
      say(b, s, L("{A} est blessé par la\ntempête de sable !", "{A} is buffeted\nby the sandstorm!"), "");
      hurt(b, s, frac(f, 16));
      if (fainted(b, s)) continue;
    }
    if (x == ABILITY_DRY_SKIN && (w == WEATHER_RAIN || w == WEATHER_SUN) && !magic_guard(b, s)) {
      if (w == WEATHER_RAIN)
        heal(b, s, frac(f, 8));
      else
        hurt(b, s, frac(f, 8));
      if (fainted(b, s)) continue;
    }
    if (b->terrain == TERRAIN_GRASSY && grounded(b, s) && f->hp < f->max_hp) heal(b, s, frac(f, 16));
    if (((w == WEATHER_RAIN && x == ABILITY_RAIN_DISH) || (w == WEATHER_SNOW && x == ABILITY_ICE_BODY)) &&
        f->hp < f->max_hp) {
      ability_says(b, s, L("{X} soigne\n{A} !", "{X} restored\n{A}'s HP!"));
      heal(b, s, frac(f, 16));
    }
    if (w == WEATHER_SUN && x == ABILITY_SOLAR_POWER && !magic_guard(b, s)) {
      hurt(b, s, frac(f, 8));
      if (fainted(b, s)) continue;
    }
    uint8_t ie = item_effect(f);
    if ((ie == ITEM_EFFECT_LEFTOVERS || (ie == ITEM_EFFECT_BLACK_SLUDGE && has_type(b, s, TYPE_POISON))) &&
        f->hp < f->max_hp) {
      heal(b, s, frac(f, 16));
      say(b, s, L("{A} récupère un peu\nde PV grâce à {X} !", "{A} restored a little\nHP using its {X}!"),
          item_names[f->p.item]);
    } else if (ie == ITEM_EFFECT_BLACK_SLUDGE && !has_type(b, s, TYPE_POISON) && !magic_guard(b, s)) {
      say(b, s, L("{A} est blessé\npar la BOUE NOIRE !", "{A} is hurt\nby the BLACK SLUDGE!"), "");
      hurt(b, s, frac(f, 8));
      if (fainted(b, s)) continue;
    }
    if (v->disable_turns && !--v->disable_turns) v->disabled_move = 0;
    if (v->silenced) v->silenced--;
    if (v->salt && !magic_guard(b, s)) {
      say(b, s, L("SALAISON blesse {A} !", "Salt Cure hurts {A}!"), "");
      hurt(b, s, frac(f, has_type(b, s, TYPE_STEEL) || has_type(b, s, TYPE_WATER) ? 4 : 8));
      if (fainted(b, s)) continue;
    }
    if (v->bind) {
      v->bind--;
      if (!magic_guard(b, s)) {
        hurt(b, s, frac(f, 8));
        if (fainted(b, s)) continue;
      }
    }
    if (v->seeded && mon(b, vs(b, s))->hp && !magic_guard(b, s)) {
      uint16_t lost = hurt(b, s, frac(f, 8));
      say(b, s, L("VAMPIGRAINE draine\nl'énergie de {A} !", "{A}'s health is\nsapped by LEECH SEED!"), "");
      heal(b, vs(b, s), lost);
      if (fainted(b, s)) continue;
    }
    if (f->status == STATUS_BURN || f->status == STATUS_POISON || f->status == STATUS_TOXIC) {
      bool poisoned = f->status != STATUS_BURN;
      if (poisoned && x == ABILITY_POISON_HEAL) {
        if (f->hp < f->max_hp)
          heal(b, s, frac(f, 8)), say(b, s, L("SOIN POISON soigne\n{A} !", "POISON HEAL restores\n{A}'s HP!"), "");
      } else if (!magic_guard(b, s)) {
        uint16_t dmg = f->status == STATUS_BURN ? frac(f, 16)
                       : f->status == STATUS_POISON
                           ? frac(f, 8)
                           : (uint16_t)(f->max_hp * f->status_turns / 16 ? f->max_hp * f->status_turns / 16 : 1);
        say(b, s,
            f->status == STATUS_BURN ? L("{A} souffre\nde sa brûlure !", "{A} is hurt\nby its burn!")
                                     : L("{A} souffre\ndu poison !", "{A} is hurt\nby poison!"),
            "");
        hurt(b, s, dmg);
        if (fainted(b, s)) continue;
      }
      if (f->status == STATUS_TOXIC && f->status_turns < 15) f->status_turns++;
    }
    if (v->cursed && !magic_guard(b, s)) {
      say(b, s, L("{A} est touché\npar la MALÉDICTION !", "{A} is afflicted\nby the CURSE!"), "");
      hurt(b, s, frac(f, 4));
      if (fainted(b, s)) continue;
    }
    if (f->status &&
        ((x == ABILITY_SHED_SKIN && rng_percent(&b->rng, 33)) || (x == ABILITY_HYDRATION && w == WEATHER_RAIN))) {
      set_status(b, s, STATUS_NONE);
      ability_says(b, s, L("{X} guérit\n{A} !", "{X} cured\n{A}!"));
    }
    if (f->status == STATUS_SLEEP && mon(b, vs(b, s))->ability == ABILITY_BAD_DREAMS && mon(b, vs(b, s))->hp &&
        !magic_guard(b, s)) {
      say(b, s, L("{A} fait un\nmauvais rêve !", "{A} is tormented\nby BAD DREAMS!"), "");
      hurt(b, s, frac(f, 8));
      if (fainted(b, s)) continue;
    }
    if (x == ABILITY_HEALER && f->hp && b->doubles && mon(b, s ^ 2)->hp && mon(b, s ^ 2)->status && rng_percent(&b->rng, 30))
      set_status(b, s ^ 2, STATUS_NONE);
    if (x == ABILITY_MOODY) {
      int up[5], down[5], nu = 0, nd = 0, pick = -1;
      for (int stat = 0; stat < 5; stat++)
        if (v->stage[stat] < 6) up[nu++] = stat;
      if (nu) pick = up[rng_below(&b->rng, nu)];
      for (int stat = 0; stat < 5; stat++)
        if (stat != pick && v->stage[stat] > -6) down[nd++] = stat;
      if (pick >= 0) change_stage(b, s, pick, 2, false);
      if (nd) change_stage(b, s, down[rng_below(&b->rng, nd)], -1, false);
    }
    if(x==ABILITY_HUNGER_SWITCH && f->p.species==SPECIES_MORPEKO_FULL_BELLY){
      f->hungry=!f->hungry;
      say(b,s,f->hungry?L("MORPEKO affamé !\nROUE LIBRE TÉNÈBRES","Hangry! Dark Aura Wheel"):L("MORPEKO rassasié !\nROUE LIBRE ÉLECTRIK","Full! Electric Aura Wheel"),"");
    }
    if (x == ABILITY_SPEED_BOOST && !v->joined) change_stage(b, s, STAGE_SPE, 1, false);
    if (!f->status && item_effect(f) == ITEM_EFFECT_TOXIC_ORB) give_status(b, s, STATUS_TOXIC, s);
    if (!f->status && item_effect(f) == ITEM_EFFECT_FLAME_ORB) give_status(b, s, STATUS_BURN, s);
    if (v->taunt && !--v->taunt) say(b, s, L("{A} n'est plus\nprovoqué.", "{A} shook off\nthe TAUNT!"), "");
    if (v->on_field < 255 && ++v->on_field == 5 && x == ABILITY_SLOW_START)
      say(b, s, L("{A} a trouvé\nson rythme !", "{A} finally got\nits act together!"), "");
  }
  for (int s = 0; s < 2; s++) {
    Side *sd = &b->side[s];
    if(!s && b->gravity)b->gravity--;
    if(sd->veil)sd->veil--;
    for(int j=0;j<4;j++)if(sd->residual[j])sd->residual[j]--;
    if(sd->sea)sd->sea--;
    if(sd->swamp)sd->swamp--;
    if(sd->rainbow)sd->rainbow--;
    sd->wide=sd->quick=false;
    if (sd->reflect && !--sd->reflect)
      say(b, s,
          s == SIDE_PLAYER ? L("Votre PROTECTION\ndisparaît.", "Your team's REFLECT\nwore off!")
                           : L("La PROTECTION ennemie\ndisparaît.", "The foe's REFLECT\nwore off!"),
          "");
    if (sd->light_screen && !--sd->light_screen)
      say(b, s,
          s == SIDE_PLAYER ? L("Votre MUR LUMIÈRE\ndisparaît.", "Your team's LIGHT SCREEN\nwore off!")
                           : L("Le MUR LUMIÈRE ennemi\ndisparaît.", "The foe's LIGHT SCREEN\nwore off!"),
          "");
    if (sd->tailwind && !--sd->tailwind)
      say(b, s,
          s == SIDE_PLAYER ? L("Votre VENT ARRIÈRE\nretombe.", "Your team's TAILWIND\npetered out!")
                           : L("Le VENT ARRIÈRE ennemi\nretombe.", "The foe's TAILWIND\npetered out!"),
          "");
    for (int k = 0; k < 2; k++)
      sd->v[k].flinch = sd->v[k].protecting = sd->v[k].fresh = sd->v[k].moved = sd->v[k].berserk = false;
  }
  if (b->terrain && !--b->terrain_turns) {
    b->terrain = TERRAIN_NONE;
    push(b, EV_TERRAIN, SIDE_PLAYER, TERRAIN_NONE);
    say(b, SIDE_PLAYER, L("Le champ disparaît.", "The terrain returned\nto normal."), "");
  }
  if (b->trick_room && !--b->trick_room)
    say(b, SIDE_PLAYER,
        L("Les dimensions tordues\nredeviennent normales !", "The twisted dimensions\nreturned to normal!"), "");
  if (b->weather && b->weather_turns && !--b->weather_turns) {
    say(b, SIDE_PLAYER, weather_end[lang][b->weather], "");
    b->weather = WEATHER_NONE;
  }
}

/* ------------------------------------------------------------------------- interface */

static void init_side(Side *sd, const Team *t, bool mega) {
  memset(sd, 0, sizeof *sd);
  sd->count = t->count;
  sd->mega_allowed = mega;
  for (int i = 0; i < t->count; i++) {
    Fighter *f = &sd->team[i];
    f->p = t->mon[i];
    for (int k = 0; k < NUM_STATS; k++)
      f->stat[k] = pokemon_stat(&f->p, (uint8_t)k);
    f->hp = f->max_hp = f->stat[STAT_HP];
    for (int k = 0; k < MOVES_MAX; k++) {
      uint16_t mv = pokemon_move(&f->p, (uint8_t)k);
      f->pp[k] = mv ? (uint8_t)move_info[mv].pp : 0;
    }
    f->ability = pokemon_ability(&f->p);
    battle_form(f, false);
  }
}

void battle_start(Battle *b, const Team *player, const Team *foe, const char *foe_name, uint32_t seed, bool player_mega,
                  bool foe_mega) {
  battle_start_ex(b, player, foe, foe_name, seed, player_mega, foe_mega, false);
}

void battle_start_ex(Battle *b, const Team *player, const Team *foe, const char *foe_name, uint32_t seed,
                     bool player_mega, bool foe_mega, bool doubles) {
  memset(b, 0, sizeof *b);
  mold = -1;
  b->acting = b->target = -1;
  b->rng = seed ? seed : 1;
  bool wild = !foe_name; /* un Pokémon sauvage, sans dresseur */
  b->foe_name = wild ? L("Le POKéMON", "The POKéMON") : foe_name;
  b->doubles = doubles && !wild && player->count >= 2 && foe->count >= 2;
  init_side(&b->side[SIDE_PLAYER], player, player_mega);
  init_side(&b->side[SIDE_FOE], foe, foe_mega);
  for (int s = 0; s < 2; s++)
    b->side[s].slots = b->doubles ? 2 : 1, b->side[s].active[1] = b->doubles;
  if (wild) { /* raid : un légendaire géant */
    Fighter *f = &b->side[SIDE_FOE].team[0];
    b->raid = true;
    f->hp = f->max_hp = (uint16_t)(f->max_hp * 4);
    for (int k = STAT_ATK; k < NUM_STATS; k++)
      f->stat[k] = (uint16_t)(f->stat[k] * 5 / 4);
  }
  for (int s = 0; s < npos(b); s++)
    reset_types(b, s);
  if (!wild) say(b, SIDE_FOE, L("{X} veut\nse battre !", "{X}\nwould like to battle!"), foe_name);
  /* les talents d'entrée agissent dans l'ordre de Vitesse, une fois tous les Pokémon sur le terrain */
  static const uint8_t intro[POSITIONS] = {1, 3, 0, 2};
  for (int k = 0; k < POSITIONS; k++) {
    int s = intro[k];
    if (s >= npos(b)) continue;
    vol(b, s)->fresh = true;
    illusion(b,s);
    say(b, s,
        POS_SIDE(s) == SIDE_PLAYER ? L("Vas-y ! {A} !", "Go! {A}!")
        : wild                     ? L("Un {X} géant\napparaît ! (PV ×4)", "A giant {X}\nappeared! (HP ×4)")
                                   : L("{X} envoie\n{A} !", "{X} sent\nout {A}!"),
        wild ? species_name(mon(b, s)->p.species) : foe_name);
    send_out(b,s,side_of(b,s)->active[POS_SLOT(s)]);
    push(b, EV_HP, s, mon(b, s)->hp);
  }
  for (int k = 0; k < POSITIONS; k++)
    if (intro[k] < npos(b)) form_change(b, intro[k]);
  uint8_t ord[POSITIONS];
  for (int s = 0; s < npos(b); s++)
    hp_form(b, s);
  order(b, NULL, ord);
  for (int k = 0; k < npos(b); k++)
    entry_ability(b, ord[k]);
  field_types(b);
  update_result(b);
}

void battle_turn_all(Battle *b, const Action act[POSITIONS]) {
  b->nevents = 0;
  if (b->result) return;
  b->z_user[0] = b->z_user[1] = -1;
  b->turn++;
  b->previous_attack = 0;
  if (!b->echoed) b->echo_power = 0;
  b->echoed = false;
  for (int k = 0; k < 2; k++) {
    b->side[k].retaliate = b->side[k].ally_fell;
    b->side[k].ally_fell = false;
  }
  int n = npos(b);
  for (int p = 0; p < n; p++) {
    Volatile *v = vol(b, p);
    v->redirect=0;v->helping=false;
    v->hit_by = 0;
    v->dropped = v->damaged = v->joined = false;
    b->act[p] = act[p];
  }
  uint8_t ord[POSITIONS];
  order(b, NULL, ord);
  for (int k = 0; k < n; k++) { /* les changements passent avant les attaques */
    int s = ord[k];
    if (act[s].kind == ACT_SWITCH && mon(b, s)->hp && !battle_forced_move(b, s) &&
        can_enter(side_of(b, s), act[s].index)) {
      enter(b, s, act[s].index, false, false);
      vol(b, s)->moved = true;
    }
  }
  for (int k = 0; k < n; k++) { /* puis les Méga-Évolutions, avant les attaques */
    int s = ord[k];
    if (act[s].kind == ACT_MOVE && act[s].mega && !vol(b, s)->moved && mon(b, s)->hp) mega_evolve(b, s);
  }
  /* Bec-Canon chauffe avant les attaques, jusqu'à la tentative du lanceur. */
  for (int s = 0; s < n; s++) {
    Volatile *v = vol(b, s);
    if (act[s].kind != ACT_MOVE || v->moved || v->recharge || !mon(b, s)->hp) continue;
    uint8_t slot = forced_slot(b, s, act[s].index);
    v->heating_beak = slot < MOVES_MAX && pokemon_move(&mon(b, s)->p, slot) == MOVE_BEAK_BLAST &&
                      battle_can_move(b, s, slot);
  }
  Initiative key;
  prepare_order(b, b->act, &key);
  for (int k = 0; k < n; k++) {
    /* Les autres Chant Canon passent immédiatement après le premier. */
    if (b->round_started) {
      for (int j = k; j < n; j++) {
        int q = ord[j];
        if (act[q].kind != ACT_MOVE || vol(b, q)->moved || !mon(b, q)->hp) continue;
        unsigned slot = forced_slot(b, q, act[q].index);
        if (slot < MOVES_MAX && pokemon_move(&mon(b, q)->p, slot) == MOVE_ROUND)
          key.bracket[q] = 100;
      }
    }
    next_actor(b, &key, ord, k);
    int s = ord[k];
    bool wants_move = act[s].kind == ACT_MOVE || battle_forced_move(b, s);
    if (wants_move && !vol(b, s)->moved && mon(b, s)->hp && !b->result) run_move(b, s, act[s].index, act[s].target);
    if(b->waiting){
      int q=s^2;
      unsigned t=pledge_type(pokemon_move(&mon(b,q)->p,forced_slot(b,q,act[q].index)));
      unsigned u=b->waiting;b->waiting=0;
      b->combo=(u==TYPE_WATER || t==TYPE_WATER)?((u==TYPE_GRASS || t==TYPE_GRASS)?TYPE_GRASS:TYPE_WATER):TYPE_FIRE;
      run_move(b,q,act[q].index,act[q].target);
      b->combo=0;
    }
    field_types(b);
    update_result(b);
  }
  b->round_started = false;
  b->ion_deluge = false;
  for (int s = 0; s < n; s++) vol(b, s)->heating_beak = false;
  if (!b->result) {
    order(b, NULL, ord);
    end_of_turn(b, ord);
    /* Le recul, la météo et les statuts peuvent aussi faire franchir le seuil. */
    for(int k=0;k<n;k++) {
      int s=ord[k];
      Fighter *f=mon(b,s);
      if(!vol(b,s)->retreat) continue;
      vol(b,s)->retreat=false;
      int next=other_alive(b,s,-1);
      if(next>=0 && f->hp && f->hp*2<=f->max_hp &&
         (f->ability==ABILITY_EMERGENCY_EXIT || f->ability==ABILITY_WIMP_OUT)){
        ability_says(b,s,L("{X} de {A} !","{A}'s {X}!"));
        enter(b,s,next,false,false);
      }
    }
    for (int s = 0; s < n; s++) {
      Volatile *v = vol(b, s);
      Fighter *f = mon(b, s);
      unsigned it = item_effect(f);
      if (f->max_turns && !--f->max_turns) resize_max(b,s,false);
      if (v->uproar && !--v->uproar && f->ability != ABILITY_GORILLA_TACTICS &&
          !(it >= ITEM_EFFECT_CHOICE_ATK && it <= ITEM_EFFECT_CHOICE_SPE)) v->locked_slot = 0;
    }
    field_types(b);
  }
  if (!b->result)
    for (int s = 0; s < npos(b); s++)
      hp_form(b, s);
  update_result(b);
}

void battle_turn(Battle *b, Action player, Action foe) {
  Action act[POSITIONS] = {player, foe, player, foe};
  battle_turn_all(b, act);
}

bool battle_must_replace(const Battle *b, int s) {
  const Side *sd = &b->side[POS_SIDE(s)];
  if (b->result || s >= battle_positions(b) || sd->team[sd->active[POS_SLOT(s)]].hp) return false;
  for (uint8_t i = 0; i < sd->count; i++)
    if (can_enter(sd, i)) return true;
  return false;
}

void battle_send(Battle *b, int s, uint8_t index) {
  b->nevents = 0;
  if (!can_enter(side_of(b, s), index)) return;
  enter(b, s, index, false, true);
  update_result(b);
}

bool battle_can_move(const Battle *b, int s, uint8_t slot) {
  const Fighter *f = battle_active((Battle *)b, s);
  const Volatile *v = battle_vol((Battle *)b, s);
  uint16_t move = pokemon_move(&f->p, slot);
  if(f->max_turns)return move && f->pp[slot] && !((v->taunt || item_effect(f)==ITEM_EFFECT_ASSAULT_VEST) && move_is_status(&move_info[move]));
  if(v->torment && !f->max_turns && v->last_move==move)return false;
  if (!move || !f->pp[slot] || (v->disable_turns && v->disabled_move == move) ||
      (v->silenced && move_info[move].sound) || (move == MOVE_GIGATON_HAMMER && v->last_move == move))
    return false;
  if ((v->taunt || item_info[f->p.item].effect == ITEM_EFFECT_ASSAULT_VEST) && move_is_status(&move_info[move]))
    return false;
  return !v->locked_slot || v->locked_slot == slot + 1;
}

bool battle_can_switch(const Battle *b, int s, uint8_t index) {
  const Side *sd = &b->side[POS_SIDE(s)];
  bool shed = item_info[battle_active((Battle *)b, s)->p.item].effect == ITEM_EFFECT_SHED_SHELL;
  return can_enter(sd, index) && (shed || !trapped(b, s)) && !battle_forced_move(b, s);
}

bool battle_forced_move(const Battle *b, int s) {
  const Volatile *v = battle_vol((Battle *)b, s);
  return v->recharge || v->charging || v->rampage || v->rollout || v->uproar;
}
