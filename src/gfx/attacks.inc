void gfx_veil(const Image *im,int x,int y,int t);
#include "data.h"
#include "gfx/motion.inc"
static int mag(int x){return x<0?-x:x;}
static void stroke(int x,int y,int u,int v,int w,uint16_t c){
 int dx=mag(u-x),dy=-mag(v-y),sx=u>x?1:-1,sy=v>y?1:-1,e=dx+dy;
 for(;;){
   gfx_fill(x-w/2,y-w/2,w,w,c);
   if(x==u&&y==v)break;
   int q=e*2;
   if(q>=dy){e+=dy;x+=sx;}
   if(q<=dx){e+=dx;y+=sy;}
 }
}
static const int8_t wheel[16]={16,15,11,6,0,-6,-11,-15,-16,-15,-11,-6,0,6,11,15};
static int arcx(int i,int r){return wheel[i&15]*r/16;}
static int arcy(int i,int r){return arcx(i+12,r);}
static void halo(int x,int y,int rx,int ry,int w,uint16_t c){
 for(int i=0;i<16;i++)stroke(x+arcx(i,rx),y+arcy(i,ry),x+arcx(i+1,rx),y+arcy(i+1,ry),w,c);
}
static void twinkle(int x,int y,int r,uint16_t c){
 gfx_fill(x-r,y,2*r+1,1,c);gfx_fill(x,y-r,1,2*r+1,c);gfx_fill(x-1,y-1,3,3,0xffff);
}
static void burst(int x,int y,int t,uint16_t col){
 if(t<0||t>5)return;
 for(int k=0;k<16;k+=2){
  int r=5+t*4,l=r+10-t;
  stroke(x+arcx(k,r),y+arcy(k,r),x+arcx(k,l),y+arcy(k,l),3,col);
  stroke(x+arcx(k,r),y+arcy(k,r),x+arcx(k,l),y+arcy(k,l),1,0xffff);
 }
 if(t<3)ui_oval(x,y,10-t*3,10-t*3,0xffff);
}
static void art(int id,int x,int y){
 const Image *im=&attack_art[id];
 gfx_image(im,x+(int)im->x-32,y+(int)im->y-32);
}
static void compact(int id,int x,int y){
 gfx_stamp(&attack_art[id],NULL,NULL,x,y,-1);
}
#include "gfx/pose.inc"
#include "gfx/variants.inc"
static void attack_draw(int k,int t,int a,int b,int x,int y){
 if(!t||t>=16)return;
 int d=x>a?1:-1;
 if(k==SHIELD){x=a;y=b-3;}
 a+=d*4;b-=4*d;

 if(k==FLAME||k==JET||k==FROST){
   int jet=k==JET,ice=k==FROST;
   for(int j=0;j<12;j++){
     int z=3*t-2*j;
     if(z<0||z>19)continue;
     int cx=a+(x-a)*z/19,cy=b+(y-b)*z/19;
     if(ice){
       int dy=arcy(t+j,10);
       compact(SPR_ICE_CRYSTALS_0,cx,cy+dy);
       if(j%2==0)compact(SPR_ICE_CRYSTALS_0,cx,cy-dy);
     }else if(jet){
       int r=arcy(3*t+j,5);
       gfx_veil(&attack_art[SPR_HYDRO_PUMP+j%3],cx,cy+r,0);
       gfx_veil(&attack_art[SPR_HYDRO_PUMP+(j+1)%3],cx,cy-r,0);
     }else{
       compact(SPR_SPINNING_FIRE+(t+j)%4,cx,cy+arcy(t+j,6));
     }
   }
   if(t>=6&&t<15){
     if(ice){
       for(int i=0;i<5;i++)compact(SPR_ICE_CRYSTALS_0,x+arcx(t+3*i,22),y+arcy(t+3*i,17));
     }else if(jet){
       compact(SPR_WATER_DROPLET+t%3,x,y+14);
       for(int i=0;i<4;i++)compact(SPR_BUBBLE+(t+i)%3,x+arcx(t+i*4,20),y+arcy(t+i*4,20));
     }else for(int i=0;i<3;i++)compact(SPR_SPINNING_FIRE+(t+i)%4,x+arcx(t+5*i,13),y+arcy(t+5*i,15));
   }
 }else if(k==BOLT){
   if(t>=2&&t<=7){
     int i=(t-2)/2, cx=x+(i==0?22:i==1?-22:0);
     for(int yy=y-8;yy>-18;yy-=27)art(SPR_LIGHTNING+(i==2?2:0),cx,yy);
   }else if(t>9)for(int j=0;j<2;j++)art(SPR_ELECTRICITY+(t+j)%4,x+arcx(t+8*j,15),y+arcy(t+8*j,11));
 }else if(k==SHADE||k==SEED){
   if(t>=4&&t<=12){
     int z=t-4;
     art(k==SHADE?SPR_SHADOW_BALL:SPR_ENERGY_BALL,a+(x-a)*z/8,b+(y-b)*z/8+arcy(t*2,4));
   }
 }else if(k==MIND){
   if(t>7&&t<13)halo(x,y,22+t%3,17+t%3,1,0xfaf8);
 }else if(k==FISTS){
   int count=(t-1)/2,cx=x+arcx(count*5+2,15),cy=y+arcy(count*5+2,13);
   art(SPR_HANDS_AND_FEET+count%4,cx-d*7,cy);
   art(SPR_HIT+1+2*(t%2),cx+3*d,cy-4);
 }else if(k==SLASH){
   if(t<14)for(int i=0;i<3;i++)compact(SPR_SPINNING_FIRE+(i+t)%4,a+arcx(t+i*5,29),b+arcy(t+i*5,18));
   if(t>=7&&t<=12)for(int i=-1;i<=1;i++){
     int frame=t<=9?(t-7)*2:(12-t)*2;
     art(SPR_CLAW_SLASH+frame,x+i*9,y-i*8);
   }
 }else if(k==ROCKS){
   for(int i=0;i<5;i++){
    int q=t-i*2,cx=x+(i*19%45)-22;if(q<0||q>10)continue;
    if(q<6)art(SPR_ROCKS+(i&1),cx,y-68+q*q*3);
    else{
      int h=q-6;
      for(int j=-1;j<=1;j+=2)art(SPR_ROCKS+2+(h>3?3:h),cx+j*(6+h*5),y+10-4*h+h*h);
      art(SPR_HIT+h,cx,y+9);
    }
   }
 }else if(k==SHIELD){
   if(t>=2&&t<=14)gfx_veil(&attack_art[SPR_PROTECT],x+(d*20),y,t);
 }
}

/* Deux demi-ellipses séparées par le sprite opaque du lanceur. */
static void healing_layer(const BattleView *v, bool front){
 int t=v->fx_t,s=v->fx_side;
 if(t==0||t>=16)return;
 const Image *im=s&1?&pokemon_front[v->mon[s].species]:&pokemon_back[v->mon[s].species];
 int x,y;
 center(v,s,&x,&y);
 bool native=v->doubles || ((s&1) && !dex.large_foes && !v->mon[s].dynamax);
 if(!native){
   x+=im->x+im->w/2-32;
   if(s&1)y+=im->y+im->h/2-34;
 }
 x+=v->dx[s];y+=v->dy[s];
 int h=im->h/(native?3:2),r=im->w/(native?3:2)+7;
 if(r<17)r=17;
 if(t<=11){
   for(int i=0;i<6;i++){
     int phase=(t+3*i)%9,angle=(i*5+t)&15;
     if((angle<8)!=front)continue;
     int radius=(r+11)*(9-phase)/9;
     compact(SPR_ORBS,x+arcx(angle,radius),y+arcy(angle,radius*2/3)-5);
   }
 }else if(front){
   for(int i=0;i<6;i++){
     int angle=3*i+t;
     art(SPR_GREEN_SPARKLE+(t+i)%4,x+arcx(angle,r-5),y+arcy(angle,h-4));
   }
 }
}
