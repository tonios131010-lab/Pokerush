/* Each Tera starter converts a weakness into a resistance or immunity. */
static const struct {uint16_t sp; uint8_t type;} tera_starts[]={
 {SPECIES_DRAGONITE,TYPE_STEEL},{SPECIES_GARCHOMP,TYPE_FIRE},
 {SPECIES_GENGAR,TYPE_NORMAL},{SPECIES_TYRANITAR,TYPE_GHOST},
 {SPECIES_SCIZOR,TYPE_WATER},{SPECIES_GYARADOS,TYPE_GROUND},
 {SPECIES_HYDREIGON,TYPE_STEEL},{SPECIES_VOLCARONA,TYPE_GROUND},
 {SPECIES_CORVIKNIGHT,TYPE_DRAGON},{SPECIES_FERROTHORN,TYPE_FIRE},
 {SPECIES_LUCARIO,TYPE_FLYING},{SPECIES_GARDEVOIR,TYPE_NORMAL},
 {SPECIES_BLASTOISE,TYPE_GRASS},{SPECIES_GRENINJA,TYPE_POISON},
 {SPECIES_CHARIZARD,TYPE_STEEL},{SPECIES_VENUSAUR,TYPE_WATER},
 {SPECIES_SNORLAX,TYPE_GHOST},{SPECIES_AZUMARILL,TYPE_GROUND}
};
int starter_signature(int species){
  Pokemon p={.species=species};
  for(int id=ITEM_PIKANIUM_Z;id<=ITEM_GARDE_Z;id++)
    if(z_match(&p,id,z_spec(id)->move))return id;
  return 0;
}
static int strategic_type(int sp){
  for(unsigned j=0;j<COUNT(tera_starts);j++)if(tera_starts[j].sp==sp)return tera_starts[j].type;
  return -1;
}
static void ensure_move(Pokemon *p,int move){
  if(!move)return;
  int slot=3;
  for(int j=0;j<4;j++){
    int m=pokemon_move(p,j);
    if(move==m)return;
    if(!m){slot=j;break;}
    if(move_is_status(&move_info[m]))slot=j;
  }
  pokemon_set_move(p,slot,move);
}
static bool ensure_g_move(Pokemon *p){
  p->gmax=1;
  const SpeciesInfo *s=sp_info(p->species);
  int best=0;
  for(int j=0;j<s->learn_cnt;j++){
    int m=species_learnset(s,j);
    if(m!=MOVE_TERA_BLAST && giant_move(p,move_info[m].type) && !move_is_status(&move_info[m])
       && (!best||move_info[m].power>move_info[best].power))best=m;
  }
  ensure_move(p,best);
  if(!best)p->gmax=0;
  return best!=0;
}
void power_starters(uint32_t seed,int power,Pokemon out[3]){
  uint32_t r=trainer_stage_seed(1,seed^0x54f19u);
  unsigned count=0;
  for(int i=0;i<ROSTER_SIZE;i++){
    int sp=roster_species(i);
    if(!(power==POWER_MAX?giant_id(sp):power==POWER_Z?starter_signature(sp):
       power==POWER_MEGA?species_stone(sp):strategic_type(sp)>=0))continue;
    int pos=count<3?count:rng_below(&r,count+1);
    count++;
    if(pos<3)out[pos].species=sp;
  }
  for(int j=0;j<3;j++){
    int pos=j+rng_below(&r,3-j),sp=out[pos].species;
    out[pos].species=out[j].species;
    Pokemon p=trainer_build(sp,ARCH_BALANCED,PR_STARTER_SKILL,false,&r);
    p.shiny=!rng_below(&r,PR_SHINY_START);
    if(power==POWER_Z)ensure_move(&p,z_spec(starter_signature(sp))->move);
    if(power==POWER_MAX){ensure_g_move(&p);p.gmax=0;p.starter_g=1;}
    if(power==POWER_TERA)p.tera_choice=strategic_type(sp)+1;
    /* Preserve signature moves and offer one usable counter for the opening duel. */
    int base=pre_evolution(sp)?2*STARTER_COUNT:0;
    bool covered=false;
    for(int k=0;k<4;k++){
      int id=pokemon_move(&p,k);
      if(!id || move_is_status(&move_info[id]) || move_info[id].effect==EFFECT_EXPLODE)continue;
      for(int q=0;q<STARTER_COUNT;q++)
        covered|=matchup(move_info[id].type,sp_info(starter_at(base+q)))>4;
    }
    if(!covered){
      const SpeciesInfo *info=sp_info(sp);
      int best=0,slot=-1;
      p.gmax=power==POWER_MAX;
      for(int k=0;k<4;k++){
        int id=pokemon_move(&p,k);
        if(power==POWER_Z && id==z_spec(starter_signature(sp))->move)continue;
        if(p.gmax && giant_move(&p,move_info[id].type) && !move_is_status(&move_info[id]))continue;
        slot=k;
      }
      p.gmax=0;
      for(int k=0;k<info->learn_cnt;k++){
        int id=species_learnset(info,k);
        const MoveInfo *mv=&move_info[id];
        if(id==MOVE_TERA_BLAST || mv->power<40 || mv->effect==EFFECT_EXPLODE || move_is_status(mv))continue;
        for(int q=0;q<STARTER_COUNT;q++)
          if(matchup(mv->type,sp_info(starter_at(base+q)))>4 && (!best || mv->power>move_info[best].power))best=id;
      }
      if(best && slot>=0)pokemon_set_move(&p,slot,best);
    }
    out[j]=p;
  }
}
