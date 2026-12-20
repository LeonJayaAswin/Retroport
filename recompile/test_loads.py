"""Native tests for delayed MIPS-I register writes."""
from pathlib import Path
import struct, subprocess, tempfile, unittest
import static_mips

class LoadTests(unittest.TestCase):
    def test_native_loads(self):
        here=Path(__file__).resolve().parent
        compiler=next((here.parent/'tools').glob('llvm-mingw*/bin/clang++.exe'))
        source="""#include <cstdint>
#include <cstring>
#include <cassert>
#include <stdexcept>
using namespace std;
using U=uint32_t;using I=int32_t;
U r[32],mem[]={0x88776655,0x44332211};
template<class T>T load(U a){assert(a+sizeof(T)<=8);T v;memcpy(&v,(char*)mem+a,sizeof v);return v;}
template<class T>void store(U a,T v){assert(a==4);memcpy((char*)mem+a,&v,sizeof v);}
void rp_present(){}
"""
        checks=[]
        def case(words,test):
            nonlocal source
            words=words+[((0x52501<<6)|12),((0x52500<<6)|12)]
            code=static_mips.compile_game(struct.pack('<%dI'%len(words),*words),0x80010000,0x80010000)[0]
            name='game'+str(len(checks))
            source+=code.replace('game_game_main',name)
            checks.append('memset(r,0,sizeof r);r[2]=7;'+name+'();assert('+test+');')
        old,new=0x00401821,0x00402021
        lw=0x8c020000
        for op,value in [(lw,0x88776655),(0x80020003,0xffffff88),(0x90020003,0x88),
                         (0x84020002,0xffff8877),(0x94020002,0x8877)]:
            case([op,old,new],f'r[3]==7&&r[4]=={value}u')
        case([lw,0x24420001,old],'r[2]==8&&r[3]==8')
        case([lw,lw+4,old,new],'r[3]==0x88776655&&r[4]==0x44332211')
        case([0x10000002,lw,0xffffffff,old,new],'r[3]==7&&r[4]==0x88776655')
        case([0x24050007,lw,0x10450002,old,0x24060001,new],'r[3]==0x88776655&&!r[6]')
        case([0x88020004,0x98020001,0,new],'r[4]==0x11887766')
        case([0x98020001,0x88020004,0,new],'r[4]==0x11887766')
        case([0x8c000000,0,old],'!r[0]&&r[3]==7')
        case([lw,0xac020004],'mem[1]==7&&r[2]==0x88776655')
        with tempfile.TemporaryDirectory(dir=here) as tmp:
            cpp=Path(tmp)/'loads.cpp'
            cpp.write_text(source+'int main(){'+'\n'.join(checks)+'}')
            exe=cpp.with_suffix('.exe')
            subprocess.run([compiler,'-std=c++17','-O2','-static',cpp,'-o',exe],check=True)
            subprocess.run([exe],check=True,timeout=10)
