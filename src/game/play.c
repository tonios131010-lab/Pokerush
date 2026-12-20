/* La partie : difficulté, graine, starter, combats, butin, draft, checkpoints sauvegardés tous les 10
 * combats, Boss tous les 10 combats, Méga-Anneau au combat 10, légendaire garanti au draft du combat 20,
 * raids de légendaires géants, Maître au combat 100 (cinématique et Hall of Fame), puis Kanto. Mode
 * Nuzlocke au choix (une défaite y termine la partie). Le Carnet, le journal et les succès suivent tout. */
#include "game/play.h"
#include <string.h>
#include "core/dex.h"
#include "core/rng.h"
#include "core/save.h"
#include "data.h"
#include "game/battle.h"
#include "game/fight.h"
#include "game/meta.h"
#include "game/screens.h"
#include "game/trainer.h"
#include "gfx/menu.h"
#include "gfx/widgets.h"
#include "platform/input.h"
#include "platform/pc.h"

RunStats run_stats;
static Run run;
static bool quit;
static uint32_t rng;

static const char *num(char *buf, unsigned v) { /* buf : 12 octets */
  char *p = buf + 11;
  *p = 0;
  do *--p = (char)('0' + v % 10); while (v /= 10);
  return p;
}

static void own(const Pokemon *p) {
  dex_own(p->species, p->shiny);
  if(p->shiny && run_stats.shinies<UINT16_MAX)run_stats.shinies++;
  if (p->shiny) achieve(ACH_SHINY, &quit);
  if (dex_count(dex.owned) >= 100) achieve(ACH_DEX100, &quit);
}

static bool save_all(void) {
  bool ok = save_write(&run, &run_stats);
  if(ok)ok=resume_clear();
  if (run.battle > dex.best) dex.best = run.battle;
  bool book = dex_save();
  if (!ok || !book)
    menu_message(!ok ? L("Échec sauvegarde partie !", "Run save failed!") :
                       L("Échec sauvegarde carnet !", "Dex save failed!"), &quit);
  return ok && book;
}

static bool purchase(const char *what,uint32_t price) {
  if(price>run.money) {
    menu_message(L("Solde insuffisant.","Not enough money."),&quit);
    return false;
  }
  char text[164],b[12];
  strcpy(text,what);
  strcat(strcat(strcat(text,"\n"),num(b,price)),L(" P · Confirmer ?"," P · Confirm?"));
  if(!menu_confirm(text,&quit) || quit) return false;
  run.money-=price;
  return true;
}

/* Nouvelle attaque (parmi celles que l'espèce peut apprendre) ; false si le joueur revient en arrière. */
static bool change_move(Pokemon *p,bool local) {
  uint16_t slots[MOVES_MAX];
  for (uint8_t k = 0; k < MOVES_MAX; k++) slots[k] = pokemon_move(p, k);
  const SpeciesInfo *s = &species_info[p->species];
  static uint16_t ids[128];
  int n = 0;
  for (uint8_t i = 0; i < s->learn_cnt; i++) {
    uint16_t mv = species_learnset(s, i);
    if(mv==MOVE_TERA_BLAST)continue;
    bool known = false;
    for (uint8_t k = 0; k < MOVES_MAX; k++) known |= pokemon_move(p, k) == mv;
    if (!known) ids[n++] = mv;
  }
  if (!n) {
    menu_message(L("Toutes les attaques disponibles sont déjà connues.", "All available moves are already known."), &quit);
    return false;
  }
  for (;;) {
    int slot = screen_moves(L("Oublier quelle attaque ?", "Forget which move?"), slots, MOVES_MAX, &quit);
    if (slot < 0) return false;
    int c = screen_learn(ids,n,&quit);
    if (quit) return false;
    if (c < 0) continue; /* retour : une autre attaque à oublier */
    static char what[96];
    strcat(strcat(strcat(strcpy(what, move_name(slots[slot])), " → "), move_name(ids[c])), ".");
    Pokemon edited=*p;
    pokemon_set_move(&edited,slot,ids[c]);
    int crystal=p->item;
    if(!local && run_power(&run)==POWER_Z && run.reward && run.reward<=25 &&
       z_usable(p,ITEM_PIKANIUM_Z+run.reward-1))crystal=ITEM_PIKANIUM_Z+run.reward-1;
    if(!local && z_usable(p,crystal) && !z_usable(&edited,crystal) &&
       !menu_confirm(L("Le cristal Z deviendra inutilisable. Continuer ?","This disables the Z-Crystal. Continue?"),&quit))continue;
    if (!local && !purchase(what,PR_MOVE_COST)) {
      if (quit) return false;
      continue;
    }
    pokemon_set_move(p, (uint8_t)slot, ids[c]);
    return true;
  }
}

/* Une autre nature ; false si le joueur revient en arrière. */
static bool change_nature(Pokemon *p,bool local) {
  static char labels[NUM_NATURES][40];
  const char *items[NUM_NATURES];
  const char *const stat[6] = {"", L("ATQ", "ATK"), L("DÉF", "DEF"), L("VIT", "SPE"), L("A.SP", "SPA"), L("D.SP", "SPD")};
  for (int n = 0; n < NUM_NATURES; n++) {
    strcpy(labels[n], nature_names[n]);
    if (n / 5 != n % 5) strcat(strcat(strcat(strcat(labels[n], "  +"), stat[n / 5 + 1]), " -"), stat[n % 5 + 1]);
    items[n] = labels[n];
  }
  Menu m = {.title = L("Quelle nature ?", "Which nature?"), .items = items, .n = NUM_NATURES, .hue = 3, .cursor = p->nature};
  for (;;) {
    int n = menu_run(&m, &quit);
    if (n < 0) return false;
    if (n == p->nature) { menu_message(L("Nature déjà active.", "Already active."), &quit); continue; }
    static char what[64];
    strcat(strcat(strcpy(what, L("Nature ", "Nature: ")), nature_names[n]), ".");
    if (local || purchase(what,PR_NATURE_COST)) return p->nature = (uint8_t)n, true;
    if (quit) return false;
  }
}

static void train(void) {
  lesson(1,run.team.mon,run.team.count,NULL,&quit);
  while(!quit) {
    int who=screen_team(L("ENTRAÎNER","TRAIN"),&run.team,&quit);
    if(who<0) return;
    Pokemon *p=&run.team.mon[who];
    int row=0;
    while(!quit) {
      char talent[96],nature[64];
      uint16_t other=species_ability(pokemon_species(p),!p->ability);
      strcat(strcat(strcpy(talent,ability_names[pokemon_ability(p)])," → "),ability_names[other]);
      strcat(strcat(strcpy(nature,L("Nature actuelle : ","Current nature: ")),nature_names[p->nature]),".");
      int cap=training_limit(run.battle,trainer_difficulty);
      const char *why[]={cap==24?L("24 points. Après le boss 10, 44. Aucun remboursement.","24 points. 44 after boss 10. No refunds."):cap==44?L("44 points. Après le boss 20, 66. Aucun remboursement.","44 points. 66 after boss 20. No refunds."):L("66 points, 32 par stat. Aucun remboursement.","66 total, 32 per stat. No refunds."),
                         L("Trier les attaques par type ou par nom avec {ALT}.","Sort moves by type or name with {ALT}."),nature,talent};
      int op=screen_coach(p,&run,&row,why,&quit);
      if(op<0) break;
      if(op==0) {
        Pokemon edited=*p;
        uint32_t cost=0;
        if(screen_training(&edited,run.money,&cost,training_limit(run.battle,trainer_difficulty),&quit) && purchase(L("Modifier les statistiques ?","Apply stat changes?"),cost)) *p=edited;
      } else if(op==1) change_move(p,false);
      else if(op==2) change_nature(p,false);
      else if(purchase(talent,PR_ABILITY_COST)) p->ability^=1;
    }
  }
}

/* L'équipe, réordonnable : choisir un Pokémon, puis celui avec qui il échange sa place. */
static void view_team(void) {
  while (!quit) {
    int a = screen_team(L("ÉQUIPE","TEAM"), &run.team, &quit);
    if (a < 0) return;
    int b = screen_team(L("Échanger sa place avec ?", "Swap places with?"), &run.team, &quit);
    if (b < 0 || b == a) continue;
    Pokemon tmp = run.team.mon[a];
    run.team.mon[a] = run.team.mon[b], run.team.mon[b] = tmp;
  }
}

/* Donne un objet du sac à un membre (l'ancien objet retourne dans le sac). */
static bool give_item(void) {
  uint16_t items[BAG_MAX];
  int idx[BAG_MAX], n = 0;
  for (int i = 0; i < BAG_MAX; i++)
    if (run.bag[i]) idx[n] = i, items[n++] = run.bag[i];
  if (!n) return menu_message(L("Le sac est vide.", "The bag is empty."), &quit), false;
  int c = screen_items(L("Donner quel objet ?", "Give which item?"), items, n, &quit);
  if (c < 0) return false;
  int who = screen_team(L("À quel POKéMON ?", "To which POKéMON?"), &run.team, &quit);
  if (who < 0) return false;
  if(run_power(&run)==POWER_Z && items[c]>=ITEM_NORMALIUM_Z && !z_usable(&run.team.mon[who],items[c])){
    menu_message(L("Ce Pokémon ne connaît aucune attaque compatible.","No compatible move on this Pokémon."),&quit);
    return false;
  }
  uint16_t old = run.team.mon[who].item;
  run.team.mon[who].item = run.bag[idx[c]];
  run.bag[idx[c]] = old;
  return true;
}

static int free_slot(void) {
  for(int j=0;j<BAG_MAX;j++) if(!run.bag[j]) return j;
  return -1;
}

static bool store_loot(uint16_t loot) {
  static char text[64];
  for (int i = 0; i < BAG_MAX; i++)
    if (!run.bag[i]) {
      run.bag[i] = loot;
      if(boss_recap && !recap_items[1]){recap_items[!!recap_items[0]]=loot;return true;}
      strcat(strcat(strcpy(text, L("Vous trouvez :\n", "You found:\n")), item_names[loot]), " !");
      menu_message(text, &quit);return true;
    }
  strcpy(text, L("Sac plein ! Prendre ", "Full bag! Take "));
  strcat(strcat(text, item_names[loot]), " ?");
  if (!menu_confirm(text, &quit) || quit) return false;
  uint16_t choices[BAG_MAX];memcpy(choices,run.bag,sizeof choices);
  int i = screen_items(L("Quel objet remplacer ?", "Replace which item?"), choices, BAG_MAX, &quit);
  if (i >= 0 && !quit && menu_confirm(L("Remplacer cet objet ?", "Replace this item?"), &quit)) {run.bag[i] = loot;return true;}
  return false;
}

#include "game/rewards.inc"
static bool buy_item(int id){
  if(!purchase(item_names[id],path_price(&run,id)))return false;
  spend_voucher(&run,id);
  return true;
}
static void shop(bool mega,bool *sold) {
  if(mega && run.battle<10) return menu_message(L("Battez le boss du combat 10.","Defeat boss 10 first."),&quit);
  if(mega && *sold) return menu_message(L("Revenez après le combat suivant.","Come back after the next battle."),&quit);
  lesson(2,run.team.mon,run.team.count,NULL,&quit);
  if(quit)return;
  uint16_t stock[NUM_ITEMS];
  int n=0,cursor=0;
  if(mega) {
    n=power_stock(stock,run_power(&run),run.battle,run_stats.seed);
    if(!run_power(&run))team_stones(stock,&run.team,run.battle,run_stats.seed);
    if(run_power(&run)==POWER_Z){
      int first=0;
      for(int pass=0;pass<2;pass++)for(int j=first;j<n;j++){
        int id=stock[j];
        if((z_spec(id)!=NULL)!=(pass==0))continue;
        for(int k=0;k<run.team.count;k++)if(z_usable(&run.team.mon[k],id)){
          memmove(stock+first+1,stock+first,(j-first)*sizeof *stock);
          stock[first++]=id;break;
        }
      }
    }
  } else {
    for(int level=shop_level(run.battle);level>=0;--level)
      for(int i=1;i<NUM_ITEMS;i++) if(shop_unlock(i)==level) stock[n++]=(uint8_t)i;
  }
  while(!quit) {
    int c=screen_shop(stock,n,&run,mega,&cursor,&quit);
    if(c<0) return;
    if(mega && run_power(&run)==POWER_TERA){
      int id=stock[c],who=screen_team(item_names[id],&run.team,&quit);
      if(who<0)continue;
      Pokemon *p=&run.team.mon[who];
      int slot=-1;
      if(id==ITEM_TM_TERA_BLAST){
        uint16_t moves[MOVES_MAX];bool known=false;
        for(int k=0;k<MOVES_MAX;k++){
          moves[k]=pokemon_move(p,k);
          if(moves[k]==MOVE_TERA_BLAST)known=true;
          if(!moves[k] && slot<0)slot=k;
        }
        if(known){menu_message(L("Attaque déjà connue.","Already learned."),&quit);continue;}
        if(slot<0)slot=screen_moves(L("Oublier quelle attaque ?","Forget which move?"),moves,MOVES_MAX,&quit);
        if(slot<0)continue;
      }else if(tera_locked(p) || tera_type(p)==item_info[id].type){
        menu_message(tera_locked(p)?L("Type Téra lié à la forme.","Tera type locked to form."):L("Type Téra déjà actif.","Already this Tera type."),&quit);
        continue;
      }
      if(!buy_item(id))continue;
      if(slot>=0)pokemon_set_move(p,slot,MOVE_TERA_BLAST);
      else {p->tera_choice=item_info[id].type+1;run.reward|=1;}
      *sold=true;
      menu_message(slot>=0?L("Téra Explosion apprise !","Tera Blast learned!"):L("Éclat utilisé ! Type Téra modifié.","Shard used! Tera type changed."),&quit);
      return;
    }
    if(stock[c]==ITEM_MAX_SOUP){
      int j=screen_team("Maxi Soupe",&run.team,&quit);
      if(j<0)continue;
      Pokemon *p=&run.team.mon[j];
      if(!giant_id(p->species)||p->gmax||p->g_pause){
        menu_message(L("Incompatible ou déjà Gigamax.","Incompatible or already G-Max."),&quit);
        continue;
      }
      if(!buy_item(ITEM_MAX_SOUP))continue;
      p->gmax=1;
      *sold=true;
      menu_message(L("Facteur Gigamax obtenu !","Gigantamax factor gained!"),&quit);
      return;
    }
    int slot=free_slot();
    if(slot<0) return menu_message(L("Sac plein ! Faites de la place.","Bag full! Free up space first."),&quit);
    uint16_t id=stock[c];
    bool usable=false;
    for(int k=0;k<run.team.count;k++)usable|=shop_match(&run.team.mon[k],id);
    if(!usable && !menu_confirm(L("Aucun porteur compatible. Acheter quand même ?","No compatible holder. Buy anyway?"),&quit))continue;
    if(!buy_item(id)) continue;
    run.bag[slot]=id;
    pc_sfx(SFX_SELECT);
    if(mega) { *sold=true; return; }
  }
}

static void bag_menu(void) {
  while(!quit) {
    const char *items[]={L("DONNER","GIVE"),L("RETIRER","TAKE BACK"),L("JETER","DISCARD")};
    int c=menu_illustrated(L("SAC","BAG"),items,(uint8_t[]){ART_GIVE,ART_TAKE,ART_DISCARD},2,&quit);
    if(c<0) return;
    if(c==0) give_item();
    if(c==1) {
      int slot=free_slot();
      if(slot<0) {menu_message(L("Sac plein !","Bag full!"),&quit);continue;}
      int who=screen_team(L("Retirer quel objet ?","Take whose item?"),&run.team,&quit);
      if(who>=0) {
        run.bag[slot]=run.team.mon[who].item;
        run.team.mon[who].item=0;
      }
    }
    if(c==2) {
      uint16_t ids[BAG_MAX],slots[BAG_MAX]; int n=0;
      for(int i=0;i<BAG_MAX;i++) if(run.bag[i]) slots[n]=i,ids[n++]=run.bag[i];
      if(!n) {menu_message(L("Sac vide.","Bag empty."),&quit);continue;}
      int i=screen_items(L("Jeter quel objet ?","Discard which item?"),ids,n,&quit);
      if(i>=0 && menu_confirm(L("Jeter définitivement ?","Discard for good?"),&quit)) run.bag[slots[i]]=0;
    }
  }
}

static void team_menu(bool *sold) {
  lesson(3,run.team.mon,run.team.count,NULL,&quit);
  while(!quit) {
    if(run_power(&run)==POWER_MEGA && (run.reward&1))claim_stone();
    if(run_power(&run)==POWER_Z && run.battle>=10 && run.reward && run.reward<=25 &&
       store_loot(ITEM_PIKANIUM_Z+run.reward-1))run.reward=0;
    if(quit)return;
    const char *items[]={L("RÉORGANISER","REORDER"),L("OBJETS","ITEMS"),L("ENTRAÎNEMENT","TRAINING"),"GIGAMAX"};
    int op;
    if(run_power(&run)==POWER_MAX && run.battle>=10){
      Menu menu={.title=L("ÉQUIPE","TEAM"),.items=items,.n=4,.art=(uint8_t[]){ART_REORDER,ART_BAG,ART_TRAIN,ART_MAX},.hue=1};
      op=menu_run(&menu,&quit);
    }else op=menu_illustrated(L("ÉQUIPE","TEAM"),items,(uint8_t[]){ART_REORDER,ART_BAG,ART_TRAIN},1,&quit);
    if(op==3)toggle_factor();
    if(op<0) return;
    if(op==0) view_team();
    if(op==2) train();
    while(op==1 && !quit) {
      char title[48],b[12];
      strcat(strcat(strcpy(title,L("OBJETS · ","ITEMS · ")),num(b,run.money))," P");
      const char *opts[]={L("SAC","BAG"),L("BOUTIQUE","SHOP"),
        run.battle<10?L("POUVOIR · BOSS 10","POWER · BOSS 10"):run_power(&run) ? (*sold ? L("ÉPUISÉ","SOLD OUT") : run_power(&run)==POWER_TERA ? L("BOUTIQUE TÉRA","TERA SHOP") :
          run_power(&run)==POWER_MAX ? "DYNAMAX" : L("CRISTAUX Z","Z CRYSTALS")) :
        run.battle<10?L("MÉGA-GEMMES · BOSS 10","MEGA STONES · BOSS 10"):
        *sold?L("MÉGA-GEMMES · ÉPUISÉ","MEGA STONES · SOLD"):L("MÉGA-GEMMES","MEGA STONES")};
      int c=menu_illustrated(title,opts,(uint8_t[]){ART_BAG,ART_SHOP,(uint8_t[]){ART_MEGA,ART_TERA,ART_MAX,ART_Z}[run_power(&run)]},2,&quit);
      if(c<0) break;
      if(c==0) bag_menu(); else shop(c==2,sold);
    }
  }
}

static void game_menu(void) {
  while(!quit) {
    const char *opts[]={L("CARNET","POKéDEX"),L("SUCCÈS","ACHIEVEMENTS"),L("PARAMÈTRES","SETTINGS")};
    int op=menu_illustrated(L("JEU","GAME"),opts,game_icons,1,&quit);
    if(op<0) return;
    if(op==0) screen_dex(&quit);
    if(op==1) screen_achievements(&quit);
    if(op==2) screen_settings(&quit);
  }
}

/* Recruter une des offres : false si le joueur revient au choix de la récompense. */
static bool recruit(Pokemon *offers, int n, const Trainer *next) {
  static int cursor;
  cursor = cursor < n ? cursor : 0;
  for (;;) {
    int c = screen_draft(offers, n, &run.team, next, &cursor, &quit);
    if (quit) return false;
    if (c < 0) return false;
    /* une équipe complète : la recrue prend la place d'un membre ; sinon elle s'ajoute */
    int slot = run.team.count;
    if (run.team.count == TEAM_MAX) {
      slot = screen_team(L("Remplacer qui ?", "Replace whom?"), &run.team, &quit);
      if (slot < 0) continue;
    }
    static char what[96];
    strcpy(what, species_name(offers[c].species));
    if (slot < run.team.count) strcat(strcat(strcat(what, L(" remplace ", " replaces ")), species_name(run.team.mon[slot].species)), ".");
    else strcat(what, L(" rejoint l'équipe.", " joins the team."));
    if (!(slot<run.team.count?guide_compare_team(&offers[c],&run.team.mon[slot],&quit):menu_confirm(what,&quit))) {
      if (quit) return false;
      continue;
    }
    if (slot < run.team.count) {
      uint16_t held=run.team.mon[slot].item;
      if(held && !store_loot(held) && (quit || !menu_confirm(L("Perdre cet objet ?","Discard held item?"),&quit)))continue;
    }
    run.team.mon[slot] = offers[c];
    if (slot == run.team.count) run.team.count++;
    own(&offers[c]);
    if(run_power(&run)==POWER_MEGA && (run.reward&1))claim_stone();
    if (offers[c].species == SPECIES_CLAUDE_CODE) achieve(ACH_CLAUDE, &quit);
    if (run.team.count == TEAM_MAX) achieve(ACH_FULL_TEAM, &quit);
    return true;
  }
}

static bool resume_error,in_preparation;
static void remember(Preparation *prep,bool sold) {
  run.flags=(run.flags & ~RUN_SPECIAL_SOLD) | (sold?RUN_SPECIAL_SOLD:0);
  run.seed=rng;
  bool failed=!resume_write(&run,&run_stats,prep);
  if(failed && !resume_error && !quit)
    menu_message(L("Reprise impossible ! Vérifiez la mémoire Python.","Resume save failed! Check Python storage."),&quit);
  resume_error=failed;
}

/* run.battle désigne toujours le prochain combat sur disque. Le menu utilise
 * le numéro de la victoire pour le gain, les prix et les déblocages. */
static void prepare(Preparation *prep,const Trainer *next) {
  pc_music(MUSIC_DRAFT);
  in_preparation=true;
  int cursor=prep->open?0:1;
  bool sold=(run.flags & RUN_SPECIAL_SOLD)!=0;
  uint16_t stage=run.battle;
  if(prep->open)lesson(0,prep->offers,DRAFT_COUNT,NULL,&quit);
  if(next && next->boss)brief(&run,next,&quit);
  if(prep->won>=10)lesson(5,run.team.mon,run.team.count,NULL,&quit);
  while(!quit) {
    if(prep->won)run.battle=prep->won;
    int c=screen_reward(prep->open?prep->offers:NULL,&run,next,
                        prep->won?prep->gain:UINT32_MAX,&cursor,&quit);
    if(c==0 && prep->open && recruit(prep->offers,DRAFT_COUNT,next)) {
      prep->open=0;
      cursor=1;
    }
    if(c==1) {
      if(!prep->won)run.battle=stage-1;
      team_menu(&sold);
    }
    if(c==2)game_menu();
    run.battle=stage;
    if(c==3 && !quit) {
      if(prep->open && run.team.count<TEAM_MAX &&
         !menu_confirm(L("Une place est libre. Partir sans recruter ?","Free team slot. Skip recruitment?"),&quit)){
        if(quit)break;
        continue;
      }
      /* À partir du lancement, la sélection est définitive. */
      prep->open=0;
      prep->won=0;
    }
    remember(prep,sold);
    if(quit || c<0 || c==3) {
      dex_save();
      break;
    }
  }
  in_preparation=false;
}

static void draft(uint16_t won,int bonus,const Trainer *next,uint32_t gain,const char *boss,unsigned goals) {
  Preparation prep={.won=won,.gain=gain,.open=1};
  if(bonus>=0 && !quit){
    Pokemon raid=trainer_build(bonus,ARCH_BALANCED,8,false,&rng);
    raid.shiny=!rng_below(&rng,PR_SHINY_RARE);
    dex_see(bonus);
    if(menu_confirm(L("Recruter aussi le Pokémon du raid ?","Recruit the raid Pokémon as a bonus?"),&quit))recruit(&raid,1,next);
  }
  bool secret=trainer_offers(prep.offers,won,-1,&run.team,&rng);
  path_offers(&run,prep.offers,won,run_stats.seed);
  for(int i=0;i<DRAFT_COUNT;i++)dex_see(prep.offers[i].species);
  run.battle=next_round(won);
  remember(&prep,false);
  if(boss && !quit){
    dex_save();
    guide_summary(&run,boss,won,gain,goals,evolution_count,&quit);
    if(quit)return;
  }
  if(secret && !quit)menu_message(L("Un signal étrange… Un POKéMON inconnu se cache parmi les offres !",
                                  "A strange signal… An unknown POKéMON hides among the offers!"),&quit);
  prepare(&prep,next);
}

static bool new_game(bool had_save) {
  if (had_save && !menu_confirm(L("Effacer la partie en cours\net en commencer une autre ?", "Erase the current game\nand start a new one?"), &quit)) return false;
  const char *const diffs[3] = {L("FACILE", "EASY"), L("NORMAL", "NORMAL"), L("DIFFICILE", "HARD")};
  const char *const diff_why[3] = {
      L("6 adversaires au combat " PR_STR(PR_FULL_EASY) ". Les dresseurs sont plus indulgents.",
        "6 opponents by battle " PR_STR(PR_FULL_EASY) ". Trainers go easier on you."),
      L("6 adversaires au combat " PR_STR(PR_FULL_NORMAL) ". Difficulté classique.",
        "6 opponents by battle " PR_STR(PR_FULL_NORMAL) ". Standard difficulty."),
      L("6 adversaires au combat " PR_STR(PR_FULL_HARD) ". Des dresseurs plus habiles.",
        "6 opponents by battle " PR_STR(PR_FULL_HARD) ". More skilled trainers.")};
  Menu dm = {.title = L("Difficulté", "Difficulty"), .items = diffs, .descs = diff_why, .n = 3, .hue = 1, .cursor = 1};
  uint32_t previous=rng;int mode=0,power=0,sm=0;
choose_diff:;
  int diff = menu_run(&dm, &quit);
  if (diff < 0) return false;
  const char *const modes[2] = {L("MODE NORMAL", "NORMAL MODE"), L("MODE NUZLOCKE (K.O. = PERDU)", "NUZLOCKE (FAINTED = LOST)")};
  const char *const mode_why[2] = {L("Une défaite renvoie au dernier palier sauvegardé (réglable dans les PARAMÈTRES).", "A loss sends you back to the last checkpoint (set in SETTINGS)."),
                                           L("Un POKéMON K.O. quitte l'équipe, et une défaite termine la partie.", "A fainted POKéMON leaves the team, and a loss ends the game.")};
choose_mode:;
  Menu mm={.title=L("Mode","Mode"),.items=modes,.descs=mode_why,.n=2,.cursor=mode,.hue=1};
  int selected=menu_run(&mm,&quit);
  if(quit)return false;
  if(selected<0)goto choose_diff;
  mode=selected;
  const char *const powers[]={L("MÉGA-ÉVOLUTION","MEGA EVOLUTION"),L("TÉRACRISTALLISATION","TERASTALLIZATION"),"DYNAMAX",L("ATTAQUES Z","Z-MOVES")};
  const char *const why[]={
    L("Une Méga-Gemme adaptée transforme son porteur après le boss 10.","A matching Mega Stone transforms its holder after boss 10."),
    L("Starter avec Téra tactique. Éclats et CT après le boss 10.","Custom starter Tera type. Shards and TM after boss 10."),
    L("Dynamax sans objet. Starter Gigamax après le boss 10.","No held item. Starter G-Max after boss 10."),
    L("Starter avec attaque signature. Cristal offert après le boss 10.","Signature starter. Free Z-Crystal after boss 10.")};
choose_power:;
  Menu power_menu={.cursor=power,.title=L("Pouvoir de la partie","Run power"),.items=powers,.descs=why,.n=4,.hue=1,
                   .art=(uint8_t[]){ART_MEGA,ART_TERA,ART_MAX,ART_Z}};
  selected=menu_run(&power_menu,&quit);
  if(quit)return false;
  if(selected<0)goto choose_mode;
  power=selected;
  const char *const seeds[2] = {L("GRAINE ALÉATOIRE", "RANDOM SEED"), L("SAISIR UNE GRAINE", "ENTER A SEED")};
  const char *const seed_why[2] = {L("Des dresseurs et des drafts tirés au hasard.", "Random trainers and drafts."),
                                           L("Rejouer une partie précise : sa graine s'affiche au bilan de fin.", "Replay a specific game: its seed is shown in the final summary.")};
choose_seed:;
  rng=previous;
  Menu seed_menu={.title=L("Graine de la partie","Game seed"),.items=seeds,.descs=seed_why,.n=2,.cursor=sm,.hue=1};
  selected=menu_run(&seed_menu,&quit);
  if(quit)return false;
  if(selected<0)goto choose_power;
  sm=selected;
  uint32_t seed = rng_next(&rng);
  if (sm == 1 && !seed_entry(&seed, &quit)){if(quit)return false;goto choose_seed;}
  rng = seed ? seed : 1;
  trainer_difficulty = diff;
  if (quit) return false;
  Pokemon starters[3]={0};
  int c = screen_starter(rng,power,starters,&quit);
  if(quit)return false;
  if(c<0)goto choose_seed;
  memset(&run, 0, sizeof run);
  memset(&run_stats, 0, sizeof run_stats);
  run_stats.seed = rng;
  run.battle = 1;
  run.trainer_seed = trainer_stage_seed(1, run_stats.seed);
  run.flags = (uint16_t)((mode ? RUN_NUZLOCKE : 0) | diff << RUN_DIFF_SHIFT | power << 5);
  run.team.count = 1;
  run.team.mon[0] = starters[c];
  if(power==POWER_Z)run.reward=starter_signature(starters[c].species)-ITEM_PIKANIUM_Z+1;
  own(&run.team.mon[0]);
  /* Les cadeaux n'utilisent ni gemmes ni objets de forme d'espèces absentes. */
  int gifts = dex_count(dex.owned) / 50;
  uint32_t gifts_rng = rng;
  for (int i = 0; i < gifts && i < 4; i++) run.bag[i] = trainer_gift(&gifts_rng);
  if (run.bag[0]) menu_message(L("Le CARNET vous offre\ndes objets pour la route !", "The POKéDEX gives you\nitems for the road!"), &quit);
  run.seed = rng;
  dex.runs++;
  if(!save_all() && !quit)
    return menu_confirm(L("Continuer malgré l'échec de sauvegarde ?","Continue despite the save error?"),&quit);
  return !quit;
}

/* Le butin du dresseur vaincu, s'il y en a, rangé dans le sac. */

static void take_loot(const Trainer *t, uint16_t n) {
  uint8_t loot = trainer_loot(t, n, &run.team, (run.flags & RUN_MEGA) != 0, &rng);
  if (loot) store_loot(loot);
}

static void journal(const char *title) {
  static char text[160];
  char a[12], b[12], c[12], d[12];
  strcpy(text, title);
  strcat(strcat(strcat(text, L("  K.O. ", "  KOs ")), num(a, run_stats.kos)), L("\nDégâts ", "\nDamage "));
  strcat(strcat(strcat(text, num(b, run_stats.damage)), L("  Crit. ", "  Crits ")), num(c, run_stats.crits));
  strcat(strcat(text, L("  Pouvoir ", "  Power ")), num(d, run_stats.megas+run_stats.uses));
  menu_message(text, &quit);
}

/* Mode Nuzlocke : les Pokémon K.O. pendant le combat quittent l'équipe. pick : l'indice dans
 * l'équipe de chaque Pokémon du combat (duo : les 4 choisis). */
static void bury(const Battle *b, const uint8_t *pick) {
  bool down[TEAM_MAX] = {false};
  for (int k = 0; k < b->side[SIDE_PLAYER].count; k++) down[pick[k]] = !b->side[SIDE_PLAYER].team[k].hp;
  int n = 0;
  for (int i = 0; i < run.team.count; i++)
    if (!down[i]) run.team.mon[n++] = run.team.mon[i];
    else{
      int held=run.team.mon[i].item;
      if(held>=ITEM_MAX_BAND || item_info[held].effect==ITEM_EFFECT_MEGA_STONE)store_loot(held);
    }
  if (n < run.team.count) menu_message(L("Mode Nuzlocke : les POKéMON\nK.O. quittent l'équipe…", "Nuzlocke: the fainted\nPOKéMON leave the team…"), &quit);
  run.team.count = (uint8_t)n;
}

static void check_achievements(uint16_t n, const Battle *b) {
  achieve(ACH_FIRST_WIN, &quit);
  if (!run_power(&run) && run_stats.megas) achieve(ACH_MEGA, &quit);
  if (fight_feats & FEAT_MEGA_KO) achieve(ACH_MEGA_KO, &quit);
  if (n >= 10) achieve(ACH_BOSS, &quit);
  if (n >= 50) achieve(ACH_B50, &quit);
  if (n >= 150) achieve(ACH_B150, &quit);
  if (n >= 100) {
    achieve(ACH_CHAMPION, &quit);
    if (run.flags & RUN_NUZLOCKE) achieve(ACH_NUZLOCKE, &quit);
    if (run_difficulty(run.flags) == DIFF_HARD) achieve(ACH_HARD, &quit);
  }
  if (run_stats.uses>=3 || run_stats.megas>=3) achieve(ACH_POWER3,&quit);
  if (b->raid) achieve(ACH_RAID, &quit);
  if (run_stats.crits >= 50) achieve(ACH_CRITS, &quit);
  if (run_stats.damage >= 20000) achieve(ACH_DAMAGE, &quit);
}

/* La musique du combat n contre ce dresseur. */
static int battle_music(const Trainer *t, uint16_t n) {
  if (t->wild) return MUSIC_LEGEND;
  if (!t->boss) return MUSIC_TRAINER;
  if (n == 90) return MUSIC_RIVAL;
  if (n >= 96 && n <= 99) return MUSIC_ELITE;
  if (n == 100) return MUSIC_CHAMPION;
  return n > 100 ? MUSIC_KANTO_GYM : MUSIC_GYM;
}

/* Six manches de draft communes, trois espèces nationales distinctes par manche. */
static bool prepare_squad(Team *t){
  while(!quit){
    const char *entries[]={L("ÉQUIPE PRÊTE","READY"),L("MODIFIER UN POKéMON","EDIT A POKéMON")};
    int choice=menu_list(L("PRÉPARATION","PREPARATION"),entries,2,1,&quit);
    if(choice<=0)return choice==0;
    int who=screen_team(L("Quel POKéMON ?","Which POKéMON?"),t,&quit);
    if(who<0)continue;
    Pokemon *p=&t->mon[who];const SpeciesInfo *sp=pokemon_species(p);
    while(!quit){
      char ability[52];strcat(strcpy(ability,L("Talent → ","Ability → ")),ability_names[species_ability(sp,!p->ability)]);
      const char *opts[]={L("Attaques","Moves"),L("Nature","Nature"),ability};
      int op=menu_list(species_name(p->species),opts,sp->ability1?3:2,1,&quit);
      if(op<0)break;
      if(op==0)change_move(p,true);
      if(op==1)change_nature(p,true);
      if(op==2)p->ability^=1;
    }
  }
  return false;
}
static void local_duel(Battle *b) {
  guide_path=POWER_MEGA;
  const char *formats[] = {L("SIMPLE · 1 contre 1", "SINGLES · 1 vs 1"), L("DUO · 2 contre 2", "DOUBLES · 2 vs 2")};
  const char *details[] = {L("Choisissez six Pokémon. Ils combattent un par un. Vous choisissez le premier.", "Draft six Pokémon and choose a lead. One active at a time."),
                           L("Format VGC. Parmi vos six Pokémon, choisissez quatre Pokémon. Les deux premiers ouvrent le combat.", "VGC format. Pick four of your six Pokémon. The first two lead.")};
  const char *sets[] = {"BO1", "BO3", "BO5"};
format:;
  int duo = menu_list_desc(L("DUEL LOCAL", "LOCAL BATTLE"), formats, details, 2, 1, &quit);
  if (duo < 0) return;
series:;
  int goal = menu_list("DUEL", sets, 3, 1, &quit) + 1;
  if(!goal){if(quit)return;goto format;}
  Team offers[12], draft_team[2] = {0};
  duel_draw(offers,&rng);
  int s=0;
  for (; s < 2; s++) {
    pass_device(s, &quit);
    if (quit) return;
choose_team:;
    for (int i = draft_team[s].count; i < 6; i++) {
      char label[] = "DRAFT 1/6   J1";
      label[12] = lang ? 'P' : 'J';
      label[13] += s;
      label[6] += i;
      int pick = screen_team(label, &offers[6*s+i], &quit);
      if(pick<0){
        if(quit)return;
        if(i){draft_team[s].count--;goto choose_team;}
        if(!s)goto series;
        s=0;pass_device(s,&quit);if(quit)return;
        draft_team[s].count=5;goto choose_team;
      }
      draft_team[s].mon[draft_team[s].count++] = offers[6*s+i].mon[pick];
    }
    if(!prepare_squad(&draft_team[s])){if(quit)return;draft_team[s].count=5;goto choose_team;}
  }
  int score[2] = {0};
  while (!quit && score[0] < goal && score[1] < goal) {
    Trainer rival = {0};
    Team squad[2];
    for (s=0; s < 2; s++) {
      pass_device(s, &quit);
      if (quit) return;
      rival.team = draft_team[1-s];
      strcpy(rival.name, s ? "P1" : "P2");
      if (duo) {
        uint8_t picks[4];
        if (screen_local_preview(&draft_team[s], &rival, picks, &quit) != 4) {
          if(quit)return;
          if(!s && !score[0] && !score[1]){s=1;pass_device(s,&quit);if(quit)return;goto choose_team;}
          s=-1;continue;
        }
        squad[s] = (Team){.count = 4};
        for (int j = 0; j < 4; j++) squad[s].mon[j] = draft_team[s].mon[picks[j]];
      } else {
        squad[s] = draft_team[s];
        int i = screen_team(L("Qui commence ?", "Choose your lead"), &squad[s], &quit);
        if(i<0){
          if(quit)return;
          if(s){s=-1;continue;}
          if(!score[0] && !score[1]){s=1;pass_device(s,&quit);if(quit)return;goto choose_team;}
          s=-1;continue;
        }
        Pokemon first = squad[s].mon[i];
        squad[s].mon[i] = squad[s].mon[0];
        squad[s].mon[0] = first;
      }
    }
    strcpy(rival.name, "P2");
    rival.team = squad[1];
    battle_start_ex(b, &squad[0], &squad[1], rival.name, rng_next(&rng), true, true, duo);
    RunStats original = run_stats;
    fight_local_mode(true);
    int result = fight_run(b, &rival, 1 + score[0] + score[1]);
    fight_local_mode(false);
    run_stats = original;
    if (!result) { quit = true; return; }
    if (battle_draw(b)) {
      menu_message(L("Égalité ! Manche à rejouer.", "Draw! Replay this game."), &quit);
      continue;
    }
    score[result == BATTLE_LOST]++;
    char tally[] = "P1  0 - 0  P2";
    if (!lang) tally[0] = tally[11] = 'J';
    tally[4] += score[0]; tally[8] += score[1];
    menu_message(tally, &quit);
    if (!quit && score[result == BATTLE_LOST] == goal)
      menu_message(result == BATTLE_WON ? L("Victoire du joueur 1 !","Player 1 wins!") :
                                         L("Victoire du joueur 2 !","Player 2 wins!"), &quit);
  }
}

static void session(uint32_t seed, bool startup) {
  static Battle battle;
  static Trainer trainer;
  rng = seed ? seed : 1;
  quit = false;
  dex_load();
  boss_recap=false;
  settings_apply();
  if(startup && !dex.tuto) {
    tutorial(&quit);
    if(quit) return;
    screen_settings(&quit);
    if(quit) return;
  }
  Run saved;
  RunStats saved_stats;
  bool have;
  Preparation prep;
title:
  resume_error=false;
  memset(&prep,0,sizeof prep);
  have = save_read(&saved, &saved_stats);
  if(have)resume_read(&saved,&saved_stats,&prep);
  int c;
  for (;;) {
    pc_music(MUSIC_TITLE);
    c = screen_title(have ? &saved : NULL, &quit);
    if (quit || c < 0 || c == 5) return; /* 5 : QUITTER (PC) */
    if (c == 7) goto title;
    if (c == 6) local_duel(&battle);
    if (c == 0) break;
    if (c == 1 && new_game(have)) break;
    if (c == 2) screen_dex(&quit);
    if (c == 3) screen_achievements(&quit);
    if (c == 4) screen_settings(&quit);
    if (quit) return;
  }
  if (c == 0) run = saved, run_stats = saved_stats, rng = run.seed ? run.seed : rng;
  trainer_difficulty = run_difficulty(run.flags) % 3;
  guide_path=run_power(&run);
  if (run.trainer_seed) {
    uint32_t replay = run.trainer_seed;
    trainer_make(&trainer, run.battle, &run.team, &replay);
  } else trainer_make(&trainer, run.battle, &run.team, &rng);

  if(c==0) {
    uint16_t won=prep.won;
    prepare(&prep,&trainer);
    if(quit)return;
    if(won && (won%10==0 || dex.checkpoint!=CHECKPOINT_10) && !save_all())return;
  }

  while (!quit) {
    uint16_t n = run.battle;
    /* duo (format VGC) : on voit l'équipe adverse et on choisit ses 4 ; l'adversaire choisit les siens */
    if(n>10 || run_power(&run)==POWER_MAX || run_power(&run)==POWER_TERA)trainer_power(&trainer,run_power(&run));
  replay_battle: ;
    Team mine = run.team, theirs = trainer.team;
    uint8_t pick[TEAM_MAX];
    for (int i = 0; i < TEAM_MAX; i++) pick[i] = (uint8_t)i;
    bool duo = !dex.singles && !trainer.wild && run.team.count >= 2 && trainer.team.count >= 2;
    if(!duo)trainer_solo_adjust(&theirs,n);
    lesson(4,mine.mon,mine.count,NULL,&quit);
    if(duo)lesson(6,mine.mon,mine.count,&trainer,&quit);
    if(trainer.wild)lesson(7,theirs.mon,theirs.count,&trainer,&quit);
    if(quit)return;
    pc_music(battle_music(&trainer, n));
    if (duo) {
      int count = screen_preview(&run.team, &trainer, pick, &quit);
      if (quit || !count) return;
      mine.count = (uint8_t)count;
      for (int k = 0; k < count; k++) mine.mon[k] = run.team.mon[pick[k]];
      trainer_bring(&trainer, &run.team, 4, &theirs);
    }
    battle_start_ex(&battle, &mine, &theirs, trainer.wild ? NULL : trainer.name, rng_next(&rng),
                    run_power(&run)==POWER_MAX || run_power(&run)==POWER_TERA || (run.flags & RUN_MEGA), trainer.mega, duo);
    battle.power = run_power(&run);
    battle.foe_skill = trainer.skill;
    battle.foe_opening = trainer.opening;
    uint8_t result = fight_run(&battle, &trainer, n);
    if (result == BATTLE_MENU) {
      dex_save();
      goto title;
    }
    if (result == BATTLE_ONGOING) return;
    if (battle_draw(&battle)) goto replay_battle;
    if (result == BATTLE_LOST) {
      pc_music(MUSIC_NONE);
      dex_save();
      if ((run.flags & RUN_NUZLOCKE) || dex.checkpoint == CHECKPOINT_NEVER) { /* Nuzlocke, ou sans palier : c'est fini */
        hall_of_fame(&run, &run_stats, L("FIN DE LA PARTIE", "GAME OVER"), &quit);
        run.team.count = 0;
        save_all(); /* une équipe vide : plus de partie à continuer */
        return;
      }
      if (!resume_clear()) {
        menu_message(L("Échec du retour au palier.","Checkpoint reset failed."),&quit);
        return;
      }
      journal(dex.checkpoint == CHECKPOINT_EACH ? L("Défaite. Combat à rejouer.", "Defeat... let's replay this battle.")
                                                : L("Défaite. Retour au palier.", "Defeat... back to the checkpoint."));
      if (!save_read(&run, &run_stats)) return;
      rng = run.seed ? run.seed : 1;
      trainer_difficulty = run_difficulty(run.flags);
      uint32_t replay = run.trainer_seed ? run.trainer_seed : trainer_stage_seed(run.battle, run_stats.seed);
      trainer_make(&trainer, run.battle, &run.team, &replay);
      if(trainer.boss)brief(&run,&trainer,&quit);
      continue;
    }
    if (run.flags & RUN_NUZLOCKE) bury(&battle, pick);
    unsigned previous_goals=dex.achievements;
    boss_recap=trainer.boss;
    recap_items[0]=recap_items[1]=0;
    evolution_count=0;
    if (n == 10 && !(run.flags & RUN_MEGA)) {
      unlock_path();
    }
    if(!quit && (n==10 || n==20))evolve_team();
    if(!quit && n>=100 && trainer.boss)boss_bonus();
    check_achievements(n, &battle);
    uint32_t gain=prize(&trainer,n,run_stats.seed)+battle.coins*500u;
    run.money = run.money > 99999999u-gain ? 99999999u : run.money+gain;
    if (!quit && !trainer.wild) take_loot(&trainer, n);
    boss_recap=false;
    unsigned count=0;
    char defeated[sizeof trainer.name];
    if(trainer.boss){
      strcpy(defeated,trainer.name);
      for(unsigned bits=dex.achievements & ~previous_goals;bits;bits>>=1)count+=bits&1;
    }
    if (n == 100) {
      run.flags |= RUN_CHAMPION_BEATEN, dex.champ++;
      pc_music(MUSIC_ENDING);
      ending(&run.team, &quit);
      pc_music(MUSIC_HALL_OF_FAME);
      hall_of_fame(&run, &run_stats, "HALL OF FAME", &quit);
    }
    if (quit) return;
    bool defeated_boss=trainer.boss;
    int bonus = trainer.wild ? trainer.team.mon[0].species : -1;
    run.trainer_seed = trainer_stage_seed(next_round(n), run_stats.seed);
    uint32_t next_rng = run.trainer_seed;
    trainer_make(&trainer, next_round(n), &run.team, &next_rng); /* le prochain : son indice guide le draft */
    draft(n,bonus,&trainer,gain,defeated_boss?defeated:NULL,count);
    if (quit) return;
    /* checkpoint : on repartira d'ici en cas de défaite (tous les 10 combats, ou à chaque combat). Sans
     * palier, la partie est gardée à chaque combat pour la reprendre, mais une défaite la termine. */
    if (n % 10 == 0 || dex.checkpoint != CHECKPOINT_10) {
      run.seed = rng;
      if (!save_all()) {
        if(quit || !menu_confirm(L("Palier non confirmé. Continuer quand même ?","Save not confirmed. Continue anyway?"),&quit))return;
        continue;
      }
    }
    if (n % 10 == 0)
      journal(n == 100 ? L("Vous êtes le MAÎTRE !", "You are the CHAMPION!")
              : dex.checkpoint == CHECKPOINT_10 ? L("Palier sauvegardé.", "Checkpoint saved.")
                                                : L("Partie sauvegardée.", "Game saved."));
  }
}

static void draw_exit_prompt(const void *ctx) {
  (void)ctx;
  ui_window(0,60,SCREEN_W,40);
  ui_center(&font_normal,3,62,208,L("Retour au menu principal ?","Return to title?"),INK_BLUE,INK_DARK_SHADOW);
  ui_center(&font_small,3,76,208,resume_error?L("Attention : reprise non enregistrée !","Warning: resume not saved!") :
    in_preparation ? L("Reprise à cette préparation.","Resume at this preparation screen.") :
    L("Tout combat en cours sera à refaire.","Current battle will restart."),INK_RED,INK_DARK_SHADOW);
  ui_center(&font_small,3,86,208,L("{OK} confirmer    {BACK} annuler","{OK} confirm    {BACK} cancel"),INK_DARK,INK_DARK_SHADOW);
}
static bool ask_exit(void) {
  gfx_title_strip(false);
  gfx_render(0,60,SCREEN_W,40,draw_exit_prompt,NULL);
  uint16_t key;
  do key=input_wait_frame(); while(!(key&(KEY_OK|KEY_BACK|KEY_HOME)));
  gfx_title_strip(true);
  return (key&KEY_OK)!=0;
}

void play_run(uint32_t seed) {
  input_title_prompt(ask_exit);
  session(seed,true);
  while(input_take_title()) session(rng,false);
}
