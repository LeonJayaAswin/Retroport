"""Run generated BIOS and unaligned-store code in a native Windows process."""
from pathlib import Path
import struct, subprocess, tempfile, unittest
import static_mips

class BiosTests(unittest.TestCase):
    def test_bios_and_stores(self):
        here=Path(__file__).resolve().parent
        compiler=next((here.parent/'tools').glob('llvm-mingw*/bin/clang++.exe'))
        source="""
#include "bios.hpp"
#include <cassert>
using namespace std;
using U=uint32_t;using I=int32_t;
U r[32],mem[2];
template<class T>T load(U a){assert(a==0||a==4);return mem[a/4];}
template<class T>void store(U a,T v){assert(a==0||a==4);mem[a/4]=v;}
void rp_present(){}
"""
        def compile_fn(name,words):
            words=words+[((0x52501<<6)|12),((0x52500<<6)|12)]
            code=static_mips.compile_game(struct.pack('<%dI'%len(words),*words),0x80010000,0x80010000)[0]
            return code.replace('game_game_main',name)
        source+=compile_fn('services',[0x24040002,12,0x00402821,0x24040001,12,0x00403021,12])
        source+=compile_fn('select_service',[12])
        source+=compile_fn('pair_store',[0xa8020004,0xb8020001])
        tests=[]
        for left in (False,True):
            for offset in range(4):
                name=f'write{int(left)}_{offset}'
                source+=compile_fn(name,[(0xa8020000 if left else 0xb8020000)+offset])
                expected=bytearray.fromhex('aabbccdd')
                value=bytes.fromhex('11223344')
                if left:expected[:offset+1]=value[3-offset:]
                else:expected[offset:]=value[:4-offset]
                tests.append(f'mem[0]=0xddccbbaa;{name}();assert(mem[0]=={int.from_bytes(expected,"little")}u);')
        source+="""
int main(){
 r[2]=99;services();assert(r[5]==99&&r[6]==1&&r[2]==0);
 r[4]=3;
 try{select_service();return 1;}catch(const runtime_error& e){assert(string(e.what()).find("r4=3")!=string::npos);}
 r[2]=0x44332211;mem[0]=mem[1]=0xaaaaaaaa;
 pair_store();assert(mem[0]==0x332211aa&&mem[1]==0xaaaaaa44);
"""+'\n'.join(tests)+'}'
        with tempfile.TemporaryDirectory(dir=here) as tmp:
            cpp=Path(tmp)/'bios_test.cpp'
            cpp.write_text(source)
            exe=cpp.with_suffix('.exe')
            subprocess.run([compiler,'-std=c++17','-O2','-static','-I'+str(here),cpp,'-o',exe],check=True)
            subprocess.run([exe],check=True,timeout=10)
