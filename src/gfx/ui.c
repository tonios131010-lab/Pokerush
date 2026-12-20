#include "gfx/ui.h"
#include "core/dex.h"
#include <string.h>
#include "assets.h"
#include "game/pokemon.h"
#include "game/battle.h"
#include "gfx/display.h"
#include "gfx/widgets.h"

/* Disposition : celle de la GBA (240×160), les éléments de droite rapprochés de 26 px. */
#define FOE_DX -26 /* plateforme adverse */
#define PLAYER_DX -4
#define FOE_X 117 /* cadre de 64×64 du Pokémon adverse */
#define FOE_Y 10 /* (4 px plus bas que la GBA : place pour le compteur de combats) */
#define FOE_DY 4
#define PLAYER_X 26

#define BOX_W 100
#define BOX_H 51
#define FOE_BOX_X 3
#define FOE_BOX_Y 4
#define PLAYER_BOX_X (SCREEN_W - BOX_W - 3)
#define PLAYER_BOX_Y (SCENE_H - BOX_H - 3)
#define MINI_W 107
#define MINI_H 25

static const char *const menu_items[2][4] = {{"ATTAQUE", "POKéMON", "INFOS", "FUITE"}, {"FIGHT", "POKéMON", "INFO", "RUN"}};

static void draw_hp(const BattleView *v, int p) {
  const BattleSide *s = &v->mon[p];
  int x = p ? FOE_BOX_X : PLAYER_BOX_X, y = p ? FOE_BOX_Y : PLAYER_BOX_Y;
  const Image *frame = &img_hpbox_foe;
  gfx_image_rows(frame, 0, 10, x, y);
  for (int j = 0; j < BOX_H - frame->h; j++)
    gfx_image_rows(frame, 10, 1, x, y + 10 + j);
  gfx_image_rows(frame, 10, frame->h - 10, x, y + BOX_H - frame->h + 10);
  bool mega = species_info[s->species].is_mega;
  int nx = ui_fit(&font_normal, x + 6, y + 1, BOX_W - 14 - (mega || s->shiny ? 9 : 0), s->name, UI_NAVY, INK_DARK_SHADOW);
  if (mega) ui_mega(nx + 1, y + 4);
  else if (s->shiny) ui_shiny_star(nx + 1, y + 5);
  if(s->tera==TYPE_MYSTERY+1)ui_pill(x+6,y+16,"STEL.",UI_NAVY);
  else if (s->tera) ui_type_badge(x+6,y+16,s->tera-1);
  else ui_types(x + 6, y + 16, s->species);
  if (s->status) ui_status_badge(x + 6, y + 36, s->status);
  gfx_text(&font_small, x + 6, y + 23, L("PV", "HP"), UI_NAVY, INK_DARK_SHADOW);
  ui_meter(x + 20, y + 29, BOX_W - 35, s->hp, s->max_hp);
  if (p && v->tag[p]!=255 && v->moves_menu) {
    ui_eff_pill(x+85-ui_eff_pill(-100,-100,v->tag[p]), y+36, v->tag[p]);
  } else if (p && !v->local) {
    for (int i = 0; i < v->foe_count; i++)
      gfx_image(&ball_icon[i < v->foe_alive ? 0 : 2], x + 78 - (v->foe_count - 1 - i) * 10, y + 36);
  } else {
    int r = gfx_number(&font_normal, x + BOX_W - 16, y + 33, s->max_hp, UI_NAVY, INK_DARK_SHADOW);
    gfx_text(&font_normal, r - 6, y + 33, "/", UI_NAVY, INK_DARK_SHADOW);
    gfx_number(&font_normal, r - 8, y + 33, s->hp, UI_NAVY, INK_DARK_SHADOW);
    if (v->local && !s->status) gfx_text(&font_small, x + 6, y + 33, (p ^ v->reverse) ? L("J2","P2") : L("J1","P1"), INK_BLUE, INK_DARK_SHADOW);
  }
}

static void draw_trainer(const BattleView *v) {
  const Image *im = &trainer_pic[v->trainer];
  gfx_image(im, FOE_X + im->x, FOE_Y + im->y);
}

/* Le coin haut gauche du cadre de 64×64 du sprite de la position p. */
static void spot(const BattleView *v, int p, const Image *im, int *x, int *y) {
  if (v->doubles) {
    static const int cx[4] = {26, 135, 77, 187};
    *x = cx[p] - 32;
    *y = (p & 1 ? 56 : SCENE_H) - (im->h / 2) * 2 / 3 - 32;
    return;
  }
  *x = p ? FOE_X + 5 : PLAYER_X;
  *y = p ? FOE_Y - 3 : SCENE_H - im->y - im->h;
  /* Face à taille native. Poser les pieds juste au-dessus du cadre des PV. */
  if(p && !dex.large_foes && !v->mon[p].dynamax)
    *y = 57 - (im->h/2)*2/3 - 32;
}

static void center(const BattleView *v, int p, int *x, int *y) {
  const BattleSide *b = &v->mon[p];
  const Image *im = p & 1 ? &pokemon_front[b->species] : &pokemon_back[b->species];
  spot(v, p, im, x, y);
  *x += 32, *y += v->doubles ? 32 : p & 1 ? (b->dynamax || dex.large_foes ? 34 : 32) : im->y + im->h / 2;
}

static void mini_box_at(int p, int *x, int *y) {
  *x = p & 1 ? 2 : SCREEN_W - MINI_W - 2;
  *y = (p & 1 ? 2 : 58) + (p >> 1) * 27;
}

static void draw_mini_box(const BattleView *v, int p) {
  const BattleSide *s = &v->mon[p];
  const SpeciesInfo *sp = &species_info[s->species];
  int x, y;
  mini_box_at(p, &x, &y);
  bool focus = p == v->choosing, target = p == v->aim;
  uint16_t color = target ? INK_RED : focus ? UI_ORANGE : (p & 1) ? RGB565(80, 72, 72) : RGB565(56, 80, 80);
  ui_panel(x, y, MINI_W, MINI_H, focus || target ? UI_CREAM : RGB565(255, 255, 224), color);
  gfx_fill(x + 1, y + 3, 2, MINI_H - 6, color);
  int tx = x + MINI_W - 2;
  if (!s->tera && sp->type2 != sp->type1) {
    tx -= ui_type_mini(-100, -100, sp->type2);
    ui_type_mini(tx--, y + 2, sp->type2);
  }
  int type=s->tera ? s->tera-1 : sp->type1;
  tx -= ui_type_mini(-100, -100, type);
  ui_type_mini(tx, y + 2, type);
  int nx = ui_fit(&font_small, x + 4, y - 1, tx - x - 5 - (sp->is_mega || s->shiny ? 10 : 0), s->name, UI_NAVY, INK_DARK_SHADOW);
  if (sp->is_mega) ui_mega(nx, y + 2);
  else if (s->shiny) ui_shiny_star(nx, y + 4);
  int right = x + MINI_W - 4;
  if (v->tag[p] != 255) {
    right -= ui_eff_pill(-100, -100, v->tag[p]);
    ui_eff_pill(right, y + 13, v->tag[p]);
  } else if (!(p & 1) || v->local) {
    right = gfx_number(&font_small, right, y + 10, s->hp, INK_DARK, INK_DARK_SHADOW);
  }
  if (s->status) {
    right -= ui_status_badge(-100, -100, s->status) + 2;
    ui_status_badge(right, y + 13, s->status);
  }
  ui_meter(x + 5, y + 16, right - x - 8, s->hp, s->max_hp);
}

static void draw_sparkle(int cx, int cy, int frame) {
  static const int8_t pos[6][2] = {{-24, -18}, {20, -22}, {26, 6}, {-20, 14}, {0, -28}, {4, 20}};
  for (int k = 0; k < 6; k++) {
    if ((frame + k) % 3 == 0) continue;
    int r = 1 + (frame + k) % 3;
    int x = cx + pos[k][0] * (12 - frame % 12) / 12, y = cy + pos[k][1] * (12 - frame % 12) / 12;
    if(k%2==0){gfx_stamp(&attack_art[SPR_YELLOW_STAR],NULL,NULL,x,y,-1);continue;}
    gfx_fill(x - r, y, 2 * r + 1, 1, RGB565(255, 255, 200));
    gfx_fill(x, y - r, 1, 2 * r + 1, RGB565(255, 255, 200));
  }
}

/* Anneaux colorés de la Méga-Évolution, autour de (cx, cy). */
static void draw_rings(int cx, int cy, int r0) {
  static const uint16_t rainbow[6] = {RGB565(248, 80, 80),  RGB565(248, 176, 48), RGB565(248, 240, 80),
                                      RGB565(96, 224, 96),   RGB565(80, 160, 248), RGB565(200, 112, 248)};
  for (int k = 0; k < 3; k++) {
    int r = (r0 + k * 12) % 40 + 4;
    uint16_t c = rainbow[(r0 / 3 + k) % 6];
    for (int x = 0, y = r, d = 3 - 2 * r; x <= y; x++) { /* cercle de Bresenham */
      static const int8_t sx[8] = {1, -1, 1, -1, 1, -1, 1, -1}, sy[8] = {1, 1, -1, -1, 1, 1, -1, -1};
      for (int q = 0; q < 8; q++) {
        int px = q < 4 ? x : y, py = q < 4 ? y : x;
        gfx_fill(cx + sx[q] * px, cy + sy[q] * py, 1, 1, c);
      }
      if (d < 0) d += 4 * x + 6;
      else d += 4 * (x - y) + 10, y--;
    }
  }
}

/* Effet d'une attaque : boule de la couleur du type qui file vers la cible, impact, étincelles. */
#include "gfx/attacks.inc"
static void draw_fx(const BattleView *v) {
  int t = v->fx_t, fx, fy, tx, ty;
  center(v, v->fx_side, &fx, &fy);
  center(v, v->fx_to, &tx, &ty);
  if(v->fx_kind==FLAME || v->fx_kind==JET || v->fx_kind==FROST){
    const BattleSide *user=&v->mon[v->fx_side];
    bool enemy=v->fx_side&1;
    const Image *im=enemy?&pokemon_front[user->species]:&pokemon_back[user->species];
    if(!v->doubles && (!enemy || dex.large_foes || user->dynamax)){
      fx+=im->x+im->w/2-32;
      if(enemy)fy+=im->y+im->h/2-34;
    }
    fy-=im->h/((v->doubles || (enemy && !dex.large_foes))?9:6);
    if(!enemy && !v->doubles && user->species==SPECIES_CHARIZARD){fx+=5;fy+=2;}
    if(!enemy && !v->doubles && user->species==SPECIES_BLASTOISE){fx+=2;fy+=6;}
    fx+=v->dx[v->fx_side];fy+=v->dy[v->fx_side];
  }
  if(t==0||t>=16)return;
  if(v->fx_kind<=SHIELD)attack_draw(v->fx_kind,t,fx,fy,tx,ty);
  else varied(v,fx,fy,tx,ty);
}
static void draw_attacks(const BattleView *v){
  if(!v->fx_area){draw_fx(v);return;}
  BattleView copy=*v;
  for(int p=0;p<VIEW_POS;p++){
    if(!v->mon[p].hp || p==v->fx_side)continue;
    if((p&1)==(v->fx_side&1)&&move_info[v->fx_move].spread!=2)continue;
    copy.fx_to=p;
    draw_fx(&copy);
  }
}

/* Fenêtre de détail de l'attaque sous le curseur. */
static void draw_moves(const BattleView *v) {
  const MoveSlot *m = &v->moves[v->cursor];
  int y = DIALOG_Y;
  gfx_fill(0, y, SCREEN_W, DIALOG_H, UI_NAVY);
  if (m->name) {
    int w = m->type==TYPE_MYSTERY && m->charge==POWER_TERA ? ui_pill(2,y+1,"STEL.",UI_NAVY) : ui_type_badge(2, y + 1, m->type);
    gfx_stamp(&category_icon[m->category], NULL, NULL, w + 10, y + 6, -1);
    gfx_text(&font_small, 57, y - 2, "PP", UI_AQUA, INK_LIGHT_SHADOW);
    gfx_number(&font_small, 81, y - 2, m->pp, m->pp * 4 <= m->max_pp ? UI_GOLD : INK_LIGHT, INK_LIGHT_SHADOW);
    gfx_text(&font_small, 81, y - 2, "/", UI_LINE, INK_LIGHT_SHADOW);
    gfx_number(&font_small, 96, y - 2, m->max_pp, INK_LIGHT, INK_LIGHT_SHADOW);
    if (m->category != CATEGORY_STATUS) {
      gfx_text(&font_small, 101, y - 2, L("PUI", "POW"), UI_AQUA, INK_LIGHT_SHADOW);
      if (m->power > 1) gfx_number(&font_small, 136, y - 2, m->power, INK_LIGHT, INK_LIGHT_SHADOW);
      else gfx_text(&font_small, 127, y - 2, "?", INK_LIGHT, INK_LIGHT_SHADOW);
    }
    gfx_text(&font_small, 140, y - 2, L("PRÉ", "ACC"), UI_AQUA, INK_LIGHT_SHADOW);
    if (m->accuracy) gfx_number(&font_small, 174, y - 2, m->accuracy, INK_LIGHT, INK_LIGHT_SHADOW);
    else gfx_text(&font_small, 167, y - 2, "-", INK_LIGHT, INK_LIGHT_SHADOW);

    gfx_fill(0, y + 12, SCREEN_W, 10, UI_OCEAN);
    if (m->desc) {
      int width=v->mega_ready?152:207;
      int room=90, x=3;
      if(m->eff!=255)room-=ui_eff_pill(-100,-100,m->eff)+1;
      if(m->eff2!=255)room-=ui_eff_pill(-100,-100,m->eff2)+1;
      int name_width=text_width(&font_small,m->name);
      /* Show an abbreviated move's full name when both texts fit. */
      if(name_width>room && name_width+8+text_width(&font_small,m->desc)<=width){
        x=gfx_text(&font_small,x,y+9,m->name,UI_AQUA,INK_LIGHT_SHADOW)+8;
      }
      ui_fit(&font_small,x,y+9,width+3-x,m->desc,INK_LIGHT,INK_LIGHT_SHADOW);
    }
    if (v->mega_ready) {
      ui_cut(156, y + 12, 57, 10, 1, v->mega_on ? UI_GOLD : UI_TINT);
      ui_center(&font_small, 157, y + 9, 55, v->power_label,
                UI_NAVY, INK_DARK_SHADOW);
    }
  }
  for (int i = 0; i < 4; i++) {
    int x = 1 + (i & 1) * 107, top = y + 22 + (i >> 1) * 13;
    bool on = i == v->cursor;
    int power=v->moves[i].charge;
    uint16_t tone=ui_type_color(v->moves[i].type);
    uint16_t base=power==POWER_MAX?0x5112:power==POWER_Z?0xff27:power?ui_pale(tone):UI_PAPER;
    gfx_fill(x,top,106,13,power?base:on?UI_CREAM:UI_PAPER);
    if(power){
      gfx_fill(x,top+12,106,1,power==POWER_MAX?0x981f:power==POWER_Z?0xe460:tone);
      if(on) {
        uint16_t edge=power==POWER_MAX?0xfdff:UI_NAVY;
        gfx_fill(x,top,106,1,edge);gfx_fill(x,top+12,106,1,edge);
        gfx_fill(x,top,1,13,edge);gfx_fill(x+105,top,1,13,edge);
      }
    }
    if (on) ui_pointer(x + 2, top + 6, power==POWER_MAX?INK_LIGHT:UI_NAVY);
    const MoveSlot *slot = &v->moves[i];
    if (slot->name) ui_type_dot(x + 8, top + 3, slot->type);
    int right=x+105;
    uint8_t mult[2]={slot->eff,slot->eff2};
    for (int j=1;j>=0;j--) if (mult[j]!=255) {
      right-=ui_eff_pill(-100,-100,mult[j])+1;
      ui_eff_pill(right,top+2,mult[j]);
    }
    const char *name=slot->name ? slot->name : "-";
    const Font *font=text_width(&font_normal,name)>right-x-15 ? &font_small : &font_normal;
    ui_fit(font,x+15,top-1,right-x-15,name,power==POWER_MAX?INK_LIGHT:slot->pp?UI_NAVY:UI_MUTED,power==POWER_MAX?0x280b:power?base:INK_DARK_SHADOW);
  }
}

static void draw_dialog_box(const BattleView *v) {
  if (v->moves_menu) return draw_moves(v);
  int w = v->menu ? 88 : SCREEN_W;
  uint16_t ink, shadow;
  gfx_fill(0, DIALOG_Y, SCREEN_W, DIALOG_H, UI_NAVY);
  ui_dialog(0, DIALOG_Y, w, DIALOG_H, &ink, &shadow);
  if (!v->menu) {
    if (v->text) {
      const Font *font = text_width(&font_normal, v->text) <= SCREEN_W - 16 ? &font_normal : &font_small;
      gfx_text_n(font, 8, DIALOG_Y + 7, v->text, v->shown, ink, shadow);
    }
    return;
  }
  int p = v->choosing >= 0 ? v->choosing : 0;
  const char *label = v->local ? (v->reverse ? L("JOUEUR 2", "PLAYER 2") : L("JOUEUR 1", "PLAYER 1")) : (dex.fast?"VAR  x2":"VAR  x1");
  gfx_text(&font_normal, 8, DIALOG_Y + 7, label, ink, shadow);
  if(!v->local)gfx_text(&font_small,58,DIALOG_Y+8,dex.fast?">>":">",ink,shadow);
  int end = gfx_text(&font_normal, 8, DIALOG_Y + 23, v->mon[p].name, ink, shadow);
  (void)end;
  gfx_nine(&nine_menubox, w, DIALOG_Y, SCREEN_W - w, DIALOG_H);
  for (int i = 0; i < 4; i++) {
    int x = w + 5 + (i & 1) * 58, top = DIALOG_Y + 5 + (i >> 1) * 19;
    if (i == v->cursor) {
      gfx_fill(x, top, 58, 19, UI_CREAM);
      ui_pointer(x + 2, top + 9, UI_NAVY);
    }
    const char *name = i == MENU_RUN && v->local ? L("FORFAIT", "FORFEIT") : menu_items[lang][i];
    gfx_text(&font_normal, x + 9, top + 1, name, UI_NAVY, INK_DARK_SHADOW);
  }
}

#include "gfx/special.h"
static void draw_scene(const void *ctx) {
  const BattleView *v = ctx;
  if(v->special && v->special!=4){cinematic(v);return;}
  BattleView pov;
  if (v->reverse) {
    pov=*v;
    for (int i=0;i<VIEW_POS;i++) {
      pov.mon[i]=v->mon[i^1]; pov.tag[i]=v->tag[i^1];
      pov.dx[i]=-v->dx[i^1]; pov.dy[i]=-v->dy[i^1];
      pov.sparkle[i]=v->sparkle[i^1]; pov.hide[i]=v->hide[i^1];
      pov.ring[i]=v->ring[i^1]; pov.cut[i]=v->cut[i^1];
      pov.silhouette[i]=v->silhouette[i^1]; pov.frame2[i]=false;
    }
    if (pov.choosing>=0) pov.choosing^=1;
    if (pov.aim>=0) pov.aim^=1;
    pov.fx_side^=1; pov.fx_to^=1;
    v=&pov;
  }
  int shake=v->fx_kind==QUAKE ? ((v->fx_t&1)?3:-3) : 0;
  gfx_backdrop(&backdrops[v->backdrop], 0, FOE_DX+shake+(v->doubles?12:0), FOE_DY-(v->doubles?12:dex.large_foes?0:11), PLAYER_DX+shake);
  if (v->terrain) { /* Champs : le sol prend leur couleur */
    static const uint16_t tint[5] = {0, RGB565(248, 224, 64), RGB565(72, 200, 72), RGB565(248, 160, 216), RGB565(176, 96, 232)};
    gfx_tint(0, 40, SCREEN_W, SCENE_H - 40, tint[v->terrain], 1);
  }
  if(v->fx_kind)attack_background(v);
  if (v->show_trainer) draw_trainer(v);
  /* un Pokémon pas encore envoyé ou K.O. (0 PV) n'a ni sprite ni cadre de PV, comme sur GBA ; les plus
   * éloignés d'abord */
  static const uint8_t back_to_front[VIEW_POS] = {1, 3, 2, 0};
  bool projectile = v->fx_kind==FLAME || v->fx_kind==JET || v->fx_kind==FROST ||
                    v->fx_kind==SHADE || v->fx_kind==SEED || v->fx_kind==BEAM ||
                    v->fx_kind==AURA || v->fx_kind==DRAGON || v->fx_kind==BUBBLES ||
                    v->fx_kind==FIREBALL || v->fx_kind==SOUND ;
  bool healing = v->fx_kind==HEAL;
  bool layered = projectile || healing;
  /* Les jets doivent couvrir la cible et rester derrière le lanceur. */
  for (int k = 0; k < VIEW_POS + (int)layered; k++) {
    int s = k==VIEW_POS ? v->fx_side : back_to_front[k];
    if(layered && s==v->fx_side && k!=VIEW_POS)continue;
    if(k==VIEW_POS){
      if(healing)healing_layer(v,false);
      else draw_attacks(v);
    }
    if (!v->doubles && s >= 2) continue;
    const BattleSide *b = &v->mon[s];
    bool foe = s & 1;
    if ((!b->hp && !v->cut[s]) || v->hide[s] || (foe && v->show_trainer)) continue;
    const Image *im = foe ? &pokemon_front[b->species] : &pokemon_back[b->species];
    int x, y;
    int extra=-1;
    if(b->species==SPECIES_TERAPAGOS_NORMAL)extra=b->tera?68:66;
    else if(b->tera)switch(b->species){
      case SPECIES_OGERPON_TEAL:extra=70;break;
      case SPECIES_OGERPON_WELLSPRING:extra=72;break;
      case SPECIES_OGERPON_HEARTHFLAME:extra=74;break;
      case SPECIES_OGERPON_CORNERSTONE:extra=76;break;
    }
    if(extra>=0)im=&gmax_images[extra+!foe];
    if(b->dynamax && b->giant_id) im=&gmax_images[2*(b->giant_id-1)+!foe];
    spot(v, s, im, &x, &y);
    x += v->dx[s]+shake, y += v->dy[s];
    if (b->dynamax && !v->silhouette[s]) {
      void gfx_large(const Image*,const uint16_t*,int,int,int,bool);
      int cx=x+32, bottom=v->doubles?(foe?56:SCENE_H)+v->dy[s]:y+im->y+im->h;
      int h=im->h*(v->doubles?15:21)/10;
      if(b->giant_id && !v->doubles && !foe && h>81)h=81;
      if(b->giant_id && !v->doubles && foe && h>84)h=84;
      if(foe && h>bottom*3/2-5)bottom=(h+6)*2/3;
      int top=bottom-h*2/3;
      for(int i=-1;i<=1;i++){
        int dx=cx+i*11,dy=top+(i?3:0);
        ui_oval(dx,dy,8,3,0xb02c);
        ui_oval(dx+1,dy-1,5,2,0xfad5);
      }
      uint16_t pal[16];
      const uint16_t *src=&image_palettes[(im->pal+b->shiny)*16];
      for(int i=0;i<16;i++)pal[i]=(src[i]&0xf7de)/2+(src[i]&0xe79c)/4+(0xf818&0xe79c)/4;
      if(v->cut[s])gfx_clip_push(0,0,SCREEN_W,bottom);
      gfx_large(im,pal,cx*3/2,(bottom+v->cut[s])*3/2,h,false);
    } else if (v->doubles || (foe && !dex.large_foes)) {
      int cx = x + 32, cy = y + 32;
      int base = v->doubles ? (foe ? 56 : SCENE_H) + v->dy[s] : cy+(im->h/2)*2/3;
      if(foe && v->doubles) ui_oval(cx, base-1, 16, 2, RGB565(80, 120, 120));
      if (v->cut[s]) gfx_clip_push(0, 0, SCREEN_W, base);
      if (v->silhouette[s]) gfx_stamp(im, NULL, NULL, cx, cy + v->cut[s], INK_LIGHT);
      else if(extra>=0)gfx_stamp(im,NULL,&image_palettes[(im->pal+b->shiny)*16],cx,cy+v->cut[s],-1);
      else ui_portrait(b->species, b->shiny, !foe, foe && v->frame2[s], cx, cy + v->cut[s]);
    } else {
      if (v->cut[s]) gfx_clip_push(0, 0, SCREEN_W, y + im->y + im->h);
      if (v->silhouette[s]) gfx_image_flat(im, x + im->x, y + v->cut[s] + im->y, INK_LIGHT);
      else if (foe) gfx_image_frame2(im,extra<0 && v->frame2[s]?&pokemon_front2[b->species]:NULL,x+im->x,y+im->y+v->cut[s],&image_palettes[(im->pal+b->shiny)*16]);
      else if(extra>=0)gfx_image_pal(im,x+im->x,y+v->cut[s]+im->y,&image_palettes[(im->pal+b->shiny)*16]);
      else ui_pokemon(b->species, b->shiny, !foe, x, y + v->cut[s]);
    }
    if (v->cut[s]) gfx_clip_pop();
    bool charged = s==v->fx_side && ((v->fx_kind==SLASH && v->fx_t<12) ||
      (v->fx_kind==HEAL && v->fx_t<9) || (v->fx_kind==MIND && v->fx_t==5));
    bool darkened = s==v->fx_to && v->fx_kind==BOLT && v->fx_t==8;
    bool chilled = s==v->fx_to && v->fx_kind==FROST && v->fx_t>=6 && v->fx_t<=13;
    if(!b->dynamax && (charged||darkened||chilled)){
      int tint=darkened?0x1082:chilled?0x353f:v->fx_kind==SLASH?0xfca0:0xff68;
      if(v->doubles || (foe && !dex.large_foes))gfx_stamp(im,foe && v->frame2[s]?&pokemon_front2[b->species]:NULL,NULL,x+32,y+32,tint);
      else {
        uint16_t pal[16];
        const uint16_t *src=&image_palettes[(im->pal+b->shiny)*16];
        for(int i=0;i<16;i++)pal[i]=(src[i]&0xf7de)/2+(tint&0xf7de)/2;
        if(foe) gfx_image_frame2(im,extra<0 && v->frame2[s]?&pokemon_front2[b->species]:NULL,x+im->x,y+im->y,pal);
        else gfx_image_pal(im,x+im->x,y+im->y,pal);
      }
    }
    if (v->ring[s]) {
      int t=v->ring[s],cx=x+32,cy=y+32;
      if(t>=80){
        int f=t-80;
        if(b->status==STATUS_SLEEP){
          compact(SPR_Z+(f/4)%2,cx+10+f,cy-f*2);
        }else for(int j=0;j<3;j++){
          int u=(f+j*4)%12,xx=cx+(j-1)*15,yy=cy+10-u*2;
          switch(b->status){
            case STATUS_BURN:compact(SPR_EMBERS+u%4,xx,yy);break;
            case STATUS_FREEZE:compact(SPR_ICE_CRYSTALS_0,xx,cy+10-u);break;
            case STATUS_PARALYSIS:compact(SPR_ELECTRICITY+u%4,xx,yy);break;
            case STATUS_NONE:compact(SPR_GREEN_SPARKLE+u%4,xx,yy);break;
            default:compact(SPR_POISON_BUBBLE+u%3,xx,yy);
          }
        }
      }else if(t>=60){
        for(int j=0;j<8;j++){
          int r=6+(t-60)*3;
          compact(t<65 && b->dynamax?SPR_GRAY_SMOKE+t%3:SPR_TERA_SHATTER+j%3,cx+arcx(2*j,r),cy+arcy(2*j,r));
        }
      }else if(t==50)compact(SPR_MEGA_SYMBOL,cx,cy-17);
      else if(t>35)compact(SPR_MEGA_STONE,cx,cy);
      else {
        draw_rings(cx,cy,t);
        for(int j=0;j<6;j++){
          int r=40-((t+4*j)%18)*2;
          compact(SPR_MEGA_PARTICLES+j%3,cx+arcx(j*3+t/4,r),cy+arcy(j*3+t/4,r));
        }
      }
    }
    if (s == v->aim) { /* la cible visée : une flèche qui la désigne */
      int ax = x + 28, ay = v->doubles ? y + 28 - (int)im->h / 3 : y + im->y - 8;
      if (v->doubles && foe && ay < 10) {
        /* Décaler le repère hors du compteur de combat. */
        ax += s==3 ? -12 : 12;
        ay=12;
      }
      if (ay < 9) ay = 9;
      for (int j = 0; j < 5; j++) gfx_fill(ax + j, ay + j, 9 - 2 * j, 1, RGB565(216, 48, 32));
    }
  }
  if(healing)healing_layer(v,true);
  else if (v->fx_kind && !projectile) draw_attacks(v);
  for (int s = 0; s < VIEW_POS; s++)
    if (v->sparkle[s] && !((s & 1) && v->show_trainer)) {
      int cx, cy;
      center(v, s, &cx, &cy);
      draw_sparkle(cx, cy, v->sparkle[s]);
    }
  if (v->flash) gfx_tint(0, 0, SCREEN_W, SCENE_H, RGB565(255, 255, 255), v->flash);
  if (v->doubles) {
    for (int s = 0; s < VIEW_POS; s++)
      if (v->mon[s].hp && !((s & 1) && v->show_trainer)) draw_mini_box(v, s);
    if (!v->show_trainer) /* les Poké Balls de l'adversaire, sous le compteur */
      for (int i = 0; i < v->foe_count; i++) {
        const Image *b = &ball_icon[i < v->foe_alive ? 0 : 2];
        gfx_stamp(b, NULL, NULL, 112 + 7 * i, 5, -1);
      }
  } else {
    if (v->mon[1].hp && !v->show_trainer) draw_hp(v, 1);
    if (v->mon[0].hp) draw_hp(v, 0);
  }
  if (v->number) { /* numéro du combat, en haut à droite */
    char n[16], d[8], *p = d + sizeof d;
    strcpy(n, L("COMBAT ", "BATTLE "));
    unsigned x = v->number;
    *--p = 0;
    do *--p = (char)('0' + x % 10); while (x /= 10);
    strcat(n, p);
    int w = text_width(&font_small, n) + 7, x0 = SCREEN_W - w - 2;
    gfx_fill(x0 + 1, 0, w - 2, 9, RGB565(48, 56, 88));
    gfx_fill(x0, 0, w, 8, RGB565(48, 56, 88));
    gfx_text(&font_small, x0 + 4, -4, n, INK_LIGHT, RGB565(16, 16, 40));
  }
  draw_dialog_box(v);
  if(v->special)cinematic(v);
}

void ui_draw_battle(const BattleView *v) { gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_scene, v); }
void ui_draw_scene(const BattleView *v) { gfx_render(0, 0, SCREEN_W, SCENE_H, draw_scene, v); }

void ui_draw_hpbox(const BattleView *v, int pos) {
  pos ^= v->reverse;
  if (v->doubles) {
    int x, y;
    mini_box_at(pos, &x, &y);
    gfx_render(x, y, MINI_W, MINI_H, draw_scene, v);
  } else if (!(pos & 1)) {
    gfx_render(PLAYER_BOX_X, PLAYER_BOX_Y, BOX_W, BOX_H, draw_scene, v);
  } else {
    gfx_render(FOE_BOX_X, FOE_BOX_Y, BOX_W, BOX_H, draw_scene, v);
  }
}

void ui_draw_dialog(const BattleView *v) { gfx_render(0, DIALOG_Y, SCREEN_W, DIALOG_H, draw_scene, v); }
void ui_draw_text(const BattleView *v) { gfx_render(0, DIALOG_Y, SCREEN_W, DIALOG_H, draw_scene, v); }
