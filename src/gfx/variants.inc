static void varied(const BattleView*v,int a,int b,int x,int y){
 int k=v->fx_kind,t=v->fx_t,m=v->fx_move;
 int d=x>=a?1:-1, u=t<11?t:11, q=t<8?t:16-t;
 int px=a+(x-a)*u/11,py=b+(y-b)*u/11;
 int n=(motion[m].flags&16)?7:5;
 uint16_t c=v->fx_color,light=ui_pale(c);
 if(m==MOVE_HYPER_BEAM){
   for(int j=0;j<10;j++){
     int z=t*3-2*j-7;if(z<0||z>17)continue;
     int cx=a+(x-a)*z/17,cy=b+(y-b)*z/17+arcy(j+t,6);
     if((t/3)&1)art(SPR_ORBS,cx,cy);else ui_oval(cx,cy,4,4,0xfa60);
   }
   if(t>7&&t<13)burst(x,y,t-8,0xff80);
 }else if(k==SWORD){
   for(int i=-1;i<=1;i++)compact(SPR_SWORD,a+24*i,b+22-t*3+mag(i)*5);
   if(t>8)twinkle(a,b-20,6,c);
 }else if(k==WALL){
   for(int i=0;i<5;i++){
     int cx=a+d*(13+i*3),h=q*4;
     stroke(cx,b-h,cx,b+h,2,i%2?c:light);
     if(i%2==0)twinkle(cx,b+h-((i*9+t*3)%(2*h+1)),3,light);
   }
 }else if(k==RAIN||k==SNOW||k==SAND||k==SUN){
   if(k==SUN){
     art(SPR_SUNLIGHT,112,22);halo(112,22,17+t,17+t,2,0xff46);
     for(int i=0;i<6;i++)stroke(74+i*29,0,22+i*29,111,1+(i+t)%4,0xffb3);
   }else for(int i=0;i<24;i++){
     int cx=(i*41+245-t*(k==SAND?13:2))%214,cy=(i*23+t*(k==RAIN?10:4))%114;
     if(k==SAND)gfx_fill(cx,cy,6,2,i%2?0xc440:0xff2b);
     else compact(k==RAIN?SPR_RAIN_DROPS+(t+i)%3:m==MOVE_HAIL?SPR_HAIL:SPR_SNOWFLAKES+(i+t)%2,cx,cy);
   }
 }else if(k==DOLL){
   if(t>4)art(SPR_MONSTER_DOLL,a,b+12-q);
   if(t<9)for(int i=-1;i<=1;i++)art(SPR_GRAY_SMOKE+t%3,a+i*t*2,b+10-t*2);
 }else if(k==SLEEP){
   for(int i=0;i<3;i++){int j=(t+5*i)%16;art(SPR_Z+j/8,a+10+j,b-2*j+4);}
 }else if(k==POWDER||k==TOXIN||k==PETALS||k==SMOKE){
   for(int i=0;i<n+2;i++){
     int h=(t*2+32-i*2),r;
     if(t*2<i*2)continue;
     r=(t*2-i*2);if(r>19)r=19;
     int cx=a+(x-a)*r/19+arcx(h+i,4+i*2),cy=b+(y-b)*r/19+arcy(i+t,11+i)-q;
     int id=k==POWDER?SPR_SPORE+i%2:k==TOXIN?SPR_POISON_BUBBLE+(t+i)%3:k==PETALS?SPR_PETAL+(t+i)%4:SPR_GRAY_SMOKE+(i+t)%3;
     if(k==PETALS&&m==MOVE_LEAF_STORM)id=SPR_LEAF+(i+t)%8;
     art(id,cx,cy);
   }
 }else if(k==CUTTING){
   for(int j=0;j<2;j++){
    int z=t-4*j;if(z<1||z>10)continue;
    int sign=j?-1:1,head=z<6?z*10:60,tail=z<6?0:(z-5)*10;
    stroke(x+sign*(tail-30),y+23-tail*4/5,x+sign*(head-30),y+23-head*4/5,5,c);
    stroke(x+sign*(tail-30),y+23-tail*4/5,x+sign*(head-30),y+23-head*4/5,2,0xffff);
    if(m==MOVE_AIR_SLASH||m==MOVE_AIR_CUTTER)art(SPR_AIR_SLASH+z%3,px,py);
   }
 }else if(k==HAZARD){
   for(int i=-1;i<=1;i++)compact(m==MOVE_SPIKES?SPR_SPIKES:m==MOVE_TOXIC_SPIKES?SPR_TOXIC_SPIKES:SPR_STEALTH_ROCK,px+i*u*2,py+u*2-q*4);
 }else if(k==VINES){
   if(t<8)compact(SPR_LEECH_SEED,a+(x-a)*t/8,b+(y-b)*t/8-t*(8-t));
   else for(int i=-1;i<=1;i++)art(SPR_LEECH_SEED+1+(t>10),x+15*i,y+15+mag(i)*4);
 }else if(k==TERRAIN){
   for(int i=0;i<3;i++){
     int z=(t*7+30*i)%94;halo(107,80,z,1+z/3,2,i==1?light:c);
   }
 }else if(k==CURSE||k==TRANCE){
   int self=m==MOVE_AMNESIA||m==MOVE_TEETER_DANCE;
   int cx=self?a:x,cy=self?b:y;
   if(k==CURSE)art(SPR_GHOSTLY_SPIRIT,cx,cy-q*3);
   for(int j=0;j<3;j++){
    int z=(t*2+j*9)%30+1;
    halo(cx,cy,z,z/2+1,2,j?c:0xff9f);
   }
 }else if(k==HEART||k==NOTE||k==AID){
   for(int i=0;i<4;i++){
    int z=t-i*2;if(z<=0||z>12)continue;
    int cx=a+(x-a)*z/12,cy=b+(y-b)*z/12+arcy(z+i*2,13);
    if(k==AID)compact(SPR_CLAPPING+z%3,a+arcx(i*4,25),b+arcy(i*4,25));
    else art(k==HEART?SPR_MAGENTA_HEART:SPR_MUSIC_NOTES+(i+t)%5,cx,cy);
   }
 }else if(k==WIND){
   if(m==MOVE_HURRICANE||m==MOVE_BLEAKWIND_STORM)art(SPR_TORNADO+t%3,px,py);
   else for(int j=-1;j<=1;j++)art(SPR_GUST+(t&1),px+j*20,py+j*7);
 }else if(k==BURN){
   for(int j=0;j<3;j++)art(SPR_SPINNING_FIRE+(t+j)%4,px+arcx(t+j*5,18),py+arcy(t+j*5,16));
 }else if(k==ZAP){
   for(int j=0;j<4;j++)art(SPR_ELECTRICITY+(t+j)%4,x+arcx(t+j*4,28-q*2),y+arcy(t+j*4,23-q*2));
 }else if(k==DRUM||k==DANCE){
   for(int i=0;i<6;i++){
    int z=(t+i*5)&15,ang=t*2+i*3;
    int cx=a+(k==DANCE?arcx(ang,27):i*10-25),cy=b+(k==DANCE?arcy(ang,13):20-z*3);
    if(k==DANCE)twinkle(cx,cy,3+z%5,light);
    else compact(SPR_ARROWS+z%3,cx,cy);
   }
 }else if(k==WEB||k==SOUND){
   for(int i=0;i<3;i++){
    int z=t-i*2;if(z<1||z>11)continue;
    int cx=a+(x-a)*z/11,cy=b+(y-b)*z/11;
    if(k==WEB)stroke(a,b,cx,cy+i*9-9,1,0xffff);
    else if(m==MOVE_METAL_SOUND)art(SPR_METAL_SOUND_WAVES+z%2,cx,cy);
    else halo(cx,cy,4+z,8+z*2,2,i==1?c:0xffff);
   }
 }else if(k==BITE){
   int gap=mag(7-t)*3;
   gfx_clip_push(0,0,214,y-gap);
   art(SPR_TEETH_NEW,x,y-gap);
   gfx_clip_pop();
   for(int i=-3;i<=3;i++)for(int j=0;j<8;j++)gfx_fill(x+i*7-j/2,y+gap+j,1+j,1,light);
   burst(x,y,t-6,c);
 }else if(k==FIREBALL||k==BLAZE){
   if(m==MOVE_FIRE_BLAST&&t>=8){
     for(int i=0;i<5;i++)for(int j=1;j<=3;j++)compact(SPR_EMBERS+2,x+arcx(1+i*3,3*q+j*4),y+arcy(1+i*3,3*q+j*4));
   }else for(int j=0;j<5;j++){
     int cx=k==BLAZE?x+18*(j-2):px+arcx(t+j*3,13),cy=k==BLAZE?y+20-(t+j)%9*6:py+arcy(t+j*3,13);
     if(m==MOVE_BLUE_FLARE)gfx_image_flat(&attack_art[SPR_FIRE+t%4],cx-14,cy-14,0x651f);
     else art(k==BLAZE?SPR_FIRE+(j+t)%4:SPR_EMBERS+2,cx,cy);
   }
 }else if(k==WAVE){
   for(int i=0;i<214;i+=3){
    int wave=mag(i-(d>0?t*23:214-t*23));
    int top=110-q*14+arcy(t+i/6,4)-(wave<45?(45-wave):0);
    if(top<0)top=0;
    gfx_tint(i,top,3,112-top,m==MOVE_MUDDY_WATER?0x9b48:0x433e,t<12?3:1);
    gfx_fill(i,top,3,3,0xafff);gfx_fill(i,top,3,1,0xffff);
    if(wave<44&&i%12==0)compact(SPR_BUBBLE+t%3,i,top+6);
   }
 }else if(k==BUBBLES||k==DRAGON){
   for(int i=0;i<6;i++){
    int z=t-i;if(z<0||z>11)continue;
    int cx=a+(x-a)*z/11,cy=b+(y-b)*z/11+arcy(i+t,5);
    if(k==DRAGON)art(SPR_DRAGON_PULSE_RING,cx,cy);
    else art(m==MOVE_WATER_GUN?SPR_WATER_GUN:SPR_BUBBLE+(i+t)%3,cx,cy);
   }
   burst(x,y,t-10,c);
 }else if(k==BEAM){
   int lead=t<7?t:7,end=t>9?t-9:0;
   int x1=a+(x-a)*end/7,y1=b+(y-b)*end/7,x2=a+(x-a)*lead/7,y2=b+(y-b)*lead/7;
   int w=move_info[m].power>100?6:3;
   stroke(x1,y1,x2,y2,2*w+1,c);stroke(x1,y1,x2,y2,w,light);stroke(x1,y1,x2,y2,2,0xffff);
   for(int i=0;i<4;i++){int z=(t+3*i)%12;twinkle(x1+(x2-x1)*z/12,y1+(y2-y1)*z/12+arcy(z,9),4,c);}
   if(t>=7)art(SPR_HIT+(t-7)%5,x,y);
 }else if(k==QUAKE){
   if(m!=MOVE_EARTHQUAKE)art(SPR_FLYING_DIRT,x,y+12);
 }else if(k==BLAST||k==METEOR){
   for(int j=0;j<5;j++){
    int z=t-2*j;if(z<0||z>8)continue;
    int cx=(k==BLAST?a:x)+arcx(3*j,25),cy=(k==BLAST?b:y)+arcy(3*j,20);
    if(k==METEOR&&z<5)compact(SPR_METEOR,cx+45-z*9,cy-55+z*11);
    else art(SPR_EXPLOSION+z%4,cx,cy);
   }
   if(k==BLAST)gfx_tint(0,0,214,112,0xff59,q>5?2:1);
 }else if(k==ICE){
   for(int i=0;i<11;i++){
    int cx=x+((i*19+150-t*5)%77)-38,cy=y+(i*29+6*t)%84-48;
    compact(m==MOVE_BLIZZARD?SPR_SNOWFLAKES+i%2:SPR_ICICLE_SPEAR,cx,cy);
   }
 }else if(k==STAR){
   if(m==MOVE_MOONBLAST&&t<7)compact(SPR_MOON,a,b-24);
   for(int i=0;i<n;i++)compact(SPR_YELLOW_STAR,px+arcx(i*3+t,7+2*q),py+arcy(i*3+t,8+q));
 }else if(k==AURA){
   int id=m==MOVE_FLASH_CANNON?SPR_FLASH_CANNON_BALL:SPR_AURA_SPHERE;
   ui_oval(px,py,q+8,q+8,c);art(id,px,py);burst(x,y,t-11,c);
 }else if(k==DRAIN){
   for(int i=0;i<8;i++){
    int z=(t+i*3)%15;int cx=x+(a-x)*z/14,cy=y+(b-y)*z/14+arcy(t+i*3,13);
    ui_oval(cx,cy,4,4,c);twinkle(cx,cy,2,light);
   }
 }else if(k==GEM||k==SEEDS||k==BONES||k==DIRT){
   int id=k==GEM?SPR_POWER_GEM:k==SEEDS?SPR_LEECH_SEED:k==BONES?SPR_BONE:SPR_FLYING_DIRT;
   for(int i=0;i<4;i++){
    int z=t-i*2;if(z<0||z>10)continue;
    compact(id,a+(x-a)*z/10,b+(y-b)*z/10-z*(10-z)/2+i*4);
   }
   burst(x,y,t-10,c);
 }else{
   int kick=k==KICK,punch=k==PUNCH;
   if(k==SPIN)halo(a,b,24,7+q,2,c);
   if(k==RUSH)for(int i=0;i<4;i++)compact(SPR_SPEED_DUST+(i+t)%3,a-d*(i*7),b+16-i*3);
   if(t<9)for(int i=-1;i<=1;i++)stroke(px-15*d,py+6+i*7,px,py+i*7,2,c);
   if((kick||punch)&&t>=5&&t<13)art(SPR_HANDS_AND_FEET+kick,x-d*mag(t-9)*5,y);
   if(t>=7)art(SPR_HIT+(t-7)*5/9,x,y);
   burst(x,y,t-9,c);
 }
}
