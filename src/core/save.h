/* Sauvegarde de la partie (Run : équipe, combat en cours, objets) dans le script Python pokemon.py,
 * qu'on voit et qu'on peut transférer depuis l'app Python de la calculatrice :
 *
 *   # PokeRush : sauvegarde automatique, ne pas modifier.
 *   SAVE_DATA = "UFIBAQAA…"
 *
 * La chaîne est le Base64 d'un bloc de 140 octets : en-tête, Run bit-packé, statistiques, somme de
 * contrôle. Sa taille ne change jamais, si bien que le fichier est toujours réécrit à sa place. */
#ifndef SAVE_H
#define SAVE_H
#include <stdbool.h>
#include "game/pokemon.h"

#define SAVE_FILE "pokemon.py"
#define SAVE_SLOTS 3
unsigned save_slot(void);
void save_select(unsigned index);

/* false si la sauvegarde n'a pas pu être écrite (mémoire pleine, fichier modifié à la main…). */
bool save_write(const Run *run, const RunStats *stats);
/* false s'il n'y a pas de sauvegarde, ou si elle est abîmée ou incohérente : *run est alors intact. */
bool save_read(Run *run, RunStats *stats); /* stats peut être NULL */

#include "game/trainer.h"
typedef struct PACKED { Pokemon offers[DRAFT_COUNT]; uint32_t gain; uint16_t won; uint8_t open; } Preparation;
bool resume_write(const Run *,const RunStats *,const Preparation *);
bool resume_read(Run *,RunStats *,Preparation *);
bool resume_clear(void);
#endif
