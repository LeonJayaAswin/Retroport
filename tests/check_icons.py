"""Check actual player captures from both disc launch paths.
Run from the project root with each disc path and its library ID:
RetroPortPlayer.exe "<disc>" <id> --test 2900 tests/icons.txt
Then run python tests/check_icons.py.
"""
import struct
from pathlib import Path

root=Path(__file__).resolve().parent/'compat'
def capture(kind,n):
    data=(root/kind/'icons'/'frames'/f'frame-{n}.bmp').read_bytes()
    w,h=struct.unpack_from('<ii',data,18)
    assert w*3==-h*4 and h<0, 'Expected full 4:3 image'
    assert len(data)==54-w*h*4
    return data[54:],w
for kind in ['bin','cue']:
    lines=(root/kind/'icons'/'compat-test.log').read_text().splitlines()
    hits=[s for s in lines if 'replacements=' in s]
    assert hits and any('frames=2900' in line for line in lines)
    for line in hits:
        frame=int(line.split()[0])
        assert ('replacements=0 ' if frame<1919 else 'replacements=16 ') in line,line
    for frame,state in [(2039,'xbox=1 cross=1'),(2159,'xbox=0 cross=1'),(2399,'xbox=0 cross=80'),(2879,'xbox=1 cross=80')]:
        assert f'{frame} replacements=16 {state}' in hits
        assert capture(kind,frame)==capture('cue',frame)
    xbox,w=capture(kind,2039)
    mouse,_=capture(kind,2159)
    rebound,_=capture(kind,2399)
    def crop(data,x,y,width,height):
        return b''.join(data[(i*w+x)*4:(i*w+x+width)*4] for i in range(y,y+height))
    for y in (28,76):
        parts=[crop(img,168*w//320,y*w//320,w//12,w//32) for img in (xbox,mouse,rebound)]
        assert len(set(parts))==3, 'Accept and Action must follow the binding'
    assert crop(mouse,0,0,w//2,w*3//4)==crop(rebound,0,0,w//2,w*3//4)
    print(kind,'PASS: no strip, no title/options matches, 16 replacements, both Cross positions change')
