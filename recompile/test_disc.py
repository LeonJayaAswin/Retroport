import tempfile, unittest, struct
from pathlib import Path
import disc

class DiscTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.folder=Path(self.tmp.name)
        self.track=self.folder/'disc.bin'
        self.cue=self.folder/'disc.cue'
        self.cue.write_text('FILE "C:\\Old\\Other name.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n')
        raw=(Path(__file__).resolve().parents[1]/'games/Pong/template.bin').read_bytes()
        self.blocks=[raw[p+24:p+2072] for p in range(0,len(raw),2352)]
        self.expected=b''.join(self.blocks[25:35])
    def write(self,stride=2352,offset=24,lead=0):
        with self.track.open('wb') as f:
            f.write(bytes(lead*stride))
            for b in self.blocks:
                f.write(bytes(offset)+b+bytes(stride-offset-len(b)))
    def test_layouts(self):
        for stride,offset in ((2048,0),(2352,16),(2352,24),(2336,8)):
            self.write(stride,offset)
            payload,_,_,meta=disc.read_image(self.track)
            self.assertEqual(payload,self.expected)
            self.assertEqual(meta['sector_bytes'],stride)
    def test_stale_absolute_and_decoy(self):
        self.blocks[4]=b'PS-X EXE'+bytes(2040)
        self.write()
        data,_,_,meta=disc.read_image(self.cue)
        self.assertTrue(meta['cue_recovered'])
        self.assertEqual(data,self.expected)
    def test_bad_reference(self):
        self.write()
        self.cue.write_text('FILE "../other.bin" BINARY\n TRACK 01 MODE2/2352\n')
        with self.assertRaises(ValueError):disc.read_image(self.cue)
    def test_multitrack_no_guess(self):
        self.write()
        self.cue.write_text(self.cue.read_text()+'FILE "audio.bin" BINARY\n TRACK 02 AUDIO\n')
        with self.assertRaises(ValueError):disc.read_image(self.cue)
    def test_pregap(self):
        self.write(lead=150)
        self.cue.write_text(self.cue.read_text().replace('00:00:00','00:02:00'))
        self.assertEqual(disc.read_image(self.cue)[0],self.expected)
    def test_partial_disc(self):
        self.write()
        with self.track.open('r+b') as f:f.truncate(25*2352)
        with self.assertRaises(ValueError):disc.read_image(self.track)
    def test_shared_loader(self):
        for i in (22,23):
            self.blocks[i]=self.blocks[i].replace(b'TEMPLATE.EXE',b'SLUS_000.00 ').replace(b'template.exe',b'slus_000.00 ')
        self.blocks[23]=self.blocks[23].replace(b'00 ;',b'00; ')
        self.blocks[22]=self.blocks[22].replace(b'00 ;',b'00; ')
        self.write()
        a=disc.read_image(self.track)
        with self.track.open('ab') as f:f.write(bytes(2352))
        b=disc.read_image(self.track)
        self.assertEqual(a[0],b[0])
        self.assertNotEqual(a[3]['image_sha256'],b[3]['image_sha256'])

if __name__=='__main__':unittest.main()
