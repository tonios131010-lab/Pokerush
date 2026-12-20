#include "gfx/menu.h"
#include <stddef.h>
#include "gfx/widgets.h"
#include "platform/input.h"
#include "platform/pc.h"

const uint8_t game_icons[3]={ART_DEX,ART_TROPHY,ART_SETTINGS};

#define LIST_Y 18
#define FULL_H (SCREEN_H - LIST_Y - FOOTER_H - 2)
#define BELOW_H 37 /* fenêtre de détail sous la liste */

typedef struct {
  const Menu *m;
  int top;
} View;

static int row_height(const Menu *m) {
  if (m->art) return m->descs ? 20 : 39;
  if (m->icons) return 20;
  if (m->detail_below || m->descs) return m->n <= 3 ? 24 : m->n <= 5 ? 16 : 14;
  return m->n <= 5 ? 22 : m->n == 6 ? 20 : 17;
}
static int list_width(const Menu *m) {
  return m->detail && !m->detail_below ? (m->list_w ? m->list_w : 104) : SCREEN_W - 4;
}
static bool below(const Menu *m) { return m->detail_below || (m->descs && !m->detail); }
static int list_height(const Menu *m) {
  if (m->descs && !m->detail) { /* la liste se resserre sur ses lignes, l'explication dessous */
    int h = m->n * row_height(m) + 8;
    return h < FULL_H - BELOW_H - 2 ? h : FULL_H - BELOW_H - 2;
  }
  return below(m) ? FULL_H - BELOW_H - 2 : FULL_H;
}
static int visible(const Menu *m) { return (list_height(m) - 8) / row_height(m); }

static const char *hint(int id){
  static const char *const tips[ART_COUNT][2]={
    [ART_REORDER]={"Ordre et statistiques","Order and stats"},
    [ART_BAG]={"Gérer les objets tenus","Manage held items"},
    [ART_TRAIN]={"Stats, attaques, nature et talent","Stats, moves, nature and ability"},
    [ART_DEX]={"Pokémon vus et obtenus","Seen and caught Pokémon"},
    [ART_TROPHY]={"Suivre les objectifs","Track your goals"},
    [ART_SETTINGS]={"Combat, affichage et langue","Battle, display and language"},
    [ART_SHOP]={"Voir les prix et les effets","Check prices and effects"},
    [ART_GIVE]={"Équiper un Pokémon","Equip a Pokémon"},
    [ART_TAKE]={"Ranger un objet tenu","Return a held item"},
    [ART_DISCARD]={"Libérer une place dans le sac","Free a bag slot"}
  };
  return tips[id][lang]?tips[id][lang]:L("Pouvoir de la partie","Run power");
}

static void draw(const void *ctx) {
  const View *v = ctx;
  const Menu *m = v->m;
  int lw = list_width(m), rh = row_height(m), lh = list_height(m);
  bool scroll = m->n > visible(m);
  const Font *list_font = &font_normal;
  if (!m->row && m->items) {
    int available = lw - (scroll ? 12 : 6) - (m->icons || m->art ? 32 : 11);
    for (int i = 0; i < m->n; i++)
      if (text_width(&font_normal, m->items[i]) > available) list_font = &font_small;
  }
  ui_background(m->hue);
  ui_title(m->title);
  ui_window(2, LIST_Y, lw, lh);
  for (int k = 0; k < visible(m) && v->top + k < m->n; k++) {
    int i = v->top + k, y = LIST_Y + 4 + k * rh, x = 14;
    int ty = y + (rh - 16) / 2, w = lw - (scroll ? 12 : 6);
    if(i!=m->cursor && k%2)gfx_fill(6,y,w-2,rh,0xe778);
    if (i == m->cursor) {
      ui_cut(6,y,w-2,rh,2,UI_CREAM);
      gfx_fill(6,y+2,2,rh-4,UI_ORANGE);
      gfx_fill(9,y+rh-1,w-8,1,UI_GOLD);
      ui_pointer(9, y + rh / 2 - 1, UI_NAVY);
    }
    if (m->art) {
      ui_panel(16,y+rh/2-9,18,18, i==m->cursor?UI_PAPER:UI_TINT,i==m->cursor?UI_ORANGE:UI_LINE);
      gfx_stamp(&menu_art[m->art[i]],NULL,NULL,25,y+rh/2,-1);
      x=37;
      if(rh>22 && i+1<m->n) gfx_fill(12,y+rh-1,lw-19,1,UI_LINE);
    } else if (m->icons) {
      ui_icon_at(m->icons[i], 23, y + rh / 2);
      x = 35;
    }
    int room = 5 + w - x - 2;
    if (m->row) m->row(m->ctx, i, x, y, room);
    else if(m->art && rh>22){
      ui_fit(list_font,x,ty-6,room,m->items[i],UI_NAVY,INK_DARK_SHADOW);
      ui_fit(&font_small,x,ty+8,room,hint(m->art[i]),UI_MUTED,INK_DARK_SHADOW);
    }else ui_fit(list_font, x, ty, room, m->items[i], UI_NAVY, INK_DARK_SHADOW);
  }
  if (scroll) {
    int top = LIST_Y + 5, h = lh - 10, th = h * visible(m) / m->n;
    if (th < 6) th = 6;
    ui_cut(lw - 5, top, 4, h, 1, UI_LINE);
    ui_cut(lw - 5, top + (h - th) * v->top / (m->n - visible(m)), 4, th, 1, UI_OCEAN);
  }
  if (m->detail && m->detail_below) {
    int y = LIST_Y + lh + 2;
    ui_window(2, y, SCREEN_W - 4, BELOW_H);
    m->detail(m->ctx, m->cursor, 10, y + 5, SCREEN_W - 20, BELOW_H - 10);
  } else if (m->descs) {
    int y = LIST_Y + lh + 2, h = SCREEN_H - FOOTER_H - 2 - y;
    ui_window(2, y, SCREEN_W - 4, h);
    ui_wrap_lines(&font_small, 10, y + 2, SCREEN_W - 20, 10, (h - 8) / 10, m->descs[m->cursor], INK_DARK, INK_DARK_SHADOW);
  } else if (m->detail) {
    int x = lw + 4;
    ui_window(x, LIST_Y, SCREEN_W - x - 2, FULL_H);
    m->detail(m->ctx, m->cursor, x + 6, LIST_Y + 5, SCREEN_W - x - 14, FULL_H - 10);
  }
  ui_footer(m->help ? m->help : L("↑↓ choisir   {OK} valider   {BACK} annuler", "↑↓ select   {OK} confirm   {BACK} cancel"));
}

int menu_run(Menu *m, bool *quit) {
  if (*quit || m->n <= 0) return MENU_BACK;
  View v = {m, 0};
  if (m->cursor < 0 || m->cursor >= m->n) m->cursor = 0;
  if (m->cursor >= visible(m)) v.top = m->cursor - visible(m) + 1;
  gfx_render(0, 0, SCREEN_W, SCREEN_H, draw, &v);
  for (;;) {
    uint16_t k = input_wait_frame();
    if (k & KEY_HOME) return *quit = true, MENU_BACK;
    if(k&KEY_HELP){
      menu_message(m->descs && m->descs[m->cursor]?m->descs[m->cursor]:m->help?m->help:L("↑ ↓ ligne. ← → page. {OK} valide. {BACK} revient.","↑ ↓ row. ← → page. {OK} confirm. {BACK} return."),quit);
      if(*quit)return MENU_BACK;
      gfx_render(0,0,SCREEN_W,SCREEN_H,draw,&v);continue;
    }
    if ((k & KEY_BACK) && !m->no_back) return pc_sfx(SFX_BACK), MENU_BACK;
    if ((k & KEY_ALT) && m->alt) return pc_sfx(SFX_SELECT), MENU_ALT;
    if ((k & KEY_EXE) && m->exe) return pc_sfx(SFX_SELECT), MENU_EXE;
    if (k & KEY_OK) return pc_sfx(SFX_SELECT), m->cursor;
    int c = m->cursor + ((k & KEY_DOWN) ? 1 : 0) - ((k & KEY_UP) ? 1 : 0);
    if (k & KEY_RIGHT) c = m->cursor + visible(m) < m->n ? m->cursor + visible(m) : m->n - 1;
    if (k & KEY_LEFT) c = m->cursor - visible(m) > 0 ? m->cursor - visible(m) : 0;
    if (c < 0) c = m->n - 1; /* la liste boucle */
    if (c >= m->n) c = 0;
    if (c == m->cursor) continue;
    pc_sfx(SFX_CURSOR);
    m->cursor = c;
    if (c < v.top) v.top = c;
    if (c >= v.top + visible(m)) v.top = c - visible(m) + 1;
    gfx_render(0, 0, SCREEN_W, SCREEN_H, draw, &v);
  }
}

int menu_illustrated(const char *title,const char *const *items,const uint8_t art[3],int hue,bool *quit) {
  Menu m={.title=title,.items=items,.art=art,.n=3,.hue=hue};
  return menu_run(&m,quit);
}

int menu_list(const char *title, const char *const *items, int n, int hue, bool *quit) {
  Menu m = {.title = title, .items = items, .n = n, .hue = hue};
  return menu_run(&m, quit);
}

int menu_list_desc(const char *title, const char *const *items, const char *const *descs, int n, int hue, bool *quit) {
  Menu m = {.title = title, .items = items, .descs = descs, .n = n, .hue = hue};
  return menu_run(&m, quit);
}

#define BOX_TEXT_W (SCREEN_W - 20)

typedef struct {
  const char *text;
  int choice; /* -1 : simple message */
  bool dim;   /* une seule fois à l'ouverture */
  int h;      /* hauteur selon le texte */
} Box;

static void draw_box(const void *ctx) {
  const Box *b = ctx;
  gfx_preserve();
  if (b->dim) gfx_dim(0, 0, SCREEN_W, SCREEN_H);
  uint16_t ink, shadow;
  ui_dialog(0, SCREEN_H - b->h, SCREEN_W, b->h, &ink, &shadow);
  ui_wrap_lines(&font_normal, 10, SCREEN_H - b->h + 7, BOX_TEXT_W, 16, (b->h - 16) / 16, b->text, ink, shadow);
  if (b->choice < 0) return;
  int y0 = SCREEN_H - b->h - 44;
  ui_window(SCREEN_W - 56, y0, 54, 42);
  const char *yn[2] = {L("OUI", "YES"), L("NON", "NO")};
  for (int i = 0; i < 2; i++) {
    int y = y0 + 5 + i * 16;
    if (i == b->choice) {
      ui_focus(SCREEN_W - 53, y, 48, 16);
      ui_pointer(SCREEN_W - 49, y + 7, UI_NAVY);
    }
    gfx_text(&font_normal, SCREEN_W - 40, y, yn[i], INK_DARK, INK_DARK_SHADOW);
  }
}

static Box box(const char *text, int choice) {
  int lines = ui_wrap_count(&font_normal, BOX_TEXT_W, text);
  return (Box){text, choice, true, lines > 5 ? 96 : lines > 2 ? 16 * (lines + 1) : 48};
}

bool menu_confirm(const char *question, bool *quit) {
  if (*quit) return false;
  Box b = box(question, 0);
  gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_box, &b);
  b.dim = false;
  for (;;) {
    uint16_t k = input_wait_frame();
    if (k & KEY_HOME) return *quit = true, false;
    if (k & KEY_BACK) return pc_sfx(SFX_BACK), false;
    if (k & KEY_OK) return pc_sfx(SFX_SELECT), b.choice == 0;
    if (k & (KEY_UP | KEY_DOWN)) pc_sfx(SFX_CURSOR), b.choice ^= 1, gfx_render(SCREEN_W - 56, SCREEN_H - b.h - 44, 54, 42, draw_box, &b);
  }
}

void menu_message(const char *text, bool *quit) {
  if (*quit) return;
  Box b = box(text, -1);
  gfx_render(0, 0, SCREEN_W, SCREEN_H, draw_box, &b);
  for (;;) {
    uint16_t k = input_wait_frame();
    if (k & KEY_HOME) return (void)(*quit = true);
    if (k & (KEY_OK | KEY_BACK)) return pc_sfx(SFX_SELECT);
  }
}
