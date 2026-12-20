/* Laboratoire hors sauvegarde. Les scénarios passent par le même générateur de recrues,
 * les mêmes dresseurs et le même moteur de combat que sur la calculatrice. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/rng.h"
#include "data.h"
#include "game/ai.h"
#include "game/trainer.h"

static Battle battle;
static int power;
static int errors;

static void events(bool log) {
  if (battle.nevents >= BATTLE_EVENTS) {
    fprintf(stderr, "Journal saturé au tour %u (graine courante %u)\n", battle.turn, battle.rng);
    errors++;
  }
  if (!log) return;
  for (int i = 0; i < battle.nevents; i++) {
    const BattleEvent *e = &battle.events[i];
    if (e->kind == EV_TEXT) {
      printf("  ");
      for (const char *p = e->text; *p; p++) putchar(*p == '\n' ? ' ' : *p);
      putchar('\n');
    } else if (e->kind == EV_HP) {
      printf("    J%d%c · %u PV\n", POS_SIDE(e->side) + 1, 'a' + POS_SLOT(e->side), e->value);
    }
  }
}

static int play(const Team *a, const Team *b, bool doubles, bool raid, bool mega_a, bool mega_b,
                int skill_a, int skill_b, uint32_t seed, bool log, uint16_t opening) {
  battle_start_ex(&battle, a, b, raid ? NULL : "J2", seed, mega_a, mega_b, doubles);
  battle.power=power;
  battle.foe_opening = opening;
  events(log);
  while (battle.turn < 500 && !battle.result) {
    for (int p = 0; p < battle_positions(&battle); p++) {
      int guard = TEAM_MAX;
      while (battle_must_replace(&battle, p)) {
        if (!guard--) {
          fprintf(stderr, "Remplacement impossible, tour %u, position %d, graine %u\n", battle.turn, p, seed);
          errors++;
          return 0;
        }
        battle.foe_skill = (uint8_t)(POS_SIDE(p) ? skill_b : skill_a);
        battle_send(&battle, p, ai_replacement(&battle, p));
        events(log);
      }
    }
    if (battle.result) break;
    Action actions[POSITIONS] = {0};
    battle.foe_skill=skill_a;ai_pair(&battle,0,actions);
    battle.foe_skill=skill_b;ai_pair(&battle,1,actions);
    if (log) printf("\nTour %u\n", battle.turn + 1);
    battle_turn_all(&battle, actions);
    events(log);
  }
  if (!battle.result) {
    fprintf(stderr, "Limite au tour %u, graine %u\n", battle.turn, seed);
    for (int p = 0; p < battle_positions(&battle); p++) {
      Fighter *m = battle_active(&battle, p);
      fprintf(stderr, "  %s PV %d %s %s\n", species_name(m->p.species), m->hp, ability_names[m->ability], item_names[m->p.item]);
      for (int k = 0; k < MOVES_MAX; k++) fprintf(stderr, "  %s %d", move_name(pokemon_move(&m->p, k)), m->pp[k]);
      fprintf(stderr, "\n");
    }
  }
  if (battle.result) {
    for (int s = 0; s < 2; s++)
      for (int i = 0; i < battle.side[s].count; i++)
        if (battle.side[s].team[i].hp > 0) return battle.result;
    return 3; /* double K.O. */
  }
  return 0;
}

typedef struct {
  int trials, won, lost, turns, timeout, perfect, draws;
} Report;

static void collect(Report *report, int result) {
  report->trials++;
  report->won += result == BATTLE_WON;
  report->lost += result == BATTLE_LOST;
  report->draws += result == 3;
  report->timeout += !result;
  report->turns += battle.turn;
  bool full = true;
  for (int i = 0; i < battle.side[0].count; i++) full &= battle.side[0].team[i].hp > 0;
  report->perfect += result == BATTLE_WON && full;
}

static void show(int n, int duo, const Report *r) {
  printf("%d;%s;%d;%d;%d;%d;%.2f;%.1f;%d;%d\n", n, duo ? "duo" : "simple", r->trials, r->won, r->lost,
         r->timeout, (double)r->turns / r->trials, 100.0 * r->won / r->trials, r->perfect, r->draws);
}

static int strength(Pokemon mon) {
  const SpeciesInfo *sp = &species_info[mon.species];
  int value = mon.item ? 12 : 0;
  for (int i = 0; i < NUM_STATS; i++) value += sp->base[i];
  return value;
}

/* Stratégie simple et reproductible. Équiper les objets trouvés, recruter le meilleur total
 * de stats parmi les cinq, remplacer le plus faible si la recrue est plus forte. */
static Run route;
static Pokemon pick_starter(int i,int starter,uint32_t *r){
  route=(Run){.flags=power<<5};
  if(starter>=0)return trainer_starter(starter,r);
  Pokemon trio[3]={0};
  power_starters(*r,power,trio);
  return trio[i%3];
}
static void reward(Team *party, const Trainer *foe, int n, uint32_t *rng) {
  if (!foe->wild) {
    uint8_t item = trainer_loot(foe, (uint16_t)n, party, n >= 10, rng);
    for (int i = 0; item && i < party->count; i++) {
      Pokemon *p = &party->mon[i];
      if (item_info[item].effect == ITEM_EFFECT_MEGA_STONE) {
        if (mega_form(p->species, item) < 0) continue;
      } else if (item_info[item].effect == ITEM_EFFECT_FORM_ITEM) {
        if (item_form(p->species, item) < 0) continue;
      } else if (p->item) continue;
      p->item = item;
      break;
    }
  }
  Pokemon offers[DRAFT_COUNT];
  trainer_offers(offers, (uint16_t)n, foe->wild ? foe->team.mon[0].species : -1, party, rng);
  route.team=*party;
  path_offers(&route,offers,n,*rng);
  if(n==10)for(int j=0;j<party->count;j++){
    Pokemon *p=&party->mon[j];
    if(p->starter_g)p->gmax=1;
    if(power==POWER_Z && starter_signature(p->species) && z_usable(p,starter_signature(p->species))){
      p->item=starter_signature(p->species);break;
    }
  }
  int pick = 0, replace = 0;
  for (int i = 1; i < DRAFT_COUNT; i++)
    if (strength(offers[i]) > strength(offers[pick])) pick = i;
  for (int i = 1; i < party->count; i++)
    if (strength(party->mon[i]) < strength(party->mon[replace])) replace = i;
  if (party->count < TEAM_MAX) replace = party->count++;
  else if (strength(party->mon[replace]) >= strength(offers[pick])) return;
  if (power && party->mon[replace].item>=ITEM_MAX_BAND)
    offers[pick].item=party->mon[replace].item;
  party->mon[replace] = offers[pick];
}

/* Stratégie reproductible de dépense : équiper une baie, acheter une gemme utile
 * si le budget le permet, puis investir les fonds non réservés dans l'équipe. */
static void spend(Team *party,int n,uint32_t seed,uint32_t *cash) {
  uint16_t stock[NUM_ITEMS]={0};
  power_stock(stock,power,n,seed);
  if(!power){
    team_stones(stock,party,n,seed);
    if(n==10){
      int gift=power_gift(party,power);
      for(int k=0;k<party->count;k++)if(mega_form(party->mon[k].species,gift)>=0){
        party->mon[k].item=gift;
        break;
      }
    }
  }
  if(power==POWER_Z)stock[0]=z_default(&party->mon[0]);
  if (power && power!=POWER_TERA && n>=10) {
    bool equipped=false;
    for (int j=0;j<party->count;j++) equipped |= party->mon[j].item>=ITEM_MAX_BAND;
    if (!equipped && (n==10 || *cash>=shop_price(stock[0],n))) {
      party->mon[0].item=stock[0];
      if(n>10) *cash-=shop_price(stock[0],n);
    }
  }
  bool bought=false;
  for(int j=0;j<party->count;j++) {
    Pokemon *p=&party->mon[j];
    for(int i=0;!power && i<3 && !bought;i++) if(stock[i] && mega_form(p->species,stock[i])>=0 &&
       mega_form(p->species,p->item)<0 && *cash>=shop_price(stock[i],n)) {
      p->item=stock[i];
      *cash-=shop_price(stock[i],n);
      bought=true;
    }
    if(!p->item && *cash>=PR_BERRY_COST) {
      p->item=ITEM_SITRUS_BERRY;
      *cash-=PR_BERRY_COST;
    }
  }
  unsigned reserve=0;
  for(int j=0;j<party->count && *cash>=reserve+PR_STAT_COST;j++) {
    Pokemon *p=&party->mon[j];
    int atk=pokemon_stat(p,STAT_SPA)>pokemon_stat(p,STAT_ATK)?STAT_SPA:STAT_ATK;
    while(*cash>=reserve+PR_STAT_COST && training_sum(p)<(unsigned)training_limit(n,trainer_difficulty)) {
      int stat=training_get(p,atk)<TRAIN_CAP?atk:training_get(p,STAT_SPE)<TRAIN_CAP?STAT_SPE:p->species==SPECIES_SHEDINJA?STAT_DEF:STAT_HP;
      p->training+=training_unit(stat);
      *cash-=PR_STAT_COST;
    }
  }
}

/* A checkpoint after every win. Retries keep the trainer, team and money,
 * varying only the battle seed. No prize or draft after a loss. */
static void progression(int count,int last,int skill,uint32_t seed,int starter,int retries) {
  puts("difficulty;power;duo;seed;wins;losses;cash;timeouts");
  for(int i=0;i<count;i++){
    uint32_t initial=rng_next(&seed);
    for(int duo=0;duo<2;duo++){
      uint32_t rng=initial,cash=0;
      Trainer me={0};
      me.team.mon[0]=pick_starter(i,starter,&rng);
      me.team.count=1;
      int wins=0,losses=0,timeouts=0;
      for(int n=1;n<=last;n++){
        Trainer foe;
        trainer_stage(&foe,n,&me.team,initial);
        if(n>10 || power==POWER_MAX || power==POWER_TERA)trainer_power(&foe,power);
        me.mega=n>10 || power==POWER_MAX || power==POWER_TERA;
        Team a=me.team,b=foe.team;
        bool vgc=duo && a.count>=2 && b.count>=2 && !foe.wild;
        if(vgc){
          trainer_bring(&me,&foe.team,4,&a);
          trainer_bring(&foe,&me.team,4,&b);
        }
        uint32_t fight=rng_next(&rng);
        int result=0;
        for(int attempt=0;attempt<=retries;attempt++){
          result=play(&a,&b,vgc,foe.wild,me.mega,foe.mega,skill,foe.skill,fight,false,foe.opening);
          if(result==BATTLE_WON)break;
          if(!result)timeouts++;
          losses++;
          rng_next(&fight);
        }
        if(result!=BATTLE_WON)break;
        wins++;
        cash+=prize(&foe,n,initial);
        reward(&me.team,&foe,n,&rng);
        spend(&me.team,n,initial,&cash);
      }
      printf("%d;%d;%d;%u;%d;%d;%u;%d\n",trainer_difficulty,power,duo,initial,wins,losses,cash,timeouts);
    }
  }
}

/* Chaque étape est évaluée même après une défaite (victoire supposée pour passer au palier
 * suivant). Les deux formats partagent exactement le même parcours de recrutement et de butin. */
static void campaign(int count, int last, int skill, uint32_t seed, int starter) {
  static Report rows[1024][2];
  puts("combat;format;essais;victoires;defaites;limite;tours_moyens;victoire_pct;sans_ko;double_ko");
  for (int i = 0; i < count; i++) {
    uint32_t initial = rng_next(&seed), rng = initial, cash=0;
    Trainer me = {0};
    me.team.mon[0] = pick_starter(i,starter,&rng);
    me.team.count = 1;
    for (int n = 1; n <= last; n++) {
      Trainer foe;
      trainer_stage(&foe, (uint16_t)n, &me.team, initial);
      if(n>10 || power==POWER_MAX || power==POWER_TERA)trainer_power(&foe,power);
      me.mega=n>10 || power==POWER_MAX || power==POWER_TERA;
      uint32_t battle_seed = rng_next(&rng);
      for (int duo = 0; duo < 2; duo++) {
        Team a = me.team, b = foe.team;
        bool vgc = duo && a.count >= 2 && b.count >= 2 && !foe.wild;
        if (vgc) {
          trainer_bring(&me, &foe.team, 4, &a);
          trainer_bring(&foe, &me.team, 4, &b);
        }
        if(!vgc)trainer_solo_adjust(&b,n);
        int result = play(&a, &b, vgc, foe.wild, me.mega, foe.mega, skill, foe.skill, battle_seed, false, foe.opening);
        collect(&rows[n][duo], result);
      }
      if (n < last) {
        cash+=prize(&foe,n,initial);
        reward(&me.team,&foe,n,&rng);
        spend(&me.team,n,initial,&cash);
      }
    }
  }
  for (int n = 1; n <= last; n++)
    for (int duo = 0; duo < 2; duo++) show(n, duo, &rows[n][duo]);
}

static bool read_team(Team *team, uint32_t *rng) {
  int count;
  if (scanf("%d", &count) != 1 || count < 1 || count > TEAM_MAX) return false;
  team->count = (uint8_t)count;
  for (int i = 0; i < count; i++) {
    int sp, nature, ability, item, moves[4];
    if (scanf("%d%d%d%d%d%d%d%d", &sp, &nature, &ability, &item, &moves[0], &moves[1], &moves[2], &moves[3]) != 8)
      return false;
    if (sp < 0 || sp >= NUM_SPECIES || (sp>=NUM_BASE_SPECIES && sp<DUEL_START) || nature < -1 || nature >= NUM_NATURES ||
        ability < -1 || ability > 1 || item < -1 || item >= NUM_ITEMS) return false;
    Pokemon mon = trainer_build((uint16_t)sp, ARCH_BALANCED, 10, true, rng);
    if (item >= 0) mon.item = (uint16_t)item;
    if (nature >= 0) mon.nature = (uint8_t)nature;
    if (ability >= 0) mon.ability = (uint8_t)ability;
    for (int k = 0; k < MOVES_MAX; k++) {
      if (moves[k] < -1 || moves[k] >= NUM_MOVES) return false;
      if (moves[k] >= 0) pokemon_set_move(&mon, (uint8_t)k, (uint16_t)moves[k]);
    }
    for(int k=0;k<NUM_STATS;k++) {
      int points;
      if(scanf("%d",&points)!=1 || points<0 || points>TRAIN_CAP ||
          (sp==SPECIES_SHEDINJA && k==STAT_HP && points)) return false;
      mon.training+=training_unit(k)*points;
    }
    if(training_sum(&mon)>TRAIN_TOTAL) return false;
    team->mon[i] = mon;
  }
  return true;
}

static void print_team(const Team *team, int side) {
  printf("J%d\n", side);
  for (int i = 0; i < team->count; i++) {
    const Pokemon *p = &team->mon[i];
    printf("  %s · %s · %s · %s\n    ", species_name(p->species), nature_names[p->nature],
           ability_names[pokemon_ability(p)], item_names[p->item]);
    for (int k = 0; k < MOVES_MAX; k++) printf("%s%s", k ? " / " : "", move_name(pokemon_move(p, (uint8_t)k)));
    printf("\n    PV %u · ATQ %u · DÉF %u · A.SP %u · D.SP %u · VIT %u · %u/66\n",
           pokemon_stat(p,STAT_HP),pokemon_stat(p,STAT_ATK),pokemon_stat(p,STAT_DEF),
           pokemon_stat(p,STAT_SPA),pokemon_stat(p,STAT_SPD),pokemon_stat(p,STAT_SPE),training_sum(p));
  }
}

static int match(int count, int duo, int skill_a, int skill_b, uint32_t seed, bool log) {
  Team a, b;
  uint32_t rng = seed;
  if (!read_team(&a, &rng) || !read_team(&b, &rng)) return 2;
  if (duo && (a.count < 2 || b.count < 2 || a.count > 4 || b.count > 4)) return 2;
  Report result = {0};
  print_team(&a, 1);
  print_team(&b, 2);
  for (int i = 0; i < count; i++) {
    int r = play(&a, &b, duo, false, true, true, skill_a, skill_b, rng_next(&seed), log && i == 0, 0);
    collect(&result, r);
    if (!i && log) printf("\n%s\n", r == BATTLE_WON ? "Victoire de J1" : r == BATTLE_LOST ? "Victoire de J2" : r == 3 ? "Double K.O." : "Limite atteinte");
  }
  printf("\n%d combats · J1 %d / J2 %d · doubles K.O. %d · limite %d · %.2f tours en moyenne\n",
         count, result.won, result.lost, result.draws, result.timeout, (double)result.turns / count);
  return 0;
}

int main(int argc, char **argv) {
  if (argc != 8 && argc != 9) return 2;
  trainer_pre_evolutions = argc==8 || atoi(argv[8])!=0;
  uint32_t seed = (uint32_t)strtoul(argv[2], NULL, 10);
  int count = atoi(argv[3]), a = atoi(argv[4]), b = atoi(argv[5]), c = atoi(argv[6]), d = atoi(argv[7]);
  if (!seed || count < 1 || count > 10000 || b < 0 || b > 10) return 2;
  if (!strcmp(argv[1], "campaign")) {
    if (a < 1 || a > 1023 || c < 0 || c > 2 || d < -1 || d >= STARTER_COUNT*(trainer_pre_evolutions?3:1)) return 2;
    if (getenv("POKERUSH_POWER")) power=atoi(getenv("POKERUSH_POWER"));
    if (power<0 || power>POWER_Z) return 2;
    trainer_difficulty = c;
    const char *retries=getenv("POKERUSH_RETRIES");
    if(retries){
      int limit=atoi(retries);
      if(limit<0 || limit>100)return 2;
      progression(count,a,b,seed,d,limit);
    }else campaign(count, a, b, seed, d);
  } else if (!strcmp(argv[1], "match")) {
    if (a < 0 || a > 1 || c < 0 || c > 10 || match(count, a, b, c, seed, d != 0)) return 2;
  } else return 2;
  if (errors) fprintf(stderr, "%d anomalies de simulation\n", errors);
  return errors != 0;
}
