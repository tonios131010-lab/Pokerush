#include "game/meta.h"
static const uint8_t marks[][9]={
 {56,68,130,146,130,68,56}, {84,254,254,254,126,60,60}, {2,14,62,254,124,48,64},
 {124,254,146,146,254,56,84}, {8,28,54,99,198,254}, {24,60,118,238,220,120},
 {68,40,124,214,124,124,40}, {56,124,254,146,254,254,170}, {60,126,231,195,231,126,60},{},
 {8,12,76,110,254,238,68},{16,56,56,124,254,190,124},{6,30,126,246,236,88,128},
 {30,60,120,254,28,56,32},{60,66,153,165,157,65,62,0},{16,84,56,254,56,84,16},
 {66,102,254,186,124,24,48,96},{60,112,224,224,224,114,60},{16,56,56,254,56,56,16}};
static void glint(int x,int y,int r,uint16_t c){
 gfx_fill(x-r,y,2*r+1,1,c);gfx_fill(x,y-r,1,2*r+1,c);gfx_fill(x-1,y-1,3,3,0xffff);
}
static void glyph(int x,int y,int type,int scale,uint16_t color){
 for(int j=0;j<9;j++)for(int k=0;k<8;k++)if(marks[type][j]&(128>>k))gfx_fill(x+(k-4)*scale,y+(j-3)*scale,scale,scale,color);
}
static void pulse(int x,int y,int r,uint16_t color){
 for(int j=0;j<160;j++){
   int dy=j-y,rr=r*r-dy*dy;
   if(rr<=0)continue;
   int lo=0,hi=r+1;
   while(hi>lo+1){int m=(lo+hi)/2;if(m*m<=rr)lo=m;else hi=m;}
   gfx_fill(x-lo,j,lo*2+1,1,color);
 }
}
static void cinematic(const BattleView*v){
 int s=v->source,t=v->tick,type=v->element,k=v->special;
 int foe=s&1;
 uint16_t c=ui_type_color(type),pale=ui_pale(c),ink=0x1007;
 const BattleSide*b=&v->mon[s];
 if(k==4){
   int x, y;
   center(v, v->fx_to, &x, &y);
   if(t<7){
     gfx_tint(0,0,214,160,0x200b,2);
     pulse(x,y,23-t*3,0xe29f);pulse(x,y,20-t*3,0x300e);glint(x,y,t*2,0xffff);
   }else if(t<21){
     int r=(t-6)*23;
     pulse(x,y,r,b->giant_id?c:0x5817);pulse(x,y,r-6,0xf33f);pulse(x,y,r-12,0xffdf);
     if(r>26)pulse(x,y,r-23,0xcc3f);
     if(r>45)pulse(x,y,r-43,0xfb53);
     if(r>63)pulse(x,y,r-61,0xff2e);
     if(r>80)pulse(x,y,r-79,0xfffb);
     if(b->giant_id&&t<16)glyph(x,y,type,2,c);
   }else gfx_tint(0,0,214,160,0xfffb,24-t);
   return;
 }
 gfx_fill(0,0,214,160,ink);
 if(k==3){
   int shift=t<7?(7-t)*12:t>19?(t-19)*14:0;
   for(int j=0;j<160;j++){
     int x=118-j/3;
     gfx_fill(0,j,x,1,j<17||j>141?0x5080:0xff03);
     gfx_fill(x,j,5,1,0xffff);gfx_fill(x+5,j,4,1,0xfce0);
   }
   for(int i=0;i<13;i++){
     int y=19+i*10,a=(i*41+t*8)%86;
     gfx_fill(a-42,y,38,2,0xffb0);gfx_fill(214-a/2,y,42,1,0xb300);
   }
   const Image*im=&trainer_pic[foe?v->trainer:avatar_pic()];
   for(int i=0;i<4;i++)gfx_image_flat(im,47-im->w/2-shift+(i==0?-2:i==1?2:0),81-im->h/2+(i==2?-2:i==3?2:0),0xffff);
   gfx_image(im,47-im->w/2-shift,81-im->h/2);
   ui_pokemon(b->species,b->shiny,false,126+shift,46);
   if(t>=5){
     compact(SPR_Z_MOVE_SYMBOL,106,77);
     glint(124,56,4+t%6,0xffff);
   }
   gfx_fill(0,133,214,27,ink);ui_center(&font_normal,0,138,214,"FORCE Z",0xff45,0x81a0);
   return;
 }
 if(k==2)c=0xf955,pale=0xfd5b;
 for(int y=0;y<160;y+=8)gfx_fill(0,y,214,8,y<48?0x1007:y<88?0x200c:0x3010);
 int r=t<10?9*t:89;
 ui_oval(107,122,r,r/8,c);ui_oval(107,122,r-4,r/8-1,ink);
 for(int i=0;i<14;i++){
   int dir=i%2?1:-1,q=(i*19+t*(3+type%4))%96,x=107+dir*(35+(i*17)%65),y=121-q;
   if(k==1){x+=dir*((t+3*i)%(5+type)-type/2);if(type==11||type==15||type==5)y=145-y;if(type==13)x+=((t+i)%3-1)*7;}
   if(k==2)gfx_fill(x,y,2,9,c);
   else if(i%4==0||i%4==1)glyph(x,y,type,1,c);else glint(x,y,2+q%5,pale);
 }
 int cx=107,cy=86;
 if(k==2){
   for(int i=-1;i<=1;i++){int x=107+34*i,y=13+(i?6:0);
     ui_oval(x,y,16,5,c);ui_oval(x+3,y-2,11,4,pale);ui_oval(x-3,y-3,6,4,c);}
 }
 const Image *im=k==2&&b->giant_id&&t>=8?&gmax_images[2*(b->giant_id-1)]:&pokemon_front[b->species];
 void giant(const Image*,const uint16_t*,int);
 int x=cx-im->w/2,y=cy-im->h/2;
 if(k==1)for(int i=0;i<4;i++)gfx_image_flat(im,x+(i==0?-2:i==1?2:0),y+(i==2?-2:i==3?2:0),c);
 uint16_t pal[16];const uint16_t *src=&image_palettes[(im->pal+b->shiny)*16];
 for(int i=0;i<16;i++)pal[i]=(src[i]&0xf7de)/2+(((src[i]&0xf7de)/2+(c&0xf7de)/2)&0xf7de)/2;
 if(k==2)giant(im,t<8?src:pal,t);else if(t==8||t==9)gfx_image_flat(im,x,y,0xffff);else gfx_image_pal(im,x,y,t<8?src:pal);
 if(k==1 && t>=4 && t<10)art(SPR_TERA_CRYSTAL,cx,cy);
 if(k==1 && t>=10 && t<19)for(int j=0;j<10;j++){
   int shard_radius=18+(t-10)*5;
   compact(SPR_TERA_SHATTER+j%3,cx+arcx(j*5,shard_radius),cy+arcy(j*5,shard_radius));
 }
 if(k==1 && t>=10){
   int top=y-20-(t<11?(11-t)*3:0);
   for(int i=-1;i<=1;i++){
     int h=i?8:16;
     for(int j=-h;j<=h;j++){
       int w=h-(j<0?-j:j);
       int u=107+21*i,vv=top+j+(i?8:0);
       gfx_fill(u-w-1,vv,2*w+3,1,0xffff);gfx_fill(u-w,vv,w+1,1,pale);gfx_fill(u,vv,w+1,1,c);
     }
   }
   compact(SPR_TERA_SYMBOL,107,top);glint(115,top-9,3+t%4,0xffff);
 }
 gfx_fill(0,134,214,26,ink);gfx_fill(0,134,214,1,c);
 if(k==1){ui_center(&font_normal,42,139,65,"TÉRA",pale,ink);if(type==TYPE_MYSTERY)ui_pill(109,142,"STEL.",UI_NAVY);else ui_type_badge(109,142,type);}
 else ui_center(&font_normal,0,139,214,b->giant_id?"GIGAMAX":"DYNAMAX",pale,ink);
}
