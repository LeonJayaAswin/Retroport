"""Build a self-contained test disc without a game dump or external SDK."""
import struct
import tempfile
import unittest
from pathlib import Path
import static_mips, rebuild, profiles

def fixture(mapped=False):
    iso=bytearray(32*2048)
    p=16*2048
    iso[p:p+7]=b'\1CD001\1'
    struct.pack_into('<H',iso,p+128,2048)
    struct.pack_into('<I',iso,p+158,18)
    struct.pack_into('<I',iso,p+166,2048)
    p=18*2048
    iso[p]=44
    struct.pack_into('<I',iso,p+2,19)
    struct.pack_into('<I',iso,p+10,4096)
    iso[p+32:p+44]=b'\x0bPSX.EXE;001'
    p=19*2048
    iso[p:p+8]=b'PS-X EXE'
    base=0x80018000
    struct.pack_into('<4I',iso,p+16,base,0,base,2048)
    def service(n):return (0x52500+n)<<6|12
    # Read one pixel straddling sectors 26/27 each frame. Increment
    # it in a subroutine with live JAL and JR delay slots.
    words=[0x2404001a,0x240507fe,0x3c068008,0x24070004,service(2),
           0x8cc80000,0,0x0c000000|((base+13*4)>>2&0x3ffffff),0x26100001,
           0x3c048008,service(1),0x1000fff4,0,
           0x01104021,0x03e00008,0xacc80000]
    if mapped:
        def jal(offset):return 0x0c000000|(((base+offset)>>2)&0x3ffffff)
        words=words[:4]+[jal(0x100),0,0x8cc80000,0,jal(60),0x26100001,
                         0x3c048008,jal(0x104),0,0x1000fff2,0]+words[13:]
    struct.pack_into('<%dI'%len(words),iso,p+2048,*words)
    struct.pack_into('<I',iso,27*2048-2,0xff123400)
    return iso

class StaticTests(unittest.TestCase):
    def test_branch_and_call(self):
        with tempfile.TemporaryDirectory() as d:
            src=Path(d)/'fixture.iso'
            src.write_bytes(fixture())
            p,b=profiles.analyze(src)
            self.assertEqual(p['adapter'],'Static MIPS',p)
            self.assertEqual(p['services'],[1,2])
            code,_,_=static_mips.compile_game(b,0x80018000,0x80018000)
            self.assertIn('goto L80018034',code)
            self.assertIn('case 2147581988u:',code)
    def test_mapped_function(self):
        # Ordinary JAL to a framebuffer wrapper, with its address from a link map.
        body=struct.pack('<5I',0x0c004004,0x3c048008,0x1000fffd,0,0xffffffff)
        code,_,services=static_mips.compile_game(body,0x80010000,0x80010000,
                                                {'present':'0x80010010'})
        self.assertEqual(services,[1])
        self.assertIn('rp_present();target=r[31];if(!target)return;goto dispatch;',code)
        with self.assertRaises(ValueError):
            static_mips.compile_game(body,0x80010000,0x80010000,{'present':'0x80010011'})

    def test_reject(self):
        for op in (0xffffffff,0x03e0f809,0x0bffffff,0x8c420000,0x0000000c):
            with self.assertRaises(ValueError):
                static_mips.compile_game(struct.pack('<II',op,1),0,0)
    def test_log(self):
        import os
        if 'RP_STREAM_LOG' not in os.environ:self.skipTest('Optional Windows gameplay log')
        text=Path(os.environ['RP_STREAM_LOG']).read_text()
        for frame in (0,599):
            self.assertIn(f'frame {frame} pixel {0xff123401+frame}',text)
        self.assertIn('PASS:',text)

if __name__=='__main__':
    import sys
    with tempfile.TemporaryDirectory() as d:
        src=Path(d)/'fixture.iso'
        mapped='--mapped' in sys.argv
        src.write_bytes(fixture(mapped))
        if mapped:
            import json
            from unittest.mock import patch
            services=Path(d)/'services'
            services.mkdir()
            key=profiles.digest(profiles.read(src)[0])
            (services/(key+'.json')).write_text(json.dumps({'read':'0x80018100','present':'0x80018104'}))
            with patch.object(profiles,'here',Path(d)):
                rebuild.build(src,Path(sys.argv[1]),sys.stdout)
        else:
            rebuild.build(src,Path(sys.argv[1]),sys.stdout)
