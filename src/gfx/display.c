#include "gfx/display.h"
#include <eadk.h>
#include <string.h>
#include "platform/input.h"
#include "platform/pc.h"

/* La RAM ne peut contenir un écran entier en RGB565. Une bande occupe 75 Kio et suffit
 * pour un demi-écran ou une animation locale. Un seul envoi pour les petites régions. */
#define STRIP_PIXELS (LCD_W * (LCD_H / 2))
static uint16_t fb[STRIP_PIXELS];
static eadk_rect_t surface;
static int cx0, cy0, cx1, cy1;
static int saved_clip[4][4], depth;

static inline int px(int logical) { return (logical * 3) >> 1; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static inline int imin(int a, int b) { return a < b ? a : b; }
static inline uint16_t mix(uint16_t a, uint16_t b) {
  return (uint16_t)((a & b) + (((a ^ b) & 0xF7DEu) >> 1));
}
static uint16_t *at(int x, int y) { return fb + (y - surface.y) * surface.width + (x - surface.x); }

void gfx_render(int x, int y, int w, int h, draw_fn draw, const void *ctx) {
  int l = imax(px(x), 0), t = imax(px(y), 0);
  int r = imin(px(x + w), LCD_W), b = imin(px(y + h), LCD_H);
  if (l >= r || t >= b) return;
  int step = STRIP_PIXELS / (r - l);
  for (int j = t; j < b; j += step) {
    cx0 = l, cy0 = j, cx1 = r, cy1 = imin(j + step, b), depth = 0;
    surface = (eadk_rect_t){(uint16_t)l, (uint16_t)j, (uint16_t)(r - l), (uint16_t)(cy1 - j)};
    draw(ctx);
    /* Le simulateur garde lui aussi la copie LCD pour les superpositions. */
    eadk_display_push_rect(surface, fb);
    pc_present(fb, l, j, r - l, cy1 - j);
  }
}

void gfx_preserve(void) { eadk_display_pull_rect(surface, fb); }

void gfx_clip_push(int x, int y, int w, int h) {
  if (depth++ >= 4) return;
  int *s = saved_clip[depth - 1];
  s[0] = cx0, s[1] = cy0, s[2] = cx1, s[3] = cy1;
  cx0 = imax(cx0, px(x)), cy0 = imax(cy0, px(y));
  cx1 = imin(cx1, px(x + w)), cy1 = imin(cy1, px(y + h));
}

void gfx_clip_pop(void) {
  if (!depth || --depth >= 4) return;
  const int *s = saved_clip[depth];
  cx0 = s[0], cy0 = s[1], cx1 = s[2], cy1 = s[3];
}

void gfx_fill_px(int x, int y, int w, int h, uint16_t color) {
  int x0 = imax(x, cx0), y0 = imax(y, cy0), x1 = imin(x + w, cx1), y1 = imin(y + h, cy1);
  if (x0 >= x1 || y0 >= y1) return;
  for (int j = y0; j < y1; j++) {
    uint16_t *d = at(x0, j);
    for (int i = x0; i < x1; i++) *d++ = color;
  }
}

void gfx_fill(int x, int y, int w, int h, uint16_t color) {
  gfx_fill_px(px(x), px(y), px(x + w) - px(x), px(y + h) - px(y), color);
}

void gfx_dim(int x, int y, int w, int h) { gfx_tint(x, y, w, h, 0, 2); }

void gfx_tint(int x, int y, int w, int h, uint16_t color, int amount) {
  int x0 = imax(px(x), cx0), y0 = imax(px(y), cy0), x1 = imin(px(x + w), cx1), y1 = imin(px(y + h), cy1);
  if (amount <= 0 || x0 >= x1 || y0 >= y1) return;
  for (int j = y0; j < y1; j++) {
    uint16_t *d = at(x0, j);
    for (int i = x0; i < x1; i++, d++) {
      uint16_t half = mix(*d, color);
      *d = amount == 1 ? mix(*d, half) : amount == 2 ? half : amount == 3 ? mix(half, color) : color;
    }
  }
}

/* Indice du pixel u d'une ligne d'image. */
static inline uint8_t texel(const uint8_t *row, int bpp8, int u) {
  return bpp8 ? row[u] : (uint8_t)((row[u >> 1] >> ((u & 1) << 2)) & 15);
}

/* ------------------------------------------------------------------------- deflate (RFC 1951)
 * Décodeur canonique minimal (à la puff.c de zlib) pour les sprites compressés par
 * tools/convert_assets.py. Les références arrière peuvent remonter avant d : la 2e image d'une
 * animation est décodée juste après la 1re, qui lui sert de dictionnaire. */

typedef struct {
  uint16_t count[16];  /* nombre de codes de chaque longueur */
  uint16_t symbol[288]; /* symboles rangés par code */
} Tree;

static struct {
  const uint8_t *s;
  unsigned bits, nbits;
  Tree lit, dist;
} inf;

static unsigned bits(unsigned n) {
  while (inf.nbits < n) inf.bits |= (unsigned)*inf.s++ << inf.nbits, inf.nbits += 8;
  unsigned v = inf.bits & ((1u << n) - 1);
  inf.bits >>= n, inf.nbits -= n;
  return v;
}

static void build(Tree *t, const uint8_t *len, int n) {
  uint16_t offs[16];
  for (int i = 0; i < 16; i++) t->count[i] = 0;
  for (int i = 0; i < n; i++) t->count[len[i]]++;
  t->count[0] = 0;
  for (int i = 0, sum = 0; i < 16; i++) offs[i] = (uint16_t)sum, sum += t->count[i];
  for (int i = 0; i < n; i++)
    if (len[i]) t->symbol[offs[len[i]]++] = (uint16_t)i;
}

static int decode(const Tree *t) {
  int code = 0, first = 0, index = 0;
  for (int len = 1; len < 16; len++) {
    code |= (int)bits(1);
    int count = t->count[len];
    if (code - first < count) return t->symbol[index + code - first];
    index += count, first = (first + count) << 1, code <<= 1;
  }
  return -1;
}

static void inflate(const uint8_t *src, uint8_t *d, const uint8_t *end) {
  static const uint16_t lbase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                     31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const uint8_t lext[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const uint16_t dbase[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                     193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const uint8_t dext[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
  uint8_t len[320];
  inf.s = src, inf.bits = inf.nbits = 0;
  for (int last = 0; !last && d < end;) {
    last = (int)bits(1);
    unsigned type = bits(2);
    if (type == 0) { /* bloc stocké */
      inf.bits = inf.nbits = 0;
      unsigned n = inf.s[0] | inf.s[1] << 8;
      inf.s += 4;
      while (n-- && d < end) *d++ = *inf.s++;
      continue;
    }
    if (type == 1) { /* codes fixes */
      int i = 0;
      for (; i < 144; i++) len[i] = 8;
      for (; i < 256; i++) len[i] = 9;
      for (; i < 280; i++) len[i] = 7;
      for (; i < 288; i++) len[i] = 8;
      build(&inf.lit, len, 288);
      for (i = 0; i < 30; i++) len[i] = 5;
      build(&inf.dist, len, 30);
    } else { /* codes dynamiques */
      int nlen = (int)bits(5) + 257, ndist = (int)bits(5) + 1, ncode = (int)bits(4) + 4;
      for (int i = 0; i < 19; i++) len[order[i]] = i < ncode ? (uint8_t)bits(3) : 0;
      build(&inf.lit, len, 19);
      for (int i = 0; i < nlen + ndist;) {
        int sym = decode(&inf.lit), rep = 0;
        uint8_t v = 0;
        if (sym < 16) {
          len[i++] = (uint8_t)sym;
          continue;
        }
        if (sym == 16) v = len[i - 1], rep = 3 + (int)bits(2);
        else if (sym == 17) rep = 3 + (int)bits(3);
        else rep = 11 + (int)bits(7);
        while (rep--) len[i++] = v;
      }
      build(&inf.lit, len, nlen);
      build(&inf.dist, len + nlen, ndist);
    }
    for (;;) {
      int sym = decode(&inf.lit);
      if (sym < 256) {
        if (d < end) *d++ = (uint8_t)sym;
        continue;
      }
      if (sym == 256) break;
      sym -= 257;
      unsigned n = lbase[sym] + bits(lext[sym]);
      int ds = decode(&inf.dist);
      const uint8_t *p = d - (dbase[ds] + bits(dext[ds]));
      while (n-- && d < end) *d++ = *p++;
    }
  }
}

/* Les pixels de l'image ; une image compressée est décodée dans l'un des 5 tampons de 2 Ko, gardés
 * tant qu'on redessine les mêmes (un combat : les deux Pokémon et le dresseur). */
static const uint8_t *pixels(const Image *im) {
  static uint8_t buf[5][32 * 64];
  static const Image *cached[5];
  static uint8_t next;
  if (!im->z) return image_data(im);
  for (int k = 0; k < 5; k++)
    if (cached[k] == im) return buf[k];
  int k = next;
  next = (uint8_t)((next + 1) % 5);
  inflate(image_data(im), buf[k], buf[k] + image_stride(im) * im->h);
  cached[k] = im;
  return buf[k];
}

static const uint8_t *frame(const Image *im, const Image *second) {
  static uint8_t pair[2 * 32 * 64];
  static const Image *last;
  int n = image_stride(im) * im->h;
  if (!second || !second->w || n > 32 * 64) return pixels(im);
  if (last != second) {
    memcpy(pair, pixels(im), (size_t)n);
    inflate(image_data(second), pair + n, pair + 2 * n);
    last = second;
  }
  return pair + n;
}

/* Sprites non rééchantillonnés. Le centre porte sur la zone opaque recadrée. */
void gfx_stamp(const Image *im, const Image *second, const uint16_t *palette, int cx, int cy, int ink) {
  int x = px(cx) - im->w / 2, y = px(cy) - im->h / 2;
  int x0 = imax(x, cx0), y0 = imax(y, cy0), x1 = imin(x + im->w, cx1), y1 = imin(y + im->h, cy1);
  if (x0 >= x1 || y0 >= y1) return;
  const uint8_t *data = frame(im, second);
  if (!palette) palette = image_palette(im);
  for (int j = y0; j < y1; j++) {
    const uint8_t *line = data + (j - y) * image_stride(im);
    uint16_t *d = at(x0, j);
    for (int i = x0; i < x1; i++, d++) {
      int v = texel(line, im->bpp8, i - x);
      if (v || !im->key) *d = ink < 0 ? palette[v] : (uint16_t)ink;
    }
  }
}

static inline uint16_t sample(const uint8_t *row, int x, int bpp8, int key, const uint16_t *pal, int ink, uint16_t bg) {
  int p = texel(row, bpp8, x);
  return !p && key ? bg : ink < 0 ? pal[p] : (uint16_t)ink;
}

/* Les grands sprites gardent l'agrandissement net 2 vers 3. La phase d'échantillonnage
 * est liée au sprite afin que ses pixels ne tremblent pas pendant un déplacement. */
static void image_at(const Image *im, const Image *second, const uint16_t *pal, int ink, int x, int y, int w, int h, int sy, bool smooth) {
  int ox = px(x), oy = px(y);
  int x0 = imax(ox, cx0), y0 = imax(oy, cy0), x1 = imin(px(x + w), cx1), y1 = imin(px(y + h), cy1);
  if (x0 >= x1 || y0 >= y1 || !im->w || !im->h) return;
  const uint8_t *data = frame(im, second);
  if (!pal) pal = image_palette(im);
  int stride = image_stride(im), bpp = im->bpp8, key = im->key;
  for (int j = y0; j < y1; j++) {
    int v = (sy + 2 * (j - oy) / 3) % im->h;
    const uint8_t *a = data + v * stride;
    const uint8_t *b = smooth && (j - oy) % 3 == 1 && v + 1 < im->h && v + 1 < h + sy ? a + stride : a;
    uint16_t *d = at(x0, j);
    for (int i = x0; i < x1; i++, d++) {
      int u = im->w == 1 ? 0 : (2 * (i - ox) / 3);
      if (u >= im->w) u %= im->w;
      bool mid = smooth && (i - ox) % 3 == 1 && u + 1 < im->w;
      uint16_t p = sample(a, u, bpp, key, pal, ink, *d);
      if (mid) p = mix(p, sample(a, u + 1, bpp, key, pal, ink, *d));
      if (b != a) {
        uint16_t q = sample(b, u, bpp, key, pal, ink, *d);
        if (mid) q = mix(q, sample(b, u + 1, bpp, key, pal, ink, *d));
        p = mix(p, q);
      }
      *d = p;
    }
  }
}

void gfx_image(const Image *im, int x, int y) { image_at(im, NULL, NULL, -1, x, y, im->w, im->h, 0, true); }
void gfx_image_pal(const Image *im, int x, int y, const uint16_t *pal) {
  image_at(im, NULL, pal, -1, x, y, im->w, im->h, 0, false);
}
void gfx_image_flat(const Image *im, int x, int y, uint16_t color) {
  image_at(im, NULL, NULL, color, x, y, im->w, im->h, 0, true);
}
void gfx_image_frame2(const Image *first, const Image *second, int x, int y, const uint16_t *pal) {
  image_at(first, second, pal, -1, x, y, first->w, first->h, 0, true);
}
void gfx_image_rows(const Image *im, int sy, int h, int x, int y) {
  if (sy >= 0 && sy < im->h) image_at(im, NULL, NULL, -1, x, y, im->w, imin(h, im->h - sy), sy, true);
}
void gfx_image_tiled(const Image *im, int x, int y, int w, int h) { image_at(im, NULL, NULL, -1, x, y, w, h, 0, true); }

void gfx_nine(const Nine *n, int x, int y, int w, int h) {
  int c = n->c;
  if (px(y) >= cy1 || px(y + h) <= cy0) return;
  gfx_fill(x + c, y + c, w - 2 * c, h - 2 * c, n->fill);
  gfx_image_tiled(&n->edge[0], x + c, y, w - 2 * c, c);
  gfx_image_tiled(&n->edge[1], x + c, y + h - c, w - 2 * c, c);
  gfx_image_tiled(&n->edge[2], x, y + c, c, h - 2 * c);
  gfx_image_tiled(&n->edge[3], x + w - c, y + c, c, h - 2 * c);
  gfx_image(&n->corner[0], x, y);
  gfx_image(&n->corner[1], x + w - c, y);
  gfx_image(&n->corner[2], x, y + h - c);
  gfx_image(&n->corner[3], x + w - c, y + h - c);
}

void gfx_backdrop(const Backdrop *bd, int y, int foe_dx, int foe_dy, int player_dx) {
  for (int j = 0; j < SCREEN_H; j++) {
    int r = j - y;
    if (r < 0) r = (BACKDROP_PERIOD - (-r % BACKDROP_PERIOD)) % BACKDROP_PERIOD;
    if (r >= BACKDROP_H) r = BACKDROP_H - 1;
    gfx_fill(0, j, SCREEN_W, 1, bd->rows[r]);
  }
  gfx_image(&bd->foe, bd->foe.x + foe_dx, y + bd->foe.y + foe_dy);
  gfx_image(&bd->player, bd->player.x + player_dx, y + bd->player.y);
}

/* ------------------------------------------------------------------------- texte */

static uint16_t next_char(const char **s) {
  const uint8_t *p = (const uint8_t *)*s;
  if (p[0] < 0x80) {
    *s += 1;
    return p[0];
  }
  if ((p[1] & 0xC0) != 0x80) return *s += 1, '?';
  if ((p[0] & 0xE0) == 0xC0) {
    *s += 2;
    return (uint16_t)((p[0] & 0x1F) << 6 | (p[1] & 0x3F));
  }
  if ((p[0] & 0xF0) != 0xE0 || (p[2] & 0xC0) != 0x80) return *s += 1, '?';
  *s += 3;
  return (uint16_t)((p[0] & 0x0F) << 12 | (p[1] & 0x3F) << 6 | (p[2] & 0x3F));
}

/* {OK}, {BACK}, {ALT}, {EXE} dans un texte : le nom de la touche (input.c), qui dépend de la
 * calculatrice, du clavier ou de la manette. Renvoie ce nom et avance *s, ou NULL. */
static const char *key_token(const char **s) {
  static const struct { const char *tok; uint16_t key; } keys[] = {
      {"{OK}", KEY_OK}, {"{BACK}", KEY_BACK}, {"{ALT}", KEY_ALT}, {"{EXE}", KEY_EXE}};
#ifdef POKERUSH_PC
  /* The handheld tutorials also spell out some keys outside {...}. */
  if (**s=='X' || **s=='V' || **s=='B' || **s=='T' || **s=='E' || **s=='S') {
    static const struct { const char *token; uint16_t key; } legacy[] = {
      {"XNT",KEY_HELP},{"VAR ",KEY_SPEED},{"Boîte à outils",KEY_HOME},{"Toolbox",KEY_HOME},
      {"EXE ",KEY_EXE},{"SHIFT ",KEY_ALT}
    };
    for (unsigned i=0;i<sizeof legacy/sizeof *legacy;i++) {
      const char *token=legacy[i].token;
      if (**s!=*token) continue;
      size_t n=strlen(token);
      if (strncmp(*s,token,n)) continue;
      if (token[n-1]==' ') n--;
      const char *label=pc_key_label(legacy[i].key);
      if (label && (strlen(label)!=n || strncmp(label,token,n))) {
        *s+=n;
        return label;
      }
    }
  }
#endif
  if (**s != '{') return 0;
  for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++) {
    size_t n = strlen(keys[i].tok);
    if (!strncmp(*s, keys[i].tok, n)) return *s += n, key_label(keys[i].key);
  }
  return 0;
}

static const Glyph *find_glyph(const Font *f, uint16_t c) {
  int lo = 0, hi = f->count - 1;
  while (lo <= hi) {
    int m = (lo + hi) >> 1;
    uint16_t g = f->glyphs[m].cp;
    if (g == c) return &f->glyphs[m];
    if (g < c) lo = m + 1;
    else hi = m - 1;
  }
  return c == '?' ? &f->glyphs[0] : find_glyph(f, '?');
}

static inline uint16_t glyph_pixel(const uint8_t *data, int k, const uint16_t ink[3], uint16_t bg) {
  unsigned v = (data[k >> 2] >> ((k & 3) << 1)) & 3;
  return v == 1 || v == 2 ? ink[v] : bg;
}

/* À 150 %, renforcer les demi-pixels des traits fins sans épaissir l’ombre. */
static inline uint16_t blend_text(uint16_t a, uint16_t b, uint16_t ink) {
  uint16_t mid = mix(a,b);
  return a == ink || b == ink ? mix(mid, ink) : mid;
}

static void draw_glyph(const Font *f, const Glyph *g, int x, int y, const uint16_t ink[3]) {
  int w = g->w, ox = px(x), oy = px(y);
  int x0 = imax(ox, cx0), y0 = imax(oy, cy0), x1 = imin(px(x + w), cx1), y1 = imin(px(y + f->height), cy1);
  if (x0 >= x1 || y0 >= y1) return;
  const uint8_t *data = f->bits + g->ofs;
  for (int j = y0; j < y1; j++) {
    int v = 2 * (j - oy) / 3;
    int dy = (j - oy) % 3 == 1 && v + 1 < f->height ? w : 0;
    uint16_t *d = at(x0, j);
    for (int i = x0; i < x1; i++, d++) {
      int u = 2 * (i - ox) / 3, k = v * w + u;
      int dx = (i - ox) % 3 == 1 && u + 1 < w;
      uint16_t a = glyph_pixel(data, k, ink, *d);
      if (dx) a = blend_text(a, glyph_pixel(data, k + dx, ink, *d), ink[1]);
      if (dy) {
        uint16_t b = glyph_pixel(data, k + dy, ink, *d);
        if (dx) b = blend_text(b, glyph_pixel(data, k + dy + dx, ink, *d), ink[1]);
        a = blend_text(a, b, ink[1]);
      }
      *d = a;
    }
  }
}

int gfx_text_n(const Font *f, int x, int y, const char *s, int n, uint16_t fg, uint16_t shadow) {
  const uint16_t ink[3] = {0, fg, shadow};
  int left = x;
  for (; *s && n != 0; n--) {
    const char *key = key_token(&s);
    if (key) {
      x = gfx_text_n(f, x, y, key, -1, fg, shadow);
      continue;
    }
    uint16_t c = next_char(&s);
    if (c == '\n') {
      x = left, y += f->line;
    } else if (c == ' ') {
      x += f->space;
    } else {
      const Glyph *g = find_glyph(f, c);
      if (px(y) < cy1 && px(y + f->height) > cy0) draw_glyph(f, g, x, y, ink);
      x += g->w;
    }
  }
  return x;
}

int gfx_text_big(const Font *f, int x, int y, const char *s, uint16_t fg, uint16_t shadow) {
  while (*s) {
    const char *key = key_token(&s);
    if (key) {
      x = gfx_text_big(f, x, y, key, fg, shadow);
      continue;
    }
    uint16_t c = next_char(&s);
    if (c == ' ') {
      x += 2 * f->space;
      continue;
    }
    const Glyph *g = find_glyph(f, c);
    const uint8_t *bits = f->bits + g->ofs;
    for (int j = 0; j < f->height; j++)
      for (int i = 0; i < g->w; i++) {
        int k = j * g->w + i;
        uint8_t v = (bits[k >> 2] >> ((k & 3) << 1)) & 3;
        if (v) gfx_fill(x + 2 * i, y + 2 * j, 2, 2, v == 1 ? fg : shadow);
      }
    x += 2 * g->w;
  }
  return x;
}

int text_advance(const Font *f, const char **s) {
  const char *key = key_token(s);
  if (key) return text_width(f, key);
  uint16_t cp = next_char(s);
  return cp == ' ' ? f->space : cp == '\n' ? 0 : find_glyph(f, cp)->w;
}

int text_width(const Font *f, const char *s) {
  int x = 0, best = 0;
  while (*s) {
    const char *key = key_token(&s);
    if (key) {
      x += text_width(f, key);
      best = imax(best, x);
      continue;
    }
    uint16_t c = next_char(&s);
    if (c == '\n') x = 0;
    else x += c == ' ' ? f->space : find_glyph(f, c)->w;
    best = imax(best, x);
  }
  return best;
}

int text_length(const char *s) {
  int n = 0;
  while (*s) {
    if (!key_token(&s)) next_char(&s);
    n++;
  }
  return n;
}

int gfx_number(const Font *f, int right, int y, unsigned v, uint16_t fg, uint16_t shadow) {
  char buf[12], *p = buf + sizeof buf;
  *--p = 0;
  do *--p = (char)('0' + v % 10); while (v /= 10);
  int x = right - text_width(f, p);
  gfx_text(f, x, y, p, fg, shadow);
  return x;
}
void gfx_large(const Image *im,const uint16_t *pal,int center,int bottom,int h,bool flash){
 int w=h*im->w/im->h;
 int ox=center-w/2,oy=bottom-h;
 const uint8_t*d=pixels(im);
 for(int j=imax(oy,cy0);j<imin(bottom,cy1);j++){
 const uint8_t*row=d+(j-oy)*im->h/h*image_stride(im);
 for(int i=imax(ox,cx0);i<imin(ox+w,cx1);i++){
 int p=texel(row,0,(i-ox)*im->w/w);
 if(p)*at(i,j)=flash?0xffff:pal[p];
 }}
}
void giant(const Image *im,const uint16_t *pal,int t){
 gfx_large(im,pal,160,183,px(im->h)+(t<15?t:15)*3,t==8);
}

/* The shield scrolls within the original tile, blending into the current LCD strip. */
void gfx_veil(const Image *im,int x,int y,int t){
 int left=px(x-im->w/2), top=px(y-im->h/2),w=px(im->w),h=px(im->h);
 const uint8_t *data=pixels(im);
 const uint16_t *palette=image_palette(im);
 for(int j=imax(top,cy0);j<imin(top+h,cy1);j++){
   int v=2*(j-top)/3;
   const uint8_t *row=data+v*image_stride(im);
   for(int i=imax(left,cx0);i<imin(left+w,cx1);i++){
     int u=(2*(i-left)/3+5*t)%im->w;
     int p=texel(row,0,u);
     if(p){uint16_t *dst=at(i,j);*dst=mix(*dst,palette[p]);}
   }
 }
}

/* Réserver la seconde moitié du tampon pendant la confirmation de sortie. */
void gfx_title_strip(bool restore) {
  eadk_rect_t rect={0,90,LCD_W,60};
  uint16_t *copy=fb+STRIP_PIXELS/2;
  if(!restore) eadk_display_pull_rect(rect,copy);
  else {
    eadk_display_push_rect(rect,copy);
    pc_present(copy,0,90,LCD_W,60);
  }
}
