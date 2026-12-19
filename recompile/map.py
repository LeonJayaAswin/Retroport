import sys,struct,collections
sys.path.insert(0,'tools/disasm')
from capstone import *
s=open('recompile/body.bin','rb').read()
c=Cs(CS_ARCH_MIPS,CS_MODE_MIPS32|CS_MODE_LITTLE_ENDIAN)
c.skipdata=True
out=open('recompile/mips.txt','w')
targets=set()
calls={}
for i in c.disasm(s[:0x9000],0x80010000):
 p=i.address&65535
 print('%04x'%p,i.mnemonic,i.op_str,file=out)
 if i.mnemonic in ('jal','j'):
  t=int(i.op_str,0)&65535
  targets.add(t)
  calls[p]='%04x'%t
for a,b in zip(sorted(targets),sorted(targets)[1:]):
 if a<0x5000:print('%04x'%a, ' '.join(v for p,v in calls.items() if a<=p<b)[:200])
