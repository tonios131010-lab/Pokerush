/* Les dresseurs : un nom, un sprite entier d'Émeraude, un style de jeu (archétype) et une
 * équipe construite pour ce style, de plus en plus forte et soignée à mesure que la partie avance.
 * Quelques combats sont fixes, comme dans Émeraude :
 *   1        FLORA, avec le starter que celui du joueur bat ;
 *   10 à 80  les 8 Champions d'arène de Hoenn (un type chacun) ;
 *   96 à 99  le Conseil 4 ;
 *   100      le Maître, avec six légendaires ;
 *   110, 120… les Champions puis le Conseil 4 de Kanto, et Blue au 230 ;
 *   35, 55…  un légendaire sauvage.
 * Les Champions méga-évoluent à partir du combat 20, les dresseurs ordinaires parfois après le 40. */
#ifndef TRAINER_H
#define TRAINER_H
#include <stdbool.h>
#include <stdint.h>
#include "game/pokemon.h"

enum {
  ARCH_BALANCED, ARCH_RAIN, ARCH_SUN, ARCH_SAND, ARCH_SNOW, ARCH_BATON, ARCH_STALL,
  ARCH_PHYSICAL, ARCH_SPECIAL, ARCH_CHOICE, ARCH_MONOTYPE, ARCH_TRICK_ROOM, ARCH_HAZARDS, ARCH_TAILWIND, NUM_ARCHETYPES
};

#define STARTER_COUNT 27
/* Les starters finaux des 9 générations, par trois : Plante, Feu, Eau. */
extern const uint16_t starter_species[STARTER_COUNT];

typedef struct {
  char name[32];      /* « MONTAGNARD LÉO », « ROXANNE »… */
  uint8_t pic;        /* son sprite : indice dans trainer_pic */
  uint16_t opening;     /* coup d’ouverture du boss, si disponible */
  uint8_t archetype;  /* ARCH_* */
  uint8_t type;       /* type favori (annoncé avant le draft), celui de l'équipe pour ARCH_MONOTYPE */
  uint8_t skill;      /* 0..10 : qualité de l'équipe et de l'IA */
  uint8_t backdrop;   /* BACKDROP_* */
  uint8_t loot_bonus; /* Champions, Conseil 4, Maître : un objet à coup sûr */
  bool mega;          /* peut méga-évoluer (un de ses Pokémon tient sa méga-gemme) */
  bool wild;          /* raid : un Pokémon légendaire sauvage géant, sans dresseur */
  bool boss;          /* Boss (tous les 10 combats, Conseil 4) : équipe et stratégie fixes */
  uint16_t stage;
  uint32_t roll;
  Team team;
} Trainer;

/* Le dresseur du combat n° battle (1, 2, …). player : l'équipe du joueur (pour le combat 1). */
void trainer_make(Trainer *t, uint16_t battle, const Team *player, uint32_t *rng);
/* Le dresseur annoncé avant le draft doit être le même après un rechargement. */
uint32_t trainer_stage_seed(uint16_t battle, uint32_t seed);
void trainer_stage(Trainer *t, uint16_t battle, const Team *player, uint32_t seed);
Pokemon trainer_starter(int index, uint32_t *rng);
#define DRAFT_COUNT 5
/* Retourne vrai si l'offre spéciale est présente. bonus = -1 hors raid. */
bool trainer_offers(Pokemon offers[DRAFT_COUNT], uint16_t won, int bonus, const Team *team, uint32_t *rng);
uint8_t trainer_gift(uint32_t *rng);
void power_starters(uint32_t seed,int power,Pokemon out[3]);
int starter_signature(int species);
void starter_draw(uint32_t seed, uint8_t out[3]);
extern bool trainer_pre_evolutions;
uint16_t starter_at(int index);
void duel_draw(Team offers[12], uint32_t *rng);
uint32_t prize(const Trainer *t, uint16_t won, uint32_t seed);
int shop_level(uint16_t won);
int shop_unlock(uint16_t id);
int power_stock(uint16_t *stock, int power, uint16_t won, uint32_t seed);
void team_stones(uint16_t stock[3],const Team *party,uint16_t won,uint32_t seed);
uint16_t power_gift(const Team *party,int power);
void path_offers(Run *run,Pokemon *offers,int won,uint32_t seed);
static inline int training_limit(int won,int diff){return diff==DIFF_EASY || won>=20?66:won>=10?44:24;}
unsigned voucher(const Run *r);
void spend_voucher(Run *r,int id);
uint32_t path_price(const Run *r,int id);
void trainer_solo_adjust(Team *team,int stage);
void trainer_power(Trainer *t, int power);
uint32_t shop_price(uint16_t id, uint16_t won);
void stone_draw(uint8_t stones[3], uint16_t won, uint32_t seed);
/* Uniquement des objets au-dessus du niveau actuel de boutique. */
uint8_t trainer_loot(const Trainer *t, uint16_t battle, const Team *player, bool mega, uint32_t *rng);
/* Un Pokémon de l'espèce donnée, avec attaques, nature et objet choisis selon l'archétype et le
 * soin (skill) : sert aussi au draft. */
Pokemon trainer_build(uint16_t species, uint8_t archetype, uint8_t skill, bool item, uint32_t *rng);
/* Difficulté (DIFF_*) : taille des équipes, finesse de l'IA, force des Pokémon. */
extern int trainer_difficulty;
/* La méga-gemme de l'espèce (la première s'il y en a deux), ou ITEM_NONE. */
uint8_t species_stone(uint16_t species);
/* Combat en duo : les n Pokémon (au plus) que le dresseur amène contre cette équipe, les deux qui
 * ouvrent le combat en premier. */
void trainer_bring(const Trainer *t, const Team *opponent, int n, Team *out);
/* Un objet qui donne une forme à l'espèce (au hasard s'il y en a plusieurs, le premier si rng est
 * NULL), ou ITEM_NONE. */
uint8_t species_form_item(uint16_t species, uint32_t *rng);

#endif
