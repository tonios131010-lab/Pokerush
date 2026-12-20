/* One voucher is reserved for a team without a mega stone user. */
static void claim_stone(void){
  if(run_power(&run)!=POWER_MEGA || !(run.reward&1) || quit)return;
  uint16_t options[32];int n=0;
  for(int id=1;id<ITEM_MAX_BAND && n<32;id++){
    if(item_info[id].effect!=ITEM_EFFECT_MEGA_STONE)continue;
    for(int j=0;j<run.team.count;j++)if(mega_form(run.team.mon[j].species,id)>=0){
      options[n++]=id;break;
    }
  }
  if(!n)return;
  int i=screen_items(L("Gemme offerte","Free Mega Stone"),options,n,&quit);
  if(i>=0 && store_loot(options[i]))run.reward&=~1u;
}
static void unlock_path(void){
  run.flags|=RUN_MEGA;
  int power=run_power(&run);
  if(power==POWER_MEGA){
    run.reward=1;
    claim_stone();
  }else if(power==POWER_MAX){

    for(int j=0;j<run.team.count;j++){
      Pokemon *p=&run.team.mon[j];
      if(p->starter_g && giant_id(p->species)){p->starter_g=0;p->gmax=1;}
    }
    if(!quit)store_loot(ITEM_MAX_ATK);
  }else if(power==POWER_TERA){
  }else{
    int id=run.reward?ITEM_PIKANIUM_Z+run.reward-1:0;
    run.reward=0;
    uint16_t ids[43];int n=0;
    if(z_spec(id))ids[n++]=id;
    for(int k=ITEM_NORMALIUM_Z;k<=ITEM_GARDE_Z;k++){
      if(k==id)continue;
      for(int j=0;j<run.team.count;j++)if(z_usable(&run.team.mon[j],k)){ids[n++]=k;break;}
    }
    if(n){
      int i=screen_items(L("Cristal offert","Free Z-Crystal"),ids,n,&quit);
      if(!quit && !store_loot(ids[i<0?0:i]) && z_spec(id))run.reward=id-ITEM_PIKANIUM_Z+1;
    }
  }
}
static void toggle_factor(void){
  int i=screen_team(L("Facteur Gigamax","Gigantamax factor"),&run.team,&quit);
  if(i<0)return;
  Pokemon *p=&run.team.mon[i];
  if(!p->gmax && !p->g_pause){menu_message(L("Aucun facteur G acquis.","No G factor yet."),&quit);return;}
  if(menu_confirm(p->gmax?L("Revenir au Dynamax ?","Use regular Max?"):L("Réactiver le Gigamax ?","Restore G-Max?"),&quit)){
    p->gmax=!p->gmax;p->g_pause=!p->gmax;
  }
}
static unsigned evolution_count;
static void evolve_team(void){
  static const uint16_t paths[][2]={
#include "game/evolutions.inc"
  };
  if(!trainer_pre_evolutions)return;
  for(int j=0;j<run.team.count && !quit;j++){
    Pokemon *p=&run.team.mon[j];
    if(!pre_evolution(p->species))continue;
    uint16_t ids[12];const char *names[12];int n=0;
    for(unsigned i=0;i<sizeof paths/sizeof paths[0] && n<12;i++){
      int sp=paths[i][1];
      if(paths[i][0]!=p->species || (sp>=NUM_BASE_SPECIES && sp<DUEL_START))continue;
      ids[n]=sp;names[n++]=species_name(sp);
    }
    if(!n)continue;
    char prompt[96];
    strcat(strcat(strcpy(prompt,species_name(p->species)),L(" peut évoluer."," can evolve.")),L(" Évoluer ?"," Evolve?"));
    if(!menu_confirm(prompt,&quit))continue;
    int k=n==1?0:menu_list_desc(L("Évolution","Evolution"),names,NULL,n,1,&quit);
    if(k<0)continue;
    Pokemon next=*p;
    next.species=ids[k];
    if(!species_info[next.species].ability1)next.ability=0;
    if((p->gmax || p->g_pause || p->starter_g) && !giant_id(next.species)){
      if(!menu_confirm(L("Le facteur G sera perdu. Continuer ?","G factor will be lost. Continue?"),&quit))continue;
      next.gmax=next.g_pause=next.starter_g=0;
    }
    int signature=starter_signature(p->species);
    if(signature && run_power(&run)==POWER_Z && !z_usable(&next,signature) &&
       !menu_confirm(L("Signature Z perdue. Continuer ?","Lose Z signature?"),&quit))continue;
    /* Carry inherited moves forward only after identifying them. */
    bool valid=true,inherited=false;
    const SpeciesInfo *form=pokemon_species(&next);
    for(int q=0;q<4;q++){
      int id=pokemon_move(&next,q);
      if(!id || id==MOVE_TERA_BLAST)continue;
      if(id>=NUM_MOVES){valid=false;break;}
      bool learnable=false;
      for(int l=0;l<form->learn_cnt;l++)learnable|=species_learnset(form,l)==id;
      if(!learnable)inherited=true;
    }
    if(!valid || (inherited && !menu_confirm(L("Attaque héritée non réapprenable. La garder et évoluer ?","Inherited move cannot be relearned. Keep it and evolve?"),&quit)))continue;
    if((next.item && (item_info[next.item].effect==ITEM_EFFECT_FORM_ITEM ||
       item_info[next.item].effect==ITEM_EFFECT_MEGA_STONE || z_usable(p,p->item))) &&
       item_form(next.species,next.item)<0 && mega_form(next.species,next.item)<0 && !z_usable(&next,next.item)){
      if(!store_loot(next.item))continue;
      next.item=0;
    }
    *p=next;dex_own(p->species,p->shiny);
    evolution_count++;
  }
}
static void boss_bonus(void){
  int id=ITEM_LEFTOVERS;
  for(int k=0;k<run.team.count;k++){
    int candidate=species_form_item(run.team.mon[k].species,&rng);
    if(candidate && candidate!=run.team.mon[k].item){id=candidate;break;}
  }
  if((run.reward&16) || (run_power(&run)==POWER_Z && run.reward)){store_loot(id);return;}
  const char *names[]={item_names[id],L("Bon de 2 000 P","2,000 P voucher")};
  int c=menu_list_desc(L("Récompense du boss","Boss reward"),names,NULL,2,1,&quit);
  if(!quit && c==0)store_loot(id);
  if(!quit && c==1)run.reward=run_power(&run)==POWER_Z?31:run.reward|16;
}
