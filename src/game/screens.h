/* Les écrans hors combat : titre, choix du starter (un trio de starters par graine), draft,
 * choix d'un membre de l'équipe, d'une attaque, d'un objet, et la fiche d'un Pokémon. Chaque
 * fonction renvoie le choix du joueur, ou -1 s'il revient en arrière (*quit : touche Maison). */
#ifndef SCREENS_H
#define SCREENS_H
#include <stdbool.h>
#include <stdint.h>
#include "game/battle.h"
#include "game/trainer.h"

/* 0 : continuer, 1 : nouvelle partie, 2 : Carnet, 3 : succès, 4 : paramètres, 5 : quitter, 6 : duel local. */
extern int guide_path;
bool guide_compare_team(const Pokemon*,const Pokemon*,bool*);
void guide_combat(const Battle*,bool*);
void lesson(int,const Pokemon*,int,const Trainer*,bool*);
void brief(const Run*,const Trainer*,bool*);
void guide_summary(const Run*,const char*,int,unsigned,int,int,bool*);
int screen_title(const Run *saved, bool *quit);
/* Indice dans starter_species. */
int screen_starter(uint32_t seed,int power,Pokemon out[3],bool *quit);
/* Le Carnet : les espèces vues, obtenues, chromatiques (core/dex.h). */
void screen_dex(bool *quit);
/* Après victoire : recrutement, équipe, jeu, combat suivant. */
int screen_reward(const Pokemon *offers, const Run *run, const Trainer *next, uint32_t gain, int *cursor, bool *quit);
bool shop_match(const Pokemon*,int);
int screen_coach(const Pokemon*,const Run*,int*,const char**,bool*);
int screen_shop(const uint16_t *items,int n,const Run *run,bool mega,int *cursor,bool *quit);
bool screen_training(Pokemon *p,uint32_t money,uint32_t *cost,int limit,bool *quit);
int screen_learn(uint16_t *ids,int n,bool *quit);
/* Indice de l'offre choisie, MENU_BACK (retour au choix de la récompense) ou MENU_ALT (le menu) ;
 * cursor : celle sous le curseur au départ, mise à jour. next : le prochain adversaire, annoncé dans le
 * bandeau (ou NULL). */
int screen_draft(const Pokemon *offers, int n, const Team *team, const Trainer *next, int *cursor, bool *quit);
int screen_team(const char *title, const Team *team, bool *quit);
/* Combat en duo : l'équipe adverse (6 Pokémon) face à la vôtre, dont on choisit les 4 qui combattent
 * (tous s'il y en a 4 ou moins), dans l'ordre : les deux premiers ouvrent. order reçoit leurs indices ;
 * renvoie leur nombre (0 : Maison). */
int screen_local_preview(const Team *,const Trainer *,uint8_t order[4],bool *);
int screen_preview(const Team *mine, const Trainer *foe, uint8_t order[4], bool *quit);
/* Une attaque parmi moves[0..n-1] (p : le Pokémon concerné, pour l'efficacité et le titre). */
int screen_moves(const char *title, const uint16_t *moves, int n, bool *quit);
int screen_items(const char *title, const uint16_t *items, int n, bool *quit);
/* Fiche d'un Pokémon en combat (stats modifiées, statut, PP) ; Gauche / Droite : l'autre camp. */
void screen_summary(Battle *b, int pos, bool *quit);
/* Ce que fait un objet. */
const char *item_description(uint16_t item);

#endif
