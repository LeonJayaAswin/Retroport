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
    def test_split_audio_disc(self):
        audio=self.folder/'music.bin'
        audio.write_bytes(bytes(2352*4))
        self.cue.write_text('FILE "disc.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n'
                            'FILE "music.bin" BINARY\n TRACK 02 AUDIO\n INDEX 01 00:00:00\n')
        root=disc.u32(self.blocks[16],158)
        buf=bytearray(self.blocks[root])
        i=0
        while buf[i]:i+=buf[i]
        name=b'AUDIO.DAT;1'
        xa=34+len(name)-(len(name)%2)
        row=bytearray(xa+14)
        row[0]=len(row)
        row[32]=len(name)
        row[33:33+len(name)]=name
        struct.pack_into('<I',row,2,len(self.blocks))
        struct.pack_into('<I',row,10,4*2048)
        row[xa+4:xa+8]=b'\x45\x55XA'
        buf[i:i+len(row)]=row
        self.blocks[root]=buf
        self.write()
        for src in (self.track,audio,self.cue):
            data,_,_,meta=disc.read_image(src)
            self.assertEqual(data,self.expected)
            self.assertEqual(meta['cue_file'],self.cue.name)
            self.assertEqual(meta['audio_tracks'],1)
        buf[i+xa+4]=0x0d
        self.write()
        with self.assertRaisesRegex(ValueError,'Truncated disc'):disc.read_image(self.cue)
        buf[i+xa+4]=0x45
        self.write()
        audio.write_bytes(bytes(2352*3))
        with self.assertRaisesRegex(ValueError,'truncated CD audio'):disc.read_image(self.track)
        audio.unlink()
        with self.assertRaisesRegex(ValueError,'Missing audio'):disc.read_image(self.cue)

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
