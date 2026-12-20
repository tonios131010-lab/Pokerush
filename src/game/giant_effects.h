static void giant_effect(Battle *b,int a,int g){
  Side *us=side_of(b,a),*them=side_of(b,a^1);
  switch(g){
    case G_VINE_LASH:case G_CANNONADE:case G_WILDFIRE:case G_VOLCALITH:{
      uint8_t *timer=&them->residual[g==G_VOLCALITH?3:g-1];
      if(!*timer)*timer=4;
      return;
    }
    case G_STONESURGE:them->stealth_rock=true;return;
    case G_STEELSURGE:them->steel=true;return;
    case G_GRAVITAS:b->gravity=5;return;
    case G_RESONANCE:us->veil=item_effect(mon(b,a))==ITEM_EFFECT_LIGHT_CLAY?8:5;return;
    case G_WIND_RAGE:
      them->reflect=them->light_screen=them->veil=0;
      for(int i=0;i<2;i++){
        Side *s=&b->side[i];
        s->spikes=s->toxic_spikes=0;s->steel=s->stealth_rock=false;
      }
      b->terrain=b->terrain_turns=0;push(b,EV_TERRAIN,a,0);return;
    case G_GOLD_RUSH:if(!(a&1))b->coins++;break;
    case G_SWEETNESS:
      for(int j=0;j<us->count;j++)us->team[j].status=us->team[j].status_turns=0;
      break;
  }
  for(int q=0;q<npos(b);q++){
    Fighter *f=mon(b,q);
    Volatile *v=vol(b,q);
    if(!f->hp)continue;
    if(!foes(a,q)){
      if(g==G_CHI_STRIKE && v->chi<3)v->chi++;
      if(g==G_FINALE)heal(b,q,frac(f,6));
      if(g==G_SWEETNESS)push(b,EV_STATUS,q,STATUS_NONE);
      if(g==G_REPLENISH && !f->p.item && f->berry && rng_below(&b->rng,2)){
        f->p.item=f->berry;f->berry=0;f->item_lost=false;
        check_berry(b,q);cure_with_lum(b,q);
      }
      continue;
    }
    if((g==G_CUDDLE || g==G_MELTDOWN) && (ab(b,q)==ABILITY_AROMA_VEIL || partner(b,q,ABILITY_AROMA_VEIL)))continue;
    switch(g){
      case G_BEFUDDLE:give_status(b,q,((uint8_t[]){STATUS_POISON,STATUS_PARALYSIS,STATUS_SLEEP})[rng_below(&b->rng,3)],a);break;
      case G_STUN_SHOCK:give_status(b,q,rng_below(&b->rng,2)?STATUS_POISON:STATUS_PARALYSIS,a);break;
      case G_VOLT_CRASH:give_status(b,q,STATUS_PARALYSIS,a);break;
      case G_MALODOR:give_status(b,q,STATUS_POISON,a);break;
      case G_GOLD_RUSH:case G_SMITE:confuse(b,q);break;
      case G_TERROR:v->pinned=true;v->source=a;break;
      case G_FOAM_BURST:change_stage(b,q,STAGE_SPE,-2,true);break;
      case G_TARTNESS:change_stage(b,q,STAGE_EVA,-1,true);break;
      case G_CUDDLE:if(ab(b,q)!=ABILITY_OBLIVIOUS)v->love=a+1;break;
      case G_MELTDOWN:v->torment=1;break;
      case G_CENTIFERNO:case G_SANDBLAST:
        if(!v->bind){v->bind=4+rng_below(&b->rng,2);v->source=255;}break;
      case G_SNOOZE:if(!v->yawn&&!f->status&&!rng_below(&b->rng,2))v->yawn=2;break;
      case G_DEPLETION:
        for(int i=0;i<4;i++)if(v->last_move && pokemon_move(&f->p,i)==v->last_move)
          f->pp[i]=f->pp[i]>2?f->pp[i]-2:0;
        break;
    }
  }
}
