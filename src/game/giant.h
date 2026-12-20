/* One-based indices match the image pairs emitted by convert_assets.py. */
enum { G_NONE,
#define G(sp,t,m,fr,desc,en) G_##m,
#include "game/gmax.inc"
#undef G
};
static const struct {uint16_t species; uint8_t type; const char *fr,*desc,*en;} giants[]={
 {0},
#define G(sp,t,m,fr,desc,en) {SPECIES_##sp,TYPE_##t,fr,desc,en},
#include "game/gmax.inc"
#undef G
};
int giant_id(int species){
  for(int i=1;i<34;i++)if(giants[i].species==species)return i;
  return 0;
}
int giant_move(const Pokemon *p,int type){
  int i=p->gmax?giant_id(p->species):0;
  return giants[i].type==type?i:0;
}
const char *giant_name(int id,int desc){
  return lang?giants[id].en:desc?giants[id].desc:giants[id].fr;
}
static bool ignores(int g){return g>=G_DRUM_SOLO && g<=G_HYDROSNIPE;}
