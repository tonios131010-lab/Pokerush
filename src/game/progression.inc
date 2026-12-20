static int counter_type(const Pokemon *p){
  const SpeciesInfo *s=sp_info(p->species);
  int best=-1,high=0;
  for(int t=0;t<NUM_TYPES;t++){
    if(t==TYPE_MYSTERY || is_type(s,t))continue;
    int score=0;
    for(int k=0;k<4;k++){
      const MoveInfo *m=&move_info[pokemon_move(p,k)];
      if(m->type==t && m->power>=60)score+=2;
    }
    for(int a=0;a<NUM_TYPES;a++){
      if(matchup(a,s)>4){
        if(type_effect(a,t)<EFF_NORMAL)score+=12;
        if(type_effect(a,t)==EFF_SUPER)score-=4;
      }
    }
    if(score>=12 && score>high){high=score;best=t;}
  }
  return best;
}
void trainer_power(Trainer *t,int power){
  if(t->wild || !t->team.count)return;
  int n=t->stage;
  uint32_t r=trainer_stage_seed(n,t->roll^0x54f19u);
  rng_next(&r);
  if(power==POWER_MEGA){
    if(n<=10)return;
    /* Some late rosters consist entirely of protected roles. Account for
       those skipped draws when targeting one actual Mega user in two. */
    if(!t->boss && !rng_percent(&r,n<50?25:68)){
      t->mega=false;
      for(int j=0;j<t->team.count;j++)if(item_info[t->team.mon[j].item].effect==ITEM_EFFECT_MEGA_STONE)t->team.mon[j].item=0;
      return;
    }
    if(t->mega)return;
    t->mega=true;assign_mega(t);
    if(!t->mega){
      int pick=-1,slot=-1;
      for(int i=t->team.count-2;i>0 && pick<0;i--){
        Pokemon *old=&t->team.mon[i];
        const SpeciesInfo *prior=sp_info(old->species);
        if(prior->legendary || (!t->boss && !optional_item(old)) ||
           item_info[old->item].effect==ITEM_EFFECT_FORM_ITEM)continue;
        int ability=pokemon_ability(old);
        bool essential=ability==ABILITY_DRIZZLE || ability==ABILITY_DROUGHT ||
                       ability==ABILITY_SAND_STREAM || ability==ABILITY_SNOW_WARNING;
        for(int k=0;k<4;k++){
          int id=pokemon_move(old,k);
          if(id && (id==t->opening || id==MOVE_TRICK_ROOM || id==MOVE_TAILWIND ||
            id==MOVE_BATON_PASS || id==MOVE_RAIN_DANCE || id==MOVE_SUNNY_DAY ||
            id==MOVE_SANDSTORM || id==MOVE_SNOWSCAPE))essential=true;
        }
        if(essential)continue;
        int seen=0;
        for(int j=0;j<NUM_BASE_SPECIES;j++){
          const SpeciesInfo *s=sp_info(j);
          if(!species_stone(j) || s->legendary || (n<50 && s->tier>2+n/12))continue;
          if((t->boss||t->archetype==ARCH_MONOTYPE) && !is_type(s,t->type))continue;
          if(!t->boss && (s->base[STAT_ATK]>s->base[STAT_SPA])!=(prior->base[STAT_ATK]>prior->base[STAT_SPA]))continue;
          if(contains(t->team.mon,t->team.count,j))continue;
          if(!rng_below(&r,++seen)){slot=i;pick=j;}
        }
      }
      if(pick>=0 && slot>=0){
        Pokemon p=trainer_build(pick,t->archetype,t->skill,false,&r);
        p.training=t->team.mon[slot].training;
        p.item=species_stone(pick);t->team.mon[slot]=p;t->mega=true;
      }
    }
    return;
  }
  t->mega=power!=POWER_Z || n>10;
  int choice=-1,seen=0,ace=-1;
  for(int i=0;i<t->team.count;i++){
    Pokemon *p=&t->team.mon[i];
    if(item_info[p->item].effect==ITEM_EFFECT_MEGA_STONE)p->item=0;
    if(power==POWER_MAX && n>10 && giant_id(p->species) &&
       rng_percent(&r,n<50?15:n<100?25:35) && !rng_below(&r,++seen))choice=i;
    if(power==POWER_MAX && t->boss && ((n==40 && p->species==SPECIES_CHARIZARD) ||
       (n==50 && p->species==SPECIES_SNORLAX)))ace=i;
    if(power==POWER_TERA && !tera_locked(p) && !rng_below(&r,++seen))choice=i;
  }
  if(ace>=0)choice=ace;
  if(power==POWER_MAX && choice>=0 && n>10)
    ensure_g_move(&t->team.mon[choice]);
  if(power==POWER_TERA && n>=20 && choice>=0 && rng_percent(&r,25)){
    Pokemon *p=&t->team.mon[choice];p->tera_choice=counter_type(p)+1;
  }
  if(power==POWER_Z && t->mega){
    for(int pass=0;pass<(t->boss?2:1);pass++){
      int best=-1,id=0,score=-1;
      for(int i=0;i<t->team.count;i++){
        Pokemon *p=&t->team.mon[i];
        /* Only repurpose a generic attacker when every flexible slot is taken. */
        bool berry=p->item==ITEM_SITRUS_BERRY;
        if(berry)for(int k=0;k<4;k++)if(pokemon_move(p,k)==MOVE_BELLY_DRUM)berry=false;
        int priority=optional_item(p)?3:
          (item_info[p->item].effect==ITEM_EFFECT_TYPE_BOOST || p->item==ITEM_ROCKY_HELMET ||
           p->item==ITEM_HEAVY_BOOTS || berry)?2:
          (p->item==ITEM_CHOICE_BAND || p->item==ITEM_CHOICE_SPECS)?1:
          p->item==ITEM_CHOICE_SCARF?0:-1;
        if(p->item>=ITEM_MAX_BAND || priority<0 || (pass && priority<3) ||
           (i==0 && t->opening && p->item))continue;
        int z=z_default(p);
        for(int k=ITEM_PIKANIUM_Z;k<=ITEM_GARDE_Z;k++)if(z_usable(p,k)){z=k;break;}
        if(!z_usable(p,z))continue;
        int value=sp_info(p->species)->tier+(z_spec(z)?20:0)+(p->item?0:8);
        int strongest=0;
        for(int k=0;k<4;k++){
          int move=pokemon_move(p,k);
          if(z_match(p,z,move) && move_info[move].power>strongest)strongest=move_info[move].power;
        }
        value+=strongest/10+priority*100;
        if(value>=score){score=value;best=i;id=z;}
      }
      if(best>=0)t->team.mon[best].item=id;
    }
  }
}
void path_offers(Run *run,Pokemon *offers,int won,uint32_t seed){
  if(won<10)return;
  int path=run_power(run);
  uint32_t r=trainer_stage_seed(won,seed^0x81ac23u);
  if(path==POWER_MAX){
    for(int j=0;j<DRAFT_COUNT;j++){
      Pokemon *p=&offers[j];
      if(!giant_id(p->species))continue;
      if(won<15)run->reward=1;
      if(rng_percent(&r,won<50?20:won<100?30:40))ensure_g_move(p);
    }
  }
  bool max=path==POWER_MAX && won==15 && !run->reward;
  bool stone=path==POWER_MEGA && run->reward && won>=10 && won<=12;
  if(!max && !stone)return;
  int slot=-1,pick=-1,seen=0;
  for(int j=0;j<DRAFT_COUNT;j++){
    Pokemon *p=&offers[j];
    if(stone && species_stone(p->species))return;
    if(max && giant_id(p->species)){ensure_g_move(p);return;}
    if(p->species!=SPECIES_CLAUDE_CODE && !sp_info(p->species)->legendary)slot=j;
  }
  for(int j=0;j<ROSTER_SIZE;j++){
    int sp=roster_species(j);
    if(!(max?giant_id(sp):species_stone(sp)) || sp_info(sp)->legendary || (!trainer_pre_evolutions && pre_evolution(sp)))continue;
    if(contains(run->team.mon,run->team.count,sp)||contains(offers,DRAFT_COUNT,sp))continue;
    if(!rng_below(&r,++seen))pick=sp;
  }
  if(slot>=0 && pick>=0){
    offers[slot]=trainer_build(pick,ARCH_BALANCED,PR_DRAFT_SKILL,false,&r);
    if(max)ensure_g_move(&offers[slot]);
  }
}
unsigned voucher(const Run *r){
  if(r->battle<100 || !(r->reward&16) || (run_power(r)==POWER_Z && r->reward!=31))return 0;
  return r->team.credit?r->team.credit*100:2000;
}
unsigned before_voucher(const Run *r,int id){
  if(id>=ITEM_NORMAL_TERA_SHARD && id<=ITEM_FAIRY_TERA_SHARD && !(r->reward&1))return 2000;
  return shop_price(id,r->battle);
}
uint32_t path_price(const Run *r,int id){
  unsigned price=before_voucher(r,id),credit=voucher(r);
  return price>credit?price-credit:0;
}
void spend_voucher(Run *r,int id){
  unsigned price=before_voucher(r,id),credit=voucher(r);
  if(!credit)return;
  unsigned left=credit>price?credit-price:0;
  r->team.credit=left/100;
  r->money+=left%100;
  if(!r->team.credit)r->reward=run_power(r)==POWER_Z?0:r->reward&15;
}
