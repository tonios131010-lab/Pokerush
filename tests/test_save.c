/* Tests de la sauvegarde sur PC (make test) : Base64, fichiers d'Epsilon, pokemon.py.
 * Le système de fichiers est celui du simulateur (sim/eadk_host.c), neuf à chaque test. */
#include <stdio.h>
#include <string.h>
#include "core/base64.h"
#include "core/save.h"
#include "core/dex.h"
#include "data.h"
#include "platform/storage.h"

uint8_t *sim_storage_area(uint32_t *size);

static int failures;
#define CHECK(c)                                                        \
  do {                                                                  \
    if (!(c)) printf("ECHEC ligne %d : %s\n", __LINE__, #c), failures++; \
  } while (0)

static void fresh_storage(void) {
  uint32_t size;
  uint8_t *s = sim_storage_area(&size);
  memset(s, 0, size); /* (après le premier appel : le fichier storage.bin n'est plus relu) */
}

static Run sample_run(void) {
  Run r;
  memset(&r, 0, sizeof r);
  r.seed = 0xDEADBEEF;
  r.battle = 37;
  r.bag[0] = 5;
  r.team.count = 3;
  for (int i = 0; i < 3; i++) {
    r.team.mon[i].species = (uint8_t)(10 * i + 1);
    r.team.mon[i].nature = (uint8_t)(3 + i);
    pokemon_set_move(&r.team.mon[i], 0, 100 + i);
    pokemon_set_move(&r.team.mon[i], 3, 511);
    r.team.mon[i].item = ITEM_CORNERSTONE_MASK; /* indice 246 dans les fichiers historiques */
    r.team.mon[i].shiny = i == 1;
  }
  return r;
}

static void test_base64(void) {
  char out[16];
  CHECK(base64_encode(out, "Man", 3) == 4 && !memcmp(out, "TWFu", 4));
  CHECK(base64_encode(out, "Ma", 2) == 4 && !memcmp(out, "TWE=", 4));
  CHECK(base64_encode(out, "M", 1) == 4 && !memcmp(out, "TQ==", 4));
  for (uint32_t n = 0; n < 10; n++) {
    uint8_t in[10], back[10];
    for (uint32_t i = 0; i < n; i++) in[i] = (uint8_t)(i * 77 + 3);
    char text[16];
    uint32_t len = base64_encode(text, in, n);
    CHECK(len == BASE64_LEN(n));
    CHECK(base64_decode(back, sizeof back, text, len) == (int32_t)n && !memcmp(in, back, n));
  }
  uint8_t b[4];
  CHECK(base64_decode(b, sizeof b, "TW#u", 4) < 0);
  CHECK(base64_decode(b, sizeof b, "TWF", 3) < 0);
  CHECK(base64_decode(b, 2, "TWFu", 4) < 0);
}

static void test_storage(void) {
  fresh_storage();
  uint32_t len;
  CHECK(!eadk_storage_read("a.py", &len));
  CHECK(eadk_storage_write("a.py", "\1x=1\n", 6));
  CHECK(eadk_storage_write("b.py", "\1y=2\n", 6));
  const uint8_t *p = eadk_storage_read("a.py", &len);
  CHECK(p && len == 6 && !memcmp(p, "\1x=1\n", 6));
  CHECK(eadk_storage_write("a.py", "\1x=9\n", 6));             /* même taille, au milieu : sur place */
  CHECK(!eadk_storage_write("a.py", "\1x=10\n", 7));           /* autre taille, au milieu : refusé */
  CHECK(eadk_storage_write("b.py", "\1y=200\n", 8));           /* le dernier peut grandir */
  CHECK(eadk_storage_write("b.py", "\1y\n", 4));               /* et rétrécir */
  p = eadk_storage_read("a.py", &len);
  CHECK(p && len == 6 && !memcmp(p, "\1x=9\n", 6));
  p = eadk_storage_read("b.py", &len);
  CHECK(p && len == 4 && !memcmp(p, "\1y\n", 4));
  uint32_t size;
  uint8_t *s = sim_storage_area(&size);
  uint32_t end = (uint32_t)(p + len - s);
  CHECK(s[end] == 0 && s[end + 1] == 0 && s[end + 2] == 0 && s[end + 3] == 0); /* fin propre */
  static uint8_t big[40000];
  CHECK(!eadk_storage_write("c.py", big, UINT32_MAX));
  CHECK(!eadk_storage_write("c.py", big, sizeof big)); /* plein : refusé, rien n'est abîmé */
  CHECK(eadk_storage_read("b.py", &len) && len == 4);
}

static void test_save(void) {
  fresh_storage();
  Run in = sample_run(), out;
  memset(&out, 0, sizeof out);
  CHECK(!save_read(&out, NULL));
  static const char old[] = "\1SAVE_DATA = \"UFIE776t3iUABQAAAAAAAAABkAEAAP7bDwuUASAA/tsTFZgBAAD+2xcAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAADAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAiTTTh\"\n";
  CHECK(eadk_storage_write(SAVE_FILE, old, sizeof old));
  CHECK(!save_read(&out,NULL));
  CHECK(next_round(1023)==1024 && next_round(65535)==65406);
  fresh_storage();
  in.bag[0]=ITEM_MAX_SPD;
  in.team.mon[1].gmax=1;
  in.team.mon[0].item=ITEM_ZARD_Z;
  in.money = 23751;
  in.team.mon[1].training = 32 + 32*33 + 2*33*33;
  in.battle = 1024;
  in.trainer_seed = 0xabcdef01;
  CHECK(save_write(&in, NULL) && save_read(&out, NULL) && !memcmp(&in,&out,sizeof in));
  in.bag[1] = NUM_ITEMS;
  CHECK(save_write(&in, NULL) && !save_read(&out, NULL));
  in = sample_run();
  CHECK(save_write(&in, NULL));
  CHECK(eadk_storage_write("apres.py", "\1z=3\n", 6)); /* pokemon.py n'est plus le dernier */
  CHECK(save_write(&in, NULL));                               /* même taille : réécrit sur place */
  CHECK(save_read(&out, NULL) && !memcmp(&in, &out, sizeof in));
  CHECK(out.team.mon[1].species == 11 && pokemon_move(&out.team.mon[2], 0) == 102 && out.team.mon[1].shiny && out.battle == 37);

  uint32_t len;
  const uint8_t *p = eadk_storage_read(SAVE_FILE, &len);
  CHECK(p && p[0] == 1 && p[len - 1] == 0 && !memcmp(p + 1, "SAVE_DATA = ", 12));
  printf("pokemon.py (%u octets) :\n%s\n", (unsigned)len, (const char *)p + 1);

  /* Un caractère abîmé : la somme de contrôle le voit. */
  uint8_t *q = (uint8_t *)p + len - 20;
  uint8_t keep = *q;
  *q = *q == 'A' ? 'B' : 'A';
  CHECK(!save_read(&out, NULL));
  *q = keep;
  CHECK(save_read(&out, NULL));

  /* Une sauvegarde cohérente pour la somme de contrôle mais pas pour le jeu : refusée. */
  Run bad = in;
  bad.team.mon[0].gmax=2;
  CHECK(save_write(&bad,NULL) && !save_read(&out,NULL));
  bad=in;
  bad.team.mon[0].training = 32 + 32*33 + 3*33*33;
  CHECK(save_write(&bad,NULL) && !save_read(&out,NULL));
  bad=in;
  bad.bag[0] = NUM_ITEMS;
  CHECK(save_write(&bad, NULL) && !save_read(&out, NULL));
  bad = in;
  bad.flags = 3 << RUN_DIFF_SHIFT;
  CHECK(save_write(&bad, NULL) && !save_read(&out, NULL));
  bad = in;
  bad.team.mon[0].species = NUM_SPECIES-1;
  CHECK(save_write(&bad,NULL) && save_read(&out,NULL) && out.team.mon[0].species==NUM_SPECIES-1);
  bad.team.mon[0].species = NUM_SPECIES;
  CHECK(save_write(&bad, NULL) && !save_read(&out, NULL));
  bad = in;
  bad.team.count = 0;
  CHECK(save_write(&bad, NULL) && !save_read(&out, NULL));
  bad = in;
  bad.team.mon[2].species = NUM_BASE_SPECIES; /* une forme Méga ne se sauvegarde jamais */
  CHECK(save_write(&bad, NULL) && !save_read(&out, NULL));
  bad=in;pokemon_set_move(&bad.team.mon[0],1,NUM_MOVES);
  CHECK(save_write(&bad,NULL) && !save_read(&out,NULL));
  for(int k=0;k<4;k++)pokemon_set_move(&in.team.mon[0],k,NUM_MOVES-1-k);
  CHECK(save_write(&in,NULL) && save_read(&out,NULL));
  for(int k=0;k<4;k++)CHECK(pokemon_move(&out.team.mon[0],k)==NUM_MOVES-1-k);
  for(unsigned i=0;i<NUM_MOVES;i++){
    Pokemon p={0};
    for(int k=0;k<4;k++)pokemon_set_move(&p,k,(i+17*k)%NUM_MOVES);
    for(int k=0;k<4;k++)CHECK(pokemon_move(&p,k)==(i+17*k)%NUM_MOVES);
  }
  RunStats stats = {.turns=721, .taken=98012, .uses=29}, readback;
  for (int i=1;i<SAVE_SLOTS;i++) {
    save_select(i);
    CHECK(!save_read(&out,NULL));
    Run other=in;
    other.flags = (other.flags & 31) | (i<<5);
    other.battle=100+i;
    CHECK(save_write(&other,&stats));
  }
  save_select(1);
  CHECK(save_read(&out,&readback) && out.battle==101 && run_power(&out)==1);
  CHECK(!memcmp(&stats,&readback,sizeof stats));
  save_select(0);
  CHECK(save_read(&out,NULL) && !memcmp(&out,&in,sizeof in));
  /* Un fichier rallongé à la main, au milieu des autres : il garde sa taille. */
  fresh_storage();
  static uint8_t edited[300];
  memset(edited, '#', sizeof edited);
  edited[0] = 1, edited[299] = 0;
  CHECK(eadk_storage_write(SAVE_FILE, edited, sizeof edited));
  CHECK(eadk_storage_write("apres.py", "\1z=3\n", 6));
  CHECK(!save_read(&out, NULL));
  CHECK(save_write(&in, NULL) && save_read(&out, NULL) && !memcmp(&in, &out, sizeof in));
  CHECK(eadk_storage_read(SAVE_FILE, &len) && len == 300);
}

static void test_dex(void) {
  fresh_storage();
  dex_load();
  CHECK(dex.singles && !dex.no_pre);
  unsigned char blob[443]={'P','D',2};
  for(int j=0;j<3;j++) blob[3+128*j+75]=1;
  blob[3+384]=52;
  uint32_t hash=2166136261u;
  for(unsigned i=0;i<439;i++) hash=(hash^blob[i])*16777619u;
  memcpy(blob+439,&hash,4);
  char file[680]="\1# PokeRush : carnet des POKeMON, ne pas modifier.\nDEX = \"";
  size_t len=strlen(file);
  len+=base64_encode(file+len,blob,sizeof blob);
  strcpy(file+len,"\"\n");
  CHECK(eadk_storage_write(DEX_FILE,file,len+3));
  CHECK(eadk_storage_write("after.py","\1a=1\n",6));
  dex_load();
  CHECK(dex.best==52 && !dex.singles && dex_has(dex.shiny,600));
  dex.no_pre=1;
  dex_own(NUM_SPECIES-1,true);
  CHECK(dex_save());
  dex_load();
  CHECK(dex.no_pre && dex_has(dex.owned,600) && dex_has(dex.shiny,NUM_SPECIES-1) && dex_count(dex.owned)==2);
}

int main(void) {
  test_dex();
  test_base64();
  test_storage();
  test_save();
  printf(failures ? "%d test(s) en échec\n" : "Tous les tests passent.\n", failures);
  return failures != 0;
}
