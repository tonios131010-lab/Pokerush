/* Éléments d'interface communs aux écrans : badges de type et de statut, barre de PV, sprites de
 * Pokémon (palette chromatique comprise), fenêtres et fonds. Tout se dessine dans le rectangle en
 * cours de gfx_render (display.h). */
#ifndef WIDGETS_H
#define WIDGETS_H
#include <stdbool.h>
#include <stdint.h>
#include "assets.h"
#include "game/pokemon.h"
#include "gfx/display.h"

/* Palette commune. Les lettres restent contrastées sur les deux variantes de dialogue. */
#define INK_DARK RGB565(24, 44, 68)
#define INK_DARK_SHADOW RGB565(204, 220, 220)
#define INK_LIGHT RGB565(255, 255, 248)
#define INK_LIGHT_SHADOW RGB565(8, 24, 48)
#define INK_BLUE RGB565(16, 84, 168)
#define INK_RED RGB565(188, 44, 48)
#define INK_GREEN RGB565(8, 116, 88)
#define UI_NAVY RGB565(16, 36, 64)
#define UI_OCEAN RGB565(24, 64, 96)
#define UI_TEAL RGB565(8, 128, 136)
#define UI_AQUA RGB565(80, 224, 192)
#define UI_GOLD RGB565(255, 200, 56)
#define UI_ORANGE RGB565(240, 104, 32)
#define UI_CREAM RGB565(255, 244, 192)
#define UI_PAPER RGB565(248, 252, 240)
#define UI_TINT RGB565(224, 240, 232)
#define UI_MUTED RGB565(72, 100, 120)
#define UI_LINE RGB565(144, 180, 184)

/* Les images sont centrées sur le pixel de l'écran correspondant à (cx, cy). */
void ui_icon_at(uint16_t species, int cx, int cy);
void ui_portrait(uint16_t species, bool shiny, bool back, bool second, int cx, int cy);
void ui_mega(int x, int y);
void ui_cut(int x, int y, int w, int h, int r, uint16_t color);
void ui_panel(int x, int y, int w, int h, uint16_t color, uint16_t edge);
void ui_focus(int x, int y, int w, int h);
void ui_pointer(int x, int cy, uint16_t color);
void ui_oval(int cx, int cy, int rx, int ry, uint16_t color);
void ui_meter(int x, int y, int w, int value, int max);
int ui_fit(const Font *font, int x, int y, int width, const char *s, uint16_t fg, uint16_t shadow);
int ui_center(const Font *font, int x, int y, int width, const char *s, uint16_t fg, uint16_t shadow);

#define BADGE_H 10
/* Badge de type (couleur du type, nom court) ; renvoie sa largeur. */
int ui_type_badge(int x, int y, uint8_t type);
int ui_type_badge_width(uint8_t type);
/* Badge de type compact, trois lettres (cadres du duo) ; renvoie sa largeur. */
int ui_type_mini(int x, int y, uint8_t type);
/* Pastille de 5×7 de la couleur du type (listes d'attaques). */
void ui_type_dot(int x, int y, uint8_t type);
uint16_t ui_type_color(uint8_t type);
/* Les deux types d'une espèce côte à côte ; renvoie la largeur totale. */
int ui_types(int x, int y, uint16_t species);
/* Badge de statut (SOM, PSN, BRÛ, GEL, PAR, TOX), rien pour STATUS_NONE ; renvoie sa largeur. */
int ui_status_badge(int x, int y, uint8_t status);
/* Pastille d'efficacité (« x2 » en vert, « x0,5 » en orange…) pour une efficacité ×16 (0..64). */
int ui_eff_pill(int x, int y, uint8_t eff);
/* Barre de PV d'Émeraude (étiquette « PV » et barre de 48 px), 66×6. */
void ui_hpbar(int x, int y, uint16_t hp, uint16_t max);
/* Sprite de face ou de dos dans son cadre de 64×64 dont le coin haut gauche est (x, y). */
void ui_pokemon(uint16_t species, bool shiny, bool back, int x, int y);
/* La face du Pokémon, 2e image de son animation (la 1re s'il n'en a pas). */
void ui_pokemon_frame2(uint16_t species, bool shiny, int x, int y);
/* Icône des menus dans son cadre de 32×32. */
void ui_icon(uint16_t species, int x, int y);
/* Personnalisation (succès) : thème des menus (0..7) et boîte de dialogue claire. */
extern uint8_t ui_theme, ui_bubble;
#define THEME_COUNT 9
extern const char *const theme_names_fr[THEME_COUNT], *const theme_names_en[THEME_COUNT];
#define theme_names L(theme_names_fr, theme_names_en)
/* Boîte de dialogue (classique ou claire, selon ui_bubble) et les couleurs de son texte. */
void ui_dialog(int x, int y, int w, int h, uint16_t *ink, uint16_t *shadow);
/* Fenêtre standard d'Émeraude. */
void ui_window(int x, int y, int w, int h);
/* Fond des menus : rayures diagonales douces, teinte selon `hue` (0..3). */
void ui_background(int hue);
/* Bandeau de titre en haut de l'écran. */
void ui_title(const char *title);
/* Barre d'aide en bas de l'écran (« ←→ choisir · OK valider »), FOOTER_H de haut. */
#define FOOTER_H 11
void ui_footer(const char *help);
void ui_ball(int x, int y);
/* Pastille de couleur avec un texte blanc ; renvoie sa largeur. */
int ui_pill(int x, int y, const char *label, uint16_t color);
/* La couleur éclaircie aux deux tiers vers le blanc (fonds de cartes). */
uint16_t ui_pale(uint16_t c);
/* Cadre d'un pixel. */
void ui_frame(int x, int y, int w, int h, uint16_t c);
/* Texte coupé en lignes de `width` px au plus (aux espaces) ; renvoie le nombre de lignes. */
int ui_wrap(const Font *f, int x, int y, int width, const char *s, uint16_t fg, uint16_t shadow);
/* Pareil avec un interligne et un nombre de lignes au plus (la dernière finit par « … » si besoin). */
int ui_wrap_lines(const Font *f, int x, int y, int width, int line, int max, const char *s, uint16_t fg, uint16_t shadow);
/* Le nombre de lignes qu'occuperait le texte, sans le dessiner. */
int ui_wrap_count(const Font *f, int width, const char *s);
/* Petite étoile des Pokémon chromatiques (7×7). */
void ui_shiny_star(int x, int y);
/* Jauge horizontale (stats) : value sur max, w px. */
void ui_gauge(int x, int y, int w, int value, int max, uint16_t color);

#endif
