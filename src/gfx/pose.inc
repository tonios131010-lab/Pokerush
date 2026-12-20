int ui_attack_ticks(unsigned move){
  if(move>=NUM_MOVES)return 16;
  return (motion[move].flags&8)?28:move_info[move].power>=100?22:16;
}
void ui_attack_pose(BattleView *v,int s,int to,unsigned move,int t){
  int p=(unsigned)to<VIEW_POS?to:s^1;
  v->dx[s]=v->dy[s]=v->dx[p]=v->dy[p]=0;
  v->fx_kind=FX_NONE;v->fx_area=false;
  if(!t||t>=16||!move||move>=NUM_MOVES)return;
  int k=motion[move].kind,dir=s&1?-1:1;
  v->fx_move=move;v->fx_kind=k;v->fx_side=s;v->fx_to=p;v->fx_t=t;
  v->fx_color=ui_type_color(move_info[move].type);
  v->fx_area=v->doubles && to==9 && move_info[move].spread && k!=WAVE && k!=BLAST && k!=QUAKE && k!=TERRAIN;
  int wobble=(t&1)?2:-2;
  if(k==FLAME||k==JET||k==SLASH)v->dy[s]=t<11?wobble/2:0;
  if(k==RUSH||k==IMPACT||k==PUNCH||k==KICK||k==FISTS||k==BITE||k==CUTTING){
    int q=t<8?t:16-t;
    v->dx[s]=dir*q*(k==RUSH?4:2);v->dy[s]=-dir*q;
  }
  if(k==DANCE||k==SPIN)v->dx[s]=arcx(t,6);
  if(k==DOLL)v->dy[s]=t<8?-t:0;
  if(k==ROCKS||k==QUAKE)v->dy[p]=t>4?wobble:0;
  if((motion[move].flags&2||k==MIND||k==FISTS||k==SLASH)&&t>=8&&t<15)v->dx[p]=wobble;
}
static void attack_background(const BattleView *v){
  int t=v->fx_t,k=v->fx_kind,flags=motion[v->fx_move].flags;
  int q=t<3||t>13?1:2;
  if(v->fx_move==MOVE_HYPER_BEAM){
    gfx_tint(0,0,214,112,0,t<4?t:t>12?16-t:4);
  }else if(k==QUAKE){
    gfx_tint(0,0,214,112,t%6<3?0:0xffff,1);
  }else if(k==SHADE){
    gfx_fill(0,0,214,112,0x6935);
    for(int j=0;j<5;j++)for(int i=0;i<7;i++){
      int cx=i*40+arcx(j+t,15),cy=j*28+arcy(i+t,12);
      ui_oval(cx,cy,18,14,0x9132);ui_oval(cx,cy,13,10,0xb12e);
    }
    if(t<5||t>12)gfx_tint(0,0,214,112,0,2);
  }else if(k==MIND||k==TRANCE){
    for(int y=0;y<112;y+=4){
      int shift=arcx(t+y/6,8)+t*2-y/2+56;
      for(int x=-118;x<245;x+=28){
        int l=x+shift;
        gfx_fill(l,y,28,4,0x28b2);
        gfx_fill(l,y,12,4,0x982e);
        gfx_fill(l,y,4,4,0xe959);
      }
    }
  }else if(flags&4||k==FISTS||k==RUSH){
    gfx_tint(0,0,214,112,0x1009,q);
    for(int i=0;i<18;i++)gfx_fill((i*57+t*19)%255-45,i*6,20+i%4*10,1,ui_pale(v->fx_color));
  }else if(k==TERRAIN||k==SUN||k==RAIN||k==SNOW||k==SAND){
    gfx_tint(0,k==TERRAIN?40:0,214,k==TERRAIN?72:112,v->fx_color,q);
  }else if(k==BOLT||k==FROST||k==SEED||(flags&1))gfx_tint(0,0,214,112,0x1009,q);
}
