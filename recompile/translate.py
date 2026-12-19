"""Ahead-of-time MIPS I -> direct C++ control flow. Tetrade 1.0 profile."""
import hashlib,struct,sys
from pathlib import Path
out=Path(__file__).resolve().parent
def extract(path):
    b=Path(path).read_bytes()
    if b.startswith(b'PS-X EXE'): exe=b
    else:
        pos=b.find(b'PS-X EXE')
        if pos<0: raise ValueError("Missing PS-X EXE")
        stride=2352 if pos%2352==24 else 2048
        exe=b''.join(b[i:i+2048] for i in range(pos,min(len(b),pos+311*stride),stride))
    if struct.unpack_from('<II',exe,24)!=(0x80010000,634880): raise ValueError("Unknown load layout")
    body=exe[2048:636928]
    if hashlib.sha256(body).hexdigest()!='4d5f11d59e9115da64691a8c935699583815f6cee86e5d8a6a355918c7734a27':
        raise ValueError("Unknown game revision. No translation profile.")
    return body

# Mapped game functions in link order. Addresses relative to 0x80010000.
names="""rotation_state rotation_test pick_piece random_piece valid_move place_piece remove_row
garbage music_speed check_lines squares draw_piece draw_board swap shuffle reverse_columns
reverse_rows transpose rotate_cw rotate_ccw rotate init_game reset_player init_player last_y
lose play menu marathon versus game_main""".split()
starts=[int(x,16) for x in """0 4c 11c 1cc 220 304 3a4 43c 53c 5a4 870 92c a90 dc8 de4 e74 f48
1010 10d8 1158 11d8 14f8 1a6c 1c84 1e24 1e98 20b4 2b1c 33f0 3630 3bc4""".split()]
functions=dict(zip(starts,names))
hooks={0x4160:'texture',0x41e0:'sprite',0x4318:'sheet',0x44a8:'draw',0x44e8:'rectangle',
       0x45c8:'present',0x4894:'timer',0x49c4:'pressed',0x4a34:'held',0x4c30:'font',
       0x4d44:'text',0x5004:'play_sound',0x5130:'stop_sound',0x5154:'pitch',0x5190:'load_sound',
       0x7a7c:'allocate',0x7ed8:'random_value',0x7f08:'seed'}
# Host initializes devices up front, polls both pads at frame end, no BIOS logging.
ignored={0x4718,0x4b38,0x5250,0x48a0,0x5868,0x7904,0x64a0,0x4ab0}
def translate(body,profile=None):
    pong=profile and profile['adapter']=='Pong'
    table={0:'game_main'} if pong else functions
    services=profile['hooks'] if profile else hooks
    ranges=list(table)
    end_pc=0x3b0 if pong else 0x3d10
    def word(pc): return struct.unpack_from('<I',body,pc)[0]
    def reg(r): return f'r[{r}]' if r else '0u'
    def emit(pc):
        w=word(pc)
        if not w:return ''
        op=w>>26; fn=w&63; shift=(w>>6)&31
        a,b,d=[reg(w>>k&31) for k in (21,16,11)]
        u=w&65535; i=u-65536 if u>=32768 else u
        def delay():
            if word(pc+4): raise ValueError(f'Nonempty delay slot {pc:x}')
        if op==3:
            delay()
            t=(w&0x3ffffff)*4-0x10000
            if not pong and t in ignored:return ''
            name='game_'+table[t] if t in table else 'host_'+services[t]
            return f'{name}();'
        if op in (1,4,5,6,7):
            delay()
            target=pc+4+i*4
            test={1:f'I({a})>=0' if w>>16&31 else f'I({a})<0',4:f'{a}=={b}',5:f'{a}!={b}',6:f'I({a})<=0',7:f'I({a})>0'}[op]
            return f'if({test}) goto L{target:x};'
        if not op:
            if fn==8:
                delay()
                assert a=='r[31]'
                return 'return;'
            if fn==13:return 'throw std::runtime_error("Arithmetic trap");'
            if fn==24:return f'product=int64_t(I({a}))*I({b}); lo=U(product); hi=U(product>>32);'
            if fn in (26,27):return f'divide({a},{b},{int(fn==26)});'
            expr={0:f'{b}<<{shift}',2:f'{b}>>{shift}',3:f'I({b})>>{shift}',16:'hi',18:'lo',
                  33:f'{a}+{b}',35:f'{a}-{b}',36:f'{a}&{b}',37:f'{a}|{b}',42:f'I({a})<I({b})'}[fn]
            return f'{d}={expr};'
        addr=f'{a}+({i})'
        if op in [40,41,43]:return f'store<{ {40:"uint8_t",41:"uint16_t",43:"U"}[op] }>({addr},{b});'
        expr={9:addr,10:f'I({a})<{i}',11:f'{a}<U({i})',12:f'{a}&{u}u',13:f'{a}|{u}u',15:f'{u}u<<16',
              33:f'load<int16_t>({addr})',35:f'load<U>({addr})',36:f'load<uint8_t>({addr})',37:f'load<uint16_t>({addr})'}[op]
        return f'{b}={expr};'
    result=['// Generated from the PS1 executable. No runtime instruction decoder.']
    for name in table.values():result.append(f'void game_{name}();')
    for start,end in zip(ranges,ranges[1:]+[end_pc]):
        lines=[(pc,emit(pc)) for pc in range(start,end,4)]
        labels={line.split('goto ')[1][:-1] for _,line in lines if 'goto ' in line}
        result.append(f'void game_{table[start]}() {{')
        for pc,line in lines:
            label=f'L{pc:x}'
            if label in labels:result.append(label+':;')
            if line:result.append(f'  {line} // {pc:04x}')
        result.append('}')
    return '\n'.join(result)
if __name__=='__main__':
    body=extract(sys.argv[1])
    (out/'game.inc').write_text(translate(body))
    # Retain constants, assets and initialized globals only, omit code & BIOS.
    (out/'data.bin').write_bytes(body[0x922c:])
    print('Translated',len(functions),'functions /',0x3d10//4,'instruction slots')

