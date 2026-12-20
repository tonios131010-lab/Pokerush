static void card_box(int x,int y,int w,int h,int color){
 ui_cut(x,y+2,w,h,4,UI_NAVY);ui_cut(x,y,w,h,4,color);
}
static void card_tab(int x,int y,int w,const char *s){
 ui_cut(x,y,w,14,2,UI_OCEAN);ui_center(&font_small,x,y-1,w,s,INK_LIGHT,INK_LIGHT_SHADOW);
}
static void card_art(int art,int x,int y){gfx_stamp(&menu_art[art],NULL,NULL,x,y,-1);}
static void wallet(unsigned amount){
 char a[16],b[12];
 strcat(strcpy(a,num(b,amount))," P");
 ui_center(&font_small,144,1,69,a,UI_GOLD,INK_LIGHT_SHADOW);
}
typedef struct {const Pokemon *p;const Run *r;int row,cap;} Coach;
static void draw_coach(const void *ctx){
 const Coach *c=ctx;const Pokemon *p=c->p;
 int used=training_sum(p);
 ui_background(0);ui_title(L("ENTRAÎNEMENT","TRAINING"));wallet(c->r->money);
 card_box(5,21,72,98,UI_PAPER);
 ui_portrait(p->species,p->shiny,false,false,41,48);
 ui_center(&font_normal,6,69,70,species_name(p->species),UI_NAVY,INK_DARK_SHADOW);
 ui_meter(12,89,58,used,c->cap);
 char s[64],b[12];
 strcat(strcat(strcat(strcpy(s,num(b,used))," / "),num(b,c->cap))," pts");
 ui_center(&font_small,5,98,72,s,INK_BLUE,INK_DARK_SHADOW);
 static const int art[]={ART_STATS,ART_MOVES,ART_NATURE,ART_ABILITY};
 const char *names[]={L("Statistiques","Stats"),L("Attaques","Moves"),"Nature",L("Talent","Ability")};
 const char *prices[]={PR_STR(PR_STAT_COST) " P / pt", PR_STR(PR_MOVE_COST) " P",PR_STR(PR_NATURE_COST) " P",PR_STR(PR_ABILITY_COST) " P"};
 for(int j=0;j<4;j++){
  int y=21+j*25;bool lock=j==3 && !pokemon_species(p)->ability1;
  card_box(82,y,127,22,c->row==j?UI_CREAM:UI_PAPER);card_art(art[j],96,y+11);
  small(111,y+2,names[j],lock?UI_MUTED:UI_NAVY);small(111,y+12,lock?L("Unique","Fixed"):prices[j],lock?UI_MUTED:INK_BLUE);
  if(c->row==j)ui_pointer(196,y+11,UI_ORANGE);
 }
 card_box(5,124,204,20,UI_TINT);
 strcpy(s,num(b,used<c->cap?c->cap-used:0));
 strcat(s,c->cap==24?L(" pts libres · 44 après le boss 10"," free · 44 after boss 10"):c->cap==44?L(" pts libres · 66 après le boss 20"," free · 66 after boss 20"):L(" pts libres · 32 max par stat"," free · 32 max per stat"));
 const char *notes[]={s,L("XNT · trier et apprendre","XNT · move help"),nature_names[p->nature],ability_names[pokemon_ability(p)]};
 line(11,130,193,notes[c->row],UI_NAVY);
 ui_footer(L("↑↓ choisir   {OK} ouvrir   {BACK}","↑↓ select   {OK} open   {BACK}"));
}
int screen_coach(const Pokemon *p,const Run *r,int *cursor,const char **help,bool *quit){
 int count=pokemon_species(p)->ability1?4:3;
 Coach c={p,r,*cursor%count,training_limit(r->battle,trainer_difficulty)};
 while(!*quit){
  gfx_render(0,0,SCREEN_W,SCREEN_H,draw_coach,&c);
  uint16_t k;do k=input_wait_frame();while(!k);
  if(k&KEY_HOME)*quit=true;
  if(k&KEY_BACK)break;
  if(k&KEY_HELP)menu_message(help[c.row],quit);
  if(k&KEY_OK)return *cursor=c.row;
  c.row=(c.row+count+!!(k&KEY_DOWN)-!!(k&KEY_UP))%count;
 }
 return -1;
}
typedef struct{const uint16_t *items;const Run *run;int n,pos;bool special;} Market;
static void draw_market(const void *ctx){
 const Market *m=ctx;const Run *r=m->run;
 int id=m->items[m->pos],first=m->pos/6*6;
 unsigned price=path_price(r,id);char title[48],b[12];
 const char *names[]={L("MÉGA-GEMMES","MEGA STONES"),L("BOUTIQUE TÉRA","TERA SHOP"),"DYNAMAX",L("CRISTAUX Z","Z CRYSTALS")};
 if(m->special)strcpy(title,names[run_power(r)]);
 else strcat(strcpy(title,L("BOUTIQUE  NV. ","SHOP  LV. ")),num(b,1+shop_level(r->battle)));
 ui_background(1);ui_title(title);wallet(r->money);
 for(int j=first;j<first+6 && j<m->n;j++){
  int y=21+21*(j-first),it=m->items[j];
  card_box(5,y,105,18,m->pos==j?UI_CREAM:UI_PAPER);
  gfx_stamp(it==ITEM_TM_TERA_BLAST?&menu_art[ART_MOVES]:&held_art[it],NULL,NULL,15,y+9,-1);
  line(26,y+5,81,item_names[it],path_price(r,it)>r->money?UI_MUTED:m->pos==j?INK_BLUE:UI_NAVY);
 }
 card_box(115,21,94,123,UI_PAPER);
 strcat(strcpy(title,num(b,price))," P");card_tab(119,25,86,title);
 int bag=0,held=0,count=0,sp[TEAM_MAX];
 for(int j=0;j<BAG_MAX;j++)bag+=r->bag[j]==id;
 for(int j=0;j<r->team.count;j++){
  const Pokemon *p=&r->team.mon[j];held+=p->item==id;
  if(shop_match(p,id))sp[count++]=p->species;
 }
 const ZSpec *z=z_spec(id);
 if(z){
  ui_portrait(count?sp[0]:z->species,false,false,false,162,61);
  ui_center(&font_small,116,82,92,move_name(z->move),INK_BLUE,INK_DARK_SHADOW);
  ui_center(&font_small,116,94,92,L(z->fr,z->en),count?INK_GREEN:INK_RED,INK_DARK_SHADOW);
 }else{
  ui_wrap_lines(&font_small,120,41,84,11,4,item_description(id),UI_NAVY,INK_DARK_SHADOW);
  for(int j=0;j<count;j++)ui_icon_at(sp[j],162+(2*j+1-count)*7,97);
 }
 if(!count)card_tab(119,z?66:89,86,L("Incompatible","No match"));
 gfx_fill(122,109,80,1,UI_LINE);
 small(121,114,L("Sac","Bag"),UI_NAVY);small_num(151,114,bag,INK_BLUE);
 small(159,114,L("Tenu","Held"),UI_NAVY);small_num(201,114,held,INK_BLUE);
 bool ok=price<=r->money;
 small(121,128,ok?L("Reste","Left"):L("Manque","Short"),ok?INK_GREEN:INK_RED);
 small_num(203,128,ok?r->money-price:price-r->money,ok?INK_GREEN:INK_RED);
 if(voucher(r)){
  strcat(strcpy(title,L("Bon restant · ","Credit · ")),num(b,voucher(r)));strcat(title," P   XNT");
  ui_footer(title);
 }else ui_footer(m->special?L("←→ page  XNT infos  {OK} 1 achat","←→ page  XNT info  {OK} buy one"):L("←→ page  XNT infos  {OK} acheter","←→ page  XNT info  {OK} buy"));
}
int screen_shop(const uint16_t *items,int n,const Run *r,bool mega,int *cursor,bool *quit){
 if(!n)return -1;
 Market m={items,r,n,*cursor<n?*cursor:0,mega};
 while(!*quit){
  gfx_render(0,0,SCREEN_W,SCREEN_H,draw_market,&m);
  uint16_t k;do k=input_wait_frame();while(!k);
  if(k&KEY_HOME)*quit=true;
  if(k&KEY_BACK)break;
  if(k&KEY_HELP){
    const char *desc=item_description(items[m.pos]);
    menu_message(desc && *desc?desc:item_names[items[m.pos]],quit);
  }
  if(k&KEY_OK)return *cursor=m.pos;
  if(k&KEY_LEFT)m.pos=m.pos>=6?m.pos-6:0;
  if(k&KEY_RIGHT)m.pos=m.pos+6<n?m.pos+6:n-1;
  m.pos=(m.pos+n+!!(k&KEY_DOWN)-!!(k&KEY_UP))%n;
 }
 return -1;
}
typedef struct{int topic;const Pokemon *p;int n;const Trainer *t;} Lesson;
static void draw_lesson(const void *ctx){
 const Lesson *l=ctx;
 const char *titles[]={L("PREMIER RECRUTEMENT","FIRST RECRUIT"),L("ENTRAÎNEMENT","TRAINING"),L("BOUTIQUE","SHOP"),L("ÉQUIPE","TEAM"),L("COMBAT","BATTLE"),L("BOUTIQUE SPÉCIALE","POWER SHOP"),L("DUO","DOUBLES"),"RAID",L("MÉGA-ÉVOLUTION","MEGA EVOLUTION"),L("TÉRACRISTAL","TERA"),"DYNAMAX",L("ATTAQUES Z","Z-MOVES")};
 const char *tips[]={
 L("Sur une recrue, XNT montre ses attaques et ses faiblesses. ↓ ouvre Jeu après la victoire.","XNT shows moves and weaknesses. ↓ opens Game after a win."),
 L("Répartis les points avec les flèches. Retirer des points ne rembourse rien.","Use arrows to train. Removing points gives no refund."),
 L("Vérifie le prix et les porteurs. Pour donner un objet, ouvre le sac.","Check prices and holders. Equip items from the bag."),
 L("Réorganiser change le premier Pokémon. SHIFT affiche ses statistiques.","Reorder changes your lead. SHIFT shows stats."),
 L("XNT montre les effets du terrain. VAR change la vitesse en combat.","XNT shows field effects. VAR changes battle speed."),
 L("Après le boss 10, un achat spécial par victoire dans Équipe puis Objets.","After boss 10, one special purchase per win in Team, Items."),
 L("Choisis tes quatre Pokémon. Les deux premiers ouvrent le combat.","Pick four. The first two lead."),
 L("Le boss a quatre fois ses PV. Tu peux le recruter en plus des cinq offres.","Four times the HP. Recruit it before the usual five choices."),
 L("Après le boss 10, équipe une gemme compatible. SHIFT active la Méga.","After boss 10, equip a matching stone. SHIFT arms Mega."),
 L("SHIFT prépare la Téra. Après le boss 10, éclats et CT Téra Explosion en boutique.","SHIFT arms Tera. Shards and Tera Blast TM after boss 10."),
 L("SHIFT prépare trois tours Max sans objet. Gigamax du starter après le boss 10.","SHIFT arms three Max turns. Starter G-Max after boss 10."),
 L("Après le boss 10, équipe le cristal offert. SHIFT prépare la capacité compatible.","After boss 10, equip the crystal. SHIFT arms a matching move.")};
 int i=l->topic;
 ui_background(0);ui_title(titles[i]);card_box(5,22,204,120,UI_PAPER);
 gfx_stamp(&trainer_pic[l->t?l->t->pic:avatar_pic()],NULL,NULL,36,56,-1);
 small(69,29,L("CONSEIL","TIP"),INK_BLUE);
 ui_wrap_lines(&font_small,69,40,132,11,5,tips[i],UI_NAVY,INK_DARK_SHADOW);
 for(int j=0;j<l->n;j++)ui_icon_at(l->p[j].species,107+(2*j+1-l->n)*16,105);
 card_tab(11,121,192,!i?L("EXE passe le recrutement","EXE skips recruitment"):i>=8?L("XNT · fiche du starter","XNT · starter details"):L("Guide complet · Paramètres","Full guide · Settings"));
 ui_footer(L("{OK} compris   {BACK} passer","{OK} got it   {BACK} skip"));
}
void lesson(int topic,const Pokemon *p,int n,const Trainer *t,bool *quit){
 uint8_t *flags=&dex.reserved[topic/8],mask=1u<<(topic%8);
 if(*quit || (*flags&mask))return;
 Lesson l={topic,p,n,t};
 gfx_render(0,0,SCREEN_W,SCREEN_H,draw_lesson,&l);
 while(!*quit){
   uint16_t k=input_wait_frame();
   if(k&KEY_HOME){*quit=true;return;}
   if(k&(KEY_OK|KEY_BACK)){*flags|=mask;dex_save();return;}
 }
}
void brief(const Run *r,const Trainer *t,bool *quit){
 Trainer copy=*t;trainer_power(&copy,run_power(r));
 guide_show((Guide){.run=r,.foe=&copy},quit);
}
