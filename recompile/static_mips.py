"""Static MIPS-I control flow for homebrew with explicit RetroPort services."""
import struct

def compile_game(data,base,entry,hooks=None):
    hooks=hooks or {}
    if not isinstance(hooks,dict) or len(hooks)>4:
        raise ValueError('Invalid homebrew service map')
    mapped={}
    for name,address in hooks.items():
        if name not in ('exit','present','read','pad') or not isinstance(address,str):
            raise ValueError('Invalid homebrew service')
        pc=int(address,0)
        if pc%4 or not base<=pc<base+len(data) or pc in mapped:
            raise ValueError('Invalid homebrew service address')
        mapped[pc]=('exit','present','read','pad').index(name)
    calls=['return;','rp_present();','rp_read();','r[2]=current[0];']
    if base&3 or entry&3 or base>>21 not in (0,1024):
        raise ValueError('Unsupported RAM mapping')
    pending=[entry]
    blocks={}
    def discover(pc,rs):
        # Adjacent address materialization is a candidate only. Dispatch
        # always uses the live register, including on alternate entry paths.
        if not rs or pc<base+4:return
        last=word(pc-4)
        if (last>>16)&31!=rs:return
        op=last>>26
        low=last&65535
        if op==15:
            candidate=low<<16
        elif op in (9,13):
            src=(last>>21)&31
            hi=0
            if src:
                if pc<base+8:return
                upper=word(pc-8)
                if upper>>16!=0x3c00|src:return
                hi=(upper&65535)<<16
            candidate=(hi+((low^32768)-32768))&0xffffffff if op==9 else hi|low
        else:return
        if candidate%4==0 and base<=candidate<base+len(data):
            pending.append(candidate)
    services=set()
    bios_sites=set()
    def word(pc):
        if not base<=pc<=base+len(data)-4:
            raise ValueError(f'External code target 0x{pc:08x}')
        return struct.unpack_from('<I',data,pc-base)[0]
    def reg(n):return f'r[{n}]' if n else '0u'
    def emit(pc,slot=False):
        # Capture operands before retiring the previous load. This works
        # across branches too, including a load in a branch delay slot.
        w=word(pc)
        rs,rt=(w>>21)&31,(w>>16)&31
        return f'srcA={reg(rs)};srcB={reg(rt)};retire();'+instruction(pc,slot)
    def instruction(pc,slot):
        w=word(pc)
        op=w>>26
        fn=w&63
        rs,rt,rd,sh=[w>>i&31 for i in (21,16,11,6)]
        a,b='srcA','srcB'
        u=w&65535
        i=(u^32768)-32768
        def fail():raise ValueError(f'Unsupported MIPS instruction {w:08x} at {pc:08x}')
        def assign(n,v):return f'r[{n}]={v};' if n else f'(void)({v});'
        def jump(t):
            pending.append(t)
            return f'goto L{t:x};'
        if op in range(1,8) or (op==0 and fn in (8,9)):
            if slot:fail()
            delay=emit(pc+4,True)
            if op==0:
                if rt or sh or (fn==8 and rd):fail()
                link=''
                if fn==9 and rd:
                    pending.append(pc+8)
                    link=f'r[{rd}]={pc+8}u;'
                if fn==9 or rs!=31:
                    discover(pc,rs)
                # JR and JALR latch the address before the delay slot.
                # The link is visible to the delay instruction.
                exit_check='if(!target)return;' if fn==8 and rs==31 else ''
                return f'target={a};'+link+delay+exit_check+'goto dispatch;'
            if op in (2,3):
                link=''
                if op==3:
                    pending.append(pc+8)
                    link=f'r[31]={pc+8}u;'
                return link+delay+jump(((pc+4)&0xf0000000)|((w&0x3ffffff)<<2))
            if (op==1 and rt>1) or (op in (6,7) and rt):fail()
            cond={1:f'I({a})<0' if not rt else f'I({a})>=0',4:f'{a}=={b}',5:f'{a}!={b}',6:f'I({a})<=0',7:f'I({a})>0'}[op]
            if op==4 and rs==rt:return delay+jump(pc+4+i*4)
            return f'take={cond};'+delay+'if(take) '+jump(pc+4+i*4)+jump(pc+8)
        if op==0 and fn==12:
            code=(w>>6)-0x52500
            if slot:fail()
            if w==12:
                bios_sites.add(pc)
                return f'bios.syscall(r,{pc}u);'+jump(pc+4)
            if code not in range(4):
                raise ValueError(f'Unmapped MIPS SYSCALL {(w>>6):#x} at {pc:08x}')
            services.add(code)
            if not code:return 'return;'
            return calls[code]+jump(pc+4)
        if op==0:
            expr={0:f'{b}<<{sh}',2:f'{b}>>{sh}',3:f'I({b})>>{sh}',4:f'{b}<<({a}&31)',6:f'{b}>>({a}&31)',7:f'I({b})>>({a}&31)',16:'hi',18:'lo',33:f'{a}+{b}',35:f'{a}-{b}',36:f'{a}&{b}',37:f'{a}|{b}',38:f'{a}^{b}',39:f'~({a}|{b})',42:f'I({a})<I({b})',43:f'{a}<{b}'}
            if fn in expr:line=assign(rd,expr[fn])
            elif fn in (17,19):line=('hi=' if fn==17 else 'lo=')+a+';'
            elif fn in (24,25):
                mul=f'int64_t(I({a}))*I({b})' if fn==24 else f'uint64_t({a})*{b}'
                line='{uint64_t p='+mul+';lo=U(p);hi=U(p>>32);}'
            elif fn in (26,27):line=f'if({b})divide({a},{b},{int(fn==26)});else{{hi={a};lo='+ (f'I({a})<0?1u:~0u' if fn==26 else '~0u')+';}'
            else:fail()
        else:
            addr=f'{a}+U({i})'
            imm={9:addr,10:f'I({a})<{i}',11:f'{a}<U({i})',12:f'{a}&{u}u',13:f'{a}|{u}u',14:f'{a}^{u}u',15:f'{u}u<<16'}
            if op==8:
                # ADDI traps on signed overflow even when writing register zero.
                line=('{int64_t sum=int64_t(I('+a+'))+('+str(i)+');'
                      'if(sum<INT32_MIN||sum>INT32_MAX)throw runtime_error("ADDI overflow");'
                      +assign(rt,'U(sum)')+'}')
            elif op in imm:line=assign(rt,imm[op])
            elif op in (42,46):
                # SWL/SWR update only the addressed side of a little-endian word.
                shift='24-8*(ea&3)' if op==42 else '8*(ea&3)'
                direction='>>' if op==42 else '<<'
                line=(f'{{U ea={addr},shift={shift},aligned=ea&~3u;'
                      f'U mask=~0u{direction}shift;'
                      f'store<U>(aligned,(load<U>(aligned)&~mask)|({b}{direction}shift));}}')
            elif op in (40,41,43):
                typ={40:'uint8_t',41:'uint16_t',43:'U'}[op]
                line=f'store<{typ}>({addr},{b});'
            elif op in (32,33,34,35,36,37,38):
                if op in (34,38):
                    # Little-endian LWL/LWR forward a previous partial load
                    # to the merge operand only. Base still uses old srcA.
                    shift='24-8*(ea&3)' if op==34 else '8*(ea&3)'
                    direction='<<' if op==34 else '>>'
                    line=(f'{{U ea={addr},shift={shift};'
                          f'U mask=~0u{direction}shift;'
                          f'nextValue=({reg(rt)}&~mask)|(load<U>(ea&~3u){direction}shift);}}')
                else:
                    typ={32:'int8_t',33:'int16_t',35:'U',36:'uint8_t',37:'uint16_t'}[op]
                    line=f'nextValue=U(load<{typ}>({addr}));'
                line+=f'nextReg={rt};'
            else:fail()
        return line if slot else line+jump(pc+4)
    while pending:
        pc=pending.pop()
        if pc in blocks:continue
        if len(blocks)>=32768:raise ValueError('Static code limit exceeded')
        if pc in mapped:
            code=mapped[pc]
            services.add(code)
            blocks[pc]='retire();'+calls[code]+('target=r[31];if(!target)return;goto dispatch;' if code else '')
        else:
            blocks[pc]=emit(pc)
    if 1 not in services:raise ValueError('Missing native frame service')
    result=['void game_game_main(){ U target=0,srcA=0,srcB=0,nextReg=0,nextValue=0;bool take=false;',
            'auto retire=[&](){if(nextReg)r[nextReg]=nextValue;nextReg=0;};',f'goto L{entry:x};']
    if bios_sites:
        result.insert(1,'retroport::Bios bios;')
    result+= [f'L{k:x}: {v}' for k,v in sorted(blocks.items())]
    result+=['dispatch: switch(target){']
    result+=[f'case {v}u:goto L{v:x};' for v in sorted(blocks)]
    result+=['default:throw runtime_error("Indirect target outside compiled code");}}']
    return '\n'.join(result),len(blocks),sorted(services)
