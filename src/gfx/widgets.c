#include "gfx/widgets.h"
#include <string.h>
#include "game/battle.h"

/* Couleurs officielles des types, dans l'ordre TYPE_*. */
static const uint16_t type_color[NUM_TYPES] = {
    RGB565(168, 168, 120), RGB565(192, 48, 40),  RGB565(168, 144, 240), RGB565(160, 64, 160), RGB565(224, 192, 104),
    RGB565(184, 160, 56),  RGB565(168, 184, 32), RGB565(112, 88, 152),  RGB565(184, 184, 208), RGB565(104, 160, 144),
    RGB565(240, 128, 48),  RGB565(104, 144, 240), RGB565(120, 200, 80), RGB565(248, 208, 48),  RGB565(248, 88, 136),
    RGB565(152, 216, 216), RGB565(112, 56, 248), RGB565(112, 88, 72),   RGB565(238, 153, 172),
};
static const char *const type_short[2][NUM_TYPES] = {
    {"NORMAL", "COMBAT", "VOL", "POISON", "SOL", "ROCHE", "INSECT", "SPECTR", "ACIER", "???", "FEU", "EAU", "PLANTE",
     "ÉLECTR", "PSY", "GLACE", "DRAGON", "TÉNÈB", "FÉE"},
    {"NORMAL", "FIGHT", "FLYING", "POISON", "GROUND", "ROCK", "BUG", "GHOST", "STEEL", "???", "FIRE", "WATER", "GRASS",
     "ELECTR", "PSYCHC", "ICE", "DRAGON", "DARK", "FAIRY"}};

static uint16_t darker(uint16_t c) {
  unsigned r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  return (uint16_t)((r * 5 / 8) << 11 | (g * 5 / 8) << 5 | (b * 5 / 8));
}

/* Coins en escalier, sans alpha ni espace autour du rectangle. */
void ui_mega(int x, int y) {
  static const uint8_t rows[] = {17, 27, 21, 17, 17};
  ui_cut(x, y, 9, 9, 2, RGB565(91, 37, 148));
  for (int i = 0; i < 5; i++)
    for (int j = 0; j < 5; j++)
      if (rows[i] & (1 << j)) gfx_fill(x + 2 + j, y + 2 + i, 1, 1, 0xffff);
}

void ui_cut(int x, int y, int w, int h, int r, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  if (2 * r >= h || 2 * r >= w) r = 0;
  gfx_fill(x, y + r, w, h - 2 * r, color);
  for (int i = 0; i < r; ++i) {
    gfx_fill(x + r - i, y + i, w - 2 * (r - i), 1, color);
    gfx_fill(x + r - i, y + h - i - 1, w - 2 * (r - i), 1, color);
  }
}

void ui_panel(int x, int y, int w, int h, uint16_t color, uint16_t edge) {
  ui_cut(x, y, w, h, 3, edge);
  ui_cut(x + 1, y + 1, w - 2, h - 2, 2, color);
  gfx_fill(x + 3, y + h - 2, w - 6, 1, darker(color));
}

void ui_focus(int x, int y, int w, int h) {
  ui_cut(x, y, w, h, 2, UI_ORANGE);
  ui_cut(x + 1, y + 1, w - 2, h - 2, 1, UI_GOLD);
  ui_cut(x + 3, y + 1, w - 4, h - 3, 1, UI_CREAM);
}

void ui_pointer(int x, int cy, uint16_t color) {
  for (int i = 0; i < 4; i++) gfx_fill(x + i, cy - 3 + i, 1, 7 - 2 * i, color);
}

void ui_oval(int cx, int cy, int rx, int ry, uint16_t color) {
  int k = rx;
  for (int j = 0; j <= ry; j++) {
    while (k && k * k * ry * ry + j * j * rx * rx > rx * rx * ry * ry) k--;
    gfx_fill(cx - k, cy + j, 2 * k + 1, 1, color);
    if (j) gfx_fill(cx - k, cy - j, 2 * k + 1, 1, color);
  }
}

void ui_meter(int x, int y, int w, int value, int max) {
  uint16_t color = value * 2 > max ? RGB565(24, 208, 128) : value * 5 > max ? UI_GOLD : RGB565(248, 72, 72);
  ui_cut(x, y, w, 5, 1, UI_NAVY);
  int fill = max > 0 ? (w - 2) * value / max : 0;
  if (value && !fill) fill = 1;
  if (fill > w - 2) fill = w - 2;
  gfx_fill(x + 1, y + 1, w - 2, 3, RGB565(64, 76, 96));
  gfx_fill(x + 1, y + 1, fill, 3, color);
  gfx_fill_px(3 * (x + 1) / 2, 3 * (y + 1) / 2, 3 * fill / 2, 1, ui_pale(color));
}

static int pill(int x, int y, const char *label, uint16_t c) {
  int w = text_width(&font_small, label) + 5;
  uint16_t edge = darker(c);
  int lum = 6 * (c >> 11) + 6 * ((c >> 5) & 63) + 2 * (c & 31);
  bool light = lum >= 274;
  c = light ? ui_pale(c) : darker(c);
  ui_cut(x, y, w, BADGE_H, 1, edge);
  ui_cut(x + 1, y + 1, w - 2, BADGE_H - 2, 1, c);
  gfx_text(&font_small, x + 3, y - 3, label, light ? UI_NAVY : INK_LIGHT, light ? c : darker(c));
  return w;
}

uint16_t ui_type_color(uint8_t type) { return type_color[type]; }

int ui_pill(int x, int y, const char *label, uint16_t color) { return pill(x, y, label, color); }

uint16_t ui_pale(uint16_t c) {
  unsigned r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  return (uint16_t)(((r + 62) / 3) << 11 | ((g + 126) / 3) << 5 | ((b + 62) / 3));
}

void ui_frame(int x, int y, int w, int h, uint16_t c) {
  gfx_fill(x, y, w, 1, c), gfx_fill(x, y + h - 1, w, 1, c);
  gfx_fill(x, y, 1, h, c), gfx_fill(x + w - 1, y, 1, h, c);
}

void ui_type_dot(int x, int y, uint8_t type) {
  uint16_t c = type_color[type], edge = darker(c);
  gfx_fill(x, y + 1, 5, 5, edge);
  gfx_fill(x + 1, y, 3, 7, edge);
  gfx_fill(x + 1, y + 1, 3, 5, c);
}

int ui_type_badge_width(uint8_t type) { return text_width(&font_small, type_short[lang][type]) + 5; }
int ui_type_badge(int x, int y, uint8_t type) { return pill(x, y, type_short[lang][type], type_color[type]); }

int ui_type_mini(int x, int y, uint8_t type) {
  static const char *const abbr[2][NUM_TYPES] = {
      {"NOR", "COM", "VOL", "POI", "SOL", "ROC", "INS", "SPE", "ACI", "???", "FEU", "EAU", "PLA", "ÉLE", "PSY", "GLA",
       "DRA", "TÉN", "FÉE"},
      {"NOR", "FIG", "FLY", "POI", "GRO", "ROC", "BUG", "GHO", "STE", "???", "FIR", "WAT", "GRA", "ELE", "PSY", "ICE",
       "DRA", "DAR", "FAI"}};
  return pill(x, y, abbr[lang][type], type_color[type]);
}

int ui_eff_pill(int x, int y, uint8_t eff) {
  static const char *const label[2][6] = {{"x0", "x0,25", "x0,5", "x1", "x2", "x4"}, {"x0", "x0.25", "x0.5", "x1", "x2", "x4"}};
  static const uint16_t color[6] = {RGB565(112, 112, 120), RGB565(184, 56, 40), RGB565(216, 104, 40),
                                    RGB565(120, 128, 152), RGB565(48, 160, 64), RGB565(24, 128, 48)};
  int k = !eff ? 0 : eff <= 4 ? 1 : eff <= 8 ? 2 : eff <= 16 ? 3 : eff <= 32 ? 4 : 5;
  return pill(x, y, label[lang][k], color[k]);
}

int ui_types(int x, int y, uint16_t species) {
  const SpeciesInfo *s = &species_info[species];
  int w = ui_type_badge(x, y, (uint8_t)s->type1);
  if (s->type2 != s->type1) w += 2 + ui_type_badge(x + w + 2, y, (uint8_t)s->type2);
  return w;
}

int ui_status_badge(int x, int y, uint8_t status) {
  static const char *const labels[2][7] = {{"", "SOM", "PSN", "BRÛ", "GEL", "PAR", "TOX"},
                                           {"", "SLP", "PSN", "BRN", "FRZ", "PAR", "TOX"}};
  const char *const *label = labels[lang];
  static const uint16_t color[] = {0,
                                   RGB565(140, 140, 140),
                                   RGB565(160, 64, 160),
                                   RGB565(232, 112, 48),
                                   RGB565(104, 184, 216),
                                   RGB565(200, 168, 24),
                                   RGB565(120, 48, 136)};
  if (!status || status > STATUS_TOXIC) return 0;
  return pill(x, y, label[status], color[status]);
}

void ui_hpbar(int x, int y, uint16_t hp, uint16_t max) {
  static const uint16_t colors[3][2] = {
      {RGB565(90, 213, 131), RGB565(115, 255, 172)}, /* plus de la moitié */
      {RGB565(205, 172, 8), RGB565(255, 230, 57)},   /* plus d'un cinquième */
      {RGB565(172, 65, 74), RGB565(255, 90, 57)},    /* moins */
  };
  gfx_image(&img_hpbar, x, y);
  int fill = max ? hp * HPBAR_FILL_W / max : 0;
  if (hp && !fill) fill = 1;
  int level = hp * 2 > max ? 0 : hp * 5 > max ? 1 : 2;
  gfx_fill(x + HPBAR_FILL_X, y + 2, fill, 1, colors[level][0]);
  gfx_fill(x + HPBAR_FILL_X, y + 3, fill, 1, colors[level][1]);
}

void ui_pokemon(uint16_t species, bool shiny, bool back, int x, int y) {
  const Image *im = back ? &pokemon_back[species] : &pokemon_front[species];
  const uint16_t *pal = &image_palettes[(im->pal + (shiny ? 1 : 0)) * 16];
  gfx_image_pal(im, x + im->x, y + im->y, pal);
}

void ui_pokemon_frame2(uint16_t species, bool shiny, int x, int y) {
  const Image *im = &pokemon_front[species];
  gfx_image_frame2(im, &pokemon_front2[species], x + im->x, y + im->y, &image_palettes[(im->pal + (shiny ? 1 : 0)) * 16]);
}

void ui_icon_at(uint16_t species, int cx, int cy) { gfx_stamp(&pokemon_icon[species], NULL, NULL, cx, cy, -1); }

void ui_icon(uint16_t species, int x, int y) { ui_icon_at(species, x + 16, y + 17); }

void ui_portrait(uint16_t species, bool shiny, bool back, bool second, int cx, int cy) {
  const Image *im = back ? &pokemon_back[species] : &pokemon_front[species];
  gfx_stamp(im, second && !back ? &pokemon_front2[species] : NULL,
            &image_palettes[(im->pal + (shiny ? 1 : 0)) * 16], cx, cy, -1);
}

void ui_window(int x, int y, int w, int h) {
  ui_cut(x,y,w,h,4,UI_NAVY);
  ui_cut(x+1,y+1,w-2,h-2,3,UI_OCEAN);
  ui_cut(x+2,y+2,w-4,h-4,2,0xaef7);
  ui_cut(x+3,y+3,w-6,h-6,1,UI_PAPER);
  gfx_fill(x+5,y+2,w-10,1,INK_LIGHT);
}

uint8_t ui_theme, ui_bubble;
const char *const theme_names_fr[THEME_COUNT] = {"CLASSIQUE", "OCÉAN", "BRAISE", "FORÊT", "NUIT",
                                                 "OR",        "ROSE",  "CRISTAL", "TERRE CUITE"};
const char *const theme_names_en[THEME_COUNT] = {"CLASSIC", "OCEAN", "EMBER", "FOREST", "NIGHT",
                                                 "GOLD",    "PINK",  "CRYSTAL", "TERRACOTTA"};
static const uint16_t theme_tones[THEME_COUNT][3] = {
    {0, 0, RGB565(72, 80, 112)},
    {RGB565(144, 184, 232), RGB565(128, 168, 216), RGB565(40, 72, 144)},
    {RGB565(240, 176, 136), RGB565(224, 160, 120), RGB565(152, 56, 40)},
    {RGB565(160, 208, 144), RGB565(144, 192, 128), RGB565(48, 104, 56)},
    {RGB565(96, 96, 136), RGB565(80, 80, 120), RGB565(24, 24, 56)},
    {RGB565(240, 216, 128), RGB565(224, 200, 112), RGB565(136, 104, 24)},
    {RGB565(240, 184, 208), RGB565(224, 168, 192), RGB565(160, 64, 112)},
    {RGB565(200, 232, 240), RGB565(184, 216, 232), RGB565(64, 136, 160)},
    {RGB565(244, 214, 196), RGB565(234, 198, 178), RGB565(190, 96, 64)}, /* terre cuite (succès « Code secret ») */
};

void ui_dialog(int x, int y, int w, int h, uint16_t *ink, uint16_t *shadow) {
  if (ui_bubble) {
    ui_window(x, y, w, h);
    *ink = INK_DARK, *shadow = INK_DARK_SHADOW;
  } else {
    gfx_nine(&nine_msgbox, x, y, w, h);
    ui_cut(x + 5, y + 5, w - 10, h - 10, 2, RGB565(32, 88, 96));
    *ink = INK_LIGHT, *shadow = INK_LIGHT_SHADOW;
  }
}

void ui_background(int hue) {
  static const uint16_t tones[4][2] = {
      {RGB565(60, 184, 176), RGB565(80, 196, 184)}, {RGB565(176, 192, 232), RGB565(160, 176, 216)},
      {RGB565(240, 156, 80), RGB565(248, 172, 88)}, {RGB565(136, 128, 200), RGB565(152, 144, 212)},
  };
  const uint16_t *t = ui_theme && ui_theme < THEME_COUNT ? theme_tones[ui_theme] : tones[hue & 3];
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, t[0]);
  for (int y = 0; y < SCREEN_H; y += 2)
    for (int x = -((y / 2) % 28); x < SCREEN_W; x += 28) {
      gfx_fill(x, y, 11, 2, t[1]);
      gfx_fill(x + 13, y, 2, 2, t[1]);
    }
}

/* Petite Poké Ball de 9×9 (décor des bandeaux). */
void ui_ball(int x, int y) {
  static const char *const ball[9] = {"..#####..", ".#rrrrr#.", "#rrrrrrr#", "#rrr#rrr#", "####w####",
                                      "#www#www#", "#wwwwwww#", ".#wwwww#.", "..#####.."};
  for (int j = 0; j < 9; j++)
    for (int i = 0; i < 9; i++) {
      char c = ball[j][i];
      if (c != '.')
        gfx_fill(x + i, y + j, 1, 1, c == '#' ? RGB565(40, 40, 56) : c == 'r' ? RGB565(232, 72, 56) : RGB565(248, 248, 248));
    }
}

void ui_title(const char *title) {
  uint16_t c = ui_theme && ui_theme < THEME_COUNT ? theme_tones[ui_theme][2] : RGB565(12, 72, 88);
  gfx_fill(0, 0, SCREEN_W, 16, c);
  gfx_fill(0, 15, SCREEN_W, 1, UI_GOLD);
  gfx_fill(0, 16, SCREEN_W, 1, UI_NAVY);
  for(int j=0;j<4;j++)gfx_fill(0,j*4,16,4,j%2?UI_TEAL:UI_OCEAN);
  ui_ball(4, 3);
  ui_fit(&font_normal, 20, 0, SCREEN_W - 23, title, INK_LIGHT, INK_LIGHT_SHADOW);
}

void ui_footer(const char *help) {
  int y = SCREEN_H - FOOTER_H;
  gfx_fill(0, y, SCREEN_W, FOOTER_H, UI_NAVY);
  gfx_fill(0, y, SCREEN_W, 1, UI_AQUA);
  ui_center(&font_small, 2, y - 2, SCREEN_W - 4, help, INK_LIGHT, INK_LIGHT_SHADOW);
}

/* Découpe par caractère UTF-8 ou touche entière, jamais au milieu d'un accent ou de {OK}. */
static int shorten(const Font *f, int x, int y, int width, const char *s, uint16_t fg, uint16_t shade) {
  const char *p = s;
  int w = text_width(f, "…"), n = 0;
  while (*p && *p != '\n') {
    w += text_advance(f, &p);
    if (w > width) break;
    n++;
  }
  int end = gfx_text_n(f, x, y, s, n, fg, shade);
  return gfx_text(f, end, y, "…", fg, shade);
}

int ui_fit(const Font *f, int x, int y, int width, const char *s, uint16_t fg, uint16_t shadow) {
  if (text_width(f, s) > width) return shorten(f, x, y, width, s, fg, shadow);
  return gfx_text(f, x, y, s, fg, shadow);
}

int ui_center(const Font *f, int x, int y, int width, const char *s, uint16_t fg, uint16_t shadow) {
  int w = text_width(f, s);
  if (w > width) return shorten(f, x, y, width, s, fg, shadow);
  return gfx_text(f, x + (width - w) / 2, y, s, fg, shadow);
}

int ui_wrap(const Font *f, int x, int y, int width, const char *s, uint16_t fg, uint16_t shadow) {
  return ui_wrap_lines(f, x, y, width, f->line, 99, s, fg, shadow);
}

static int wrap(const Font *f, int x, int y, int width, int step, int max, const char *s, uint16_t fg, uint16_t shadow,
                bool draw);

int ui_wrap_lines(const Font *f, int x, int y, int width, int step, int max, const char *s, uint16_t fg, uint16_t shadow) {
  return wrap(f, x, y, width, step, max, s, fg, shadow, true);
}

int ui_wrap_count(const Font *f, int width, const char *s) { return wrap(f, 0, 0, width, 0, 99, s, 0, 0, false); }

static int wrap(const Font *f, int x, int y, int width, int step, int max, const char *s, uint16_t fg, uint16_t shadow,
                bool draw) {
  int lines = 0;
  while (*s && lines < max) {
    const char *p = s, *next = s;
    int w = 0, n = 0, cut = 0;
    while (*p && *p != '\n') {
      const char *start = p;
      w += text_advance(f, &p);
      if (w > width && n) {
        if (!cut) cut = n, next = start;
        break;
      }
      n++;
      if (*p == ' ' || !*p || *p == '\n') cut = n, next = p;
    }
    while (*next == ' ') next++;
    if (*next == '\n') next++;
    if (draw && lines == max - 1 && *next) shorten(f, x, y + lines * step, width, s, fg, shadow);
    else if (draw) gfx_text_n(f, x, y + lines * step, s, cut, fg, shadow);
    lines++;
    s = next;
  }
  return lines;
}

void ui_shiny_star(int x, int y) {
  static const char *const star[7] = {"...#...", "...#...", "..###..", "#######", "..###..", ".#...#.", "#.....#"};
  for (int j = 0; j < 7; j++)
    for (int i = 0; i < 7; i++)
      if (star[j][i] == '#') gfx_fill(x + i, y + j, 1, 1, j == 3 ? RGB565(248, 200, 40) : RGB565(232, 160, 24));
}

void ui_gauge(int x, int y, int w, int value, int max, uint16_t color) {
  int fill = max ? value * w / max : 0;
  if (fill > w) fill = w;
  gfx_fill(x, y, w, 3, RGB565(200, 200, 192));
  gfx_fill(x, y, fill, 3, color);
}
