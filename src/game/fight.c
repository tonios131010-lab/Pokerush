#include "game/fight.h"
#include <string.h>
#include "assets.h"
#include "data.h"
#include "game/ai.h"
#include "core/dex.h"
#include "game/movetext.h"
#include "game/play.h"
#include "game/screens.h"
#include "gfx/display.h"
#include "gfx/menu.h"
#include "gfx/ui.h"
#include "gfx/widgets.h"
#include "platform/input.h"
#include "platform/pc.h"

#include "game/power_names.h"
static int bound_z;
static BattleView view;
static Battle *bt;
static bool quit, local;
void fight_local_mode(bool enabled) { local = enabled; }

/* Un écran entier masque les choix du joueur précédent. */
static void draw_pass(const void *ctx) {
  int side = *(const int *)ctx;
  uint16_t color = side ? RGB565(144,44,68) : RGB565(32,76,144);
  const char *name = side ? L("JOUEUR 2","PLAYER 2") : L("JOUEUR 1","PLAYER 1");
  const char *place = L("Votre équipe en bas","Your team is below");
  ui_background(side ? 0 : 1);
  ui_title(L("DUEL LOCAL","LOCAL BATTLE"));
  gfx_fill(0,39,SCREEN_W,48,color);
  gfx_fill(0,38,SCREEN_W,1,INK_LIGHT);
  gfx_fill(0,87,SCREEN_W,1,INK_LIGHT);
  ui_ball(14,58); ui_ball(SCREEN_W-24,58);
  gfx_text_big(&font_normal,SCREEN_W/2-text_width(&font_normal,name),45,name,INK_LIGHT,INK_DARK);
  ui_window(26,100,SCREEN_W-52,28);
  gfx_text(&font_normal,(SCREEN_W-text_width(&font_normal,place))/2,105,place,INK_DARK,INK_DARK_SHADOW);
  ui_footer(L("{OK} Je suis prêt !","{OK} Ready!"));
}
void pass_device(int side, bool *stop) {
  if (*stop) return;
  gfx_render(0,0,SCREEN_W,SCREEN_H,draw_pass,&side);
  for (;;) {
    uint16_t k = input_wait_frame();
    if (k & KEY_HOME) { *stop = true; return; }
    if (k & KEY_OK) return;
  }
}
static char prompt[48];

/* ------------------------------------------------------------------------- affichage */

uint8_t fight_feats;
static bool skip; /* Retour pendant les animations : la fin du tour défile sans elles */

static BattleSide *view_side(int s) { return &view.mon[s]; }
static bool animate(void) { return dex.anim && !skip && !quit; }
static int frames(int n) { return dex.fast ? (n + 1) / 2 : n; }

/* Le Pokémon index entre sur le terrain du côté s : son sprite, son nom, ses PV max, son statut. */
static void sync_side(int s, int index) {
  BattleSide *v = view_side(s);
  const Fighter *f = &bt->side[POS_SIDE(s)].team[index];
  v->species = (uint16_t)f->p.species;
  v->shiny = f->p.shiny;
  v->name = species_name(f->p.species);
  v->max_hp = f->max_hp;
  v->tera = f->tera;
  v->giant_id=f->p.gmax?giant_id(f->p.species):0;
  v->dynamax = f->max_turns != 0;
  v->status = f->status;
}

static void count_foes(void) {
  int opponent = SIDE_FOE ^ view.reverse;
  const Side *foe = &bt->side[opponent];
  view.foe_count = foe->count, view.foe_alive = 0;
  for (int i = 0; i < foe->count; i++) { /* sur le terrain : les PV affichés (le tour se rejoue) */
    int k = foe->active[0] == i ? 0 : foe->slots > 1 && foe->active[1] == i ? 1 : -1;
    view.foe_alive += k >= 0 ? view.mon[opponent + 2 * k].hp > 0 : foe->team[i].hp > 0;
  }
}

static bool wait_frame(void) {
  uint16_t k = input_wait_frame();
  if (k & KEY_HOME) quit = true;
  if(k&KEY_SPEED)dex.fast^=1;
  if (k & KEY_BACK) skip = true;
  return (k & (KEY_OK | KEY_BACK)) != 0;
}

/* Le message tel qu'il tient dans la boîte de dialogue : si une ligne est trop large (un nom long, une
 * traduction), le texte est recoupé aux espaces. */
static const char *fit(const char *text) {
  static char out[2][BATTLE_TEXT + 8];
  static int which;
  const int width = SCREEN_W - 20;
  bool wide = false;
  for (const char *p = text; *p;) { /* chaque ligne */
    char line[BATTLE_TEXT + 8];
    int n = 0;
    while (*p && *p != '\n' && n < (int)sizeof line - 1) line[n++] = *p++;
    line[n] = 0;
    wide |= text_width(&font_normal, line) > width;
    if (*p == '\n') p++;
  }
  if (!wide) return text;
  char *o = out[which ^= 1];
  int n = 0, start = 0, last_space = -1;
  for (const char *p = text; *p && n < (int)sizeof out[0] - 1; p++) {
    o[n] = *p == '\n' ? ' ' : *p;
    if (o[n] == ' ') last_space = n;
    o[++n] = 0;
    if (text_width(&font_normal, o + start) > width && last_space > start) {
      o[last_space] = '\n';
      start = last_space + 1;
    }
  }
  return o;
}

/* Message lettre par lettre (OK l'affiche d'un coup), puis une pause qu'OK écourte. */
static void say(const char *text) {
  text = fit(text);
  view.text = text;
  bool panel = view.moves_menu;
  view.menu = view.moves_menu = false;
  if (panel) ui_draw_dialog(&view);
  int n = text_length(text);
  for (view.shown = 0; view.shown < n && !quit && !skip; view.shown += dex.fast ? 4 : 2) {
    ui_draw_text(&view);
    if (wait_frame()) break;
  }
  view.shown = -1;
  ui_draw_text(&view);
  for (int t = 0; t < (skip ? 6 : frames(45)) && !quit; t++)
    if (wait_frame()) break;
}

/* La barre de PV glisse jusqu'à la nouvelle valeur. */
static void slide_hp(int s, uint16_t target) {
  BattleSide *v = view_side(s);
  int step = v->max_hp / (dex.fast ? 16 : 32);
  if (!step) step = 1;
  if (skip) step = v->max_hp;
  while (v->hp != target && !quit) {
    if (v->hp < target) v->hp = (uint16_t)(v->hp + step > target ? target : v->hp + step);
    else v->hp = (uint16_t)(v->hp - step < target || v->hp < step ? target : v->hp - step);
    ui_draw_hpbox(&view, s);
    if (!skip) wait_frame();
  }
}

static void sparkle(int s) {
  pc_sfx(SFX_SHINY);
  for (int t = 24; t > 0 && !quit && !skip; t -= dex.fast ? 2 : 1) {
    view.sparkle[s] = (uint8_t)t;
    ui_draw_scene(&view);
    wait_frame();
  }
  view.sparkle[s] = 0;
}

/* L'attaque part : le lanceur prend son élan, puis l'effet de la couleur du type (boule pour une
 * attaque spéciale, impact pour une physique, étincelles pour une attaque de statut). */
static void special_anim(int mode,int side,int type){
 if(!animate())return;
 view.source=side; view.element=type; view.special=mode;
 for(int t=1;t<=24 && animate();t+=dex.fast?2:1){
   view.tick=t;ui_draw_battle(&view);
   wait_frame();
 }
 view.special=0;ui_draw_battle(&view);
}
static void move_anim(int s, uint16_t move, int to) {
  if (!animate()) return;
  int count=ui_attack_ticks(move);
  for(int j=0;j<count && animate();j+=dex.fast?2:1){
    ui_attack_pose(&view,s,to,move,1+15*j/count);
    ui_draw_scene(&view);
    wait_frame();
  }
  ui_attack_pose(&view,s,to,move,0);
  ui_draw_scene(&view);
}

/* Touché : le sprite clignote. Sur PC, un bruit (plus fort si c'est super efficace) et, si c'est un
 * Pokémon du joueur, la manette vibre. */
static void hit_anim(int s, int sound) {
  pc_sfx(sound);
  if (POS_SIDE(s) == SIDE_PLAYER) pc_rumble(sound == SFX_HIT_SUPER ? 200 : sound == SFX_HIT_WEAK ? 70 : 130, 180);
  if (!animate()) return;
  for (int t = 0; t < 6 && !quit; t++) {
    view.hide[s] = !(t & 1);
    ui_draw_scene(&view);
    for (int k = 0; k < frames(3); k++) wait_frame();
  }
  view.hide[s] = false;
}

/* Animation de face (les deux images de l'expansion), à l'entrée et après un changement de forme. */
static void front_anim(int s) {
  if (!animate() || POS_SIDE(s) != SIDE_FOE || !pokemon_front2[view_side(s)->species].w) return;
  static const uint8_t steps[] = {10, 6, 10};
  for (int k = 0; k < 3 && !quit && !skip; k++) {
    view.frame2[s] = !(k & 1);
    ui_draw_scene(&view);
    for (int t = 0; t < frames(steps[k]) && !quit && !skip; t++) wait_frame();
  }
  view.frame2[s] = false;
  ui_draw_scene(&view);
}

/* K.O. : le sprite s'enfonce et disparaît. */
static void faint_anim(int s) {
  if (!animate()) return;
  for (int c = 4; c <= 64 && !quit && !skip; c += dex.fast ? 12 : 6) {
    view.cut[s] = (uint8_t)c;
    ui_draw_scene(&view);
    wait_frame();
  }
  view.cut[s] = 0;
}

/* Méga-Évolution : anneaux arc-en-ciel, le sprite clignote en blanc entre les deux formes de plus en
 * plus vite, flash, puis la nouvelle forme. */
/* Effets brefs de changement d'état, indépendants de l'attaque qui les déclenche. */
static void status_anim(int pos,int status){
  for(int t=1;t<=12 && animate();t+=dex.fast?2:1){
    view.ring[pos]=80+t;
    if(status==STATUS_PARALYSIS || status==STATUS_POISON || status==STATUS_TOXIC)
      view.dx[pos]=(t&2)?1:-1;
    ui_draw_scene(&view);
    wait_frame();
  }
  view.ring[pos]=0;
  view.dx[pos]=0;
  ui_draw_scene(&view);
}

static void change_form(int pos,uint16_t species){
  BattleSide *m=view_side(pos);
  for(int t=0;t<14 && animate();t++){
    if(t==7)m->species=species;
    view.silhouette[pos]=t>=4 && t<=9;
    view.dy[pos]=(t<7?t:14-t)/2;
    ui_draw_scene(&view);wait_frame();
  }
  view.dy[pos]=0;view.silhouette[pos]=false;
  m->species=species;m->name=species_name(species);
  ui_draw_battle(&view);
}

static void mega_anim(int s, uint16_t form) {
  BattleSide *v = view_side(s);
  uint16_t base = v->species;
  pc_sfx(SFX_MEGA);
  if (POS_SIDE(s) == SIDE_PLAYER) pc_rumble(160, 600);
  if (!animate()){v->species=form;v->name=species_name(form);ui_draw_battle(&view);return;}
  if (dex.anim && !skip) {
    for (int t = 0; t < 48 && !quit && !skip; t += dex.fast ? 2 : 1) {
      int period = t < 16 ? 8 : t < 32 ? 4 : 2;
      view.ring[s] = (uint8_t)(1 + t);
      view.silhouette[s] = true;
      v->species = (t / period) & 1 ? form : base;
      ui_draw_scene(&view);
      wait_frame();
    }
  }
  view.ring[s] = 0, view.silhouette[s] = false;
  for (int t = 0; t <= 8 && !quit; t++) {
    view.flash = (uint8_t)(t <= 4 ? t : 8 - t);
    view.ring[s]=t>=4?50:0;
    v->species = t < 4 ? base : form;
    ui_draw_scene(&view);
    if (!skip) for (int k = 0; k < frames(3); k++) wait_frame();
  }
  view.ring[s]=0;
  view.flash = 0;
  v->species = form;
  v->name = species_name(form);
  ui_draw_battle(&view);
}

static void play_events(void) {
  skip = false;
  for (int i = 0; i < bt->nevents && !quit; i++) {
    const BattleEvent *e = &bt->events[i];
    BattleSide *v = view_side(e->side);
    switch (e->kind) {
      case EV_TEXT:
        if (POS_SIDE(e->side) == SIDE_PLAYER && strstr(e->text, L("Coup critique", "critical hit"))) { if(run_stats.crits<UINT16_MAX)run_stats.crits++; }
        say(e->text);
        break;
      case EV_MOVE: {
        int target = e->text[0] - '0';
        if (e->text[1]) {
          view.fx_to = (unsigned)target < VIEW_POS ? target : (e->side ^ 1);
          special_anim(4, e->side, e->text[1] - 1);
        } else {
          move_anim(e->side, e->value, target);
        }
        break;
      }
      case EV_REVERT:
        for(int t=0;t<10 && animate();t++) {
          view.ring[e->side]=60+t;
          view.flash=t<5?t:9-t;
          if(t==5)v->tera=v->dynamax=0;
          ui_draw_scene(&view);wait_frame();
        }
        view.flash=view.ring[e->side]=0;
        v->tera=v->dynamax=0;
        ui_draw_battle(&view);
        break;
      case EV_SIZE:
        if(e->value<v->max_hp || e->text[2])v->dynamax=false;
        v->max_hp=e->value;
        memcpy(&v->hp,e->text,sizeof v->hp);
        ui_draw_battle(&view);
        break;
      case EV_POWER:
        special_anim(e->value,e->side,e->value==POWER_TERA?e->text[0]-1:0);
        if(e->value==POWER_MAX){v->dynamax=true;ui_draw_battle(&view);}
        if (e->value==POWER_TERA) {
          v->tera=(uint8_t)e->text[0];
          ui_draw_battle(&view);
        }
        if (!local && POS_SIDE(e->side)==SIDE_PLAYER) {
          if(run_stats.uses<255)run_stats.uses++;
          else if(run_stats.megas<UINT16_MAX)run_stats.megas++; /* overflow for non-Mega runs */
        }
        break;
      case EV_HP:
        if (e->value < v->hp) {
          if (POS_SIDE(e->side) == SIDE_FOE) run_stats.damage += (uint32_t)(v->hp - e->value);
          else run_stats.taken += v->hp - e->value;
          /* le message qui suit dit si c'est super efficace ou peu efficace */
          int sound = SFX_HIT;
          for (int k = i + 1; k < bt->nevents && k <= i + 3; k++) {
            const char *t = bt->events[k].text;
            if (bt->events[k].kind != EV_TEXT) continue;
            if (strstr(t, L("super efficace", "super effective"))) sound = SFX_HIT_SUPER;
            if (strstr(t, L("pas très", "not very"))) sound = SFX_HIT_WEAK;
          }
          hit_anim(e->side, sound);
        }
        slide_hp(e->side, e->value);
        break;
      case EV_STATUS:
        v->status = (uint8_t)e->value;
        if(v->hp && animate())status_anim(e->side,v->status);
        ui_draw_hpbox(&view, e->side);
        break;
      case EV_SWITCH:
        if (POS_SIDE(e->side) == SIDE_FOE) view.show_trainer = false; /* le dresseur laisse la place à son Pokémon */
        sync_side(e->side, e->value);
        if (battle_vol(bt,e->side)->transformed && battle_active(bt,e->side)==&bt->side[POS_SIDE(e->side)].team[e->value]) {
          const Pokemon *original=&battle_vol(bt,e->side)->original;
          v->species=original->species;
          v->name=species_name(v->species);
          v->shiny=original->shiny;
        }
        if(e->text[0]){
          Fighter *mask=&bt->side[POS_SIDE(e->side)].team[(unsigned char)e->text[0]-1];
          v->species=mask->p.species;v->name=species_name(v->species);v->shiny=mask->p.shiny;
        }
        /* une forme à objet prise juste après l'entrée : on montre d'abord la forme de base */
        if (species_info[v->species].is_form)
          for (int k = i + 1; k < bt->nevents && bt->events[k].kind != EV_SWITCH; k++)
            if (bt->events[k].kind == EV_FORM && bt->events[k].side == e->side) {
              v->species = (uint16_t)species_info[v->species].mega_base;
              v->name = species_name(v->species);
              break;
            }
        if (!local && POS_SIDE(e->side) == SIDE_FOE) dex_see(v->species);
        pc_cry(v->species);
        if (i + 1 < bt->nevents && bt->events[i + 1].kind == EV_HP && bt->events[i + 1].side == e->side)
          v->hp = bt->events[++i].value;
        count_foes();
        ui_draw_battle(&view);
        if (v->shiny) sparkle(e->side);
        front_anim(e->side);
        break;
      case EV_MEGA:
        if(POS_SIDE(e->side)==SIDE_PLAYER && run_stats.megas<UINT16_MAX)run_stats.megas++;
        mega_anim(e->side, e->value);
        break;
      case EV_REVEAL:
        change_form(e->side,e->value);v->shiny=battle_active(bt,e->side)->p.shiny;
        if(!local && POS_SIDE(e->side)==SIDE_FOE)dex_see(v->species);
        ui_draw_battle(&view);break;
      case EV_FORM:
        change_form(e->side, e->value);
        front_anim(e->side);
        break;
      case EV_TERRAIN:
        view.terrain = (uint8_t)e->value;
        ui_draw_battle(&view);
        break;
      case EV_FAINT:
        pc_cry(v->species);
        if (POS_SIDE(e->side) == SIDE_PLAYER) pc_rumble(255, 400);
        if (POS_SIDE(e->side) == SIDE_FOE) {
          if(run_stats.kos<UINT16_MAX)run_stats.kos++;
          if (species_info[v->species].is_mega) fight_feats |= FEAT_MEGA_KO;
        }
        v->hp = 1, faint_anim(e->side);
        v->hp = 0;
        count_foes();
        ui_draw_battle(&view);
        break;
    }
  }
  bt->nevents = 0;
  skip = false;
}

/* ------------------------------------------------------------------------- choix du joueur */

static void ask(int pos) {
  strcat(strcpy(prompt, L("Que doit faire\n", "What will\n")), species_name(battle_active(bt, pos)->p.species));
  view.text = strcat(prompt, L(" ?", " do?"));
  view.menu = true, view.moves_menu = false;
  view.choosing = (int8_t)(bt->doubles || local ? pos : -1);
  ui_draw_battle(&view);
}

static uint8_t remembered[2][TEAM_MAX];
static uint8_t move_cursor(uint8_t c, uint8_t k) {
  if (k & KEY_LEFT) c &= ~1;
  if (k & KEY_RIGHT) c |= 1;
  if (k & KEY_UP) c &= ~2;
  if (k & KEY_DOWN) c |= 2;
  return c;
}

/* Opponents first, then the partner if the move permits it. */
static int choose_target(int pos,uint16_t move,bool powered) {
  int choices[3], n=0, cursor=0;
  for(int i=0;i<2;i++) {
    int p=((pos^1)&1)+2*i;
    if(battle_alive(bt,p)) choices[n++]=p;
  }
  int foes=n;
  if(foes==2) cursor=pos>>1;
  if(!powered && battle_ally_target(move) && battle_alive(bt,pos^2)) choices[n++]=pos^2;
  if(n<2) return n ? choices[0] : -1;
  static char text[64];
  view.moves_menu=view.menu=false;
  for(;;) {
    int a=choices[cursor];
    view.aim=a;
    strcpy(text, a==(pos^2) ? L("VISER L'ALLIÉ ?\n","TARGET ALLY?\n") : L("Adversaire\n","Opponent\n"));
    strcat(text,species_name(battle_appearance(bt,a)));
    if(foes==2 && cursor<foes) strcat(text,cursor?"  ←":"  →");
    if(n>foes) strcat(text,cursor==foes?"  ↑":"  ↓");
    view.text=text; view.shown=-1;
    ui_draw_battle(&view);
    uint16_t k=input_wait_frame();
    if(k&KEY_HOME) return quit=true,view.aim=-1,-1;
    if(k&KEY_BACK) return view.aim=-1,-1;
    if(k&KEY_OK) return view.aim=-1,a;
    /* L'ordre à l'écran reste le même pour le deuxième attaquant. */
    if(k&KEY_LEFT) cursor=0;
    else if(k&KEY_RIGHT) cursor=foes ? foes-1 : 0;
    else if(k&KEY_DOWN) cursor=n-1;
    else if(k&KEY_UP) cursor=0;
  }
}

/* Duo : l'efficacité de l'attaque de l'emplacement slot sur chaque Pokémon qu'elle peut toucher, affichée
 * sur leurs cadres (rien pour une attaque de statut). */
static void tag_targets(int pos, uint8_t slot) {
  memset(view.tag, 255, sizeof view.tag);
  uint16_t move = pokemon_move(&battle_active(bt, pos)->p, slot);
  const MoveInfo *m = &move_info[move];
  if (!move || move_is_status(m) || view.moves[slot].category==CATEGORY_STATUS) return;
  for (int q = 0; q < battle_positions(bt); q++) {
    bool foe = POS_SIDE(q) != POS_SIDE(pos);
    bool powered=battle_active(bt,pos)->max_turns || (view.mega_on && (bt->power==POWER_MAX || (bt->power==POWER_Z && slot==bound_z)));
    if (q == pos || !battle_alive(bt, q) || (!foe && (m->spread != 2 || powered))) continue;
    uint8_t eff = 255;
    power_estimate(bt,pos,q,move,100,&eff,view.mega_on && (bt->power!=POWER_Z || slot==bound_z));
    view.tag[q] = eff;
  }
}

/* Le menu des attaques ; false si le joueur revient en arrière. mega_free : la Méga-Évolution n'est
 * pas déjà choisie par le partenaire ce tour-ci. */
static int party_menu(bool replacing, int pos, int taken);
static bool refresh_moves(int pos, int facing) {
  static char desc[MOVES_MAX][MOVETEXT_BYTES+48];
  const Fighter *f = battle_active(bt, pos);
  bool any = false;
  int tera=f->tera?f->tera-1:view.mega_on && bt->power==POWER_TERA?tera_type(&f->p):-1;
  const char *names[]={L("{ALT} MÉGA","{ALT} MEGA"),L("{ALT} TÉRA","{ALT} TERA"),"{ALT} MAX","{ALT} Z"};
  const char *active[]={L("MÉGA ON","MEGA ON"),L("TÉRA ON","TERA ON"),"DYNAMAX","FORCE Z"};
  view.power_label=view.mega_on?active[bt->power]:names[bt->power];
  if(view.mega_on && bt->power==POWER_MAX && f->p.gmax)view.power_label="GIGAMAX";
  if (view.mega_on && bt->power==POWER_TERA)
    view.power_label=tera==TYPE_MYSTERY?L("STELLAIRE","STELLAR"):type_names[tera];
  for (uint8_t k = 0; k < MOVES_MAX; k++) {
    uint16_t move = pokemon_move(&f->p, k);
    const MoveInfo *m = &move_info[move];
    bool preview=view.mega_on && (bt->power!=POWER_Z || k==bound_z);
    bool powered=f->max_turns || (preview && (bt->power==POWER_MAX || bt->power==POWER_Z));
    move_description(move, desc[k]);
    if (bt->doubles && move && m->spread)
      strcpy(desc[k], m->spread == 2 ? L("Touche tous les autres POKéMON", "Hits all other POKéMON")
                                     : L("Touche les deux adversaires", "Hits both foes"));
    uint8_t eff = 255;
    uint8_t eff2=255;
    if (move && !move_is_status(m)) {
      int first=bt->doubles ? (pos&1)^1 : facing;
      if (battle_alive(bt,first)) power_estimate(bt,pos,first,move,100,&eff,preview);
      if (bt->doubles && battle_alive(bt,first+2)) power_estimate(bt,pos,first+2,move,100,&eff2,preview);
    }
    if (powered) strcpy(desc[k],bt->power==POWER_Z ?
      (move_is_status(m)?z_status_text(move):L("Z : puissance accrue","Z boosted power")) :
      (move_is_status(m)?L("Gardomax","Max Guard"):L("Attaque Dynamax","Max Move")));
    view.moves[k] = (MoveSlot){
        .name = move==MOVE_TERA_STARSTORM ? L("Pluie Térastrale","Tera Starstorm") : move ? move_name(move) : NULL, .desc = desc[k], .pp = f->pp[k],
        .max_pp = move ? (battle_vol(bt,pos)->transformed ? 5 : (uint8_t)m->pp) : 0, .type = (uint8_t)m->type,
        .category = move_is_status(m) ? CATEGORY_STATUS : m->special ? CATEGORY_SPECIAL : CATEGORY_PHYSICAL,
        .power = powered?boost_power(&f->p,m,bt->power):m->power, .accuracy = powered?0:m->accuracy, .eff = eff, .eff2=eff2};
    if (move==MOVE_TERA_BLAST && (f->tera || (view.mega_on && bt->power==POWER_TERA)))
      view.moves[k].type=f->tera ? f->tera-1 : tera_type(&f->p);
    if(tera==TYPE_MYSTERY && (move==MOVE_TERA_STARSTORM || move==MOVE_TERA_BLAST)){
      view.moves[k].type=TYPE_MYSTERY;
      if(move==MOVE_TERA_BLAST)view.moves[k].power=100;
    }
    if(move==MOVE_IVY_CUDGEL && tera_locked(&f->p))view.moves[k].type=tera_type(&f->p);
    if(move && powered){
      view.moves[k].charge=bt->power;
      int mt=bt->power==POWER_MAX&&!move_is_status(m)?battle_move_type(bt,pos,move):m->type;
      view.moves[k].type=mt;
      view.moves[k].name=powered_name(bt->power,mt,move_is_status(m));
      int g=bt->power==POWER_MAX&&!move_is_status(m)?giant_move(&f->p,mt):0;
      if(g){view.moves[k].name=giant_name(g,0);strcpy(desc[k],giant_name(g,1));}
      const ZSpec *z=bt->power==POWER_Z?z_spec(f->p.item):NULL;
      if(z){
        static const char *const fr[]={"Frappe Z exclusive","Critique +2","Paralyse la cible","5 stats +2","Champ Psychique","Efface le terrain","5 stats +1","Retire 75 % des PV actuels","Ignore le talent","Soleil","Pluie","Récupère 25 % des PV","Atq. Spé. +1","Déf. Spé. ennemie -1","Défense ennemie -1","Vitesse +1","Déf. Spé. +1"};
        static const char *const en[]={"Signature Z-Move","Critical +2","Paralyzes","5 stats +2","Psychic Terrain","Clears terrain","5 stats +1","75% of current HP","Ignores ability","Sun","Rain","Restores 25% HP","Sp. Atk +1","Foe Sp. Def -1","Foe Defense -1","Speed +1","Sp. Def +1"};
        view.moves[k].name=L(z->fr,z->en);
        strcpy(desc[k],L(fr[z->bonus],en[z->bonus]));
        if(z->bonus==3){view.moves[k].category=CATEGORY_STATUS;view.moves[k].eff=view.moves[k].eff2=255;}
        if(z->bonus==7)view.moves[k].power=0;
      }
      if(!g && bt->power==POWER_MAX && !move_is_status(m)){
        static const char *const effects[]={"Vit. ennemie -1","Attaque +1","Vitesse +1","Atq. Spé. +1","Déf. Spé. +1","Tempête de sable","Atq. Spé. ennemie -1","Déf. ennemie -1","Défense +1","","Soleil","Pluie","Champ Herbu","Champ Électrifié","Champ Psychique","Neige","Att. ennemie -1","Déf. Spé. ennemie -1","Champ Brumeux"};
        static const char *const en[]={"Foe Speed -1","Attack +1","Speed +1","Sp. Atk +1","Sp. Def +1","Sandstorm","Foe Sp. Atk -1","Foe Defense -1","Defense +1","","Sun","Rain","Grassy Terrain","Electric Terrain","Psychic Terrain","Snow","Foe Attack -1","Foe Sp. Def -1","Misty Terrain"};
        strcpy(desc[k],L(effects[mt],en[mt]));
      }
    }else if(move && view.moves[k].type==tera)view.moves[k].charge=POWER_TERA;
    if(move && powered){
      char tmp[96];
      if(strlen(move_name(move))+strlen(desc[k])+5<sizeof tmp){
        strcat(strcat(strcpy(tmp,move_name(move))," · "),desc[k]);strcpy(desc[k],tmp);
      }
    }
    if (f->max_turns && strlen(desc[k])+3<=sizeof desc[k]) {
      size_t len=strlen(desc[k]);
      desc[k][len++]=' ';
      desc[k][len++]='0'+f->max_turns;
      desc[k][len]=0;
    }
    any |= battle_can_move(bt, pos, k);
  }
  return any;
}

static bool choose_move(Action *act, int pos, bool mega_free,int taken) {
  const Fighter *f=battle_active(bt,pos);
  int facing=pos^1;
  if (!battle_alive(bt,facing) && bt->doubles) facing^=2;
  view.mega_ready = mega_free && battle_can_mega(bt, pos) >= 0;
  view.mega_on = false;
  if (!refresh_moves(pos,facing)) { /* plus rien d'utilisable : Lutte, choisie par le moteur */
    *act = (Action){ACT_MOVE, 0, 0, false, (uint8_t)facing};
    return true;
  }
  uint8_t *last=&remembered[POS_SIDE(pos)][bt->side[POS_SIDE(pos)].active[POS_SLOT(pos)]];
  view.moves_menu = true, view.menu = false;
  view.cursor = view.moves[*last].name ? *last : 0;
  tag_targets(pos, view.cursor);
  ui_draw_battle(&view);
  for (;;) {
    uint16_t k = input_wait_frame();
    if (k & KEY_HOME) return quit = true, false;
    if (k & KEY_BACK) {
      memset(view.tag, 255, sizeof view.tag);
      return view.moves_menu = false, false;
    }
    if(k&KEY_HELP){guide_combat(bt,&quit);if(quit)return 0;ui_draw_battle(&view);continue;}
    if(k&KEY_SPEED){dex.fast^=1;view.moves_menu=false;view.text=dex.fast?L("Vitesse x2","Speed x2"):L("Vitesse x1","Speed x1");ui_draw_dialog(&view);for(int j=0;j<14 && !quit;j++)wait_frame();view.moves_menu=true;ui_draw_dialog(&view);continue;}
    if ((k & KEY_ALT) && view.mega_ready) {
      if(bt->power==POWER_Z){
        bool on=view.mega_on;
        view.mega_on=false;
        for(int j=0;j<4;j++){
          int zslot=(view.cursor+j)%4;
          if(!battle_can_move(bt,pos,zslot) || !z_match(&f->p,f->p.item,pokemon_move(&f->p,zslot)))continue;
          if(!on || (!j && bound_z!=zslot)){view.mega_on=true;bound_z=view.cursor=zslot;}
          break;
        }
      }else view.mega_on=!view.mega_on;
      refresh_moves(pos,facing);
      tag_targets(pos,view.cursor);
      if(bt->doubles)ui_draw_battle(&view);else ui_draw_dialog(&view);
      continue;
    }
    uint8_t c = move_cursor(view.cursor, k);
    if (c != view.cursor && view.moves[c].name) {
      view.cursor = c;
      tag_targets(pos, c);
      ui_draw_battle(&view);
    }
    if (k & KEY_OK) {
      if (battle_can_move(bt, pos, view.cursor)) {
        uint8_t slot = view.cursor;
        bool mega = view.mega_on && (bt->power!=POWER_Z || slot==bound_z);
        int target = facing;
        bool powered=f->max_turns || (mega && (bt->power==POWER_Z || bt->power==POWER_MAX));
        if (bt->doubles && !(pokemon_move(&f->p,slot)==MOVE_TERA_STARSTORM && (f->tera || (mega && bt->power==POWER_TERA))) && (powered ? view.moves[slot].category!=CATEGORY_STATUS : battle_move_targets_foe(pokemon_move(&f->p,slot)))) {
          target = choose_target(pos,pokemon_move(&f->p,slot),powered);
          if (target < 0) { /* retour au menu des attaques */
            if (quit) return false;
            view.cursor = slot, view.moves_menu = true, view.text = NULL;
            ui_draw_battle(&view);
            continue;
          }
        }
        uint8_t next=TEAM_MAX;
        uint8_t e=move_info[pokemon_move(&f->p,slot)].effect;
        if((!powered || (bt->power==POWER_Z && e==EFFECT_BATON_PASS)) && (e==EFFECT_PIVOT || e==EFFECT_BATON_PASS)) {
          const Side *team=&bt->side[POS_SIDE(pos)];
          for(int i=0;i<team->count;i++) if(i!=taken && team->team[i].hp && !battle_on_field(team,i)) {
            int chosen=party_menu(true,pos,taken);
            if(chosen<0) return false;
            next=(uint8_t)chosen;
            break;
          }
        }
        *last=slot;
        *act = (Action){ACT_MOVE, slot, next, mega, (uint8_t)target};
        memset(view.tag, 255, sizeof view.tag);
        view.moves_menu = view.menu = false;
        view.text = NULL;
        ui_draw_battle(&view);
        return true;
      }
      say(!f->pp[view.cursor] ? L("Plus de PP pour\ncette attaque !", "There's no PP left\nfor this move!")
                              : L("Impossible d'utiliser\ncette attaque !", "This move can't\nbe used!"));
      view.moves_menu = true;
      ui_draw_dialog(&view);
    }
  }
}

static char *add_num(char *s, unsigned v) {
  char d[6], *p = d + sizeof d;
  *--p = 0;
  do *--p = (char)('0' + v % 10); while (v /= 10);
  return strcat(s, p);
}

typedef struct {
  int pos,target,taken;
  uint8_t eff[TEAM_MAX][MOVES_MAX];
} PartyPreview;

/* Evaluate the prospective attacker without triggering entry effects, events or RNG. */
static void party_preview(PartyPreview *p) {
  Side *sd=&bt->side[POS_SIDE(p->pos)];
  int slot=POS_SLOT(p->pos),old=sd->active[slot];
  Volatile *v=battle_vol(bt,p->pos),saved=*v;
  memset(p->eff,255,sizeof p->eff);
  if(!battle_alive(bt,p->target))return;
  for(int i=0;i<sd->count;i++){
    Fighter *f=&sd->team[i];
    if(!f->hp || i==p->taken)continue;
    if(battle_on_field(sd,i)){
      int active=POS_SIDE(p->pos)+(i==sd->active[0]?0:2);
      for(int k=0;k<MOVES_MAX;k++){
        int mv=pokemon_move(&f->p,k);
        if(mv && f->pp[k] && !move_is_status(&move_info[mv]))
          battle_estimate_at(bt,active,p->target,mv,100,&p->eff[i][k]);
      }
      continue;
    }
    sd->active[slot]=i;
    memset(v,0,sizeof *v);
    v->fresh=true;
    const SpeciesInfo *sp=&species_info[f->p.species];
    v->type[0]=f->tera?f->tera-1:sp->type1;
    v->type[1]=f->tera?f->tera-1:sp->type2;
    for(int k=0;k<MOVES_MAX;k++){
      int mv=pokemon_move(&f->p,k);
      if(mv && f->pp[k] && !move_is_status(&move_info[mv]))
        battle_estimate_at(bt,p->pos,p->target,mv,100,&p->eff[i][k]);
    }
    sd->active[slot]=old;
    *v=saved;
  }
}
static void party_row(const void *ctx,int i,int x,int y,int w){
  const PartyPreview *p=ctx;
  const Side *sd=&bt->side[POS_SIDE(p->pos)];
  const Fighter *f=&sd->team[i];
  bool field=battle_on_field(sd,i)||i==p->taken;
  ui_fit(&font_small,x,y-2,w-(f->p.shiny?8:0),species_name(f->p.species),
         !f->hp?UI_MUTED:field?INK_BLUE:UI_NAVY,INK_DARK_SHADOW);
  if(f->p.shiny)ui_shiny_star(x+w-8,y+2);
  if(!f->hp || field){
    ui_fit(&font_small,x,y+7,w,!f->hp?"K.O.":i==p->taken?L("Réservé","Chosen"):L("En jeu","Active"),f->hp?INK_BLUE:INK_RED,INK_DARK_SHADOW);
  }else{
    ui_meter(x,y+12,w-15,f->hp,f->max_hp);
    int best=0;
    for(int j=0;j<4;j++)if(p->eff[i][j]!=255 && p->eff[i][j]>best)best=p->eff[i][j];
    if(best>16)ui_eff_pill(x+w-13,y+10,best);
  }
}
static void party_detail(const void *ctx,int i,int x,int y,int w,int h){
  (void)h;
  const PartyPreview *p=ctx;
  const Fighter *f=&bt->side[POS_SIDE(p->pos)].team[i], *foe=battle_active(bt,p->target);
  char hp[12]="";
  add_num(strcat(add_num(hp,f->hp),"/"),f->max_hp);
  ui_cut(x-1,y-1,w+2,21,3,UI_TINT);
  if(foe->hp){
    ui_icon_at(foe->p.species,x+10,y+9);
    ui_fit(&font_small,x+22,y-2,w-22,species_name(foe->p.species),UI_NAVY,INK_DARK_SHADOW);
    Volatile *v=battle_vol(bt,p->target);
    int z=ui_type_badge(x+22,y+10,v->type[0]);
    if(v->type[1]!=v->type[0])ui_type_badge(x+24+z,y+10,v->type[1]);
  }else ui_center(&font_small,x,y+2,w,L("Sans cible","No target"),UI_MUTED,INK_DARK_SHADOW);
  for(int k=0;k<4;k++){
    int mv=pokemon_move(&f->p,k),top=y+22+k*16;
    if(!mv)continue;
    if(k%2==0)gfx_fill(x-1,top,w+2,16,0xef9d);
    gfx_fill(x,top+2,3,12,ui_type_color(move_info[mv].type));
    int right=x+w;
    if(p->eff[i][k]!=255){
      right-=ui_eff_pill(-100,-100,p->eff[i][k]);
      ui_eff_pill(right,top+4,p->eff[i][k]);
    }else if(!f->pp[k]){right-=19;gfx_text(&font_small,right,top,"0 PP",INK_RED,INK_DARK_SHADOW);}
    ui_fit(&font_small,x+5,top,right-x-6,move_name(mv),f->pp[k]?UI_NAVY:UI_MUTED,INK_DARK_SHADOW);
    if(f->pp[k]){
      int length=26*f->pp[k]/(move_info[mv].pp?move_info[mv].pp:1);
      gfx_fill(x+5,top+13,26,2,UI_LINE);
      gfx_fill(x+5,top+13,length>26?26:length,2,f->pp[k]<=2?INK_RED:UI_TEAL);
    }
  }
  gfx_fill(x,y+88,w,1,UI_LINE);
  int end=gfx_text(&font_small,x,y+89,hp,INK_GREEN,INK_DARK_SHADOW);
  if(f->status)ui_status_badge(end+3,y+92,f->status);
  if(f->p.item)gfx_stamp(&held_art[f->p.item],NULL,NULL,x+w-7,y+97,-1);
  ui_fit(&font_small,x,y+102,w,f->p.item?item_names[f->p.item]:L("Sans objet","No item"),INK_BLUE,INK_DARK_SHADOW);
}

/* L'écran d'équipe pour la position pos. Après un K.O. (replacing), il faut choisir ; sinon Retour
 * annule (-1). taken : un équipier déjà appelé par le partenaire ce tour-ci (ou -1). */
static int party_menu(bool replacing, int pos, int taken) {
  const Side *sd = &bt->side[POS_SIDE(pos)];
  uint16_t icons[TEAM_MAX];
  for (int i = 0; i < sd->count; i++) icons[i] = sd->team[i].p.species;
  int here = sd->active[POS_SLOT(pos)];
  PartyPreview preview={.pos=pos,.taken=taken,.target=pos^1};
  if(bt->doubles && !battle_alive(bt,preview.target))preview.target^=2;
  bool toggle=bt->doubles && battle_alive(bt,preview.target^2);
  party_preview(&preview);
  Menu m = {.title = replacing ? L("Qui envoyer au combat ?", "Send out which POKéMON?") : L("POKéMON : qui envoyer ?", "POKéMON: send out who?"), .n = sd->count, .icons = icons,
            .row=party_row,.detail=party_detail,.list_w=99,.ctx=&preview,.alt=toggle,
            .help=toggle?L("↑↓ équipe   {ALT} cible   {OK} envoyer","↑↓ team   {ALT} target   {OK} send"):NULL, .hue = 0, .cursor = here};
  /* Premier équipier disponible, même en changement volontaire. */
  for (int i = sd->count - 1; i >= 0; i--)
    if (sd->team[i].hp && !battle_on_field(sd, i) && i != taken) m.cursor = i;
  int c;
  for (;;) {
    c = menu_run(&m, &quit);
    if(c==MENU_ALT){preview.target^=2;party_preview(&preview);continue;}
    if (quit || (c < 0 && !replacing)) break;
    if (c < 0) continue;
    bool ok = c != taken && (replacing ? sd->team[c].hp && !battle_on_field(sd, c) : battle_can_switch(bt, pos, (uint8_t)c));
    if (ok) break;
    menu_message(!sd->team[c].hp ? L("Ce POKéMON est K.O. !", "This POKéMON has fainted!") : battle_on_field(sd, c) || c == taken ? L("Il est déjà au combat !", "It's already in battle!") :
                                                                                                L("Impossible de fuir !", "You can't switch out!"), &quit);
  }
  ui_draw_battle(&view);
  return quit ? -1 : c;
}

/* L'action de la position pos : 1 choisie, 0 abandon (Maison), -1 retour au Pokémon précédent (duo). */
static int choose_action(Action *act, int pos, bool can_back, bool mega_free, int taken) {
  if (battle_forced_move(bt, pos)) {
    *act = (Action){ACT_MOVE, 0, 0, false, (uint8_t)(pos ^ 1)};
    return 1;
  }
  view.cursor = MENU_FIGHT;
  ask(pos);
  while (!quit) {
    uint16_t k = input_wait_frame();
    if (k & KEY_HOME) quit = true;
    if(k&KEY_HELP){guide_combat(bt,&quit);if(quit)return 0;ui_draw_battle(&view);continue;}
    if(k&KEY_SPEED){dex.fast^=1;ui_draw_dialog(&view);continue;}
    if ((k & KEY_BACK) && can_back) return view.choosing = -1, -1;
    uint8_t c = move_cursor(view.cursor, k);
    if (c != view.cursor) view.cursor = c, ui_draw_dialog(&view);
    if (!(k & KEY_OK)) continue;
    uint8_t choice = view.cursor;
    switch (choice) {
      case MENU_FIGHT:
        if (choose_move(act, pos, mega_free,taken)) return view.choosing = -1, 1;
        break;
      case MENU_INFO:
        screen_summary(bt, pos, &quit);
        ui_draw_battle(&view);
        break;
      case MENU_POKEMON: {
        int i = party_menu(false, pos, taken);
        if (i >= 0) {
          *act = (Action){ACT_SWITCH, (uint8_t)i, 0, false, (uint8_t)(pos ^ 1)};
          return view.choosing = -1, 1;
        }
        break;
      }
      case MENU_RUN:
        if (local) {
          if (menu_confirm(L("Déclarer forfait pour cette manche ?", "Forfeit this game?"), &quit)) {
            bt->result = POS_SIDE(pos) ? BATTLE_WON : BATTLE_LOST;
            view.text = NULL;
            view.menu = view.moves_menu = false;
            view.choosing = view.aim = -1;
            ui_draw_battle(&view);
            return 2;
          }
          break;
        }
        if (menu_confirm(L("Retour au menu ? Reprise au dernier point sauvegardé.",
                           "Return to title? Resume from the last save."), &quit)) {
          bt->result = BATTLE_MENU;
          return 2;
        }
        break;
    }
    view.cursor = choice;
    ask(pos);
  }
  return 0;
}

/* ------------------------------------------------------------------------- le combat */

uint8_t fight_run(Battle *b, const Trainer *t, uint16_t number) {
  static char line[64];
  bt = b, quit = false, fight_feats = 0;
  memset(remembered, 0, sizeof remembered);
  memset(&view, 0, sizeof view);
  view.number = number;
  view.backdrop = t->backdrop, view.shown = -1;
  view.show_trainer = !local && !t->wild;
  view.trainer = t->pic;
  view.local = local;
  view.doubles = b->doubles;
  view.choosing = view.aim = -1;
  memset(view.tag, 255, sizeof view.tag);
  for (int p = 0; p < battle_positions(b); p++) {
    sync_side(p, b->side[POS_SIDE(p)].active[POS_SLOT(p)]);
    view.mon[p].hp = 0; /* rien sur le terrain avant les entrées */
  }
  count_foes();
  view.foe_alive = view.foe_count;
  ui_draw_battle(&view);
  say(add_num(strcpy(line, L("COMBAT ", "BATTLE ")), number));
  play_events();
  while (!b->result && !quit) {
    bool forced_player=battle_must_replace(b,SIDE_PLAYER);
    for (int s = 0; s < battle_positions(b) && !quit; s++) {
      while (!quit && !b->result && battle_must_replace(b, s)) {
        if (local) { pass_device(POS_SIDE(s), &quit); view.reverse=POS_SIDE(s); count_foes(); }
      if (quit) break;
      int i = (local || POS_SIDE(s) == SIDE_PLAYER) ? party_menu(true, s, -1) : ai_replacement(b, s);
      if (i < 0) break;
      if (!local && s == SIDE_FOE && !b->doubles && !forced_player && dex.choice && battle_active(b, SIDE_PLAYER)->hp) {
        /* mode Choix : l'adversaire annonce son Pokémon, le joueur peut changer le sien */
        static char ask_text[80];
        bool other = false;
        for (uint8_t j = 0; j < b->side[SIDE_PLAYER].count; j++) other |= battle_can_switch(b, SIDE_PLAYER, j);
        strcat(strcat(strcpy(ask_text, L("Il va envoyer ", "They're about to send ")), species_name(b->side[SIDE_FOE].team[i].p.species)), L(".\nChanger de POKéMON ?", ".\nSwitch POKéMON?"));
        if (other && menu_confirm(ask_text, &quit)) {
          int j = party_menu(false, SIDE_PLAYER, -1);
          if (j >= 0) battle_send(b, SIDE_PLAYER, (uint8_t)j), play_events();
        }
        ui_draw_battle(&view);
      }
      if (quit || b->result) break;
      battle_send(b, s, (uint8_t)i);
      play_events();
      }
    }
    if (b->result || quit) break;
    Action act[POSITIONS];
    memset(act, 0, sizeof act);
    /* le joueur choisit pour chacun de ses Pokémon debout (Retour : revenir au précédent) */
    for (int side = 0; side <= (int)local; side++) {
      if (local) { pass_device(side, &quit); view.reverse=side; count_foes(); }
      int mine[2] = {side, side + 2}, n = b->doubles ? 2 : 1, k = 0;
      while (k < n && !quit) {
        int p = mine[k];
        if (!battle_alive(b, p)) {
          act[p] = (Action){ACT_MOVE, 0, 0, false, (uint8_t)(p ^ 1)};
          k++;
          continue;
        }
        bool first = k == 0 || !battle_alive(b, mine[0]);
        bool mega_free = first || !act[mine[0]].mega;
        int taken = !first && act[mine[0]].kind == ACT_SWITCH ? act[mine[0]].index : -1;
        if(!first && act[mine[0]].kind==ACT_MOVE && act[mine[0]].target<TEAM_MAX &&
          !battle_forced_move(b,mine[0])) {
          int e=move_info[pokemon_move(&battle_active(b,mine[0])->p,act[mine[0]].index)].effect;
          if(e==EFFECT_PIVOT || e==EFFECT_BATON_PASS) taken=act[mine[0]].target;
        }
        int r = choose_action(&act[p], p, !first, mega_free, taken);
        if (r == 2) return b->result;
        if (r == 0) break;
        k = r < 0 ? 0 : k + 1;
      }
      if (quit || k < n) { quit = true; break; }
    }
    if (quit) break;
    if (local) {
      view.text = NULL;
      view.menu = view.moves_menu = false;
      view.choosing = view.aim = -1;
      memset(view.tag, 255, sizeof view.tag);
      ui_draw_battle(&view);
    }
    else ai_pair(b,1,act);
    if (!local && run_stats.turns < UINT16_MAX) run_stats.turns++;
    battle_turn_all(b, act);
    play_events();
  }
  if (local) return quit ? BATTLE_ONGOING : b->result;
  if (!quit && battle_draw(b)) {
    say(L("Égalité ! Combat à rejouer.", "Draw! Replay this battle."));
  } else if (!quit && b->result == BATTLE_WON && t->wild) {
    pc_music(MUSIC_VICTORY_TRAINER);
    say(L("Le POKéMON légendaire\nrejoint le draft !", "The legendary POKéMON\njoins the draft!"));
  } else if (!quit && b->result == BATTLE_WON) { /* le dresseur revient, vaincu */
    pc_music(number == 100 ? MUSIC_VICTORY_LEAGUE : t->boss ? MUSIC_VICTORY_GYM : MUSIC_VICTORY_TRAINER);
    view.show_trainer = true;
    ui_draw_battle(&view);
    say(strcat(strcat(strcpy(line, L("Vous avez battu\n", "You defeated\n")), t->name), " !"));
  } else if (!quit && b->result) {
    say(L("Vous n'avez plus\nde POKéMON en forme…", "You have no more\nPOKéMON that can fight…"));
  }
  return quit ? BATTLE_ONGOING : b->result;
}
