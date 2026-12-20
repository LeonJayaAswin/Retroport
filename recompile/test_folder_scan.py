from pathlib import Path
import tempfile, unittest, shutil
from unittest.mock import patch
import folder_scan, profiles

class Folders(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.folder=self.root/'imports'
        self.folder.mkdir()
        self.source=profiles.root/'games/Pong/template.bin'
        self.other=profiles.root/'games/Tetrade/TETRADE_PSX.bin'
        mock=patch.object(profiles,'root',self.root)
        mock.start()
        self.addCleanup(mock.stop)

    def test_stale_path_and_duplicate(self):
        d=self.folder/'nested'/'part 1'
        d.mkdir(parents=True)
        shutil.copyfile(self.source,d/'Disc.bin')
        sheet=d/'Disc.cue'
        data='FILE "D:\\old\\bad.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00'
        sheet.write_text(data)
        shutil.copyfile(self.source,d/'extra.iso')
        items,errors=folder_scan.collect(self.folder)
        self.assertEqual(errors,[])
        self.assertEqual([row[0] for row in items],[sheet])
        self.assertEqual(sheet.read_text(),data)

    def test_mixed(self):
        shutil.copyfile(self.source,self.folder/'Disc 1.bin')
        shutil.copyfile(self.other,self.folder/'Disc 2.img')
        (self.folder/'broken.bin').write_bytes(b'x')
        (self.folder/'setup.exe').write_bytes(b'MZ')
        items,errors=folder_scan.collect(self.folder)
        self.assertEqual(len(items),2)
        self.assertEqual(len(errors),1)
        self.assertIn('broken.bin',errors[0])

    def test_rename(self):
        shutil.copyfile(self.source,self.folder/'renamed.bin')
        (self.folder/'old.cue').write_text('FILE "missing.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00')
        items,errors=folder_scan.collect(self.folder)
        self.assertEqual(errors,[])
        self.assertEqual(items[0][0].name,'renamed.bin')
        shutil.copyfile(self.other,self.folder/'other.bin')
        items,errors=folder_scan.collect(self.folder)
        self.assertFalse(items)
        self.assertTrue(errors)

    def test_missing_audio(self):
        shutil.copyfile(self.source,self.folder/'disc.bin')
        (self.folder/'game.cue').write_text('FILE "disc.bin" BINARY\n TRACK 01 MODE2/2352\nFILE "audio.bin" BINARY\n TRACK 02 AUDIO\n')
        items,errors=folder_scan.collect(self.folder)
        self.assertFalse(items)
        self.assertIn('Missing audio',errors[0])
        (self.folder/'audio.bin').write_bytes(bytes(2352))
        items,errors=folder_scan.collect(self.folder)
        self.assertEqual(len(items),1)
        self.assertEqual(errors,[])

    def test_empty(self):
        items,errors=folder_scan.collect(self.folder)
        self.assertFalse(items)
        self.assertIn('No PS1 image',errors[0])

    def test_report(self):
        shutil.copyfile(self.source,self.folder/'déjà.bin')
        out=self.root/'result'
        folder_scan.write_report(self.folder,out)
        lines=out.read_text(encoding='utf8').splitlines()
        self.assertEqual(lines[:3],['1','','déjà.bin'])
        self.assertEqual(len(lines),7)
