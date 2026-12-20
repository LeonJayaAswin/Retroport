import unittest,tempfile,struct,json
from pathlib import Path
import profiles,translate
root=profiles.root
class Profiles(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
    def variant(self,name,update):
        body,base,entry=profiles.read(root/'games'/('Pong' if name.startswith('template') else 'Tetrade')/name)
        b=bytearray(body);update(b)
        header=bytearray(2048);header[:8]=b'PS-X EXE'
        struct.pack_into('<4I',header,16,entry,0,base,len(b))
        src=Path(self.tmp.name)/'unseen.exe'
        src.write_bytes(header+b)
        return profiles.analyze(src)
    def test_pong(self):
        p,b=profiles.analyze(root/'games/Pong/template.cue')
        self.assertTrue(p['exportable'])
        self.assertEqual(p['controls'],['Up','Down'])
        self.assertEqual(len(p['hooks']),12)
        self.assertIn('host_sortPrim();',translate.translate(b,p))
    def test_relocated_service(self):
        def patch(b):
            b[0x4500:0x4550]=b[0x610:0x660]
            struct.pack_into('<I',b,0x244,(3<<26)|(0x14500>>2))
        p,b=self.variant('template.bin',patch)
        self.assertTrue(p['exportable'])
        self.assertEqual(p['hooks'][0x4500],'display')
        self.assertIn('host_display();',translate.translate(b,p))
    def test_changed_speed(self):
        p,b=self.variant('template.bin',lambda b:b.__setitem__(0x12c,3))
        self.assertTrue(p['exportable'])
        self.assertIn('r[19]=0u+(3); // 012c',translate.translate(b,p))
    def test_bad_wrapper(self):
        p,_=self.variant('template.bin',lambda b:b.__setitem__(0x610,b[0x610]^1))
        self.assertFalse(p['exportable'])
    def test_bad_loop(self):
        p,_=self.variant('template.bin',lambda b:b.__setitem__(0,0))
        self.assertFalse(p['exportable'])
    def test_prompt_tracks_code(self):
        p,_=self.variant('TETRADE_PSX.bin',lambda b:b.__setitem__(slice(37608,37620),b'Press X'.ljust(12,b'\0')))
        self.assertTrue(p['exportable'])
        prompt=next(t for t in p['prompts'] if t['offset']==37608)
        self.assertEqual(prompt['action'],0)
        self.assertIn('controller mask',prompt['evidence'])
        self.assertIn('return 0;',profiles.header(p))
    def test_unseen_game(self):
        p,_=profiles.analyze(root/'games/MyFate/hellocpp.cue')
        self.assertFalse(p['exportable'])
        self.assertIn('Requires model rendering',p['blockers'])
        for k,f in [(34168,'memory'),(10076,'input'),(12800,'graphics')]:
            self.assertEqual(p['functions'][k]['family'],f)
            self.assertFalse(p['functions'][k]['verified'])
    def test_bad_image(self):
        src=Path(self.tmp.name)/'truncated.bin';src.write_bytes(b'PS-X EXE')
        with self.assertRaises(ValueError):profiles.read(src)
    def test_native_pong(self):
        exe=(root/'exports/Pong/Pong.exe').read_bytes()
        pe=struct.unpack_from('<I',exe,60)[0]
        self.assertEqual(exe[pe:pe+6],b'PE\0\0\x64\x86')
        self.assertNotIn(profiles.read(root/'games/Pong/template.bin')[0][:0x3b0],exe)
        self.assertNotIn(b'retro_run',exe)
        self.assertIn(b'vulkan-1.dll',exe.lower())
        self.assertIn('PASS:',(root/'tests/results/Pong/native-test.log').read_text())
if __name__=='__main__':unittest.main()
