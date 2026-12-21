// RetroPort modifications to the PCSX-ReARMed SIMD rasterizer, GPL-2.0-or-later.
// This runs on decoded texture samples before modulation, dithering and blending.
#include "classify.h"
#include "weights.h"
static int rp_enabled;
static unsigned long long rp_changed;
static unsigned char rp_phase[MAX_BLOCKS_PER_ROW][8];
__declspec(dllexport) unsigned long long retroport_textures(int enabled){
 if(enabled>=0)rp_enabled=enabled;
 return rp_changed;
}
static inline void rp_coordinates(psx_gpu_struct *gpu,block_struct *b,
 const void *pu,const void *pv,const void *ps){
 if(!rp_enabled||gpu->vram_out_ptr==gpu->vram_ptr)return;
 u32 u[4],v[4],step[2];memcpy(u,pu,sizeof u);memcpy(v,pv,sizeof v);memcpy(step,ps,sizeof step);
 unsigned index=(unsigned)(b-gpu->blocks);
 if(index>=MAX_BLOCKS_PER_ROW)return;
 for(int k=0;k<8;k++){
  unsigned x=u[k&3]+(k>=4?step[0]:0),y=v[k&3]+(k>=4?step[1]:0);
  rp_phase[index][k]=((x>>15)&1)|((y>>14)&2);
 }
}
static inline unsigned rp_get(psx_gpu_struct *gpu,int depth,int x,int y){
 if(depth==16){
  unsigned pos=(const u16*)gpu->texture_page_ptr-gpu->vram_ptr+1024*y+x;
  return gpu->vram_ptr[pos&0x7ffff];
 }
 unsigned packed=(x&15)|((y&15)<<4)|((x&240)<<4)|((y&240)<<8);
 const u8 *indices=gpu->texture_page_ptr;
 return gpu->clut_ptr[indices[packed]];
}
static inline u16 rp_predict(psx_gpu_struct *gpu,int depth,u16 uv,int phase){
 int x=uv&255,y=uv>>8;
 if(depth!=16){x=(uv&15)|((uv>>4)&240);y=((uv>>4)&15)|((uv>>8)&240);}
 unsigned center=rp_get(gpu,depth,x,y);
 if(!center||!x||!y||x>=gpu->texture_mask_width||y>=gpu->texture_mask_height)return center;
 unsigned rgb[9];int luma[9];int varied=0;
 for(int i=0;i<9;i++){
  unsigned c=rp_get(gpu,depth,x+i%3-1,y+i/3-1);
  // Preserve cut-outs and the PS1 semi-transparency bit.
  if(!c||((c^center)&32768))c=center;
  varied|=(c!=center);
  rgb[i]=c;luma[i]=2*(c&31)+5*((c>>5)&31)+(c>>10&31);
 }
 if(!varied)return center;
 const short *w=rp_weights[rp_classify(luma)][phase];
 unsigned result=center&32768;
 for(int shift=0;shift<=10;shift+=5){
  int p=512;
  for(int i=0;i<9;i++)p+=w[i]*((rgb[i]>>shift)&31);
  int t=p>>10;
  result|=(unsigned)(t<0?0:t>31?31:t)<<shift;
 }
 if(!result)return center;
 rp_changed+=result!=center;
 return (u16)result;
}
static inline int rp_sample(psx_gpu_struct *gpu,int depth){
 if(!rp_enabled||gpu->primitive_type!=PRIMITIVE_TYPE_TRIANGLE||
    gpu->vram_out_ptr==gpu->vram_ptr||gpu->num_blocks>MAX_BLOCKS_PER_ROW)return 0;
 for(unsigned b=0;b<gpu->num_blocks;b++){
  block_struct *block=gpu->blocks+b;
  for(int k=0;k<8;k++)
   block->texels.e[k]=rp_predict(gpu,depth,block->uv.e[k],rp_phase[b][k]);
 }
 return 1;
}
