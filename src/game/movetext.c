#include "game/movetext.h"
#include <string.h>
#include "data.h"

static const char *const effect_text_fr[NUM_EFFECTS] = {
    [EFFECT_HIT] = "",
    [EFFECT_BURN] = "Brûle la cible",
    [EFFECT_PARALYZE] = "Paralyse la cible",
    [EFFECT_POISON] = "Empoisonne la cible",
    [EFFECT_BADLY_POISON] = "Empoisonne gravement",
    [EFFECT_SLEEP] = "Endort la cible",
    [EFFECT_FREEZE] = "Gèle la cible",
    [EFFECT_CONFUSE] = "Rend la cible confuse",
    [EFFECT_FLINCH] = "Apeure la cible",
    [EFFECT_TRI] = "Brûle, paralyse ou gèle",
    [EFFECT_T_ATK_DOWN] = "ATTAQUE ennemie -1",
    [EFFECT_T_DEF_DOWN] = "DÉFENSE ennemie -1",
    [EFFECT_T_SPA_DOWN] = "ATQ. SPÉ. ennemie -1",
    [EFFECT_T_SPD_DOWN] = "DÉF. SPÉ. ennemie -1",
    [EFFECT_T_SPE_DOWN] = "VITESSE ennemie -1",
    [EFFECT_T_ACC_DOWN] = "PRÉCISION ennemie -1",
    [EFFECT_T_ATK_DOWN2] = "ATTAQUE ennemie -2",
    [EFFECT_T_DEF_DOWN2] = "DÉFENSE ennemie -2",
    [EFFECT_T_SPD_DOWN2] = "DÉF. SPÉ. ennemie -2",
    [EFFECT_T_SPE_DOWN2] = "VITESSE ennemie -2",
    [EFFECT_T_SPA_DOWN2] = "ATQ. SPÉ. ennemie -2",
    [EFFECT_U_ATK_UP] = "Lanceur : ATTAQUE +1",
    [EFFECT_U_DEF_UP] = "Lanceur : DÉFENSE +1",
    [EFFECT_U_SPA_UP] = "Lanceur : ATQ. SPÉ. +1",
    [EFFECT_U_SPE_UP] = "Lanceur : VITESSE +1",
    [EFFECT_U_ATK_UP2] = "ATTAQUE +2",
    [EFFECT_U_DEF_UP2] = "DÉFENSE +2",
    [EFFECT_U_SPA_UP2] = "ATQ. SPÉ. +2",
    [EFFECT_U_SPD_UP2] = "DÉF. SPÉ. +2",
    [EFFECT_U_SPE_UP2] = "VITESSE +2",
    [EFFECT_U_ATK_SPE_UP] = "ATTAQUE et VITESSE +1",
    [EFFECT_U_SPA_SPD_UP] = "ATQ. et DÉF. SPÉ. +1",
    [EFFECT_U_ATK_DEF_UP] = "ATTAQUE et DÉFENSE +1",
    [EFFECT_U_DEF_SPD_UP] = "DÉF. et DÉF. SPÉ. +1",
    [EFFECT_U_ATK_SPA_UP] = "ATQ. et ATQ. SPÉ. +1",
    [EFFECT_U_SPA_SPD_SPE_UP] = "ATQ.S, DÉF.S, VIT. +1",
    [EFFECT_U_ALL_UP] = "Toutes les stats +1",
    [EFFECT_SHELL_SMASH] = "ATQ, ATQ.S, VIT +2, DÉF -1",
    [EFFECT_U_SPA_DOWN] = "Puis ATQ. SPÉ. -1",
    [EFFECT_U_SPA_DOWN2] = "Puis ATQ. SPÉ. -2",
    [EFFECT_U_SPE_DOWN] = "Puis VITESSE -1",
    [EFFECT_U_DEF_DOWN] = "Puis DÉFENSE -1",
    [EFFECT_U_ATK_DEF_DOWN] = "Puis ATQ. et DÉF. -1",
    [EFFECT_U_DEF_SPD_DOWN] = "Puis DÉF. et DÉF.S -1",
    [EFFECT_BELLY_DRUM] = "ATTAQUE max., 1/2 des PV",
    [EFFECT_CURSE] = "ATQ., DÉF. +1, VIT. -1",
    [EFFECT_RECOIL4] = "Recul : 1/4 des dégâts",
    [EFFECT_RECOIL3] = "Recul : 1/3 des dégâts",
    [EFFECT_RECOIL2] = "Recul : 1/2 des dégâts",
    [EFFECT_CRASH] = "Raté : perd 1/2 des PV",
    [EFFECT_DRAIN] = "Draine 1/2 des dégâts",
    [EFFECT_MULTI_HIT] = "Frappe 2 à 5 fois",
    [EFFECT_DOUBLE_HIT] = "Frappe 2 fois",
    [EFFECT_EXPLODE] = "Le lanceur est K.O.",
    [EFFECT_RECHARGE] = "Recharge au tour suivant",
    [EFFECT_SOLAR] = "Charge 1 tour (sauf soleil)",
    [EFFECT_CHARGE] = "Charge pendant 1 tour",
    [EFFECT_FIXED_LEVEL] = "Inflige toujours 50 PV",
    [EFFECT_FIXED_40] = "Inflige toujours 40 PV",
    [EFFECT_FAKE_OUT] = "Apeure, au 1er tour",
    [EFFECT_FACADE] = "×2 si le lanceur a un statut",
    [EFFECT_ERUPTION] = "Plus fort si PV élevés",
    [EFFECT_KNOCK_OFF] = "Fait tomber l'objet",
    [EFFECT_BRICK_BREAK] = "Brise les murs ennemis",
    [EFFECT_RAPID_SPIN] = "Retire les pièges, VIT +1",
    [EFFECT_RAMPAGE] = "2-3 tours, puis confusion",
    [EFFECT_PIVOT] = "Puis le lanceur est changé",
    [EFFECT_DRAG_OUT] = "Force l'ennemi à changer",
    [EFFECT_PSYSHOCK] = "Vise la DÉFENSE",
    [EFFECT_FOUL_PLAY] = "Utilise l'ATQ. ennemie",
    [EFFECT_BODY_PRESS] = "Utilise la DÉFENSE",
    [EFFECT_SUCKER_PUNCH] = "Si l'ennemi attaque",
    [EFFECT_HEX] = "×2 si la cible a un statut",
    [EFFECT_ACROBATICS] = "×2 sans objet tenu",
    [EFFECT_FREEZE_DRY] = "Super efficace sur l'Eau",
    [EFFECT_ALWAYS_CRIT] = "Toujours un coup critique",
    [EFFECT_COLLISION] = "+33 % si super efficace",
    [EFFECT_SUPER_FANG] = "Retire la moitié des PV",
    [EFFECT_JUDGMENT] = "Prend le type de l'objet tenu",
    [EFFECT_HEAL_HALF] = "Rend 1/2 des PV",
    [EFFECT_HEAL_WEATHER] = "Rend des PV (selon météo)",
    [EFFECT_REST] = "Rend tous les PV, dort",
    [EFFECT_PROTECT] = "Bloque les attaques",
    [EFFECT_SUBSTITUTE] = "Clone : coûte 1/4 des PV",
    [EFFECT_LEECH_SEED] = "Draine 1/8 PV par tour",
    [EFFECT_REFLECT] = "Dégâts physiques /2, 5 t.",
    [EFFECT_LIGHT_SCREEN] = "Dégâts spéciaux /2, 5 t.",
    [EFFECT_SPIKES] = "Blesse l'ennemi qui entre",
    [EFFECT_TOXIC_SPIKES] = "Empoisonne qui entre",
    [EFFECT_STEALTH_ROCK] = "Pierres : blesse qui entre",
    [EFFECT_RAIN] = "Pluie pendant 5 tours",
    [EFFECT_SUN] = "Soleil pendant 5 tours",
    [EFFECT_SAND] = "Tempête de sable, 5 tours",
    [EFFECT_HAIL] = "Neige pendant 5 tours",
    [EFFECT_BATON_PASS] = "Change, garde les stats",
    [EFFECT_ROAR] = "Chasse l'ennemi",
    [EFFECT_HAZE] = "Annule les stats modifiées",
    [EFFECT_HEAL_BELL] = "Soigne le statut de l'équipe",
    [EFFECT_TAUNT] = "Bloque les attaques statut",
    [EFFECT_TRICK_ROOM] = "Les lents d'abord, 5 tours",
    [EFFECT_TAILWIND] = "VITESSE ×2 pendant 4 tours",
    [EFFECT_ELECTRIC_TERRAIN] = "Champ Électrifié, 5 tours",
    [EFFECT_GRASSY_TERRAIN] = "Champ Herbu, 5 tours",
    [EFFECT_MISTY_TERRAIN] = "Champ Brumeux, 5 tours",
    [EFFECT_PSYCHIC_TERRAIN] = "Champ Psychique, 5 tours",
};

static const char *const effect_text_en[NUM_EFFECTS] = {
    [EFFECT_HIT] = "",
    [EFFECT_BURN] = "Burns the target",
    [EFFECT_PARALYZE] = "Paralyzes the target",
    [EFFECT_POISON] = "Poisons the target",
    [EFFECT_BADLY_POISON] = "Badly poisons",
    [EFFECT_SLEEP] = "Puts the target to sleep",
    [EFFECT_FREEZE] = "Freezes the target",
    [EFFECT_CONFUSE] = "Confuses the target",
    [EFFECT_FLINCH] = "Makes the target flinch",
    [EFFECT_TRI] = "Burn, paralysis or freeze",
    [EFFECT_T_ATK_DOWN] = "Foe's ATTACK -1",
    [EFFECT_T_DEF_DOWN] = "Foe's DEFENSE -1",
    [EFFECT_T_SPA_DOWN] = "Foe's SP. ATK -1",
    [EFFECT_T_SPD_DOWN] = "Foe's SP. DEF -1",
    [EFFECT_T_SPE_DOWN] = "Foe's SPEED -1",
    [EFFECT_T_ACC_DOWN] = "Foe's accuracy -1",
    [EFFECT_T_ATK_DOWN2] = "Foe's ATTACK -2",
    [EFFECT_T_DEF_DOWN2] = "Foe's DEFENSE -2",
    [EFFECT_T_SPD_DOWN2] = "Foe's SP. DEF -2",
    [EFFECT_T_SPE_DOWN2] = "Foe's SPEED -2",
    [EFFECT_T_SPA_DOWN2] = "Foe's SP. ATK -2",
    [EFFECT_U_ATK_UP] = "User: ATTACK +1",
    [EFFECT_U_DEF_UP] = "User: DEFENSE +1",
    [EFFECT_U_SPA_UP] = "User: SP. ATK +1",
    [EFFECT_U_SPE_UP] = "User: SPEED +1",
    [EFFECT_U_ATK_UP2] = "ATTACK +2",
    [EFFECT_U_DEF_UP2] = "DEFENSE +2",
    [EFFECT_U_SPA_UP2] = "SP. ATK +2",
    [EFFECT_U_SPD_UP2] = "SP. DEF +2",
    [EFFECT_U_SPE_UP2] = "SPEED +2",
    [EFFECT_U_ATK_SPE_UP] = "ATTACK and SPEED +1",
    [EFFECT_U_SPA_SPD_UP] = "SP. ATK and SP. DEF +1",
    [EFFECT_U_ATK_DEF_UP] = "ATTACK and DEFENSE +1",
    [EFFECT_U_DEF_SPD_UP] = "DEF and SP. DEF +1",
    [EFFECT_U_ATK_SPA_UP] = "ATK and SP. ATK +1",
    [EFFECT_U_SPA_SPD_SPE_UP] = "SP.ATK, SP.DEF, SPEED +1",
    [EFFECT_U_ALL_UP] = "All stats +1",
    [EFFECT_SHELL_SMASH] = "ATK, SPA, SPE +2, DEF -1",
    [EFFECT_U_SPA_DOWN] = "Then SP. ATK -1",
    [EFFECT_U_SPA_DOWN2] = "Then SP. ATK -2",
    [EFFECT_U_SPE_DOWN] = "Then SPEED -1",
    [EFFECT_U_DEF_DOWN] = "Then DEFENSE -1",
    [EFFECT_U_ATK_DEF_DOWN] = "Then ATK and DEF -1",
    [EFFECT_U_DEF_SPD_DOWN] = "Then DEF and SP. DEF -1",
    [EFFECT_BELLY_DRUM] = "Max ATTACK, costs 1/2 HP",
    [EFFECT_CURSE] = "ATK, DEF +1, SPEED -1",
    [EFFECT_RECOIL4] = "Recoil: 1/4 of damage",
    [EFFECT_RECOIL3] = "Recoil: 1/3 of damage",
    [EFFECT_RECOIL2] = "Recoil: 1/2 of damage",
    [EFFECT_CRASH] = "Miss: loses 1/2 HP",
    [EFFECT_DRAIN] = "Drains 1/2 of damage",
    [EFFECT_MULTI_HIT] = "Hits 2 to 5 times",
    [EFFECT_DOUBLE_HIT] = "Hits twice",
    [EFFECT_EXPLODE] = "The user faints",
    [EFFECT_RECHARGE] = "Must recharge next turn",
    [EFFECT_SOLAR] = "Charges 1 turn (not in sun)",
    [EFFECT_CHARGE] = "Charges for 1 turn",
    [EFFECT_FIXED_LEVEL] = "Always deals 50 HP",
    [EFFECT_FIXED_40] = "Always deals 40 HP",
    [EFFECT_FAKE_OUT] = "Flinches, first turn only",
    [EFFECT_FACADE] = "×2 if the user has a status",
    [EFFECT_ERUPTION] = "Stronger with high HP",
    [EFFECT_KNOCK_OFF] = "Knocks off the item",
    [EFFECT_BRICK_BREAK] = "Breaks the foe's screens",
    [EFFECT_RAPID_SPIN] = "Removes hazards, SPEED +1",
    [EFFECT_RAMPAGE] = "2-3 turns, then confusion",
    [EFFECT_PIVOT] = "Then the user switches out",
    [EFFECT_DRAG_OUT] = "Forces the foe to switch",
    [EFFECT_PSYSHOCK] = "Targets DEFENSE",
    [EFFECT_FOUL_PLAY] = "Uses the foe's ATTACK",
    [EFFECT_BODY_PRESS] = "Uses DEFENSE",
    [EFFECT_SUCKER_PUNCH] = "Only if the foe attacks",
    [EFFECT_HEX] = "×2 if the target has a status",
    [EFFECT_ACROBATICS] = "×2 with no held item",
    [EFFECT_FREEZE_DRY] = "Super effective on Water",
    [EFFECT_ALWAYS_CRIT] = "Always a critical hit",
    [EFFECT_COLLISION] = "+33 % if super effective",
    [EFFECT_SUPER_FANG] = "Halves the foe's HP",
    [EFFECT_JUDGMENT] = "Takes its held item's type",
    [EFFECT_HEAL_HALF] = "Restores 1/2 HP",
    [EFFECT_HEAL_WEATHER] = "Restores HP (weather)",
    [EFFECT_REST] = "Restores all HP, sleeps",
    [EFFECT_PROTECT] = "Blocks attacks",
    [EFFECT_SUBSTITUTE] = "Substitute: costs 1/4 HP",
    [EFFECT_LEECH_SEED] = "Drains 1/8 HP per turn",
    [EFFECT_REFLECT] = "Physical damage /2, 5 turns",
    [EFFECT_LIGHT_SCREEN] = "Special damage /2, 5 turns",
    [EFFECT_SPIKES] = "Hurts foes switching in",
    [EFFECT_TOXIC_SPIKES] = "Poisons foes switching in",
    [EFFECT_STEALTH_ROCK] = "Rocks: hurt foes switching in",
    [EFFECT_RAIN] = "Rain for 5 turns",
    [EFFECT_SUN] = "Sunshine for 5 turns",
    [EFFECT_SAND] = "Sandstorm for 5 turns",
    [EFFECT_HAIL] = "Snow for 5 turns",
    [EFFECT_BATON_PASS] = "Switches, keeps stat changes",
    [EFFECT_ROAR] = "Drives the foe out",
    [EFFECT_HAZE] = "Resets all stat changes",
    [EFFECT_HEAL_BELL] = "Cures the team's status",
    [EFFECT_TAUNT] = "Blocks status moves",
    [EFFECT_TRICK_ROOM] = "Slowest first, 5 turns",
    [EFFECT_TAILWIND] = "SPEED ×2 for 4 turns",
    [EFFECT_ELECTRIC_TERRAIN] = "Electric Terrain, 5 turns",
    [EFFECT_GRASSY_TERRAIN] = "Grassy Terrain, 5 turns",
    [EFFECT_MISTY_TERRAIN] = "Misty Terrain, 5 turns",
    [EFFECT_PSYCHIC_TERRAIN] = "Psychic Terrain, 5 turns",
};

void move_description(uint16_t move, char out[MOVETEXT_BYTES]) {
  const MoveInfo *m = &move_info[move];
  const char *text = L(effect_text_fr, effect_text_en)[m->effect];
  switch(move) {
    case MOVE_PLASMA_FISTS: strcpy(out,L("Normal en Électrik ce tour","Normal to Electric for turn")); return;
    case MOVE_BEAK_BLAST: strcpy(out,L("Brûle si contact avant tir","Burns on contact pre-shot")); return;
    case MOVE_PLUCK: case MOVE_BUG_BITE: strcpy(out,L("Mange la baie adverse","Eats the target's berry")); return;
    case MOVE_INCINERATE: strcpy(out,L("Détruit la baie adverse","Destroys the target's berry")); return;
    case MOVE_ROUND: strcpy(out,L("×2 après Chant Canon","×2 after another Round")); return;
    case MOVE_UPROAR: strcpy(out,L("Empêche le sommeil 3 tours","Prevents sleep for 3 turns")); return;
    case MOVE_STOMPING_TANTRUM: strcpy(out,L("×2 après un échec","×2 after a failed move")); return;
    case MOVE_FOLLOW_ME: strcpy(out,L("Attire les attaques en duo","Redirects attacks in doubles"));return;
    case MOVE_RAGE_POWDER: strcpy(out,L("Attire sauf immunité poudre","Redirects unless powder immune"));return;
    case MOVE_HELPING_HAND: strcpy(out,L("Puissance alliée +50 %","Ally power +50%"));return;
    case MOVE_WIDE_GUARD: strcpy(out,L("Bloque les attaques de zone","Blocks spread moves"));return;
    case MOVE_QUICK_GUARD: strcpy(out,L("Bloque les coups prioritaires","Blocks priority moves"));return;
    case MOVE_AURA_WHEEL: strcpy(out,L("VIT +1, type selon la forme","SPE +1, type follows form"));return;
    case MOVE_WEATHER_BALL: strcpy(out,L("Type et puissance selon météo","Power and type follow weather"));return;
    case MOVE_REVELATION_DANCE: strcpy(out,L("Prend le 1er type du lanceur","Uses user primary type"));return;
    case MOVE_GRASS_PLEDGE: case MOVE_WATER_PLEDGE: case MOVE_FIRE_PLEDGE:
      strcpy(out,L("Duo avec autre Aire : 150","Pair with different pledge: 150"));return;
    case MOVE_SURGING_STRIKES: strcpy(out,L("3 coups critiques","3 critical hits")); return;
    case MOVE_SALT_CURE: strcpy(out,L("Dégâts à chaque tour","Damage every turn")); return;
    case MOVE_GIGATON_HAMMER: strcpy(out,L("Pas deux fois de suite","Not twice in a row")); return;
    case MOVE_DRAINING_KISS: strcpy(out,L("Soigne 75 % des dégâts","Heals 75% of damage")); return;
    case MOVE_OBLIVION_WING: strcpy(out,L("Soigne 75 % des dégâts","Heals 75% of damage")); return;
    case MOVE_STEEL_BEAM: strcpy(out,L("Coûte la moitié des PV","Costs half of max HP")); return;
    case MOVE_BRINE: strcpy(out,L("×2 si cible à 50 % ou moins","×2 if target at half HP")); return;
    case MOVE_SCALE_SHOT: strcpy(out,L("2 à 5 coups, VIT+1 DÉF-1","2-5 hits, SPE+1 DEF-1")); return;
    case MOVE_EXPANDING_FORCE: strcpy(out,L("Zone sur Champ Psychique","Spread on Psychic Terrain")); return;
    case MOVE_SPIKY_SHIELD: strcpy(out,L("Abri et dégâts au contact","Protect + contact damage")); return;
    case MOVE_KINGS_SHIELD: strcpy(out,L("Bloque les coups, ATQ-1","Blocks hits, ATK-1")); return;
    case MOVE_ELECTRO_SHOT: strcpy(out,L("ATQ Spé+1, direct si pluie","SPA+1, instant in rain")); return;
    case MOVE_METEOR_BEAM: strcpy(out,L("ATQ Spé+1, puis attaque","SPA+1, then attacks")); return;
    case MOVE_FALSE_SWIPE: strcpy(out,L("Laisse au moins 1 PV","Leaves at least 1 HP")); return;
    case MOVE_ICE_SPINNER: strcpy(out,L("Détruit le champ","Removes terrain")); return;
    case MOVE_CEASELESS_EDGE: strcpy(out,L("Pose des Picots","Sets Spikes")); return;
    case MOVE_DRAGON_DARTS: strcpy(out,L("2 coups répartis en duo","2 hits split in doubles")); return;
    case MOVE_SPECTRAL_THIEF: strcpy(out,L("Vole les bonus avant le coup","Steals boosts before hit")); return;
    case MOVE_EERIE_SPELL: strcpy(out,L("Dernière attaque perd 3 PP","Last move loses 3 PP")); return;
    case MOVE_ROLLOUT: strcpy(out,L("Double à chaque coup, 5 tours","Doubles per hit, 5 turns")); return;
    case MOVE_PHOTON_GEYSER: strcpy(out,L("Utilise la meilleure attaque","Uses higher offense")); return;
    case MOVE_AVALANCHE: case MOVE_REVENGE: strcpy(out,L("×2 si touché par la cible","Double if struck by target")); return;
    case MOVE_RETALIATE: strcpy(out,L("×2 si allié K.O. tour passé","Double after ally fainted")); return;
    case MOVE_VICTORY_DANCE: strcpy(out,L("ATQ DÉF VIT +1","ATK DEF SPE +1")); return;
    case MOVE_V_CREATE: strcpy(out,L("DÉF D.SP VIT -1","DEF SPD SPE -1")); return;
    case MOVE_THROAT_CHOP: strcpy(out,L("Bloque les attaques sonores","Blocks sound moves")); return;
    case MOVE_GYRO_BALL: strcpy(out,L("Plus fort si plus lent","Stronger if slower")); return;
    case MOVE_ELECTRO_BALL: strcpy(out,L("Plus fort si plus rapide","Stronger if faster")); return;
    case MOVE_HEAT_CRASH: strcpy(out,L("Selon le rapport des poids","Based on weight ratio")); return;
    case MOVE_SHORE_UP: strcpy(out,L("Soin accru sous le sable","Heals more in sand")); return;
    case MOVE_HEAVY_SLAM: strcpy(out,L("Selon le rapport des poids","Based on weight ratio")); return;
    case MOVE_LOW_KICK: strcpy(out,L("Selon le poids adverse","Based on target weight")); return;
    case MOVE_GRASS_KNOT: strcpy(out,L("Selon le poids adverse","Based on target weight")); return;
    case MOVE_POLTERGEIST: strcpy(out,L("Cible avec objet requis","Target needs an item")); return;
    case MOVE_FISHIOUS_REND: strcpy(out,L("×2 si frappe en premier","×2 if moving first")); return;
    case MOVE_SACRED_SWORD: strcpy(out,L("Ignore DÉF et ESQ bonus","Ignores DEF and EVA stages")); return;
    case MOVE_THOUSAND_ARROWS: strcpy(out,L("Ramène la cible au sol","Grounds the target")); return;
    case MOVE_POLLEN_PUFF: strcpy(out,L("Soigne si lancé sur allié","Heals ally when targeted")); return;
  }
  out[0] = 0;
  if (text && *text) {
    strcpy(out, text);
    if (!move_is_status(m) && m->effect_chance) {
      char pct[8], *p = pct + sizeof pct;
      unsigned v = m->effect_chance;
      *--p = 0;
      do *--p = (char)('0' + v % 10); while (v /= 10);
      strcat(strcat(strcat(out, " ("), p), " %)");
    }
  } else if (move_priority(m) > 0) {
    strcpy(out, L("Frappe en premier", "Strikes first"));
  } else if (move_priority(m) < 0) {
    strcpy(out, L("Agit en dernier", "Moves last"));
  } else if (m->high_crit) {
    strcpy(out, L("Coups critiques fréquents", "High critical-hit ratio"));
  } else {
    strcpy(out, L("Aucun effet particulier", "No added effect"));
  }
}
