from pathlib import Path
import shutil,sys
here=Path(__file__).resolve().parent
folder=here.parent/'tools/pcsx-src/plugins/gpu_neon/psx_gpu'
for name in ('sampler.h','classify.h','weights.h'):shutil.copyfile(here/name,folder/name)
p=folder/'psx_gpu_simd.c'
s=p.read_text()
if '#include "sampler.h"' in s:sys.exit(0)
s=s.replace('#include "psx_gpu.h"','#include "psx_gpu.h"\n#include "sampler.h"',1)
for name,dx in [('shaded','uvrg_dx4'),('unshaded','uv_dx4')]:
 pos=s.index('  gvshrn_n_u32(u_whole_lo, u_block, 16);',s.index('#define setup_blocks_store_'+name+'_textured('))
 s=s[:pos]+'  rp_coordinates(psx_gpu,block,&u_block,&v_block,&'+dx+'); '+chr(92)+'\n'+s[pos:]
for depth in (4,8,16):
 pos=s.index('  while(num_blocks)',s.index('void texture_blocks_'+str(depth)+'bpp('))
 s=s[:pos]+'  if(rp_sample(psx_gpu,'+str(depth)+'))return;\n'+s[pos:]
p.write_text(s)
