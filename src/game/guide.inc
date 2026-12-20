int guide_path;
typedef struct {
  const Pokemon *p,*other;
  const Battle *battle;
  const Trainer *foe;
  const char *winner;
  const Run *run;
  int path,page;
  unsigned gain,won,achievements,evolved;
} Guide;
static void line(int x,int y,int w,const char *label,int ink){
  ui_fit(&font_small,x,y-3,w,label,ink,INK_DARK_SHADOW);
}
static const char *path_name(int path){
  return path==POWER_MAX?"Dynamax":path==POWER_Z?L("Attaque Z","Z-Move"):path==POWER_MEGA?L("Méga","Mega"):L("Téra","Tera");
}
static const char *path_note(const Pokemon *p,int path){
  if(path==POWER_MAX)return p->gmax?"Gigamax":p->g_pause?L("G en pause","G paused"):p->starter_g?L("G après 10","G after 10"):giant_id(p->species)?L("Maxi Soupe","Max Soup"):"Dynamax";
  if(path==POWER_TERA)return tera_type(p)==TYPE_MYSTERY?L("Stellaire","Stellar"):type_names[tera_type(p)];
  if(path==POWER_MEGA)return species_stone(p->species)?item_names[species_stone(p->species)]:"-";
  int id=starter_signature(p->species);
  if(z_usable(p,p->item))id=p->item;
  return id?item_names[id]:L("Cristal de type","Type crystal");
}
static void card_box(int,int,int,int,int);
static void card_tab(int,int,int,const char*);
static void card_art(int,int,int);
static void guide_card(const Guide *g){
  const Pokemon *p=g->p;
  int power=g->path,sp=p->species,id=starter_signature(sp);
  ui_title(species_name(sp));
  card_tab(146,1,62,g->page?"2 / 2":"1 / 2");
  if(g->page){
    card_tab(6,21,201,L("CAPACITÉS           PUI.  PRÉ.","MOVES              POW.  ACC."));
    for(int k=0;k<4;k++){
      int m=pokemon_move(p,k),y=40+14*k;
      card_box(6,y-3,201,12,UI_PAPER);
      if(!m)continue;
      ui_type_mini(10,y-2,move_info[m].type);
      line(38,y,103,move_name(m),INK_DARK);
      if(move_info[m].power)small_num(162,y,move_info[m].power,INK_BLUE);
      if(move_info[m].accuracy)small_num(199,y,move_info[m].accuracy,INK_BLUE);
    }
    const SpeciesInfo *s=pokemon_species(p);
    card_box(6,94,201,50,UI_PAPER);
    for(int row=0;row<2;row++){
      int types[NUM_TYPES],count=0;
      int x=68,y=98+15*row;
      small(10,y,row?L("Résiste","Resists"):L("Faible","Weak"),row?INK_GREEN:INK_RED);
      for(int a=0;a<NUM_TYPES;a++){
        int e=type_effect(a,s->type1),b=s->type1==s->type2?2:type_effect(a,s->type2);
        if(row?(!e||!b||e+b<4):(e && b && e+b>4))types[count++]=a;
      }
      for(int k=0;k<count;k++){
        if(count>6){ui_type_dot(x,y,types[k]);x+=9;}
        else x+=ui_type_mini(x,y,types[k])+2;
      }
    }
    static const uint16_t evo[][2]={
#include "game/evolutions.inc"
    };
    int x=70;
    small(10,130,L("Évolue","Evolves"),UI_OCEAN);
    for(unsigned i=0;i<sizeof evo/sizeof *evo && x<197;i++)
      if(evo[i][0]==sp){ui_icon_at(evo[i][1],x,134);x+=18;}
    if(x==70)small(x,130,"-",UI_MUTED);
    return;
  }
  card_box(5,21,204,50,UI_PAPER);ui_cut(9,24,51,44,4,RGB565(192,224,248));
  card_box(5,76,204,68,UI_PAPER);
  int stone=species_stone(sp);
  int mega=power==POWER_MEGA && stone?mega_form(sp,stone):-1;
  Pokemon form=*p;
  if(mega>=0){form.species=mega;form.ability=0;}
  if(power==POWER_MAX && giant_id(sp))
    gfx_stamp(&gmax_images[2*(giant_id(sp)-1)],NULL,NULL,34,48,-1);
  else ui_portrait(form.species,p->shiny,false,false,34,48);
  ui_types(65,24,form.species);
  line(65,40,139,ability_names[pokemon_ability(&form)],INK_BLUE);
  ui_wrap_lines(&font_small,65,49,139,11,2,ability_descs[pokemon_ability(&form)],INK_DARK,INK_DARK_SHADOW);
  ui_cut(10,79,194,15,2,UI_TINT);
  card_art((int[]){ART_MEGA,ART_TERA,ART_MAX,ART_Z}[power],21,86);
  line(36,82,58,path_name(power),UI_OCEAN);
  line(96,82,106,path_note(p,power),INK_DARK);
  if(power==POWER_MEGA){
    stats_grid(&form,13,99,63);
    line(12,125,186,mega>=0?L("Gemme après le boss 10","Stone after boss 10"):L("Pas de forme Méga","No Mega form"),INK_BLUE);
  }else if(power==POWER_Z && id){
    const ZSpec *z=z_spec(id);
    line(12,96,188,move_name(z->move),INK_BLUE);
    line(12,110,188,L(z->fr,z->en),INK_GREEN);
    line(12,126,188,z_usable(p,id)?L("Cristal requis après le boss 10","Crystal needed after boss 10"):L("Attaque à apprendre","Move needed"),UI_MUTED);
  }else if(power==POWER_MAX && giant_id(sp)){
    form.gmax=1;
    int m=0;
    for(int t=0;t<NUM_TYPES && !m;t++)m=giant_move(&form,t);
    if(m){line(12,96,188,giant_name(m,0),INK_BLUE);line(12,110,188,giant_name(m,1),INK_GREEN);}
    line(12,126,188,p->starter_g?L("Gigamax après le boss 10","G-Max after boss 10"):path_note(p,power),UI_MUTED);
  }else if(power==POWER_TERA){
    const SpeciesInfo *s=pokemon_species(p);
    line(12,98,190,L("Faiblesses neutralisées","Weaknesses covered"),INK_BLUE);
    int x=12;
    for(int a=0;a<NUM_TYPES;a++){
      int e=type_effect(a,s->type1),b=s->type1==s->type2?2:type_effect(a,s->type2);
      if(e && b && e+b>4 && type_effect(a,tera_type(p))<=EFF_NORMAL){
        if(x<165)x+=ui_type_badge(x,115,a)+3;
      }
    }
    if(x==12)small(x,116,"-",UI_MUTED);
  }else ui_wrap_lines(&font_small,12,95,183,12,3,power==POWER_MAX?L("Trois tours sans objet. Un échange annule le Dynamax.","Three turns. Switching ends Max."):L("Équipe un cristal du type de ton attaque.","Equip a matching crystal."),INK_DARK,INK_DARK_SHADOW);
}
static void guide_compare(const Guide *g){
  ui_title(L("REMPLACEMENT","REPLACEMENT"));
  for(int j=0;j<2;j++){
    const Pokemon *p=j?g->p:g->other;
    int x=5+104*j;
    ui_panel(x,19,100,126,UI_PAPER,UI_NAVY);
    line(x+6,25,88,j?L("Recrue","Recruit"):L("Équipe","Team"),j?INK_GREEN:UI_OCEAN);
    ui_icon_at(p->species,x+15,48);
    line(x+28,44,68,species_name(p->species),INK_DARK);
    ui_types(x+5,61,p->species);
    line(x+5,77,91,ability_names[pokemon_ability(p)],INK_BLUE);
    line(x+5,90,91,p->item?item_names[p->item]:"-",UI_MUTED);
    for(int k=0;k<6;k++){
      int st=stat_order[k],xx=x+4+46*(k%2),y=104+12*(k/2);
      line(xx,y,24,stat_labels[lang][st],INK_DARK);
      int a=pokemon_stat(p,st),b=pokemon_stat(g->other,st);
      small_num(xx+43,y,a,a>b?INK_GREEN:a<b?INK_RED:INK_BLUE);
    }
  }
}
static void guide_field(const Battle *b,int page){
  const char *weather[]={"-",L("Pluie","Rain"),L("Soleil","Sun"),L("Sable","Sand"),L("Neige","Snow")};
  const char *terrain[]={"-",L("Électrik","Electric"),L("Herbu","Grass"),L("Brume","Mist"),"Psy"};
  ui_title(L("TERRAIN","FIELD"));
  card_box(5,21,204,29,UI_CREAM);
  const char *name[]={weather[b->weather],terrain[b->terrain],L("Distorsion","Trick Room")};
  int v[]={b->weather_turns,b->terrain_turns,b->trick_room};
  for(int i=0;i<3;i++){
    line(11+i*66,25,61,name[i],INK_BLUE);
    if(!i && b->weather && !v[i])small(20,37,"MAX",UI_NAVY);
    else small_num(43+i*66,37,v[i],UI_NAVY);
  }
  for(int j=0;j<2;j++){
    int x=5+104*j;
    card_box(x,56,100,88,UI_PAPER);
    card_tab(x+4,60,92,j?L("ADVERSAIRE","FOE"):L("ÉQUIPE","TEAM"));
    const Side *s=&b->side[j];
    int y=78;
    if(s->active[0]<s->count)ui_icon_at(s->team[s->active[0]].p.species,x+15,87);
    int turns[]={s->reflect,s->light_screen,s->veil,s->tailwind,s->sea,s->swamp,s->rainbow};
    const char *labels[]={L("Protection","Reflect"),L("Mur Lumière","Light Screen"),L("Voile","Veil"),L("Vent Arr.","Tailwind"),L("Mer de feu","Fire sea"),L("Marécage","Swamp"),L("Arc-en-ciel","Rainbow")};
    int count=0;
    for(int k=0;k<7;k++)if(turns[k]){
      if(count/4==page){line(x+(y<98?28:6),y,y<98?53:76,labels[k],UI_NAVY);small_num(x+92,y,turns[k],INK_BLUE);y+=10;}
      count++;
    }
    if(y==78)line(x+30,83,67,L("Aucun effet","No effects"),UI_MUTED);
    for(int k=0;k<(b->doubles?2:1);k++){
      if(s->active[k]>=s->count)continue;
      int xx=x+67+20*k;
      small_num(xx,119,s->team[s->active[k]].max_turns,INK_BLUE);
      small_num(xx,131,s->v[k].protect_chain,INK_BLUE);
    }
    small(x+6,119,"Max",UI_NAVY);small(x+6,131,L("Abri","Protect"),UI_NAVY);
  }
}
static void prize_card(const Run *r,unsigned gain,const char *label){
  card_box(5,21,204,48,UI_CREAM);card_art(ART_TROPHY,26,45);
  ui_fit(&font_normal,47,27,156,label,UI_NAVY,INK_DARK_SHADOW);
  char a[24],b[12];
  strcat(strcat(strcpy(a,"+ "),num(b,gain))," P");line(47,49,74,a,INK_GREEN);
  strcat(strcpy(a,num(b,r->money))," P");line(125,49,79,a,INK_BLUE);
}
static void guide_boss(const Guide *g){
  const Run *r=g->run;const Trainer *t=g->foe;
  char a[96],b[12];
  if(g->won){
    ui_title(L("VICTOIRE !","VICTORY!"));
    strcat(strcpy(a,L("Contre ","Vs ")),g->winner);
    prize_card(r,g->gain,a);
    card_box(5,74,204,45,UI_PAPER);card_art(ART_SHOP,25,95);
    strcat(strcpy(a,L("Boutique niveau ","Shop level ")),num(b,1+shop_level(g->won)));
    if(voucher(r)){strcat(a,L(" · Bon "," · Credit "));strcat(a,num(b,voucher(r)));}
    line(44,79,159,a,UI_NAVY);
    strcat(strcpy(a,num(b,g->achievements)),L(" succès · "," goals · "));strcat(a,num(b,g->evolved));
    strcat(a,L(" évolutions"," evolutions"));line(44,92,159,a,INK_BLUE);
    for(int k=0;k<2;k++)if(recap_items[k])line(43+81*k,105,79,item_names[recap_items[k]],INK_GREEN);
    unsigned n=g->won;
    unsigned next=n==90?96:n>=96 && n<100?n+1:n+10;
    if(next>65535)next=65410;
    strcat(strcpy(a,L("Prochain boss · combat ","Next boss · battle ")),num(b,next));
    card_tab(5,125,204,n==10?L("Boutique spéciale ouverte","Power shop unlocked"):a);
    return;
  }
  strcat(strcpy(a,L("COMBAT ","BATTLE ")),num(b,t->stage));ui_title(a);
  card_box(5,21,204,58,UI_PAPER);gfx_stamp(&trainer_pic[t->pic],NULL,NULL,36,50,-1);
  card_tab(70,26,54,"BOSS");ui_type_badge(132,27,t->type);
  ui_fit(&font_normal,71,44,132,t->name,UI_NAVY,INK_DARK_SHADOW);
  strcat(strcpy(a,num(b,t->team.count))," Pokémon · ");strcat(a,path_name(run_power(r)));line(71,64,130,a,INK_BLUE);
  card_box(5,83,204,34,UI_TINT);
  for(int k=0;k<t->team.count;k++){
    const Pokemon *p=&t->team.mon[k];int x=107+16*(2*k+1-t->team.count);
    ui_icon_at(p->species,x,96);
    if(run_power(r)==POWER_TERA && p->tera_choice)ui_type_mini(x-11,105,tera_type(p));
    else if(p->gmax || z_usable(p,p->item) || mega_form(p->species,p->item)>=0)small(x-4,106,p->gmax?"G":run_power(r)==POWER_Z?"Z":"M",INK_BLUE);
  }
  int items=0,left=0,weak=0;
  for(int k=0;k<r->team.count;k++){
    const Pokemon *p=&r->team.mon[k];const SpeciesInfo *s=pokemon_species(p);
    int e=type_effect(t->type,s->type1),d=s->type1==s->type2?2:type_effect(t->type,s->type2);
    weak+=e && d && e+d>4;items+=!p->item;
    int extra=training_limit(t->stage-1,trainer_difficulty)-(int)training_sum(p);
    if(extra>0)left+=extra;
  }
  card_box(5,121,204,24,UI_CREAM);
  strcat(strcpy(a,num(b,weak)),L(" faibles au type "," weak to "));strcat(a,type_names[t->type]);line(12,123,192,a,UI_NAVY);
  strcat(strcpy(a,num(b,items)),L(" sans objet · "," no item · "));strcat(a,num(b,left));strcat(a,L(" pts libres"," free pts"));line(12,134,192,a,UI_NAVY);
}
static void draw_guide(const void *ctx){
  const Guide *g=ctx;
  ui_background(g->won?2:g->battle?0:1);
  if(g->other)guide_compare(g);
  else if(g->battle)guide_field(g->battle,g->page);
  else if(g->run)guide_boss(g);
  else guide_card(g);
  ui_footer(g->won?L("{EXE} continuer","{EXE} continue"):g->foe?L("{OK} préparer   XNT revoir","{OK} prepare   XNT review"):g->other?L("{OK} remplacer   {BACK} garder","{OK} replace   {BACK} keep"):g->p?L("←→ pouvoir / attaques    {BACK}","←→ power / moves   {BACK}"):g->battle?L("←→ effets   XNT fermer","←→ effects   XNT close"):L("{OK} continuer","{OK} continue"));
}
static bool guide_show(Guide g,bool *quit){
  while(!*quit){
    gfx_render(0,0,SCREEN_W,SCREEN_H,draw_guide,&g);
    uint16_t k;
    do k=input_wait_frame();while(!k);
    if(k&KEY_HOME)*quit=true;
    if(g.won && !(k&KEY_EXE))continue;
    if(k&(KEY_BACK|KEY_HELP))return false;
    if(k&KEY_OK)return true;
    if(k&(KEY_LEFT|KEY_RIGHT)){
      if(g.battle){
        int max=0;
        for(int j=0;j<2;j++){
          const Side *s=&g.battle->side[j];
          int n=!!s->reflect+!!s->light_screen+!!s->veil+!!s->tailwind+!!s->sea+!!s->swamp+!!s->rainbow;
          if(n>max)max=n;
        }
        if(max<=4)continue;
      }
      g.page^=1;
    }
  }
  return false;
}
bool guide_compare_team(const Pokemon *p,const Pokemon *old,bool *q){return guide_show((Guide){.p=p,.other=old},q);}
void guide_combat(const Battle *b,bool *q){guide_show((Guide){.battle=b},q);}
void guide_summary(const Run *r,const char *opponent,int n,unsigned gain,int achievements,int evolved,bool *q){
  guide_show((Guide){.run=r,.winner=opponent,.won=n,.gain=gain,.achievements=achievements,.evolved=evolved},q);
}
