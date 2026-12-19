"""Offline function retrieval, profile generation and deterministic export checks."""
from pathlib import Path
import re, hashlib, struct, json, sys, math
from collections import Counter
import translate
here=Path(__file__).resolve().parent
root=here.parent
model_path=here/'functions.json'
def digest(b):return hashlib.sha256(b).hexdigest()
def read(path):
    path=Path(path)
    if path.suffix.lower()=='.cue':
        if path.stat().st_size>65536:raise ValueError('Invalid CUE')
        tracks=re.findall(r'^\s*FILE\s+(?:"([^"]+)"|(\S+))\s+BINARY',path.read_text(encoding='utf-8-sig'),re.I|re.M)
        if not tracks:raise ValueError('Missing binary track')
        track=''.join(tracks[0])
        if re.search(r'[/\\:]',track) or track in ('.','..'):raise ValueError('Keep tracks beside CUE')
        path=path.with_name(track)
    with path.open('rb') as f:
        pos=0;tail=b''
        while True:
            chunk=f.read(1024*1024)
            if not chunk:raise ValueError('No unpacked PS-X EXE found')
            block=tail+chunk
            match=re.search(b'PS-X EXE',block)
            if match:
                pos+=match.start()-len(tail)
                break
            tail=block[-7:];pos+=len(chunk)
        stride=2352 if pos%2352 in (16,24) else 2048
        f.seek(pos)
        hdr=f.read(stride)
        if len(hdr)<2048:raise ValueError('Incomplete header')
        entry,_,base,size=struct.unpack_from('<4I',hdr,16)
        if not size or size%4 or (base&0x1fffffff)+size>2097152 or not base<=entry<base+size:raise ValueError('Invalid PS1 segment')
        data=b''.join(f.read(stride)[:2048] for _ in range((size+2047)//2048))[:size]
        if len(data)!=size:raise ValueError('Short track')
    return data,base,entry
def words(b):return [x[0] for x in struct.iter_unpack('<I',b)]
def calls(b,base):
    return {i*4:((x&0x3ffffff)*4|(base&0xf0000000))-base for i,x in enumerate(words(b)) if x>>26==3}
def features(b):
    # Register-aware opcode n-grams, invariant to absolute addresses.
    tokens=[]
    for w in words(b[:80]):
        op=w>>26
        tokens.append(f'{op:x}.{w&63 if not op else 0:x}.{w>>21&31 if op not in(2,3) else 0:x}')
    return Counter('/'.join(tokens[i:i+n]) for n in (1,2,3) for i in range(len(tokens)-n+1))
def norm(c):return math.sqrt(sum(x*x for x in c.values())) or 1
def similarity(a,b):
    return sum(v*b.get(k,0) for k,v in a.items())/(norm(a)*norm(b))
def classify(b,model):
    q=features(b)
    ranked=sorted(((similarity(q,s),label) for label,s in model['examples'].items()),reverse=True)
    best,label=ranked[0]
    # Similar wrappers (e.g. controller state and pad connectivity) can share
    # an entire prologue. Never interpret a similarity as a verified service.
    group='unclassified'
    if best>=0.975 and best-ranked[1][0]>0.01:
        service=label.split('.')[1]
        for family,items in {'input':'pressed held initInput isConnected readPad',
                             'memory':'allocate','graphics':'draw texture sprite sheet rectangle font text present display initGraph setBgColor createTile createTile16 createLine sortPrim FntFlush FntPrint',
                             'audio':'load_sound play_sound stop_sound pitch'}.items():
            if service in items.split():group=family
    return {'family':group,'nearest_example':label,'similarity':round(best,5),'margin':round(best-ranked[1][0],5),'verified':False}
def skeleton(b):
    # Ignore relocation of direct host calls and initial horizontal/vertical speed.
    return digest(b''.join(struct.pack('<I',0xc000000 if w>>26==3 else w&0xffff0000 if i*4 in (0x12c,0x130) else w) for i,w in enumerate(words(b))))
def normalized_prompt(data):
    # Only the bounded, NUL-terminated title prompt may differ. Keep all
    # executable code, format strings and other data under exact validation.
    title=data[37608:37620]
    if len(title)==12 and title[-1]==0 and re.fullmatch(rb'[A-Za-z !]+',title.rstrip(b'\0')):
        return data[:37608]+b'Press Start\0'+data[37620:]
    return data
def train():
    pong,base,_=read(root/'games/template.bin')
    t=translate.extract(root/'games/TETRADE_PSX.bin')
    examples={'tetrade.'+name:features(t[p:p+80]) for p,name in {**translate.functions,**translate.hooks}.items()}
    annotated={}
    for line in (root/'games/template.map').read_text().splitlines():
        if m:=re.match(r'(\w+) T (?:ffffffff)?(8\w{7}) ',line):
            annotated[int(m[2],16)-base]=m[1]
    sites=calls(pong[:0x3b0],base)
    roles={p:annotated[v] for p,v in sites.items()}
    proof={}
    for site,target in sites.items():
        name=roles[site]
        examples['pong.'+name]=features(pong[target:target+80])
        proof[name]=digest(pong[target:target+80])
    model={'examples':examples,'pong_abi':roles,'proof':proof,'loop':skeleton(pong[:0x3b0]),'tetrade':digest(t)}
    model_path.write_text(json.dumps(model,sort_keys=True))
    print('Trained nearest-neighbor model:',len(examples),'labeled function windows')
def scan_prompts(b):
    actions={'start':0,'left':1,'right':2,'up':3,'down':4,'cross':5,'x':5,'circle':6,'square':7,'l1':8}
    found=[]
    for m in re.finditer(rb'[\x20-\x7e]{2,96}\0',b):
        text=m[0][:-1].decode()
        match=re.fullmatch(r'(?:(press|push|hit|tap)\s+)?(start|cross|circle|square|left|right|up|down|l1|x)(?: button)?[! .]*',text,re.I)
        if match:found.append(dict(offset=m.start(),text=text,action=actions[match[2].lower()],standalone=not match[1]))
    return found[:64]
def analyze(path):
    data,base,entry=read(path)
    model=json.loads(model_path.read_text())
    # Bound speculative scanning; always include known code prefixes.
    edges=calls(data[:262144],base)
    targets=Counter(x for x in edges.values() if 0<=x<len(data)-80)
    predicted={p:classify(data[p:p+80],model) for p in dict.fromkeys([*list(targets)[:120],*(x for x,_ in targets.most_common(64))])}
    files=sorted(set(x.decode() for x in re.findall(rb'\\[A-Za-z0-9_.\\-]{2,64};1',data)))
    report=dict(sha256=digest(data),entry=hex(entry),load=hex(base),size=len(data),model='opcode n-gram nearest neighbor',functions=predicted,
        prompts=scan_prompts(data),disc_assets=files[:64],exportable=False,adapter=None,blockers=[],hooks={})
    if digest(normalized_prompt(data))==model['tetrade'] and base==0x80010000 and entry==0x80017970:
        report.update(adapter='Tetrade',hooks=translate.hooks,exportable=True)
    elif len(data)>=0x4000 and skeleton(data[:0x3b0])==model['loop']:
        report['adapter']='Pong'
        if base!=0x80010000 or entry!=0x80012484:report['blockers'].append('Unexpected address layout')
        if not all(1<=struct.unpack_from('<H',data,p)[0]<=6 for p in (0x12c,0x130)):report['blockers'].append('Unsupported ball speed')
        for address,expected in model['pong_abi'].items():
            p=edges.get(int(address))
            guess=predicted.get(p,{})
            if guess.get('nearest_example')!='pong.'+expected or digest(data[p:p+80])!=model['proof'][expected]:
                report['blockers'].append('Unverified service at '+hex(int(address)));continue
            report['hooks'][p]=guess['nearest_example'].split('.')[1]
        report['exportable']=not report['blockers']
    else:
        report['blockers'].append('No validated native game loop or SDK adapter')
        if files:report['blockers'].append('Requires disc asset loading')
        if any(x.endswith('.SMD;1') for x in files):report['blockers'].append('Requires model rendering')
    if report['exportable']:
        for pos,name in report['hooks'].items():
            if pos in predicted:predicted[pos].update(verified=True,service=name)
        code=words(data[:0x3b0 if report['adapter']=='Pong' else 0x3d10])
        # PSn00bSDK performs active-low tests via ANDI, or passes a mask in a1.
        masks={16:'Up',32:'Right',64:'Down',128:'Left',8:'Start',0x4000:'Cross',0x2000:'Circle',0x8000:'Square',1024:'L1'}
        if report['adapter']=='Pong':
            used={w&65535 for w in code if w>>26==12}
        else:
            used={w&65535 for w in code if w>>16 in (0x2405,0x3405)}
        report['controls']=[label for m,label in masks.items() if m in used]
    # Recover actual input mask following a text draw. Prefer this over the
    # printed word when localization or a hack changes the visible label.
    if report['adapter']=='Tetrade' and report['exportable']:
        if not any(p['offset']==37608 for p in report['prompts']):
            report['prompts'].append(dict(offset=37608,text=data[37608:37620].rstrip(b'\0').decode(),action=0,standalone=False))
        api={name:(3<<26)|(((base+offset)&0xfffffff)>>2) for offset,name in report['hooks'].items()}
        for prompt in report['prompts']:
            lookup=prompt['offset']+base
            for idx,w in enumerate(code[:-2]):
                if w>>16!=0x3c07 or code[idx+1]>>16!=0x24e7:continue
                if ((w&65535)<<16)+((code[idx+1]&65535)^32768)-32768!=lookup:continue
                block=code[idx+2:idx+18]
                if api['text'] not in block:continue
                for j,x in enumerate(block):
                    if x==api['pressed'] and j>=2 and block[j-2]>>16 in (0x2405,0x3405):
                        mask=block[j-2]&65535
                        if mask in (8,128,32,16,64,16384,8192,32768,1024):
                            prompt['action']=(8,128,32,16,64,16384,8192,32768,1024).index(mask)
                            prompt['evidence']='controller mask after draw'
    return report,data

def header(profile):
    if profile['adapter']=='Pong':
        assert profile['controls']==['Up','Down']
        return '#define RP_PONG 1\n'
    # Only emit integers derived from validated call arguments. No disc text is code.
    cases=''.join(f'case {p["offset"]+65536}:return {p["action"]};' for p in profile['prompts'])
    return '#define RP_PROFILE 1\ninline int actionFor(unsigned addr){switch(addr&0x1fffffffu){'+cases+'default:return -1;}}\n'
def save(path):
    p,b=analyze(path)
    out=root/'profiles';out.mkdir(exist_ok=True)
    dest=out/(p['sha256']+'.json')
    dest.write_text(json.dumps(p,indent=2))
    return p,b,dest
if __name__=='__main__':
    if sys.argv[1]=='--train':train()
    else:
        for src in sys.argv[1:]:
            p,b,d=save(src)
            print(src,p['adapter'],p['exportable'],len(p['functions']),p['blockers'],d.name[:10])
