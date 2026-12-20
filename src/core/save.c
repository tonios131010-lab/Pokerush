#include "core/save.h"
#include <stddef.h>
#include <string.h>
#include "data.h"
#include "core/base64.h"
#include "platform/storage.h"

#define SAVE_VERSION 11
static const char *const files[SAVE_SLOTS] = {SAVE_FILE, "pokemon2.py", "pokemon3.py"};
static unsigned slot;
unsigned save_slot(void) { return slot; }
void save_select(unsigned index) { if (index < SAVE_SLOTS) slot = index; }

typedef struct PACKED {
  char magic[2]; /* "PR" */
  uint8_t version;
  Run run;
  RunStats stats;

  uint32_t check;       /* FNV-1a de tout ce qui précède */
} SaveBlob;
_Static_assert(sizeof(SaveBlob) == 140, "SaveBlob : 140 octets, 188 caractères en Base64");

static const char head[] = "SAVE_DATA = \"";
static const char tail[] = "\"\n";
#define B64 BASE64_LEN(sizeof(SaveBlob))
/* Contenu d'un script d'Epsilon : un octet d'état (1 = importable), le texte, un zéro final. */
#define FILE_LEN 211
_Static_assert(sizeof head + B64 + sizeof tail <= FILE_LEN, "script trop long");

static uint32_t fnv1a(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  while (n--) h = (h ^ *p++) * 16777619u;
  return h;
}

bool save_write(const Run *run, const RunStats *stats) {
  SaveBlob b;
  memset(&b, 0, sizeof b);
  b.magic[0] = 'P', b.magic[1] = 'R';
  b.version = SAVE_VERSION;
  b.run = *run;
  if (stats) b.stats = *stats;
  b.check = fnv1a(&b, offsetof(SaveBlob, check));

  /* Un fichier plus long (modifié à la main) garde sa taille, complété d'espaces : ainsi il n'a
   * jamais besoin de bouger, même s'il n'est pas le dernier. */
  static uint8_t file[512];
  uint32_t old, len = FILE_LEN;
  if (eadk_storage_read(files[slot], &old) && old > FILE_LEN && old <= sizeof file) len = old;
  uint8_t *p = file;
  *p++ = 1;
  memcpy(p, head, sizeof head - 1), p += sizeof head - 1;
  p += base64_encode((char *)p, &b, sizeof b);
  memcpy(p, tail, sizeof tail - 1), p += sizeof tail - 1;
  memset(p, ' ', (size_t)(file + len - 1 - p));
  file[len - 1] = 0;
  if(!eadk_storage_write(files[slot],file,len))return false;
  uint32_t actual;
  const uint8_t *saved=eadk_storage_read(files[slot],&actual);
  return saved && actual==len && !memcmp(saved,file,len);
}

/* Les champs qui serviront d'indices dans les tables doivent rester dans leurs bornes. */
static bool run_valid(const Run *r) {
  if (!r->battle || !r->team.count || r->team.count > TEAM_MAX) return false;
  if (run_difficulty(r->flags) > DIFF_HARD) return false;
  for (int i = 0; i < BAG_MAX; i++)
    if (r->bag[i] >= NUM_ITEMS) return false;
  for (int i = 0; i < r->team.count; i++) {
    const Pokemon *m = &r->team.mon[i];
    if (m->tera_choice>NUM_TYPES || m->tera_choice==TYPE_MYSTERY+1 || m->training >= training_unit(NUM_STATS) || training_sum(m) > TRAIN_TOTAL) return false;
    if (m->species >= NUM_SPECIES || (m->species >= NUM_BASE_SPECIES && m->species < DUEL_START) || m->nature >= NUM_NATURES || m->item >= NUM_ITEMS) return false;
    for (uint8_t k = 0; k < MOVES_MAX; k++)
      if (pokemon_move(m, k) >= NUM_MOVES) return false;
  }
  return true;
}

bool save_read(Run *run, RunStats *stats) {
  uint32_t len;
  const uint8_t *p = eadk_storage_read(files[slot], &len);
  if (!p) return false;
  const char *key = "SAVE_DATA = \"";
  uint32_t klen = (uint32_t)strlen(key), i = 0;
  while (i + klen < len && memcmp(p + i, key, klen)) i++;
  if (i + klen >= len) return false;
  const char *encoded = (const char *)p + i + klen;
  unsigned size = 0;
  while (i + klen + size < len && encoded[size] != '"') ++size;
  if (i + klen + size >= len || size != B64) return false;
  SaveBlob b;
  if (base64_decode((uint8_t *)&b,sizeof b,encoded,size) != (int)sizeof b ||
      b.magic[0]!='P' || b.magic[1]!='R' || b.version!=SAVE_VERSION ||
      b.check!=fnv1a(&b,offsetof(SaveBlob,check))) return false;
  if (!run_valid(&b.run)) return false;
  *run = b.run;
  if (stats) *stats = b.stats;
  return true;
}

/* Reprise distincte du palier de défaite, liée au contenu exact de celui-ci.
 * Une taille fixe évite de déplacer les scripts Python suivants. */
static const char *const resumes[SAVE_SLOTS]={"pr_reprise1.py","pr_reprise2.py","pr_reprise3.py"};
typedef struct PACKED {
  uint32_t anchor;
  Run run;
  RunStats stats;
  Preparation prep;
  uint32_t check;
} ResumeBlob;
#define RESUME_SIZE BASE64_LEN(sizeof(ResumeBlob))
static const char prefix[]="PR_RESUME = \"";
static bool anchor(uint32_t *hash) {
  uint32_t n;
  const uint8_t *p=eadk_storage_read(files[slot],&n);
  if(!p)return false;
  *hash=fnv1a(p,n);
  return true;
}
bool resume_write(const Run *r,const RunStats *st,const Preparation *prep){
  ResumeBlob b={0};
  uint32_t hash;
  if(!anchor(&hash))return false;
  b.anchor=hash; b.run=*r; b.stats=*st; b.prep=*prep;
  b.check=fnv1a(&b,offsetof(ResumeBlob,check));
  uint8_t buf[sizeof prefix+RESUME_SIZE+sizeof tail];
  buf[0]=1;
  memcpy(buf+1,prefix,sizeof prefix-1);
  base64_encode((char*)buf+sizeof prefix,&b,sizeof b);
  memcpy(buf+sizeof prefix+RESUME_SIZE,tail,sizeof tail);
  if(!eadk_storage_write(resumes[slot],buf,sizeof buf))return false;
  uint32_t n;
  const uint8_t *p=eadk_storage_read(resumes[slot],&n);
  return p && n==sizeof buf && !memcmp(buf,p,n);
}
bool resume_read(Run *r,RunStats *st,Preparation *prep){
  uint32_t hash,n;
  if(!anchor(&hash))return false;
  const uint8_t *p=eadk_storage_read(resumes[slot],&n);
  if(!p || n<sizeof prefix+RESUME_SIZE+1 || memcmp(p+1,prefix,sizeof prefix-1))return false;
  ResumeBlob b;
  if(base64_decode(&b,sizeof b,(const char*)p+sizeof prefix,RESUME_SIZE)!=sizeof b ||
     b.anchor!=hash || b.check!=fnv1a(&b,offsetof(ResumeBlob,check)) ||
     !run_valid(&b.run) || b.stats.seed!=st->seed || b.prep.open>1) return false;
  if(b.prep.won && next_round(b.prep.won)!=b.run.battle)return false;
  if(b.prep.open){
    Run test=b.run;
    test.team.count=DRAFT_COUNT;
    memcpy(test.team.mon,b.prep.offers,sizeof b.prep.offers);
    if(!b.prep.won || !run_valid(&test))return false;
  }
  *r=b.run; *st=b.stats; *prep=b.prep;
  return true;
}
bool resume_clear(void){
  uint32_t n;
  if(!eadk_storage_read(resumes[slot],&n))return true;
  Run empty={0}; RunStats stats={0}; Preparation prep={0};
  return resume_write(&empty,&stats,&prep);
}
