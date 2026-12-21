"""Verify separate slot write/read runs from RetroPortPlayer.exe for both games."""
from pathlib import Path
import re,subprocess,sys
root=Path(__file__).resolve().parents[1]
def verify(folder):
    def values(mode):
        text=(folder/(mode+'.log')).read_text()
        assert 'ERROR' not in text and 'frames=' in text
        return re.findall(r'SLOT (\d+) RAM=(\d+) frame=',text)
    saved=values('write')
    assert [i for i,_ in saved]==['1','2'] and saved[0][1]!=saved[1][1]
    assert values('read')==saved[::-1]
    assert (folder/'browser.bmp').stat().st_size>54
    print(folder.name,'PASS: Continue slot 2, then select slot 1, both memory checks matched')
if __name__=='__main__':
    for source,prefix,inputs in zip(sys.argv[1:],('5295cc','cbdaac'),('re2-input','sh-slot-input')):
        profile,=list((root/'profiles').glob(prefix+'*.json'))
        for mode,n in [('write',4150),('read',600)]:
            subprocess.run([root/'RetroPortPlayer.exe',Path(source).resolve(),profile.stem,
                            '--test',str(n),root/'tests'/(inputs+'.txt'),'--slot-test',mode],
                           check=True,timeout=120)
        verify(root/'tests/slots'/profile.stem)
