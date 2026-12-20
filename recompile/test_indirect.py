"""Execute generated x64 control flow with a minimal host."""
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path
import static_mips

class IndirectTests(unittest.TestCase):
    def test_native_jumps(self):
        here=Path(__file__).resolve().parent
        compiler=next((here.parent/'tools').glob('llvm-mingw*/bin/clang++.exe'))
        present=(0x52501<<6)|12
        stop=(0x52500<<6)|12
        def generate(name,words):
            body=struct.pack('<%dI'%len(words),*words)
            code,_,_=static_mips.compile_game(body,0x80010000,0x80010000)
            return code.replace('game_game_main',name)
        source="""#include <cstdint>
#include <stdexcept>
#include <cassert>
#include <initializer_list>
using namespace std;
using U=uint32_t; using I=int32_t;
U r[32],frames;
void rp_present(){++frames;}
"""
        # Jump via t2. The delay instruction clears t2 before arrival.
        source+=generate('jump',[0x3c0a8001,0x354a0010,0x01400008,0x240a0000,present,stop])
        # Call via t2, link into s0, copy link during delay and return via s0.
        source+=generate('callreg',[0x3c0a8001,0x254a0018,0x01408009,0x02001821,
                                    present,stop,0x02000008,0x24020025])
        source+=generate('dynamic',[present,0x01400008,0x240a0000])
        source+="""
int main(){
 jump();assert(frames==1&&r[10]==0);
 callreg();assert(frames==2&&r[3]==0x80010010&&r[2]==37);
 for(U bad:{0u,0x80010001u,0x80300000u}){
   r[10]=bad;
   try{dynamic();return 1;}catch(const runtime_error&){assert(r[10]==0);}
 }
}
"""
        with tempfile.TemporaryDirectory(dir=here) as folder:
            cpp=Path(folder)/'jumps.cpp'
            cpp.write_text(source)
            exe=cpp.with_suffix('.exe')
            subprocess.run([compiler,'-std=c++17','-O2','-static',cpp,'-o',exe],check=True)
            subprocess.run([exe],check=True,timeout=10)

