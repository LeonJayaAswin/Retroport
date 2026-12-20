"""Run from the workspace after building the disc player.
python tests/check_saves.py "<Resident Evil 2 Disc 1.cue>" <library-id>
"""
from pathlib import Path
import re,sys,subprocess
root=Path(__file__).resolve().parents[1]
def verify(folder):
    write,read=[(folder/(mode+'.log')).read_text() for mode in ('write','read')]
    assert 'PASS strip=1' in write and 'PASS strip=0' in read
    assert 'Restored memory card' in read and 'PASS damaged save rejected' in read
    saved=re.findall(r'PASS write RAM=(\d+)',write)
    loaded=re.findall(r'PASS read RAM=(\d+)',read)
    assert len(set(saved))==2 and loaded==saved
    newer=re.search(r'Newer card=(\d+)',write)[1]
    assert re.findall(r'PASS read RAM=\d+ card=(\d+)',read)==[newer,newer]
    assert 'frames=4100' in write and 'frames=1320' in read
    print('PASS: strip preference, previous and current saves, newer card preserved, corruption rejected')
if __name__=='__main__':
    disc,game=sys.argv[1:]
    assert re.fullmatch('[a-f0-9]{64}',game)
    for mode,count in [('write',4100),('read',1320)]:
        subprocess.run([root/'RetroPortPlayer.exe',Path(disc).resolve(),game,'--test',str(count),
                        root/'tests/re2-input.txt','--save-test',mode],cwd=root,check=True,timeout=120)
    verify(root/'tests/saves'/game)
