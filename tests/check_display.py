"""Verify display tests. Run with the RE2 Disc 1 and Silent Hill CUE paths."""
import re,subprocess,sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
def verify(folder):
    first=(folder/'switch.log').read_text()
    second=(folder/'restore.log').read_text()
    for text in (first,second):
        assert 'ERROR' not in text and 'frames=' in text
    for frame,mode,quality in [(170,810,813),(3400,811,813),(3600,811,814),
                               (3700,812,814),(3900,812,815),(4000,810,815),(4100,811,815)]:
        assert f'DISPLAY {frame} mode={mode} quality={quality}' in first
    assert 'DISPLAY 10 mode=811 quality=815' in second
    assert re.search('DISPLAY 3900 .*source=640x480',first)
    print(folder.name,'PASS window modes, quality settings, 2x rendering and restart')
if __name__=='__main__':
    if len(sys.argv)!=3:raise SystemExit('Expected RE2 and Silent Hill disc paths')
    for source,prefix,keys in zip(sys.argv[1:],('5295cc','cbdaac'),('re2-input','sh-slot-input')):
        profile,=list((root/'profiles').glob(prefix+'*.json'))
        for mode,n in [('switch',4250),('restore',850)]:
            subprocess.run([root/'RetroPortPlayer.exe',Path(source).resolve(),profile.stem,
                            '--test',str(n),root/'tests'/(keys+'.txt'),'--video-test',mode],
                           check=True,timeout=120)
        verify(root/'tests/display'/profile.stem)
