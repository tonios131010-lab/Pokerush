#include "game/screens.h"
#include <string.h>
#include "core/save.h"
#include "assets.h"
#include "core/dex.h"
#include "game/meta.h"
#include "data.h"
#include "game/movetext.h"
#include "game/trainer.h"
#include "gfx/menu.h"
#include "gfx/widgets.h"
#include "platform/input.h"
#include "platform/pc.h"

/* Petit texte : la police « small » a 3 lignes vides au-dessus des lettres. */
static int small(int x, int y, const char *s, uint16_t c) { return gfx_text(&font_small, x, y - 3, s, c, INK_DARK_SHADOW); }
static int small_num(int right, int y, unsigned v, uint16_t c) { return gfx_number(&font_small, right, y - 3, v, c, INK_DARK_SHADOW); }

static char *num(char *buf, unsigned v) {
  char d[12], *p = d + sizeof d;
  *--p = 0;
  do *--p = (char)('0' + v % 10); while (v /= 10);
  return strcpy(buf, p);
}

/* ------------------------------------------------------------------------- textes */

const char *item_description(uint16_t item) { return item_descs[item]; }



/* ------------------------------------------------------------------------- morceaux de fiches */

static const uint8_t stat_order[NUM_STATS] = {STAT_HP, STAT_ATK, STAT_DEF, STAT_SPA, STAT_SPD, STAT_SPE};
static const char *const stat_labels[2][NUM_STATS] = {{"PV", "ATQ", "DÉF", "VIT", "A.SP", "D.SP"},
                                                      {"HP", "ATK", "DEF", "SPE", "SPA", "SPD"}};

/* Les 6 stats sur 2 lignes de 3 colonnes (col px), en rouge / bleu ce que la nature monte / baisse. */
static void stats_grid(const Pokemon *p, int x, int y, int col) {
  uint8_t up = (uint8_t)(p->nature / 5 + 1), down = (uint8_t)(p->nature % 5 + 1);
  for (int k = 0; k < NUM_STATS; k++) {
    uint8_t s = stat_order[k];
    int cx = x + (k % 3) * col, cy = y + (k / 3) * 9;
    uint16_t c = up != down && s == up ? INK_RED : up != down && s == down ? INK_BLUE : INK_DARK;
    small(cx, cy, stat_labels[lang][s], c);
    small_num(cx + col - 6, cy, pokemon_stat(p, s), INK_DARK);
  }
}

/* Une attaque : pastille de la couleur du type et nom. */
static void move_line(int x, int y, uint16_t move) {
  if (!move) return (void)small(x + 7, y, "-", INK_DARK);
  ui_type_dot(x, y, (uint8_t)move_info[move].type);
  small(x + 7, y, move_name(move), INK_DARK);
}

static bool header_frame2; /* le sprite de la fiche montre la 2e image de son animation */

/* En-tête d'une fiche : sprite à gauche, nom, types, talent à droite. */
static void mon_header(const Pokemon *p, int x, int y, int w, bool desc) {
  uint16_t sp = p->species;
  uint16_t tone = ui_pale(ui_type_color(species_info[sp].type1));
  ui_cut(x - 2, y - 1, 52, 45, 3, tone);
  ui_oval(x + 24, y + 39, 19, 3, UI_LINE);
  ui_portrait(sp, p->shiny, false, header_frame2 && desc, x + 24, y + 21);
  int rx = x + 54;
  int nx = ui_fit(&font_normal, rx, y - 4, w - 98, species_name(sp), UI_NAVY, INK_DARK_SHADOW);
  if (p->shiny) ui_shiny_star(nx + 1, y + 1);
  if (desc && species_info[sp].legendary) ui_pill(x + w - 41, y, L("LÉGENDE", "LEGEND"), UI_GOLD);
  ui_types(rx, y + 10, sp);
  uint16_t a = pokemon_ability(p);
  int tx = small(rx, y + 22, L("Talent ", "Ability "), INK_DARK);
  small(tx, y + 22, ability_names[a], INK_BLUE);
  if (desc) ui_wrap_lines(&font_small, rx, y + 27, w - 64, 9, 2, ability_descs[a], RGB565(96, 96, 96), INK_DARK_SHADOW);
}

/* ------------------------------------------------------------------------- titre */

typedef struct {
  const Run *saved;
  int row;
  int moving;
} Title;

static const uint8_t title_map[] = {0, 1, 6, 2, 3, 4, 5};
static int title_rows(void) { return pc_has_quit() ? 7 : 6; }

static void draw_title(const void *ctx) {
  const Title *t = ctx;
  int first = t->saved ? 0 : 1, n = title_rows() - first;
  static const uint16_t mascots[] = {SPECIES_RAYQUAZA, SPECIES_GARCHOMP, SPECIES_MIRAIDON};
  const uint16_t blue = RGB565(12, 64, 80), gold = RGB565(248, 216, 64);
  ui_background(1);
  for(int j=0;j<11;j++)gfx_fill(0,j*4,SCREEN_W,4,RGB565(56+10*j,156+7*j,176+4*j));
  for(int j=0;j<3;j++){
    ui_oval(37+j*70,37,29,5,UI_TEAL);
    ui_oval(37+j*70,36,26,4,UI_AQUA);
  }
  for (int i = 0; i < 3; i++)
    ui_portrait(mascots[i], false, false, t->moving == i, 37 + i * 70, 22);
  gfx_fill(0, 43, SCREEN_W, 25, blue);
  gfx_fill(0, 43, SCREEN_W, 1, gold);
  gfx_fill(0, 67, SCREEN_W, 1, gold);
  ui_ball(9, 51);
  ui_ball(SCREEN_W - 18, 51);
  gfx_text_big(&font_normal, SCREEN_W/2 - text_width(&font_normal, "POKéRUSH"), 39,
               "POKéRUSH", gold, RGB565(152, 64, 32));
  const char *const items[] = {L("CONTINUER", "CONTINUE"), L("NOUVELLE PARTIE", "NEW GAME"), L("CARNET", "POKéDEX"),
                               L("SUCCÈS", "ACHIEVEMENTS"), L("PARAMÈTRES", "SETTINGS"), L("QUITTER", "QUIT"),
                               L("DUEL LOCAL", "LOCAL BATTLE")};
  int step = n == 7 ? 12 : n == 6 ? 14 : 16, top = 114 - n * step / 2;
  ui_window(6, top - 4, 134, n * step + 8);
  for (int i = first; i < title_rows(); i++) {
    int y = top + (i - first) * step;
    if (i == t->row) {
      gfx_fill(11, y, 124, step, RGB565(248, 232, 168));
      gfx_fill(11, y, 2, step, RGB565(232, 128, 48));
      ui_pointer(16, y + step / 2 - 1, UI_NAVY);
    }
    static const uint8_t marks[]={ART_BAG,ART_GIVE,ART_STATS,ART_DEX,ART_TROPHY,ART_SETTINGS,ART_TAKE};
    gfx_stamp(&menu_art[marks[i]],NULL,NULL,28,y+step/2,-1);
    ui_fit(&font_normal,39,y+(step-16)/2,95,items[title_map[i]],INK_DARK,INK_DARK_SHADOW);
  }
  const Image *av = &trainer_pic[avatar_pic()];
  gfx_image(av, 145 + av->x, 69 + av->y);
  char sub[32], numbuf[12];
  if(t->saved) strcat(strcpy(sub,L("Combat ","Battle ")),num(numbuf,t->saved->battle));
  else strcpy(sub,L("Vide","Empty"));
  char slot[24];
  strcat(strcpy(slot,L("Sauvegarde ","Save slot ")),num(numbuf,1+save_slot()));
  ui_window(141, 117, 71, 42);
  ui_center(&font_small,144,119,65,slot,INK_BLUE,INK_DARK_SHADOW);
  ui_center(&font_small,144,131,65,sub,INK_DARK,INK_DARK_SHADOW);
  ui_center(&font_small,144,143,65,L("← changer →","← switch →"),INK_BLUE,INK_DARK_SHADOW);
}

int screen_title(const Run *saved, bool *quit) {
  int first = saved ? 0 : 1, n = title_rows() - first;
  Title t = {saved, first, -1};
  gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_title, &t);
  for (unsigned f = 0;; f++) {
    uint16_t k = input_wait_frame();
    if (k & KEY_HOME) return *quit = true, -1;
    if(k&KEY_HELP){
      menu_message(L("← → change de sauvegarde. {ALT} lance un duel. Tutoriel dans Paramètres.","← → changes saves. {ALT} starts a duel. Tutorial in Settings."),quit);
      if(*quit)return -1;
      gfx_render(0,0,SCREEN_W,SCREEN_H,draw_title,&t);continue;
    }
    if (k & (KEY_LEFT | KEY_RIGHT)) {
      save_select((save_slot() + ((k & KEY_LEFT) ? SAVE_SLOTS-1 : 1)) % SAVE_SLOTS);
      pc_sfx(SFX_CURSOR);
      return 7;
    }
    if (k & KEY_ALT) return pc_sfx(SFX_SELECT), 6;
    if (k & KEY_OK) return pc_sfx(SFX_SELECT), title_map[t.row];
    int delta = !!(k & KEY_DOWN) - !!(k & KEY_UP);
    if (delta) {
      pc_sfx(SFX_CURSOR);
      t.row = first + (t.row - first + delta + n) % n;
      gfx_render(6, 68, 134, 92, draw_title, &t);
    }
    unsigned phase = f % 140;
    bool second = dex.anim && ((phase >= 36 && phase < 48) || (phase >= 56 && phase < 65));
    int moving = second ? (int)((f / 140) % 3) : -1;
    if (moving != t.moving) t.moving = moving, gfx_render(0, 0, SCREEN_W, 43, draw_title, &t);
  }
}

/* ------------------------------------------------------------------------- carnet */

#define DEX_COLS 8
#define DEX_ROWS 4

static uint16_t dex_list[ROSTER_SIZE];
static int dex_total;
static int dex_size(void){return dex_total;}
static unsigned visible_species(int n){return dex_list[n];}
static void index_dex(void){
  dex_total=0;
  for(unsigned i=0;i<ROSTER_SIZE;i++){
    unsigned sp=roster_species(i);
    if(dex.no_pre && pre_evolution(sp))continue;
    int j=dex_total++;
    while(j && species_info[sp].dex && (!species_info[dex_list[j-1]].dex || species_info[dex_list[j-1]].dex>species_info[sp].dex)){
      dex_list[j]=dex_list[j-1];j--;
    }
    dex_list[j]=sp;
  }
}
static int visible_count(const uint8_t *bits) {
  int count=0;
  for(int i=0;i<dex_size();i++)count+=dex_has(bits,visible_species(i));
  return count;
}
static void draw_dex(const void *ctx) {
  int cursor = *(const int *)ctx, page = cursor / (DEX_COLS * DEX_ROWS);
  char title[64], n[12];
  ui_background(3);
  strcat(strcat(strcpy(title, L("CARNET  ", "POKéDEX  ")), num(n, (unsigned)visible_count(dex.owned))), " / ");
  strcat(strcat(title, num(n, dex_size())), L(" obtenus", " caught"));
  ui_title(title);
  for (int k = 0; k < DEX_COLS * DEX_ROWS; k++) {
    int s = page * DEX_COLS * DEX_ROWS + k;
    if (s >= dex_size()) break;
    int x = 3 + (k % DEX_COLS) * 26, y = 19 + (k / DEX_COLS) * 21;
    ui_cut(x, y, 25, 20, 2, (k / DEX_COLS + k) & 1 ? UI_TINT : UI_PAPER);
    if (s == cursor) ui_focus(x, y, 26, 21);
    s = visible_species(s);
    if (dex_has(dex.owned, (uint16_t)s)) ui_icon_at((uint16_t)s, x + 13, y + 10);
    else if (dex_has(dex.seen, (uint16_t)s) || pre_evolution(s)) {
      const Image *im = &pokemon_icon[s];
      gfx_stamp(im, NULL, NULL, x + 13, y + 10, UI_MUTED);
    } else {
      small(x + 10, y + 7, "?", RGB565(120, 120, 140));
    }
    if (dex_has(dex.shiny, (uint16_t)s)) ui_shiny_star(x + 18, y + 1);
  }
  ui_panel(2, 105, SCREEN_W - 4, 42, UI_PAPER, UI_NAVY);
  cursor = visible_species(cursor);
  bool seen = dex_has(dex.seen, (uint16_t)cursor) || pre_evolution(cursor);
  char line[72];
  strcat(strcat(strcpy(line, L("N. ", "No. ")), species_info[cursor].dex ? num(n, species_info[cursor].dex) : "???"), "  ");
  strcat(line, seen ? species_name(cursor) : "?????");
  gfx_text(&font_normal, 9, 108, line, INK_DARK, INK_DARK_SHADOW);
  if (seen) ui_types(SCREEN_W - 80, 112, (uint16_t)cursor);
  strcat(strcat(strcpy(line, L("Vus ", "Seen ")), num(n, (unsigned)visible_count(dex.seen))), L("  Chromatiques ", "  Shinies "));
  strcat(strcat(line, num(n, (unsigned)visible_count(dex.shiny))), L("  Parties ", "  Games "));
  strcat(line, num(n, dex.runs));
  small(9, 129, line, RGB565(96, 96, 96));
  ui_gauge(9, 140, SCREEN_W - 22, visible_count(dex.owned), dex_size(), RGB565(232, 128, 48));
  ui_footer(L("↑↓ ligne  {ALT} page +  {EXE} page -  {BACK}","↑↓ row  {ALT} next  {EXE} prev  {BACK}"));
}

void screen_dex(bool *quit) {
  index_dex();
  int cursor = 0;
  gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_dex, &cursor);
  for (;;) {
    uint16_t k = input_wait_frame();
    if (k & KEY_HOME) return (void)(*quit = true);
    if(k&KEY_HELP){
      menu_message(L("{ALT} page suivante. {EXE} page précédente. Les silhouettes restent à recruter.","{ALT} next page. {EXE} previous. Recruit silhouettes to register them."),quit);
      if(*quit)return;
      gfx_render(0,0,SCREEN_W,SCREEN_H,draw_dex,&cursor);continue;
    }
    if ((k & KEY_BACK) || ((k & KEY_OK) && !(k & KEY_EXE))) return;
    int c = cursor + ((k & KEY_RIGHT) ? 1 : 0) - ((k & KEY_LEFT) ? 1 : 0) + ((k & KEY_DOWN) ? DEX_COLS : 0) -
            ((k & KEY_UP) ? DEX_COLS : 0);
    if(k&(KEY_ALT|KEY_EXE)){
      int size=DEX_COLS*DEX_ROWS,pages=(dex_size()+size-1)/size;
      int page=(cursor/size+((k&KEY_ALT)?1:pages-1))%pages;
      c=page*size+cursor%size;
      if(c>=dex_size())c=dex_size()-1;
    }
    if (c < 0) c += dex_size();
    if (c >= dex_size()) c -= dex_size();
    if (c != cursor) cursor = c, gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_dex, &cursor);
  }
}

/* ------------------------------------------------------------------------- starter */

typedef struct {
  int cursor;
  Pokemon mon;
  bool moves;
  Pokemon *draw; int power;
} Starter;

#include "game/guide.inc"
#include "game/cards.inc"
static void draw_starter(const void *ctx) {
  const Starter *s = ctx;
  ui_background(0);
  ui_title(s->power==POWER_MAX?L("GIGAMAX APRÈS LE BOSS 10","G-MAX AFTER BOSS 10"):L("CHOISISSEZ VOTRE STARTER", "CHOOSE YOUR STARTER"));
  static const uint16_t bg[] = {RGB565(200, 240, 176), RGB565(255, 216, 184), RGB565(184, 224, 248)};
  for (int i=0;i<3;i++) {
    int x=3+70*i;
    uint16_t sp=s->draw[i].species;
    ui_panel(x,19,68,63,bg[i],i==s->cursor ? UI_ORANGE : UI_NAVY);
    ui_portrait(sp,false,false,false,x+34,43);
    if(i==s->cursor) {
      ui_frame(x+2,21,64,59,UI_ORANGE);
      gfx_fill(x+3,65,62,14,UI_CREAM);
    }
    ui_center(&font_small,x+3,64,62,species_name(sp),INK_DARK,INK_DARK_SHADOW);
  }
  ui_panel(2, 85, SCREEN_W - 4, 63, UI_PAPER, UI_NAVY);
  mon_header(&s->mon, 7, 89, SCREEN_W - 14, false);
  if(s->power==POWER_TERA)ui_type_badge(163,89,tera_type(&s->mon));
  else ui_pill(172,89,s->power==POWER_MAX?"MAX":s->power==POWER_Z?"Z":"MEGA",UI_OCEAN);
  if (s->moves) {
    for (int k = 0; k < MOVES_MAX; k++) {
      int x = 61 + (k & 1) * 74, y = 123 + (k >> 1) * 12;
      uint16_t mv = pokemon_move(&s->mon, (uint8_t)k);
      ui_type_dot(x, y, move_info[mv].type);
      ui_fit(&font_small, x + 7, y - 3, 65, move_name(mv), UI_NAVY, INK_DARK_SHADOW);
    }
  } else {
    ui_cut(60, 120, 147, 12, 1, UI_TINT);
    stats_grid(&s->mon, 62, 123, 49);
  }
  ui_center(&font_small, 4, 132, 54, nature_names[s->mon.nature], UI_OCEAN, INK_DARK_SHADOW);
  ui_footer(s->moves ? L("XNT fiche   {ALT} stats   {OK} valider", "XNT info   {ALT} stats   {OK} confirm")
                     : L("XNT fiche   {ALT} attaques   {OK} valider", "XNT info   {ALT} moves   {OK} confirm"));
}

int screen_starter(uint32_t seed,int power,Pokemon out[3],bool *quit) {
  Starter s = {.draw=out,.power=power};
  power_starters(seed,power,out);
  lesson(8+power,out,3,NULL,quit);
  if(*quit)return -1;
  for (;;) {
    s.mon = out[s.cursor];
    gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_starter, &s);
    for (;;) {
      uint16_t k = input_wait_frame();
      if (k & KEY_HOME) return *quit = true, -1;
      if (k & KEY_BACK) return pc_sfx(SFX_BACK), -1;
      if(k&KEY_HELP){guide_show((Guide){.p=&s.mon,.path=power},quit);if(*quit)return -1;break;}
      if (k & KEY_OK) return pc_sfx(SFX_SELECT), pc_cry(s.mon.species), s.cursor;
      if (k & KEY_ALT) {
        s.moves = !s.moves;
        gfx_render(0, 85, SCREEN_W, SCREEN_H - 85, draw_starter, &s);
      }
      int c=s.cursor;
      if(k&(KEY_LEFT|KEY_UP)) c=(c+2)%3;
      if(k&(KEY_RIGHT|KEY_DOWN)) c=(c+1)%3;
      if(c!=s.cursor) {
        pc_sfx(SFX_CURSOR);
        s.cursor=c;
        break;
      }
    }
  }
}

/* ------------------------------------------------------------------------- draft */

/* Le prochain adversaire, à droite du bandeau : son type favori, un Boss ou un raid. */
static void next_tag(const Trainer *t) {
  if (!t) return;
  char s[40];
  uint16_t c;
  if (t->boss) {
    static const char *const plans[][2]={{"BOSS","BOSS"},{"PLUIE","RAIN"},{"SOLEIL","SUN"},{"SABLE","SAND"},
      {"NEIGE","SNOW"},{"RELAIS","BATON PASS"},{"USURE","STALL"},{"PHYSIQUE","PHYSICAL"},{"SPÉCIAL","SPECIAL"},
      {"PIVOTS","PIVOTS"},{"MONOTYPE","MONOTYPE"},{"DISTORSION","TRICK ROOM"},{"PIÈGES","HAZARDS"},{"VENT ARRIÈRE","TAILWIND"}};
    strcpy(s,plans[t->archetype][lang]);
    c=RGB565(200,48,48);
  }
  else if (t->wild) strcpy(s, L("RAID !", "RAID!")), c = RGB565(208, 152, 16);
  else strcat(strcpy(s, L("ENSUITE ", "NEXT ")), type_names[t->type]), c = ui_type_color(t->type);
  ui_pill(SCREEN_W - 3 - ui_pill(-200, -200, s, c), 3, s, c);
}

typedef struct {
  const Pokemon *offers;
  const Run *run;
  const Trainer *next;
  uint32_t gain;
  int cursor;
  bool victory;
} Reward;

/* Pièce de neuf pixels, lisible même dans le volet de prix de la boutique. */
static void coin(int x,int y) {
  ui_cut(x,y,10,10,3,RGB565(128,72,16));
  ui_cut(x+1,y+1,8,8,2,RGB565(248,168,24));
  ui_cut(x+1,y+1,7,7,2,RGB565(255,224,64));
  gfx_fill(x+2,y+2,3,1,0xffff);
  gfx_fill(x+3,y+3,1,5,RGB565(128,72,16));
  gfx_fill(x+4,y+3,2,1,RGB565(128,72,16));
  gfx_fill(x+4,y+5,2,1,RGB565(128,72,16));
  gfx_fill(x+6,y+4,1,1,RGB565(128,72,16));
}

static void draw_reward(const void *ctx) {
  const Reward *r=ctx;
  ui_background(1);
  char title[48], n[12];
  if(r->victory){
    ui_title(L("VICTOIRE !","VICTORY!"));next_tag(r->next);
    strcat(strcpy(title,L("COMBAT ","BATTLE ")),num(n,r->run->battle));
    strcat(title,L(" GAGNÉ"," WON"));prize_card(r->run,r->gain,title);
    card_box(5,74,204,42,UI_PAPER);card_art(ART_REORDER,26,95);
    small(45,82,L("5 recrues disponibles","5 recruits available"),UI_NAVY);
    small(45,99,r->next && r->next->boss?L("XNT · revoir le boss","XNT · boss details"):L("XNT · première fiche","XNT · first card"),INK_BLUE);
    card_box(5,121,204,23,UI_TINT);
    for(int j=0;j<5;j++)ui_icon_at(r->offers[j].species,107+(j-2)*36,133);
    ui_footer(L("{OK} recruter  → équipe  {EXE} suite","{OK} recruit  → team  {EXE} next"));return;
  }
  bool resume=r->gain==UINT32_MAX;
  strcat(strcpy(title,resume?L("COMBAT ","BATTLE "):L("VICTOIRE ","VICTORY ")), num(n,r->run->battle));
  ui_title(title);
  next_tag(r->next);
  ui_window(3,19,208,23);
  if(resume) ui_center(&font_normal,5,22,86,L("REPRISE","RESUME"),UI_NAVY,INK_DARK_SHADOW);
  else {
    coin(9,25);
    gfx_text(&font_normal,22,22,L("Gain +","Won +"),INK_GREEN,INK_DARK_SHADOW);
    gfx_number(&font_normal,87,22,r->gain,INK_GREEN,INK_DARK_SHADOW);
  }
  gfx_stamp(&menu_art[ART_WALLET],NULL,NULL,100,30,-1);
  gfx_text(&font_normal,110,22,L("Solde","Wallet"),UI_NAVY,INK_DARK_SHADOW);
  gfx_number(&font_small,192,23,r->run->money,UI_NAVY,INK_DARK_SHADOW);
  coin(195,25);
  const char *names[]={resume?L("RECRUTER","RECRUIT"):r->offers?L("RECRUTER","RECRUIT"):L("RECRUTÉ","RECRUITED"),
                        L("ÉQUIPE","TEAM"),L("JEU","GAME"),L("COMBAT SUIVANT","NEXT BATTLE")};
  for(int i=0;i<4;i++) {
    int x=3+(i%2)*105, y=44+(i/2)*52;
    bool on=r->cursor==i;
    ui_window(x,y,103,50);
    if(on) {
      ui_focus(x+4,y+4,95,16);
      ui_pointer(x+6,y+12,UI_NAVY);
    }
    gfx_text(&font_normal,x+12,y+4,names[i],!i && !r->offers?UI_MUTED:UI_NAVY,INK_DARK_SHADOW);
    if(i==0 && r->offers) {
      for(int k=0;k<DRAFT_COUNT;k++) ui_icon_at(r->offers[k].species,x+15+k*18,y+32);
    } else if(i==1) {
      for(int j=0;j<r->run->team.count;j++) ui_icon_at(r->run->team.mon[j].species,x+13+j*15,y+32);
      for(int j=r->run->team.count;j<6;j++) {
        ui_cut(x+9+j*15,y+28,9,9,3,UI_LINE);
        ui_cut(x+10+j*15,y+29,7,7,2,UI_TINT);
      }
    } else if(i==2) {
      for(int j=0;j<3;j++) {
        ui_cut(x+14+j*27,y+22,21,20,3,UI_TINT);
        gfx_stamp(&menu_art[game_icons[j]],NULL,NULL,x+24+j*27,y+32,-1);
      }
    } else if(i==3) {
      gfx_clip_push(x+4,y+20,31,26);
      if(r->next->wild) ui_icon_at(r->next->team.mon[0].species,x+19,y+33);
      else gfx_stamp(&trainer_pic[r->next->pic],NULL,NULL,x+19,y+40,-1);
      gfx_clip_pop();
      ui_fit(&font_small,x+36,y+18,62,r->next->name,INK_BLUE,INK_DARK_SHADOW);
      ui_fit(&font_small,x+36,y+30,62,r->next->boss?"BOSS":L("Prêt ? {EXE}","Ready? {EXE}"),r->next->boss?INK_RED:INK_GREEN,INK_DARK_SHADOW);
    } else ui_center(&font_small,x+3,y+23,97,resume?L("Indisponible","Unavailable"):L("Choix effectué","Already chosen"),UI_MUTED,INK_DARK_SHADOW);
  }
  ui_footer(L("XNT aide   {OK} ouvrir   {EXE} suite","XNT help   {OK} open   {EXE} next"));
}

int screen_reward(const Pokemon *offers, const Run *run, const Trainer *next, uint32_t gain, int *cursor, bool *quit) {
  Reward r={offers,run,next,gain,*cursor,offers && !*cursor && gain!=UINT32_MAX &&
    run->battle%10!=0 && (run->battle<96 || run->battle>100)};
  while(!*quit) {
    gfx_render(0,0,SCREEN_W,SCREEN_H,draw_reward,&r);
    for(;;) {
      uint16_t k=input_wait_frame();
      if(k&KEY_HOME) return *quit=true,-1;
      if(r.victory && (k&KEY_HELP)){
        if(next && next->boss)brief(run,next,quit);
        else guide_show((Guide){.p=offers,.path=run_power(run),.page=1},quit);
        break;
      }
      if(r.victory && (k&(KEY_RIGHT|KEY_LEFT|KEY_UP|KEY_DOWN|KEY_BACK))){
        r.victory=false;r.cursor=(k&(KEY_RIGHT|KEY_LEFT))?1:(k&KEY_BACK)?0:2;break;
      }
      if(k&KEY_HELP){
        if(next && (next->boss || (run_power(run)==POWER_TERA && next->stage>=20 && !next->wild))){
          Trainer copy=*next;
          trainer_power(&copy,run_power(run));
          guide_show((Guide){.run=run,.foe=&copy},quit);
        }else menu_message(L("Recrute avant de partir. Équipe permet de préparer les objets et les statistiques.","Recruit before leaving. Team opens items and training."),quit);
        break;
      }
      if(k&KEY_EXE) return 3;
      if(k&KEY_OK) {
        if(!r.cursor && !offers) continue;
        return pc_sfx(SFX_SELECT), *cursor=r.cursor;
      }
      if(k&(KEY_LEFT|KEY_RIGHT)) r.cursor^=1;
      else if(k&(KEY_UP|KEY_DOWN)) r.cursor^=2;
      else continue;
      pc_sfx(SFX_CURSOR);
      break;
    }
  }
  return -1;
}

/* --- les offres */

typedef struct {
  const Pokemon *offers;
  int n;
  const Team *team;
  const Trainer *next;
  int cursor;
} Draft;

static void draw_draft(const void *ctx) {
  const Draft *d = ctx;
  char title[64], n[12];
  ui_background(2);
  strcat(strcat(strcpy(title, L("RECRUTER · ÉQUIPE ", "RECRUIT · TEAM ")), num(n, d->team->count)), "/6");
  ui_title(title);
  next_tag(d->next);
  /* les offres : une carte teintée du type de chaque Pokémon */
  for (int i = 0; i < d->n; i++) {
    const Pokemon *p = &d->offers[i];
    const SpeciesInfo *s = &species_info[p->species];
    bool on = i == d->cursor;
    int x = 3 + i * 42, y = 18;
    ui_window(x, y, 40, 27);
    gfx_fill(x + 3, y + 3, 34, 21, on ? RGB565(248, 232, 168) : ui_pale(ui_type_color((uint8_t)s->type1)));
    if (on) ui_frame(x + 2, y + 2, 36, 23, RGB565(232, 128, 48));
    ui_icon((uint16_t)p->species, x + 4, y - 5);
    if (p->shiny) ui_shiny_star(x + 30, y + 4);
    if(p->gmax)small(x+3,y+10,"G",INK_RED);
    if (s->legendary || p->species == SPECIES_CLAUDE_CODE) gfx_fill(x + 5, y + 5, 3, 3, RGB565(232, 176, 16));
    if (!dex_has(dex.owned, (uint16_t)p->species)) gfx_fill(x + 31, y + 18, 4, 4, RGB565(48, 176, 72)); /* jamais obtenu */
  }
  const Pokemon *p = &d->offers[d->cursor];
  int x = 8, y = 51;
  ui_panel(2, 46, SCREEN_W - 4, SCREEN_H - 46 - FOOTER_H, UI_PAPER, UI_NAVY);
  mon_header(p, x, y, SCREEN_W - 16, true);
  /* sous le sprite, à gauche : jamais obtenu, et le POKéMON secret */
  if (!dex_has(dex.owned, (uint16_t)p->species)) ui_pill(x + 140, y + 10, L("NOUVEAU", "NEW"), RGB565(48, 168, 72));
  if (p->species == SPECIES_CLAUDE_CODE) ui_pill(x + 145, y, L("TRÈS RARE", "VERY RARE"), RGB565(216, 120, 80));
  stats_grid(p, x, y + 50, 66);
  int ix = small(x, y + 67, L("Objet ", "Item "), INK_DARK);
  small(ix, y + 67, p->item ? item_names[p->item] : L("aucun", "none"), INK_BLUE);
  for (int k = 0; k < MOVES_MAX; k++) move_line(x + (k & 1) * 100, y + 76 + (k >> 1) * 9, pokemon_move(p, (uint8_t)k));
  ui_footer(L("XNT fiche   {OK} recruter   {BACK} retour", "XNT info   {OK} recruit   {BACK} back"));
}

int screen_draft(const Pokemon *offers, int n, const Team *team, const Trainer *next, int *cursor, bool *quit) {
  Draft d = {offers, n, team, next, *cursor};
  header_frame2 = false;
  gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_draft, &d);
  for (int t = 0;; t++) {
    uint16_t k = input_wait_frame();
    if(k&KEY_HELP){
      guide_show((Guide){.p=&offers[d.cursor],.path=guide_path,.page=1},quit);
      if(*quit)return -1;
      gfx_render(0,0,SCREEN_W,SCREEN_H,draw_draft,&d);continue;
    }
    /* le Pokémon choisi s'anime de temps en temps, comme à son entrée en combat */
    int phase = t % 150;
    bool f2 = dex.anim && pokemon_front2[d.offers[d.cursor].species].w && ((phase >= 60 && phase < 70) || (phase >= 76 && phase < 86));
    if (f2 != header_frame2) header_frame2 = f2, gfx_render(0, 46, 72, 62, draw_draft, &d);
    if (k & KEY_HOME) return *quit = true, -1;
    if (k & KEY_BACK) return pc_sfx(SFX_BACK), *cursor = d.cursor, MENU_BACK;
    if (k & KEY_ALT) return pc_sfx(SFX_SELECT), *cursor = d.cursor, MENU_ALT;
    if (k & KEY_OK) return pc_sfx(SFX_SELECT), pc_cry(offers[d.cursor].species), *cursor = d.cursor;
    int c = d.cursor + ((k & KEY_RIGHT) ? 1 : 0) - ((k & KEY_LEFT) ? 1 : 0);
    c = (c + n) % n;
    if (c != d.cursor) pc_sfx(SFX_CURSOR), d.cursor = c, t = 0, header_frame2 = false, gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_draft, &d);
  }
}

/* ------------------------------------------------------------------------- avant le combat (duo) */

typedef struct {
  const Team *mine;
  const Trainer *foe;
  uint8_t order[4];
  int n, need, cursor;
} Preview;

static int picked(const Preview *p, int i) {
  for (int k = 0; k < p->n; k++)
    if (p->order[k] == i) return k + 1;
  return 0;
}

#define VS_RED RGB565(136, 36, 44)
#define VS_BLUE RGB565(36, 64, 128)
#define VS_GOLD RGB565(248, 200, 64)

static void draw_preview(const void *ctx) {
  const Preview *p = ctx;
  char line[64], n[12];
  /* en haut, l'adversaire sur fond rouge ; en bas, vous sur fond bleu ; « VS » entre les deux */
  gfx_fill(0, 0, SCREEN_W, 60, VS_RED);
  gfx_fill(0, 60, SCREEN_W, 14, RGB565(24, 24, 40));
  gfx_fill(0, 74, SCREEN_W, SCREEN_H - 74, VS_BLUE);
  gfx_fill(0, 59, SCREEN_W, 1, VS_GOLD), gfx_fill(0, 74, SCREEN_W, 1, VS_GOLD);
  for (int y = 0; y < 60; y += 4) gfx_fill(0, y, SCREEN_W, 1, RGB565(120, 28, 36)); /* rayures */
  for (int y = 76; y < SCREEN_H; y += 4) gfx_fill(0, y, SCREEN_W, 1, RGB565(32, 56, 112));
  ui_ball(4, 3);
  gfx_text(&font_normal, 16, -1, L("AVANT LE COMBAT · DUO", "BEFORE THE BATTLE · DOUBLE"), INK_LIGHT, RGB565(64, 16, 24));
  int nx = gfx_text(&font_normal, 6, 12, p->foe->name, VS_GOLD, RGB565(64, 16, 24));
  if (p->foe->team.count > 4) gfx_text(&font_small, nx + 5, 15, L("en enverra 4", "will send 4"), INK_LIGHT, RGB565(64, 16, 24));
  for (int i = 0; i < p->foe->team.count; i++) {
    int x = 4 + i * 35;
    gfx_fill(x + 2, 31, 30, 24, RGB565(168, 64, 72));
    ui_frame(x + 2, 31, 30, 24, RGB565(200, 112, 112));
    ui_icon((uint16_t)p->foe->team.mon[i].species, x + 1, 25);
    if(p->foe->team.mon[i].tera_choice)ui_type_badge(x,46,tera_type(&p->foe->team.mon[i]));
  }
  int w = text_width(&font_normal, "VS");
  gfx_text(&font_normal, (SCREEN_W - w) / 2, 58, "VS", VS_GOLD, RGB565(152, 64, 32));
  strcat(strcat(strcpy(line, L("VOTRE ÉQUIPE : ", "YOUR TEAM: ")), num(n, (unsigned)p->n)), " / ");
  strcat(strcat(line, num(n, (unsigned)p->need)), L(" choisis", " chosen"));
  gfx_text(&font_small, 6, 74, line, INK_LIGHT, RGB565(16, 24, 64));
  /* vos Pokémon : deux colonnes ; le numéro d'ordre (1 et 2 en or : ils ouvrent le combat) */
  for (int i = 0; i < p->mine->count; i++) {
    const Pokemon *m = &p->mine->mon[i];
    int x = 3 + (i & 1) * 106, y = 87 + (i >> 1) * 21, k = picked(p, i);
    bool on = i == p->cursor;
    gfx_fill(x, y, 102, 20, k ? RGB565(232, 236, 248) : RGB565(168, 184, 216));
    ui_frame(x, y, 102, 20, on ? RGB565(232, 128, 48) : RGB565(24, 40, 96));
    if (on) ui_frame(x + 1, y + 1, 100, 18, RGB565(232, 128, 48));
    ui_icon((uint16_t)m->species, x - 1, y - 8);
    gfx_text(&font_small, x + 30, y - 2, species_name(m->species), INK_DARK, INK_DARK_SHADOW);
    if (m->item) gfx_text(&font_small, x + 30, y + 6, item_names[m->item], INK_BLUE, INK_DARK_SHADOW);
    if (k) {
      char d[2] = {(char)('0' + k), 0};
      uint16_t c = k <= 2 ? RGB565(216, 160, 24) : RGB565(120, 128, 152);
      gfx_fill(x + 88, y + 5, 11, 11, c), gfx_fill(x + 89, y + 4, 9, 13, c), gfx_fill(x + 87, y + 6, 13, 9, c);
      gfx_text(&font_small, x + 91, y + 2, d, INK_LIGHT, RGB565(64, 48, 16));
    }
  }
  ui_footer(L("{OK} choisir / retirer   {BACK} annuler", "{OK} pick / remove   {BACK} undo"));
}

static int preview(const Team *mine, const Trainer *foe, uint8_t order[4], bool *quit,bool local) {
  Preview p = {mine, foe, {0}, 0, mine->count < 4 ? mine->count : 4, 0};
  if (mine->count <= 4) /* tout le monde combat : l'ordre de l'équipe, modifiable */
    for (int i = 0; i < mine->count; i++) p.order[p.n++] = (uint8_t)i;
  for (;;) {
    gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_preview, &p);
    if (p.n == p.need) {
      if (menu_confirm(L("Combattre avec ces\nPOKéMON ? (1 et 2 en tête)", "Battle with these\nPOKéMON? (1 and 2 lead)"), quit)) break;
      if (*quit) return 0;
      gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_preview, &p);
    }
    for (;;) {
      uint16_t k = input_wait_frame();
      if (k & KEY_HOME) return *quit = true, 0;
      if(k&KEY_HELP){
        guide_show((Guide){.p=&mine->mon[p.cursor],.path=guide_path},quit);
        if(*quit)return 0;
        gfx_render(0,0,SCREEN_W,SCREEN_H,draw_preview,&p);continue;
      }
      int c = p.cursor;
      if (k & KEY_LEFT) c ^= 1;
      if (k & KEY_RIGHT) c ^= 1;
      if (k & KEY_UP) c -= 2;
      if (k & KEY_DOWN) c += 2;
      if (c >= mine->count) c = mine->count - 1;
      if (c < 0) c = 0;
      if (c != p.cursor) {
        pc_sfx(SFX_CURSOR);
        p.cursor = c;
        gfx_render(0, 74, SCREEN_W, SCREEN_H - 74, draw_preview, &p);
        continue;
      }
      if ((k & KEY_BACK) && !p.n && local) return 0;
      if ((k & KEY_BACK) && p.n) {
        pc_sfx(SFX_BACK);
        p.n--;
        break;
      }
      if (k & KEY_OK) {
        pc_sfx(SFX_SELECT);
        int at = picked(&p, p.cursor);
        if (at) { /* retiré : les suivants remontent */
          for (int j = at; j < p.n; j++) p.order[j - 1] = p.order[j];
          p.n--;
        } else if (p.n < p.need) {
          p.order[p.n++] = (uint8_t)p.cursor;
        }
        break;
      }
    }
  }
  for (int k = 0; k < p.n; k++) order[k] = p.order[k];
  return p.n;
}

/* ------------------------------------------------------------------------- équipe, attaques, objets */

static bool team_stats;
static void team_detail(const void *ctx, int i, int x, int y, int w, int h) {
  const Pokemon *p = &((const Team *)ctx)->mon[i];
  (void)h;
  ui_cut(x - 1, y - 1, w + 2, 45, 3, ui_pale(ui_type_color(species_info[p->species].type1)));
  ui_portrait(p->species, p->shiny, false, false, x + w / 2, y + 21);
  if(team_stats){

    ui_panel(x,y+33,w,13,UI_PAPER,UI_LINE);
    line(x+3,y+34,w-6,path_note(p,guide_path),INK_BLUE);
    for(int k=0;k<6;k++){
      int st=stat_order[k],top=y+46+11*k,val=pokemon_stat(p,st);
      small(x,top,stat_labels[lang][st],INK_DARK);
      ui_meter(x+26,top+3,w-50,val>300?300:val,300);
      small_num(x+w,top,val,INK_BLUE);
    }
    return;
  }
  ui_types(x, y + 45, p->species);
  ui_fit(&font_small, x, y + 53, w, ability_names[pokemon_ability(p)], INK_BLUE, INK_DARK_SHADOW);
  ui_fit(&font_small, x, y + 63, w, p->item ? item_names[p->item] : L("Sans objet", "No item"), INK_GREEN, INK_DARK_SHADOW);
  for (int k = 0; k < MOVES_MAX; k++) {
    uint16_t mv = pokemon_move(p, (uint8_t)k);
    int top = y + 77 + k * 10;
    ui_type_dot(x, top, move_info[mv].type);
    ui_fit(&font_small, x + 7, top - 3, w - 7, move_name(mv), INK_DARK, INK_DARK_SHADOW);
  }
}

static void team_row(const void *ctx, int i, int x, int y, int w) {
  const Pokemon *p = &((const Team *)ctx)->mon[i];
  int nx = ui_fit(&font_normal, x, y + 2, w - (p->shiny ? 8 : 0) - (p->gmax?10:0), species_name(p->species), INK_DARK, INK_DARK_SHADOW);
  if (p->shiny) ui_shiny_star(nx, y + 6);
  if(p->gmax)small(x+w-9,y+3,"G",INK_RED);
}

int screen_team(const char *title, const Team *team, bool *quit) {
  uint16_t icons[TEAM_MAX];
  for (int i = 0; i < team->count; i++) icons[i] = team->mon[i].species;
  Menu m = {.title = title, .n = team->count, .icons = icons, .detail = team_detail, .row = team_row, .ctx = team,
            .hue = 1, .list_w = 110,.alt=true};
  team_stats=false;
  while(!*quit){
    m.help=team_stats?L("↑↓ équipe   {ALT} attaques   {OK} choisir","↑↓ team   {ALT} moves   {OK} choose"):
                     L("↑↓ équipe   {ALT} stats   {OK} choisir","↑↓ team   {ALT} stats   {OK} choose");
    int c=menu_run(&m,quit);
    if(c!=MENU_ALT){team_stats=false;return c;}
    team_stats=!team_stats;
  }
  return -1;
}

typedef struct {
  const uint16_t *moves;
} MoveList;

static void move_detail(const void *ctx, int i, int x, int y, int w, int h) {
  uint16_t mv = ((const MoveList *)ctx)->moves[i];
  const MoveInfo *m = &move_info[mv];
  char desc[MOVETEXT_BYTES], buf[8];
  (void)h;
  if (!mv) return;
  int bw = ui_type_badge(x, y, (uint8_t)m->type);
  int cat = move_is_status(m) ? 2 : m->special ? 1 : 0;
  gfx_image(&category_icon[cat], x + bw + 3 + category_icon[cat].x, y - 3 + category_icon[cat].y);
  const char *const cat_name[3] = {L("Physique", "Physical"), L("Spéciale", "Special"), L("Statut", "Status")};
  small(x, y + 14, cat_name[cat], INK_DARK);
  int tx = small(x, y + 26, L("Puissance ", "Power "), INK_DARK);
  small(tx, y + 26, m->power > 1 ? num(buf, m->power) : m->power ? "?" : "-", INK_DARK);
  tx = small(x, y + 36, L("Précision ", "Accuracy "), INK_DARK);
  small(tx, y + 36, m->accuracy ? num(buf, m->accuracy) : "-", INK_DARK);
  tx = small(x, y + 46, "PP ", INK_DARK);
  small(tx, y + 46, num(buf, m->pp), INK_DARK);
  if (move_priority(m)) small(x + 34, y + 46, move_priority(m) > 0 ? L("Prio +", "Prio +") : L("Prio -", "Prio -"), INK_RED);
  move_description(mv, desc);
  ui_wrap(&font_small, x, y + 56, w, desc, INK_BLUE, INK_DARK_SHADOW);
}

static void move_row(const void *ctx, int i, int x, int y, int w) {
  uint16_t mv = ((const MoveList *)ctx)->moves[i];
  (void)w;
  if (mv) ui_type_dot(x, y + 5, (uint8_t)move_info[mv].type);
  ui_fit(&font_normal, x + 7, y, w - 7, mv ? move_name(mv) : "-", INK_DARK, INK_DARK_SHADOW);
}

int screen_moves(const char *title, const uint16_t *moves, int n, bool *quit) {
  MoveList l = {moves};
  Menu m = {.title = title, .n = n, .detail = move_detail, .row = move_row, .ctx = &l, .hue = 3, .list_w = 119};
  return menu_run(&m, quit);
}

typedef struct {
  const uint16_t *items;
} ItemList;

static void item_detail(const void *ctx, int i, int x, int y, int w, int h) {
  (void)h;
  int id=((const ItemList *)ctx)->items[i];
  const ZSpec *z=z_spec(id);
  if(z){
    ui_fit(&font_small,x,y,w,id==ITEM_TAPUNIUM_Z?L("Les quatre Toko","All Tapu"):species_name(z->species),INK_BLUE,INK_DARK_SHADOW);
    ui_fit(&font_small,x,y+16,w,move_name(z->move),UI_NAVY,INK_DARK_SHADOW);
    ui_wrap(&font_small,x,y+34,w,L(z->fr,z->en),INK_GREEN,INK_DARK_SHADOW);
  }else ui_wrap(&font_small, x, y, w, item_description(id), INK_DARK, INK_DARK_SHADOW);
}

static void item_row(const void *ctx, int i, int x, int y, int w) {
  int id=((const ItemList *)ctx)->items[i];
  gfx_stamp(id==ITEM_TM_TERA_BLAST?&menu_art[ART_MOVES]:&held_art[id],NULL,NULL,x+7,y+8,-1);
  ui_fit(&font_normal,x+16,y,w-16,item_names[id],INK_DARK,INK_DARK_SHADOW);
}

int screen_items(const char *title, const uint16_t *items, int n, bool *quit) {
  ItemList l = {items};
  Menu m = {.title = title, .n = n, .detail = item_detail, .row = item_row, .ctx = &l, .hue = 2, .list_w = 116};
  return menu_run(&m, quit);
}

/* ------------------------------------------------------------------------- fiche en combat */

typedef struct {
  Battle *b;
  int viewer;
  int pos; /* la position montrée (0..3) */
} Summary;

static void draw_summary(const void *ctx) {
  const Summary *s = ctx;
  Battle *b = s->b;
  const Fighter *f = battle_active(b, s->pos);
  const Volatile *v = battle_vol(b, s->pos);
  bool foe = POS_SIDE(s->pos) != s->viewer;
  bool masked=foe && v->disguise;
  const Fighter *shown=masked?&b->side[POS_SIDE(s->pos)].team[v->disguise-1]:f;
  uint16_t sp = shown->p.species;
  char buf[144];
  ui_background(foe ? 2 : 0);
  strcat(strcpy(buf, foe ? L("ADVERSAIRE : ", "FOE: ") : L("INFOS : ", "INFO: ")), species_name(sp));
  ui_title(buf);
  /* gauche : sprite, types, statut, talent */
  ui_panel(2, 18, 98, SCREEN_H - 20, UI_PAPER, UI_NAVY);
  ui_cut(6, 21, 90, 45, 3, ui_pale(ui_type_color(species_info[sp].type1)));
  ui_portrait(sp, shown->p.shiny, false, false, 51, 43);
  if(v->core) ui_pill(10,53,L("NOYAU","CORE"),UI_OCEAN);
  if(species_info[sp].is_mega) { ui_mega(9,24); ui_pill(10,53,L("MÉGA","MEGA"),UI_OCEAN); }
  int tx = 7;
  int t1=masked?species_info[sp].type1:v->type[0],t2=masked?species_info[sp].type2:v->type[1];
  ui_type_badge(tx,68,t1);
  if(t2!=t1)ui_type_badge(tx+ui_type_badge_width(t1)+2,68,t2);
  ui_fit(&font_small, tx, 77, 86, ability_names[shown->ability], INK_BLUE, INK_DARK_SHADOW);
  ui_wrap_lines(&font_small, tx, 87, 86, 10, 3, ability_descs[shown->ability], UI_MUTED, INK_DARK_SHADOW);
  ui_cut(6, 144, 90, 11, 2, UI_OCEAN);
  ui_center(&font_small, 7, 142, 88, L("{ALT} Terrain", "{ALT} Field"), INK_LIGHT, INK_LIGHT_SHADOW);
  ui_panel(102, 18, SCREEN_W - 104, SCREEN_H - 20, UI_PAPER, UI_NAVY);
  int x = 107, y = 23;
  ui_meter(x, y + 1, 53, f->hp, f->max_hp);
  if (!foe) {
    char hp[16];
    strcat(strcat(num(hp, f->hp), "/"), num(buf, f->max_hp));
    ui_fit(&font_small, x + 56, y - 3, 43, hp, INK_DARK, INK_DARK_SHADOW);
  } else {
    strcat(num(buf, (unsigned)(f->hp * 100 / f->max_hp)), " %");
    small(x + 65, y, buf, INK_DARK);
  }
  ui_status_badge(181, 33, f->status);
  static const char *const labels[2][7] = {{"ATQ", "DÉF", "VIT", "A.SP", "D.SP", "PRÉC", "ESQ"},
                                          {"ATK", "DEF", "SPE", "SPA", "SPD", "ACC", "EVA"}};
  const char *const *label = labels[lang];
  for (int k = 0; k < 7; k++) {
    int ly = y + 10 + k * 9;
    small(x, ly, label[k], INK_DARK);
    if (k < 5 && !foe) small_num(x + 50, ly, f->stat[k + 1], INK_DARK);
    int st = v->stage[k];
    if (st) {
      buf[0] = st > 0 ? '+' : '-';
      num(buf + 1, (unsigned)(st > 0 ? st : -st));
      small(x + 56, ly, buf, st > 0 ? INK_RED : INK_BLUE);
    }
  }
  int iy = y + 76;
  if (!foe) {
    int ix = small(x, iy, L("Objet ", "Item "), INK_DARK);
    ui_fit(&font_small, ix, iy - 3, SCREEN_W - 7 - ix, f->p.item ? item_names[f->p.item] : L("aucun", "none"), INK_BLUE, INK_DARK_SHADOW);
    for (int k = 0; k < MOVES_MAX; k++) {
      uint16_t mv = pokemon_move(&f->p, (uint8_t)k);
      if (!mv) continue;
      int my = iy + 11 + k * 10;
      ui_fit(&font_small, x, my - 3, 72, move_name(mv), INK_DARK, INK_DARK_SHADOW);
      char pp[12];
      strcat(strcat(num(pp, f->pp[k]), "/"), num(buf, v->transformed ? 5 : move_info[mv].pp));
      small(SCREEN_W - 8 - text_width(&font_small, pp), my, pp, f->pp[k] ? INK_DARK : INK_RED);
    }
  } else {
    small(x, iy, L("Gauche / Droite :", "Left / Right:"), RGB565(120, 120, 120));
    small(x, iy + 10, L("un autre POKéMON", "another POKéMON"), RGB565(120, 120, 120));
  }
  const Side *sd = &b->side[POS_SIDE(s->pos)];
  buf[0] = 0;
  if (sd->stealth_rock) strcat(buf, L("Pierres ", "Rocks "));
  if (sd->spikes) strcat(buf, L("Picots ", "Spikes "));
  if (sd->toxic_spikes) strcat(buf, L("Pics Toxik ", "T.Spikes "));
  if (sd->tailwind) strcat(buf, L("Vent ", "Tailwind "));
  if (b->trick_room) strcat(buf, L("Distorsion ", "Trick Room "));
  const char *const terrain[5] = {"", L("Ch. Électrik", "Electric T."), L("Ch. Herbu", "Grassy T."),
                                 L("Ch. Brumeux", "Misty T."), L("Ch. Psychique", "Psychic T.")};
  strcat(buf, terrain[b->terrain]);
  if (buf[0]) ui_wrap_lines(&font_small, 7, 123, 86, 10, 2, buf, INK_RED, INK_DARK_SHADOW);
}

void screen_summary(Battle *b, int pos, bool *quit) {
  Summary s = {b, POS_SIDE(pos), pos};
  gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_summary, &s);
  for (;;) {
    uint16_t k = input_wait_frame();
    if (k & KEY_HOME) return (void)(*quit = true);
    if (k & (KEY_OK | KEY_BACK)) return;
    if(k&KEY_HELP){
      guide_combat(b,quit);if(*quit)return;
      gfx_render(0,0,SCREEN_W,SCREEN_H,draw_summary,&s);continue;
    }
    if (k & KEY_ALT) {
      const Side *sd = &b->side[POS_SIDE(s.pos)];
      const char *weathers[] = {"-",L("Pluie","Rain"),L("Soleil","Sun"),L("Sable","Sand"),L("Neige","Snow")};
      const char *grounds[] = {"-",L("Électrik","Electric"),L("Herbu","Grassy"),L("Brumeux","Misty"),L("Psychique","Psychic")};
      const char *labels[] = {weathers[b->weather], grounds[b->terrain], L("Distorsion","Trick Room"),
                             L("Vent Arrière","Tailwind"),L("Protection","Reflect"),L("Mur Lumière","Light Screen"),L("Mer de feu","Sea of fire"),L("Marécage","Swamp"),L("Arc-en-ciel","Rainbow")};
      int turns[] = {b->weather ? b->weather_turns : 0,b->terrain ? b->terrain_turns : 0,b->trick_room,sd->tailwind,sd->reflect,sd->light_screen,sd->sea,sd->swamp,sd->rainbow};
      char lines[9][48], n[12];
      const char *rows[9];
      for (int j = 0; j < 9; j++) {
        rows[j] = strcpy(lines[j],labels[j]);
        strcat(lines[j],"   ");
        strcat(lines[j],turns[j] ? num(n, turns[j]) : j == 0 && b->weather ? "MAX" : "-");
      }
      menu_list(L("Terrain · tours restants","Field · turns left"),rows,9,1,quit);
      if (*quit) return;
      gfx_render(0,0,SCREEN_W,SCREEN_H,draw_summary,&s);
      continue;
    }
    if (!(k & (KEY_LEFT | KEY_RIGHT))) continue;
    /* les Pokémon sur le terrain, l'un après l'autre (0, 1, 2, 3 en duo) */
    int n = battle_positions(b), p = s.pos;
    do p = (p + ((k & KEY_RIGHT) ? 1 : n - 1)) % n;
    while (p != s.pos && !battle_alive(b, p));
    s.pos = p;
    gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_summary, &s);
  }
}

/* Les noms sont déjà en majuscules. Le tri français ignore les accents. */
static unsigned sort_letter(const char **s) {
  unsigned c=(uint8_t)*(*s)++;
  if(c==195 && **s) {
    c=(uint8_t)*(*s)++;
    if(c<=133) return 'A';
    if(c==135) return 'C';
    if(c<=139) return 'E';
    if(c<=143) return 'I';
    if(c<=150) return 'O';
    if(c<=156) return 'U';
  }
  return c;
}
static int compare_name(const char *a,const char *b) {
  while (*a && *b) {
    int diff=(int)sort_letter(&a)-(int)sort_letter(&b);
    if(diff) return diff;
  }
  return (int)*a-(int)*b;
}
static int compare_move(int a,int b,bool by_type) {
  if(by_type && move_info[a].type!=move_info[b].type)
    return compare_name(type_names[move_info[a].type],type_names[move_info[b].type]);
  return compare_name(move_name(a),move_name(b));
}
int screen_learn(uint16_t *ids,int n,bool *quit) {
  MoveList list={ids};
  bool by_type=false;
  Menu m={.n=n,.detail=move_detail,.row=move_row,.ctx=&list,.list_w=119,.hue=3,.alt=true};
  for(;;) {
    for(int i=1;i<n;i++) {
      int j=i;
      uint16_t move=ids[i];
      while(j>0 && compare_move(move,ids[j-1],by_type)<0) { ids[j]=ids[j-1]; j--; }
      ids[j]=move;
    }
    m.title=by_type?L("APPRENDRE · TYPE","LEARN · TYPE"):L("APPRENDRE · A-Z","LEARN · A-Z");
    m.help=by_type?L("{ALT} A-Z   {OK} apprendre   {BACK} retour","{ALT} A-Z   {OK} learn   {BACK} back"):
                   L("{ALT} type   {OK} apprendre   {BACK} retour","{ALT} type   {OK} learn   {BACK} back");
    int c=menu_run(&m,quit);
    if(c!=MENU_ALT) return c;
    uint16_t selected=ids[m.cursor];
    by_type=!by_type;
    int pos=0;
    for(int i=0;i<n;i++) pos+=compare_move(ids[i],selected,by_type)<0;
    m.cursor=pos;
  }
}


bool shop_match(const Pokemon *p,int id){
  if(id==ITEM_TM_TERA_BLAST){
    for(int k=0;k<4;k++)if(pokemon_move(p,k)==MOVE_TERA_BLAST)return false;
    return true;
  }
  if(id>=ITEM_NORMAL_TERA_SHARD && id<=ITEM_FAIRY_TERA_SHARD)
    return !tera_locked(p) && tera_type(p)!=item_info[id].type;
  if(id==ITEM_MAX_SOUP)return !p->gmax && !p->g_pause && giant_id(p->species);
  if(id>=ITEM_NORMALIUM_Z && id<=ITEM_GARDE_Z)return z_usable(p,id);
  if(item_info[id].effect==ITEM_EFFECT_MEGA_STONE)return mega_form(p->species,id)>=0;
  if(item_info[id].effect==ITEM_EFFECT_FORM_ITEM)return item_form(p->species,id)>=0;
  return true;
}
typedef struct { Pokemon edited; const Pokemon *original; uint32_t money,cost; int row,step,limit; } Training;
static void draw_training(const void *ctx) {
  const Training *t=ctx;
  const Pokemon *p=&t->edited;
  ui_background(1);
  ui_title(L("STATISTIQUES","STATS"));
  card_box(5,21,204,27,UI_PAPER);ui_icon_at(p->species,20,34);
  line(36,30,58,species_name(p->species),UI_NAVY);
  ui_meter(96,32,55,training_sum(p),t->limit);
  char b[12],label[48];
  strcpy(label,num(b,training_sum(p)));strcat(label," / ");strcat(label,num(b,t->limit));
  small(158,30,label,UI_NAVY);
  for(int j=0;j<6;j++){
    int y=52+12*j,stat=stat_order[j],pts=training_get(p,stat);
    ui_cut(5,y,204,12,2,j==t->row?UI_CREAM:UI_PAPER);
    small(11,y+2,stat_labels[lang][stat],UI_NAVY);small_num(58,y+2,pokemon_stat(t->original,stat),UI_MUTED);
    ui_meter(64,y+4,71,pts,TRAIN_CAP);
    small_num(159,y+2,pts,INK_BLUE);small_num(199,y+2,pokemon_stat(p,stat),INK_GREEN);
  }
  bool ok=t->cost<=t->money;
  ui_cut(5,128,204,15,2,ok?UI_OCEAN:INK_RED);
  gfx_text(&font_small,9,128,t->step==1?"x1":"x8",INK_LIGHT,INK_LIGHT_SHADOW);
  gfx_text(&font_small,32,128,L("Coût","Cost"),UI_AQUA,INK_LIGHT_SHADOW);
  gfx_number(&font_small,95,128,t->cost,INK_LIGHT,INK_LIGHT_SHADOW);
  gfx_text(&font_small,102,128,ok?L("Solde","Left"):L("Manque","Short"),UI_GOLD,INK_LIGHT_SHADOW);
  gfx_number(&font_small,204,128,ok?t->money-t->cost:t->cost-t->money,INK_LIGHT,INK_LIGHT_SHADOW);
  ui_footer(L("←→ régler   {ALT} pas   {OK} valider","←→ adjust   {ALT} step   {OK} apply"));
}
bool screen_training(Pokemon *p,uint32_t money,uint32_t *cost,int limit,bool *quit) {
  Training t={.original=p,.edited=*p,.money=money,.limit=limit,.step=1};
  while(!*quit) {
    t.cost=0;
    for(int i=0;i<6;i++) {
      int diff=(int)training_get(&t.edited,i)-(int)training_get(p,i);
      if(diff>0) t.cost+=diff*PR_STAT_COST;
    }
    gfx_render(0,0,SCREEN_W,SCREEN_H,draw_training,&t);
    uint16_t k;
    do k=input_wait_frame(); while(!k);
    if(k&KEY_HELP){menu_message(L("← → change les points. {ALT} règle le pas. Retirer ne rembourse rien.","← → adjust. {ALT} step. No refunds."),quit);if(*quit)return false;continue;}
    if(k&KEY_HOME) return *quit=true,false;
    if(k&KEY_BACK) return false;
    if(k&KEY_ALT) t.step=9-t.step;
    if(k&KEY_UP) t.row=(t.row+5)%6;
    if(k&KEY_DOWN) t.row=(t.row+1)%6;
    if(k&(KEY_LEFT|KEY_RIGHT)) {
      int stat=stat_order[t.row];
      for(int j=0;j<t.step;j++) {
        unsigned val=training_get(&t.edited,stat);
        if(k&KEY_LEFT) {
          if(val) t.edited.training-=training_unit(stat);
        } else if(stat==STAT_HP && p->species==SPECIES_SHEDINJA) {
          menu_message(L("Munja garde toujours 1 PV.","Shedinja always has 1 HP."),quit);
          break;
        } else if(val<TRAIN_CAP && training_sum(&t.edited)<(unsigned)t.limit) t.edited.training+=training_unit(stat);
      }
    }
    if(k&KEY_OK) {
      if(p->training==t.edited.training) return false;
      if(t.cost>money) {menu_message(L("Solde insuffisant.","Not enough money."),quit);continue;}
      *cost=t.cost; *p=t.edited;
      return true;
    }
  }
  return false;
}

int screen_preview(const Team *mine,const Trainer *foe,uint8_t order[4],bool *quit){
  return preview(mine,foe,order,quit,false);
}
int screen_local_preview(const Team *mine,const Trainer *foe,uint8_t order[4],bool *quit){
  return preview(mine,foe,order,quit,true);
}
