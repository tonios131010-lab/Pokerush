/* Pokémon : les espèces (avec leurs formes Méga) et les attaques des 9 générations, en tables const
 * en flash générées par tools/gen_data.py depuis data/ et pokeemerald-expansion ; le Pokémon du
 * joueur et son équipe (en RAM, sauvegardés).
 *
 * Règles : stats, types (avec le type Fée) et attaques de la 9G, catégorie physique / spéciale propre
 * à chaque attaque. Sans niveaux : tout se calcule comme au niveau 50, sans IV ni EV.
 *   PV    = base + 60
 *   autre = (base + 5), ×1,1 ou ×0,9 selon la nature
 *
 * Bit-packing : chaque groupe de champs remplit exactement son conteneur ; `packed` supprime le
 * bourrage entre les groupes, et les _Static_assert figent les tailles. Ne jamais prendre l'adresse
 * d'un champ (non aligné) : passer par les accesseurs. */
#ifndef POKEMON_H
#define POKEMON_H
#include <stdbool.h>
#include <stdint.h>

#ifndef PACKED
#define PACKED __attribute__((packed))
#endif

/* Largeurs des identifiants : elles fixent la taille des structures et le format de la sauvegarde. */
#define SPECIES_BITS 11 /* 2048 entrées au plus : les espèces, puis leurs formes Méga */
#define MOVE_BITS 10
#define MOVE_RADIX 704u /* Pair of IDs fits in 19 bits. Zero is an empty slot. */
#define ITEM_BITS 9    /* 512 objets au plus (méga-gemmes comprises) ; 0 = aucun */
#define ABILITY_BITS 9 /* 512 talents au plus ; 0 = aucun */

#define PR_STR_IMPL(x) #x
#define PR_STR(x) PR_STR_IMPL(x)
#define TEAM_MAX 6
#define MOVES_MAX 4
#define BAG_MAX 8

/* Langue des textes : 0 français, 1 anglais (PARAMÈTRES). Chaque texte existe dans les deux langues,
 * côte à côte dans le code : L("français", "English") choisit au moment de l'afficher. Les noms et
 * descriptions générés (espèces, attaques, talents, objets…) suivent par les macros plus bas. */
extern uint8_t lang;
#define L(fr, en) (lang ? (en) : (fr))

/* ------------------------------------------------------------------------- */
/* Types : l'ordre interne d'Émeraude, puis Fée. */

enum {
  TYPE_NORMAL,
  TYPE_FIGHTING,
  TYPE_FLYING,
  TYPE_POISON,
  TYPE_GROUND,
  TYPE_ROCK,
  TYPE_BUG,
  TYPE_GHOST,
  TYPE_STEEL,
  TYPE_MYSTERY, /* ??? : sans faiblesse ni résistance (Lutte, Malédiction) */
  TYPE_FIRE,
  TYPE_WATER,
  TYPE_GRASS,
  TYPE_ELECTRIC,
  TYPE_PSYCHIC,
  TYPE_ICE,
  TYPE_DRAGON,
  TYPE_DARK,
  TYPE_FAIRY,
  NUM_TYPES
};

/* Efficacité, 2 bits par couple (attaque, défense) : table de la 6G et suivantes. */
enum { EFF_IMMUNE, EFF_HALF, EFF_NORMAL, EFF_SUPER };
extern const uint8_t type_chart[(NUM_TYPES * NUM_TYPES + 3) / 4];

static inline uint8_t type_effect(uint8_t atk_type, uint8_t def_type) {
  uint16_t i = (uint16_t)(atk_type * NUM_TYPES + def_type);
  return (uint8_t)((type_chart[i >> 2] >> ((i & 3) * 2)) & 3);
}

/* ------------------------------------------------------------------------- */
/* Statistiques et natures : l'ordre d'Émeraude (Vitesse avant les spéciales). */

enum { STAT_HP, STAT_ATK, STAT_DEF, STAT_SPE, STAT_SPA, STAT_SPD, NUM_STATS };

/* Natures dans l'ordre d'Émeraude : la nature n augmente la stat n / 5 + 1 et baisse la stat
 * n % 5 + 1 ; neutre si les deux coïncident. */
#define NUM_NATURES 25

/* ------------------------------------------------------------------------- */
/* Espèce : 20 octets. Les formes Méga suivent les 150 espèces ; elles partagent les attaques de
 * leur espèce de base et s'obtiennent en combat avec leur méga-gemme. */

typedef struct PACKED {
  uint8_t base[NUM_STATS]; /* stats de base, ordre STAT_* */

  uint32_t dex : 11;      /* n° national (1..1025) */
  uint32_t type1 : 5;     /* TYPE_* */
  uint32_t type2 : 5;     /* = type1 pour un mono-type */
  uint32_t tier : 3;      /* puissance 0..7 : pondère le draft et les équipes des dresseurs */
  uint32_t legendary : 1;
  uint32_t is_mega : 1;
  uint32_t icon_pal : 3;  /* palette de l'icône (0..5) */
  uint32_t is_form : 1;   /* forme à objet (Giratina Originel…) : prise en entrant au combat */
  uint32_t : 2;

  uint32_t ability0 : 9;  /* talent principal */
  uint32_t ability1 : 9;  /* second talent, 0 s'il n'y en a qu'un */
  uint32_t stone : 8;     /* forme Méga ou à objet : l'objet qui la déclenche */
  uint32_t : 6;

  uint32_t learn_ofs : 17; /* début de son movepool dans learnset_bits */
  uint32_t learn_cnt : 7;  /* taille de son movepool */
  uint32_t : 8;

  uint16_t mega_base; /* forme Méga ou à objet : l'espèce de base */
} SpeciesInfo;
_Static_assert(sizeof(SpeciesInfo) == 20, "SpeciesInfo : 20 octets");

/* Tables générées. L'indice d'espèce est aussi l'indice de ses sprites. */
extern const SpeciesInfo species_info[];
/* Noms en majuscules et en UTF-8 : un caractère accentué prend 2 octets. */
#define NAME_BYTES 16
const char *species_label(unsigned i,unsigned en);
static inline const char *species_name(unsigned i) {return species_label(i,lang!=0);}
/* Les attaques que chaque espèce peut apprendre, par écarts de rang, alignées par espèce. */
extern const uint16_t weights[]; /* hectogrammes */
extern const uint8_t learnset_bits[];

uint16_t species_learnset(const SpeciesInfo *s, uint8_t i);

/* ------------------------------------------------------------------------- */
/* Attaque : 7 octets. Puissance 0 = attaque de statut, 1 = dégâts calculés par l'effet. */

typedef struct PACKED {
  uint32_t power : 8;
  uint32_t accuracy : 7; /* 0..100 ; 0 = ne rate jamais */
  uint32_t type : 5;     /* TYPE_* */
  uint32_t pp : 6;
  uint32_t priority : 4; /* priorité + 8 (de -8 à +7) : lire avec move_priority() */
  uint32_t contact : 1;
  uint32_t special : 1;  /* attaque offensive spéciale (Atq. Spé. contre Déf. Spé.), sinon physique */

  uint16_t effect : 7;        /* EFFECT_* (data.h) */
  uint16_t effect_chance : 7; /* 0..100 ; 0 = toujours */
  uint16_t sound : 1;
  uint16_t high_crit : 1;

  uint8_t punch : 1; /* Poing de Fer */
  uint8_t bite : 1;  /* Prognathe */
  uint8_t slice : 1; /* Tranchant */
  uint8_t pulse : 1; /* Méga Blaster */
  uint8_t spread : 2; /* duo : 0 une cible, 1 les deux adversaires, 2 tous les autres Pokémon */
  uint8_t : 2;
} MoveInfo;
_Static_assert(sizeof(MoveInfo) == 7, "MoveInfo : 7 octets");

extern const MoveInfo move_info[];
#define LABEL_BYTES 20
const char *move_label(unsigned i,unsigned en);
static inline const char *move_name(unsigned i) {return move_label(i,lang!=0);}

static inline int8_t move_priority(const MoveInfo *m) { return (int8_t)(m->priority - 8); }
static inline bool move_is_status(const MoveInfo *m) { return m->power == 0; }
static inline bool move_is_special(const MoveInfo *m) { return m->power && m->special; }
static inline bool move_is_physical(const MoveInfo *m) { return m->power && !m->special; }

/* ------------------------------------------------------------------------- */
/* Objet tenu : 2 octets. Les méga-gemmes ont l'effet ITEM_EFFECT_MEGA_STONE ; l'espèce qu'elles
 * transforment est dans SpeciesInfo.stone de la forme Méga. */

typedef struct PACKED {
  uint16_t effect : 6; /* ITEM_EFFECT_* (data.h) */
  uint16_t type : 5;   /* type renforcé, pour ITEM_EFFECT_TYPE_BOOST */
  uint16_t rarity : 2; /* 0 commun .. 3 rare : chances de butin */
  uint16_t : 3;
} ItemInfo;
_Static_assert(sizeof(ItemInfo) == 2, "ItemInfo : 2 octets");

extern const ItemInfo item_info[];
extern const char item_names_fr[][LABEL_BYTES], item_names_en[][LABEL_BYTES];
extern const char *const item_descs_fr[], *const item_descs_en[]; /* ce que fait l'objet, 36 caractères au plus */
extern const char ability_names_fr[][LABEL_BYTES], ability_names_en[][LABEL_BYTES];
extern const char *const ability_descs_fr[], *const ability_descs_en[]; /* ce que fait le talent, 40 au plus */
extern const char nature_names_fr[NUM_NATURES][LABEL_BYTES], nature_names_en[NUM_NATURES][LABEL_BYTES];
extern const char type_names_fr[NUM_TYPES][LABEL_BYTES], type_names_en[NUM_TYPES][LABEL_BYTES];
#define item_names L(item_names_fr, item_names_en)
#define item_descs L(item_descs_fr, item_descs_en)
#define ability_names L(ability_names_fr, ability_names_en)
#define ability_descs L(ability_descs_fr, ability_descs_en)
#define nature_names L(nature_names_fr, nature_names_en)
#define type_names L(type_names_fr, type_names_en)

/* ------------------------------------------------------------------------- */
/* Pokémon du joueur ou d'un dresseur : 13 octets. Pas de PV ni de PP ici : ils vivent dans l'état
 * du combat, et l'équipe est soignée entre deux combats. */

typedef struct PACKED {
  uint32_t species : 11; /* indice dans species_info (jamais une forme Méga) */
  uint32_t pair0 : 18;
  uint32_t ability : 1;
  uint32_t shiny : 1;
  uint32_t high0 : 1;
  uint32_t pair1 : 18;
  uint32_t item : 9;
  uint32_t nature : 5;
  uint32_t high1 : 1;
  uint32_t training : 31; /* six chiffres en base 33, budget commun de 66 */
  uint8_t gmax:1, tera_choice:5, g_pause:1, starter_g:1; /* 0 = type principal, sinon type + 1 */
} Pokemon;
_Static_assert(sizeof(Pokemon)==13, "Pokemon : 13 octets");
_Static_assert(MOVE_RADIX*MOVE_RADIX <= (1u<<19), "move pair overflow");

static inline uint16_t pokemon_move(const Pokemon *p,uint8_t slot){
  uint32_t pair=slot<2?p->pair0+(p->high0<<18):p->pair1+(p->high1<<18);
  return slot&1?pair/MOVE_RADIX:pair%MOVE_RADIX;
}
static inline void pokemon_set_move(Pokemon *p,uint8_t slot,uint16_t move){
  unsigned other=pokemon_move(p,slot^1);
  uint32_t pair=slot&1?other+move*MOVE_RADIX:move+other*MOVE_RADIX;
  if(slot<2) p->pair0=pair,p->high0=pair>>18;
  else p->pair1=pair,p->high1=pair>>18;
}
static inline void migrate_moves_v5(Pokemon *p){
  unsigned a=p->pair0,b=p->pair1;
  p->high0=p->high1=0;
  p->pair0=p->pair1=0;
  pokemon_set_move(p,0,a&511);
  pokemon_set_move(p,1,a>>9);
  pokemon_set_move(p,2,b&511);
  pokemon_set_move(p,3,b>>9);
}

static inline const SpeciesInfo *pokemon_species(const Pokemon *p) { return &species_info[p->species]; }

static inline uint16_t species_ability(const SpeciesInfo *s, uint8_t slot) {
  return slot && s->ability1 ? s->ability1 : s->ability0;
}
static inline uint16_t pokemon_ability(const Pokemon *p) { return species_ability(pokemon_species(p), p->ability); }

/* Stat au niveau 50 sans IV ni EV, pour une espèce (forme Méga comprise) et une nature. */
static inline uint16_t species_stat(const SpeciesInfo *s, uint8_t nature, uint8_t stat) {
  uint16_t base = s->base[stat];
  if (stat == STAT_HP) return s->dex == 292 ? 1 : base + 60; /* Munja */
  uint16_t v = base + 5;
  uint8_t up = nature / 5 + 1, down = nature % 5 + 1;
  if (up != down) {
    if (stat == up) v = v * 11 / 10;
    else if (stat == down) v = v * 9 / 10;
  }
  return v;
}
#define TRAIN_CAP 32
#define TRAIN_TOTAL 66
static inline unsigned training_unit(int stat) {
  unsigned n = 1;
  for (int i = 0; i < stat; ++i) n *= 33;
  return n;
}
static inline unsigned training_get(const Pokemon *p, int stat) { return p->training / training_unit(stat) % 33; }
static inline unsigned training_sum(const Pokemon *p) {
  unsigned total = 0;
  for (int k = 0; k < NUM_STATS; ++k) total += training_get(p, k);
  return total;
}
static inline uint16_t trained_stat(const Pokemon *p, const SpeciesInfo *form, uint8_t stat) {
  if (stat == STAT_HP && form->dex == 292) return 1;
  return species_stat(form, p->nature, stat) + training_get(p, stat);
}
static inline uint16_t pokemon_stat(const Pokemon *p, uint8_t stat) { return trained_stat(p, pokemon_species(p), stat); }

/* ------------------------------------------------------------------------- */
/* Équipe : 79 octets. Les Pokémon valides sont mon[0..count-1], le premier entre en combat. */

typedef struct PACKED {
  Pokemon mon[TEAM_MAX];
  uint8_t count : 3; /* 0..6 */
  uint8_t credit : 5; /* hundreds of P, zero for legacy saves */
} Team;
_Static_assert(sizeof(Team) == 79, "Team : 79 octets");

/* ------------------------------------------------------------------------- */
/* Partie en cours : ce que la sauvegarde écrit à chaque checkpoint. 110 octets. */

typedef struct PACKED {
  uint32_t seed; /* état du générateur aléatoire au moment du checkpoint */

  uint16_t battle;
  uint8_t flags;   /* RUN_* */

  uint16_t bag[BAG_MAX]; /* objets ramassés pas encore donnés à un Pokémon (0 = vide) */
  Team team;
  uint32_t trainer_seed; /* état avant la génération de l'adversaire annoncé */
  uint32_t money:27, reward:5; /* Per path: Z signature index + 1, Mega voucher, Tera discount used, G encounter. */
} Run;
static inline uint16_t next_round(uint16_t n) {
  /* Au plafond, répéter le dernier cycle complet de 13 boss, jamais le combat zéro. */
  return n == UINT16_MAX ? 65406 : (uint16_t)(n + 1);
}
_Static_assert(sizeof(Run) == 110, "Run : 110 octets");

/* Journal de la partie (sauvegardé avec elle) : ce qu'a fait l'équipe du joueur. */
typedef struct PACKED {
  uint32_t damage; /* PV infligés */
  uint16_t kos, crits, megas, shinies;
  uint32_t seed; /* graine de départ de la partie (à partager) */
  uint32_t taken;
  uint16_t turns;
  uint8_t uses;
} RunStats;
_Static_assert(sizeof(RunStats) == 23, "RunStats : 23 octets");

enum {
  RUN_CHAMPION_BEATEN = 1 << 0, /* le combat 100 est gagné : la suite est en mode infini */
  RUN_MEGA = 1 << 1,            /* Méga-Anneau obtenu (combat 10) : Méga-Évolution permise */
  RUN_NUZLOCKE = 1 << 2,        /* mode Nuzlocke : un Pokémon K.O. quitte l'équipe */
  RUN_SPECIAL_SOLD = 1 << 7, /* achat spécial avant la reprise */
  RUN_DIFF_SHIFT = 3,           /* difficulté sur 2 bits : DIFF_* */
};
enum { POWER_MEGA, POWER_TERA, POWER_MAX, POWER_Z };
static inline int run_power(const Run *r) { return (r->flags >> 5) & 3; }
enum { DIFF_EASY, DIFF_NORMAL, DIFF_HARD };
static inline int run_difficulty(uint16_t flags) { return (flags >> RUN_DIFF_SHIFT) & 3; }

#endif
