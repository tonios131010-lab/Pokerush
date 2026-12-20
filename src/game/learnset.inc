/* Included after learn_order and learnset_bits. The game is single-threaded.
 * Training, AI and menus scan a whole species at a time. Cache one expansion. */
static unsigned learn_bit(const uint8_t *p, unsigned bit) {
  return (p[bit>>3]>>(bit&7))&1u;
}
uint16_t species_learnset(const SpeciesInfo *s,uint8_t i) {
  static uint16_t cache[127];
  static uint32_t cached=UINT32_MAX;
  if(i>=s->learn_cnt)return 0;
  if(cached!=s->learn_ofs){
    const uint8_t *p=learnset_bits+s->learn_ofs;
    unsigned bit=1,rank=0;
    for(unsigned j=0;j<s->learn_cnt;j++){
      if(*p&1){
        unsigned move=0;
        for(unsigned k=0;k<MOVE_BITS;k++)move|=learn_bit(p,bit++)<<k;
        cache[j]=move;
      }else{
        while(!learn_bit(p,bit++))rank+=4;
        rank+=learn_bit(p,bit++);
        rank+=learn_bit(p,bit++)*2;
        cache[j]=learn_order[rank++];
      }
    }
    cached=s->learn_ofs;
  }
  return cache[i];
}
