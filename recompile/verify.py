"""Check provenance, native PE layout and the Tetrade-specific acceptance run."""
from pathlib import Path
import struct
from translate import extract,translate
root=Path(__file__).resolve().parents[1]
body=extract(root/'games/Tetrade/TETRADE_PSX.bin')
assert translate(body)==(root/'recompile/game.inc').read_text()
for game in ('exports/Tetrade/Tetrade.exe','tests/results/Legacy/Tetrade.exe'):
    b=(root/game).read_bytes()
    offset=struct.unpack_from('<I',b,60)[0]
    assert b[offset:offset+6]==b'PE\x00\x00\x64\x86'
    assert b.endswith(body[0x922c:])
    assert body[:0x3d10] not in b
    for marker in (b'retro_run',b'pcsx_rearmed',b'retro_load_game',b'PS-X EXE'):
        assert marker not in b
    assert b'vulkan-1.dll' in b.lower()
    print(game,'PE x64, data section matches, original MIPS code and emulator markers absent')
log=(root/'tests/results/Tetrade/native-test.log').read_text()
assert 'Binding restore: P, LMB, Xbox Y' in log
assert 'frame 599 mode 1 menu 1 score 88' in log
assert 'PASS:' in log
print('Verified native gameplay and rebound controls')
