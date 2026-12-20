#include "game/ai.h"
#include "core/rng.h"
#include "data.h"

static Fighter *active(Battle *b, int s) { return battle_active(b, s); }
static Volatile *vol(Battle *b, int s) { return battle_vol(b, s); }

/* L'adversaire d'en face pour la position s (l'autre s'il est K.O., en duo). */
static int facing(Battle *b, int s) {
  int f = s ^ 1;
  if (b->doubles && !active(b, f)->hp && active(b, f ^ 2)->hp) f ^= 2;
  return f;
}

static int boosts(const Volatile *v) {
  int sum = 0;
  for (int k = 0; k < STAGE_ACC; k++) sum += v->stage[k];
  return sum;
}

/* Les plus gros dégâts que la position `from` peut faire à la position `to` ce tour-ci. */
static uint16_t best_damage(Battle *b, int from, int to) {
  Fighter *f = active(b, from);
  uint16_t best = 0;
  for (uint8_t k = 0; k < MOVES_MAX; k++) {
    uint16_t move = pokemon_move(&f->p, k);
    if (!move || !battle_can_move(b, from, k) || move_is_status(&move_info[move]))
      continue;
    uint8_t eff;
    uint16_t d = battle_estimate_at(b, from, to, move, 92, &eff);
    if (d > best) best = d;
  }
  return best;
}

static bool team_statused(const Side *sd) {
  for (int i = 0; i < sd->count; i++)
    if (sd->team[i].hp && sd->team[i].status) return true;
  return false;
}

/* Les équipiers debout qui ne sont pas sur le terrain. */
static int alive_others(const Side *sd) {
  int n = 0;
  for (int i = 0; i < sd->count; i++) n += !battle_on_field(sd, i) && sd->team[i].hp;
  return n;
}

static bool team_has_ability(const Side *sd, uint16_t a1, uint16_t a2) {
  for (int i = 0; i < sd->count; i++)
    if (sd->team[i].hp && (sd->team[i].ability == a1 || sd->team[i].ability == a2)) return true;
  return false;
}

/* Vitesse moyenne de l'équipe (pour Distorsion et Vent Arrière). */
static int team_speed(const Side *sd) {
  int sum = 0, n = 0;
  for (int i = 0; i < sd->count; i++)
    if (sd->team[i].hp) sum += sd->team[i].stat[STAT_SPE], n++;
  return n ? sum / n : 0;
}

static bool is_boost(uint8_t e) {
  return (e >= EFFECT_U_ATK_UP && e <= EFFECT_SHELL_SMASH) || e == EFFECT_BELLY_DRUM || e == EFFECT_CURSE;
}

/* Note d'une attaque de statut dans la situation présente. */
static int status_score(Battle *b, int s, const MoveInfo *m, bool safe) {
  int o = facing(b, s);
  Fighter *me = active(b, s), *foe = active(b, o);
  Side *ms = &b->side[POS_SIDE(s)], *fs = &b->side[POS_SIDE(o)];
  Volatile *mv = vol(b, s), *fv = vol(b, o);
  int hp_pct = me->hp * 100 / me->max_hp;
  uint8_t e = m->effect;
  if (b->foe_skill>=5 && !battle_status_viable(b,s,o,(uint16_t)(m-move_info))) return -60;
  if (is_boost(e) && e != EFFECT_BELLY_DRUM) return safe && hp_pct > 55 && boosts(mv) < 4 ? 75 - boosts(mv) * 12 : 2;
  switch (e) {
    case EFFECT_HELPING_HAND: return b->doubles && active(b,s^2)->hp && hp_pct<45 ? 48:0;
    case EFFECT_FOLLOW_ME: case EFFECT_RAGE_POWDER: return b->doubles && active(b,s^2)->hp && hp_pct>60 && active(b,s^2)->hp*2<active(b,s^2)->max_hp ? 64:0;
    case EFFECT_WIDE_GUARD: case EFFECT_QUICK_GUARD:
      if(b->doubles && active(b,s^2)->hp && mv->last_move!=m-move_info){
        for(int q=(s^1)&1;q<4;q+=2)if(active(b,q)->hp && vol(b,q)->last_move){
          const MoveInfo *prev=&move_info[vol(b,q)->last_move];
          if(e==EFFECT_WIDE_GUARD?prev->spread:move_priority(prev)>0)return 57;
        }
      }
      return 0;
    case EFFECT_BELLY_DRUM: return safe && hp_pct > 80 && mv->stage[STAGE_ATK] < 2 ? 85 : 0;
    case EFFECT_HEAL_HALF:
    case EFFECT_HEAL_WEATHER: return hp_pct < 45 ? 95 : hp_pct < 65 ? 35 : 0;
    case EFFECT_REST: return hp_pct < 35 || (me->status && hp_pct < 60) ? 85 : 0;
    case EFFECT_SLEEP:
    case EFFECT_PARALYZE:
    case EFFECT_BURN:
    case EFFECT_POISON:
    case EFFECT_BADLY_POISON:
      if (foe->status || fv->substitute) return 0;
      if (e == EFFECT_SLEEP) return 85;
      if (e == EFFECT_BURN) return foe->stat[STAT_ATK] > foe->stat[STAT_SPA] ? 75 : 40;
      if (e == EFFECT_PARALYZE) return foe->stat[STAT_SPE] > me->stat[STAT_SPE] ? 70 : 45;
      return foe->max_hp >= 150 ? 65 : 45;
    case EFFECT_CONFUSE: return fv->confused || fv->substitute ? 0 : 30;
    case EFFECT_LEECH_SEED: return fv->seeded || fv->type[0] == TYPE_GRASS || fv->type[1] == TYPE_GRASS ? 0 : 50;
    case EFFECT_SPIKES: return fs->spikes < 3 && alive_others(fs) ? 30 + 12 * alive_others(fs) : 0;
    case EFFECT_TOXIC_SPIKES: return fs->toxic_spikes < 2 && alive_others(fs) ? 25 + 10 * alive_others(fs) : 0;
    case EFFECT_STEALTH_ROCK: return !fs->stealth_rock && alive_others(fs) ? 45 + 12 * alive_others(fs) : 0;
    case EFFECT_SUBSTITUTE: return !mv->substitute && hp_pct > 55 ? 40 : 0;
    case EFFECT_PROTECT: return mv->protect_chain ? 0 : (fv->seeded || foe->status == STATUS_TOXIC) ? 45 : 10;
    case EFFECT_REFLECT: return ms->reflect ? 0 : foe->stat[STAT_ATK] >= foe->stat[STAT_SPA] ? 40 : 10;
    case EFFECT_LIGHT_SCREEN: return ms->light_screen ? 0 : foe->stat[STAT_SPA] > foe->stat[STAT_ATK] ? 40 : 10;
    case EFFECT_RAIN: return b->weather != WEATHER_RAIN && team_has_ability(ms, ABILITY_SWIFT_SWIM, ABILITY_RAIN_DISH) ? 80 : 10;
    case EFFECT_SUN: return b->weather != WEATHER_SUN && team_has_ability(ms, ABILITY_CHLOROPHYLL, ABILITY_SOLAR_POWER) ? 80 : 10;
    case EFFECT_SAND: return b->weather != WEATHER_SAND && team_has_ability(ms, ABILITY_SAND_RUSH, ABILITY_SAND_FORCE) ? 60 : 8;
    case EFFECT_HAIL: return b->weather != WEATHER_SNOW ? 15 : 0;
    case EFFECT_BATON_PASS: return boosts(mv) >= 2 && alive_others(ms) ? 90 : 0;
    case EFFECT_ROAR:
    case EFFECT_HAZE: return boosts(fv) >= 2 ? 85 : 2;
    case EFFECT_HEAL_BELL: return team_statused(ms) ? 60 : 0;
    case EFFECT_TAUNT: return fv->taunt ? 0 : 20;
    case EFFECT_TRICK_ROOM: return !b->trick_room && team_speed(ms) * 4 < team_speed(fs) * 3 ? 80 : 0;
    case EFFECT_TAILWIND: return !ms->tailwind && alive_others(ms) ? 45 : 0;
    case EFFECT_T_ATK_DOWN2:
    case EFFECT_T_DEF_DOWN2:
    case EFFECT_T_SPD_DOWN2: return safe ? 25 : 5;
  }
  return 5;
}

/* L'équipier qui résiste le mieux aux attaques de l'adversaire (et à son type), ou -1. */
static int best_switch(Battle *b, int s, int *worst_eff) {
  Side *sd = &b->side[POS_SIDE(s)];
  Fighter *foe = active(b, facing(b, s));
  int best = -1, best_eff = 999;
  for (uint8_t i = 0; i < sd->count; i++) {
    if (!battle_can_switch(b, s, i)) continue;
    const Fighter *f = &sd->team[i];
    int eff = 0;
    for (uint8_t k = 0; k < MOVES_MAX; k++) {
      uint16_t mv = pokemon_move(&foe->p, k);
      if (mv && !move_is_status(&move_info[mv])) {
        int e = battle_effectiveness((uint8_t)move_info[mv].type, f);
        if (e > eff) eff = e;
      }
    }
    if (f->hp * 2 < f->max_hp) eff += 16; /* mieux vaut un équipier en forme */
    if (eff < best_eff) best_eff = eff, best = i;
  }
  *worst_eff = best_eff;
  return best;
}

static Action choose(Battle *b, int side) {
  int o = facing(b, side);
  Fighter *me = active(b, side), *foe = active(b, o);
  Side *mine = &b->side[POS_SIDE(side)];
  uint8_t skill = b->foe_skill > 10 ? 10 : b->foe_skill;
  uint8_t usable[MOVES_MAX], n = 0;
  bool mega = battle_can_mega(b, side) >= 0; /* l'IA méga-évolue dès qu'elle le peut */
  for (uint8_t k = 0; k < MOVES_MAX; k++)
    if (battle_can_move(b, side, k)) usable[n++] = k;
  if (!n || battle_forced_move(b, side)) return (Action){ACT_MOVE, 0, 0, false, (uint8_t)o};
  bool enhanced=me->max_turns || (mega && (b->power==POWER_MAX || b->power==POWER_Z));
  if (!b->turn && side==SIDE_FOE && b->foe_opening) {
    uint16_t op=b->foe_opening;
    bool redundant=(op==MOVE_RAIN_DANCE && b->weather==WEATHER_RAIN) ||
                   (op==MOVE_SUNNY_DAY && b->weather==WEATHER_SUN) ||
                   (op==MOVE_TRICK_ROOM && team_speed(mine)>=team_speed(&b->side[SIDE_PLAYER]));
    for(int j=0;!redundant && j<n;j++)
      if(pokemon_move(&me->p,usable[j])==op)
        return (Action){ACT_MOVE,usable[j],(uint8_t)ai_replacement(b,side),mega && !enhanced,(uint8_t)o};
  }
  if (rng_percent(&b->rng, (10u - skill) * 6u)) return (Action){ACT_MOVE, usable[rng_below(&b->rng, n)], 0, mega, (uint8_t)o};

  /* Sans coup efficace, privilégier les dégâts indirects, puis une relève
   * capable de percer Garde Mystik. En duo, on peut viser le partenaire. */
  if (skill>=5 && !b->doubles && foe->ability==ABILITY_WONDER_GUARD && !best_damage(b,side,o)) {
    for(int j=0;j<n;j++) {
      const MoveInfo *m=&move_info[pokemon_move(&me->p,usable[j])];
      if(move_is_status(m) && (m->effect==EFFECT_BURN || m->effect==EFFECT_POISON ||
          m->effect==EFFECT_BADLY_POISON || m->effect==EFFECT_LEECH_SEED)
         && status_score(b,side,m,true)>0)
        return (Action){ACT_MOVE,usable[j],0,mega,(uint8_t)o};
    }
    for(int i=0;i<mine->count;i++) {
      if(!battle_can_switch(b,side,i)) continue;
      const Fighter *candidate=&mine->team[i];
      for(int k=0;k<MOVES_MAX;k++) {
        uint16_t mv=pokemon_move(&candidate->p,k);
        if(mv && candidate->pp[k] && !move_is_status(&move_info[mv]) &&
           battle_effectiveness(move_info[mv].type,foe)>16)
          return (Action){ACT_SWITCH,(uint8_t)i,0,false,(uint8_t)o};
      }
    }
  }
  uint16_t threat = best_damage(b, o, side);
  if (b->doubles && active(b, o ^ 2)->hp) {
    uint16_t t2 = best_damage(b, o ^ 2, side);
    if (t2 > threat) threat = t2;
  }
  uint32_t own_speed = battle_speed(b, side), foe_speed = battle_speed(b, o);
  bool slower = b->trick_room ? own_speed > foe_speed : own_speed < foe_speed;
  bool safe = threat * 3 < me->hp; /* l'adversaire ne fait pas plus d'un tiers des PV restants */

  /* Sauver le cristal si une capacité précise suffit déjà à mettre K.O. */
  if(skill>=7 && mega && b->power==POWER_Z && !b->doubles) {
    for(int j=0;j<n;j++){
      int id=pokemon_move(&me->p,usable[j]);
      const MoveInfo *m=&move_info[id];
      uint8_t eff;
      if(move_is_status(m) || (m->accuracy && m->accuracy<100) || m->effect==EFFECT_CHARGE ||
         m->effect==EFFECT_SOLAR || m->effect==EFFECT_EXPLODE || m->effect==EFFECT_FAKE_OUT ||
         m->effect==EFFECT_SUCKER_PUNCH) continue;
      if(battle_estimate_at(b,side,o,id,85,&eff)>=foe->hp) {mega=enhanced=false;break;}
    }
  }

  /* menacé de K.O. sans pouvoir le rendre : changer pour un équipier qui résiste */
  if (skill >= 5 && !mega && threat >= me->hp && slower && best_damage(b, side, o) < foe->hp && !vol(b, side)->substitute) {
    int worst, i = best_switch(b, side, &worst);
    if (i >= 0 && worst <= 8 && rng_percent(&b->rng, skill * 8u)) return (Action){ACT_SWITCH, (uint8_t)i, 0, false, (uint8_t)o};
  }

  int best_score = -1000;
  uint8_t pick = usable[0], aim = (uint8_t)o;
  for (uint8_t j = 0; j < n; j++) {
    uint16_t move = pokemon_move(&me->p, usable[j]);
    const MoveInfo *m = &move_info[move];
    uint8_t e = m->effect;
    bool use=mega && (b->power!=POWER_Z || z_match(&me->p,me->p.item,move));
    enhanced=me->max_turns || (use && (b->power==POWER_MAX || b->power==POWER_Z));
    int score = -1000, target = o;
    if (move_is_status(m)) {
      score = status_score(b, side, m, safe);
      if(skill>=6 && score>0 && m->accuracy) score=score*m->accuracy/100;
      if(skill>=6 && !safe && slower && threat>=me->hp && move_priority(m)<=0 && score>0)
        score/=4;
    } else {
      /* chaque adversaire debout (en duo) ; une attaque de zone les touche tous, à 75 % */
      int zone = 0;
      for (int q = POS_SIDE(side) ^ 1; q < battle_positions(b); q += 2) {
        Fighter *t = active(b, q);
        if (!t->hp) continue;
        int sc;
        uint8_t eff;
        uint32_t d = power_estimate(b, side, q, move, 92, &eff, use);
        unsigned accuracy=enhanced || !m->accuracy ? 100 : m->accuracy;
        if (!d) {
          sc = -50;
        } else {
          sc = (int)(d * 100 / t->hp);
          if (sc > 100) sc = 100;
          if (d>=t->hp) {
            bool first=(battle_speed(b,side)>battle_speed(b,q)) != !!b->trick_room;
            bool sash=t->hp==t->max_hp && (t->p.item==ITEM_FOCUS_SASH || t->ability==ABILITY_STURDY);
            if (!sash) sc+=60+(!enhanced && move_priority(m)>0 && !first ? 40:0);
            if (skill>=7 && !sash && first) sc+=15;
          }
          if(skill>=6 && !enhanced) {
            /* Un coup prioritaire peut sauver un tour même sans K.O. */
            if(move_priority(m)>0 && slower && threat>=me->hp) sc+=55;
            if(m->effect==EFFECT_FAKE_OUT && !vol(b,side)->fresh) sc=-50;
            if(m->effect==EFFECT_EXPLODE && !alive_others(mine)) sc=-50;
            if(m->effect==EFFECT_RECHARGE && alive_others(&b->side[POS_SIDE(q)])) sc-=25;
          }
          sc=sc*accuracy/100;
          if (skill>=6 && !enhanced && (e==EFFECT_CHARGE || e==EFFECT_SOLAR) &&
              me->p.item!=ITEM_POWER_HERB && !(e==EFFECT_SOLAR && b->weather==WEATHER_SUN)) sc/=2;
          if (!enhanced && e == EFFECT_RECHARGE && d < t->hp) sc -= 30;
          if (!enhanced && e == EFFECT_EXPLODE) sc = d >= t->hp && alive_others(mine) ? sc : sc / 4;
          if (!enhanced && (e == EFFECT_U_SPA_DOWN2 || e == EFFECT_RECOIL3 || e == EFFECT_RECOIL2) && d < t->hp) sc -= 10;
        }
        if (sc>0) zone += sc;
        if (sc > score) score = sc, target = q;
      }
      if (b->doubles && m->spread && !enhanced) {
        score = zone;
        int ally = side ^ 2;
        if (m->spread == 2 && active(b, ally)->hp) { /* Séisme : le partenaire aussi */
          uint8_t eff;
          uint32_t d = battle_estimate_at(b, side, ally, move, 92, &eff);
          score -= (int)(d * 150 / active(b, ally)->hp);
        }
      }
      if (!enhanced && e == EFFECT_FAKE_OUT) score = vol(b, side)->fresh ? score + 40 : -50;
      if (!enhanced && e == EFFECT_SUCKER_PUNCH) score = score * 2 / 3; /* échoue contre une attaque de statut */
      if (e == EFFECT_RAPID_SPIN && (mine->spikes || mine->stealth_rock)) score += 30;
      if (e == EFFECT_DRAIN && me->hp * 2 < me->max_hp) score += 15;
      if (e == EFFECT_PIVOT && !safe && alive_others(mine)) score += 20;
      if (e == EFFECT_CRASH) score = score * 9 / 10;
    }
    /* un peu de hasard, d'autant moins que le dresseur est fort */
    score = score * (100 + (int)rng_below(&b->rng, 4u * (10u - skill) + 1)) / 100;
    if (!j || score > best_score) best_score = score, pick = usable[j], aim = (uint8_t)target;
  }
  if(b->power==POWER_Z && !z_match(&me->p,me->p.item,pokemon_move(&me->p,pick)))mega=false;
  if(b->power==POWER_MAX && move_is_status(&move_info[pokemon_move(&me->p,pick)]))mega=false;
  return (Action){ACT_MOVE, pick, (uint8_t)ai_replacement(b, side), mega, aim};
}

/* Estimate damage as a percentage of remaining HP without staging a switch. */
static int matchup(const Fighter *a,const Fighter *d,uint16_t move){
  const MoveInfo *m=&move_info[move];
  const SpeciesInfo *sp=pokemon_species(&a->p);
  int atk=a->stat[m->special?STAT_SPA:STAT_ATK],def=d->stat[m->special?STAT_SPD:STAT_DEF];
  int base=22*m->power*atk/(50*(def?def:1))+2;
  if(sp->type1==m->type || sp->type2==m->type) base+=base/2;
  int hit=base*battle_effectiveness(m->type,d)/16;
  if(m->type==TYPE_GROUND && d->ability==ABILITY_LEVITATE) return 0;
  int pct=hit*92/(d->hp?d->hp:1);
  if(pct>110)pct=110;
  return pct*(m->accuracy?m->accuracy:100)/100;
}

uint8_t ai_replacement(const Battle *cb, int side) {
  Battle *b = (Battle *)cb;
  const Side *sd = &b->side[POS_SIDE(side)];
  const Fighter *foe = active(b, facing(b, side));
  int best = -1, best_score = 0;
  for (uint8_t i = 0; i < sd->count; i++) {
    const Fighter *f = &sd->team[i];
    if (!f->hp || battle_on_field(sd, i)) continue;
    /* son meilleur coup contre l'adversaire, moins le pire coup de l'adversaire contre lui */
    int attack = 0, danger = 0;
    for (uint8_t k = 0; k < MOVES_MAX; k++) {
      uint16_t mv = pokemon_move(&f->p, k);
      if (mv && !move_is_status(&move_info[mv])) {
        int e = b->foe_skill>=6 ? matchup(f,foe,mv) : battle_effectiveness((uint8_t)move_info[mv].type, foe) * move_info[mv].power;
        if (e > attack) attack = e;
      }
      uint16_t fm = pokemon_move(&foe->p, k);
      if (fm && !move_is_status(&move_info[fm])) {
        int e = b->foe_skill>=6 ? matchup(foe,f,fm) : battle_effectiveness((uint8_t)move_info[fm].type, f) * move_info[fm].power;
        if (e > danger) danger = e;
      }
    }
    int score = attack - danger + f->hp * 100 / f->max_hp;
    if(b->foe_skill>=6){
      bool first=b->trick_room ? f->stat[STAT_SPE]<foe->stat[STAT_SPE] : f->stat[STAT_SPE]>foe->stat[STAT_SPE];
      score=attack-danger+f->hp*20/f->max_hp+(first?25:0);
      if(first && attack>=100)score+=120;
      if(!first && danger>=100)score-=90;
    }
    if (best < 0 || score > best_score) best_score = score, best = i;
  }
  return (uint8_t)(best < 0 ? sd->active[POS_SLOT(side)] : best);
}

/* Compare the chosen attack with and without the once-per-battle power. */
static int value_of_power(Battle *b,int s,Action a){
  if(!a.mega || a.kind!=ACT_MOVE || !battle_alive(b,s))return 0;
  Fighter *me=active(b,s);
  int m=pokemon_move(&me->p,a.index);
  if(!m || (b->power==POWER_Z && !z_match(&me->p,me->p.item,m)))return 0;
  if(b->power==POWER_MEGA)return 100;
  int q=a.aim;
  if(q>=battle_positions(b) || POS_SIDE(q)==POS_SIDE(s) || !battle_alive(b,q))q=facing(b,s);
  if(!battle_alive(b,q))return 0;
  Fighter *target=active(b,q);
  bool status=move_is_status(&move_info[m]);
  if(status && b->power==POWER_MAX)return 0;
  if(status && b->power==POWER_Z)return 55;
  Side *side=&b->side[POS_SIDE(s)];
  bool reserve=alive_others(side)>0;
  int future=0;
  for(int j=0;j<side->count;j++){
    Fighter *f=&side->team[j];
    if(!f->hp || battle_on_field(side,j))continue;
    for(int k=0;k<4;k++){
      int id=pokemon_move(&f->p,k);
      const MoveInfo *mv=&move_info[id];
      if(!id || !f->pp[k] || move_is_status(mv))continue;
      if(b->power==POWER_Z && !z_match(&f->p,f->p.item,id))continue;
      int score=mv->power*battle_effectiveness(mv->type,target)/32;
      if(b->power==POWER_TERA && mv->type!=tera_type(&f->p))score/=2;
      score=score*f->hp/f->max_hp;
      if(score>future)future=score;
    }
  }
  uint8_t eff;
  int normal=status?0:battle_estimate_at(b,s,q,m,85,&eff);
  int boosted=status?0:power_estimate(b,s,q,m,85,&eff,true);
  bool lethal=normal>=target->hp && (!move_info[m].accuracy || move_info[m].accuracy==100);
  int gain=(boosted-normal)*100/target->hp;
  if(!lethal && boosted>=target->hp)gain+=80;
  if(b->power==POWER_Z)return lethal || !boosted || (boosted<target->hp && future>40+gain)?0:40+gain;
  int danger=best_damage(b,q,s);
  if(b->power==POWER_TERA){
    if(!lethal && boosted>=target->hp)return 110;
    int type=tera_type(&me->p);
    for(int k=0;k<4;k++){
      int id=pokemon_move(&target->p,k);
      if(!id || !target->pp[k] || move_is_status(&move_info[id]))continue;
      int t=move_info[id].type;
      if(type_effect(t,type)<EFF_NORMAL && battle_effectiveness(t,me)>16 &&
         battle_estimate_at(b,q,s,id,92,&eff)*2>=me->hp)return 110;
    }
    return !lethal && gain>=18 && gain>=future?gain:0;
  }
  if(!boosted)return 0;
  if(danger>=me->hp && danger<2*me->hp)return 120;
  if(reserve && ((boosted<target->hp && future>50+gain) || lethal || me->hp*4<me->max_hp || (target->hp*4<target->max_hp && gain<80)))return 0;
  return 50+gain;
}
Action ai_choose(Battle *b,int s){
  Action a=choose(b,s);
  if(a.mega && value_of_power(b,s,a)<=0){
    Side *mine=&b->side[POS_SIDE(s)];
    bool allowed=mine->mega_allowed;
    mine->mega_allowed=false;
    a=choose(b,s);
    mine->mega_allowed=allowed;
  }
  return a;
}
void ai_pair(Battle *b,int s,Action *act){
  int t=s+2;
  for(int j=s;j<battle_positions(b);j+=2)if(battle_alive(b,j))act[j]=ai_choose(b,j);
  if(!b->doubles || !battle_alive(b,s) || !battle_alive(b,t))return;
  if(act[s].mega && act[t].mega){
    int other=value_of_power(b,s,act[s])>=value_of_power(b,t,act[t])?t:s;
    Side *mine=&b->side[s];
    bool allowed=mine->mega_allowed;mine->mega_allowed=false;
    act[other]=choose(b,other);mine->mega_allowed=allowed;
  }
  if(act[s].kind!=ACT_MOVE || act[t].kind!=ACT_MOVE || act[s].aim!=act[t].aim || b->foe_skill<4)return;
  int q=act[s].aim;
  if(q>=4 || POS_SIDE(q)==s || !battle_alive(b,q)||!battle_alive(b,q^2))return;
  for(int j=s;j<=t;j+=2){
    int k=j^2,m=pokemon_move(&active(b,j)->p,act[j].index);
    int alt=pokemon_move(&active(b,k)->p,act[k].index);
    if(!m||!alt||move_is_status(&move_info[m])||move_is_status(&move_info[alt])||move_info[alt].spread)continue;
    if(move_info[m].accuracy && move_info[m].accuracy<100)continue;
    if(active(b,q)->hp==active(b,q)->max_hp && (active(b,q)->p.item==ITEM_FOCUS_SASH || active(b,q)->ability==ABILITY_STURDY))continue;
    uint8_t eff;
    if(power_estimate(b,j,q,m,85,&eff,act[j].mega)>=active(b,q)->hp &&
       power_estimate(b,k,q^2,alt,92,&eff,act[k].mega)>0){act[k].aim=q^2;break;}
  }
}
