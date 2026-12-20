"""Read-only PS1 boot discovery. Read only bounded metadata and executable sectors."""
from pathlib import Path
import re
import struct
import hashlib

SECTOR=2048

def cue_groups(path):
    if path.stat().st_size>65536:
        raise ValueError('Invalid CUE size')
    raw=path.read_bytes()
    try:
        sheet=raw.decode('utf-8-sig')
    except UnicodeDecodeError:
        sheet=raw.decode('cp1252')
    files=re.split(r'(?im)^[ \t]*FILE[ \t]+',sheet)[1:]
    return files

def matching_cue(path):
    if path.suffix.lower()!='.bin':return path
    matches=[]
    for cue in path.parent.glob('*.cue'):
        if cue.resolve().parent!=path.resolve().parent:continue
        try:groups=cue_groups(cue)
        except (ValueError,OSError):continue
        if len(groups)<2:continue
        for group in groups:
            m=re.fullmatch(r'(?:"([^"]+)"|(\S+))\s+BINARY\s*',group.splitlines()[0],re.I)
            if m and (m[1] or m[2]).casefold()==path.name.casefold():
                matches.append(cue)
                break
    if len(matches)>1:raise ValueError('Multiple CUE sheets reference this track. Select the intended CUE.')
    return matches[0] if matches else path

def audio_ranges(cue,sectors):
    ranges=[]
    cursor=sectors
    for group in cue_groups(cue)[1:]:
        if not re.search(r'(?im)^\s*TRACK\s+\d+\s+AUDIO\b',group):continue
        m=re.fullmatch(r'(?:"([^"]+)"|(\S+))\s+BINARY\s*',group.splitlines()[0],re.I)
        if not m:raise ValueError('Invalid audio track header')
        name=m[1] or m[2]
        if any(c in name for c in '/\\:') or not name.lower().endswith('.bin'):
            raise ValueError('Invalid local audio track')
        track=cue.with_name(name)
        if track.resolve().parent!=cue.resolve().parent or not track.is_file():
            raise ValueError('Missing audio track: '+name)
        size=track.stat().st_size
        if not size or size%2352:raise ValueError('Incomplete audio track: '+name)
        ranges.append((cursor,cursor+size//2352))
        cursor+=size//2352
    return ranges

def cue_track(path):
    files=cue_groups(path)
    for group in files:
        header,*lines=group.splitlines()
        match=re.fullmatch(r'(?:"([^"]+)"|(\S+))\s+BINARY\s*',header,re.I)
        tracks=re.split(r'(?im)^\s*TRACK\s+\d+\s+', '\n'.join(lines))[1:]
        if not match:continue
        for track in tracks:
            if not re.match(r'MODE[12]/(2048|2336|2352)\b',track,re.I):continue
            index=re.search(r'(?im)^\s*INDEX\s+01\s+(\d+):(\d+):(\d+)',track)
            start=0
            if index:
                m,s,f=map(int,index.groups())
                if s>=60 or f>=75:raise ValueError('Invalid CUE time')
                start=(m*60+s)*75+f
            src=match[1] or match[2]
            # Never dereference a path supplied by a CUE outside its directory.
            parts=src.replace('\\','/').split('/')
            leaf=parts[-1]
            if '..' in parts or ':' in leaf or not leaf.lower().endswith(('.bin','.iso','.img')):
                raise ValueError('Invalid CUE track path')
            local=path.with_name(leaf)
            recovered=src!=leaf
            if not local.is_file() and len(files)==1:
                local=path.with_suffix('.bin')
                recovered=True
            if not local.is_file() or local.resolve().parent!=path.resolve().parent:
                raise ValueError('Missing local data track. Keep the correct BIN beside the CUE.')
            return local,start,recovered
    raise ValueError('No supported PS1 data track in CUE')

def u32(buf,off):
    return struct.unpack_from('<I',buf,off)[0]

def executable(header,read_data,limit):
    if len(header)<SECTOR or not header.startswith(b'PS-X EXE'):
        raise ValueError('Boot file is not an unpacked PS-X EXE')
    entry,_,base,size=struct.unpack_from('<4I',header,16)
    if not size or size%4 or (base&0x1fffffff)+size>2097152 or not base<=entry<base+size:
        raise ValueError('Invalid PS1 executable segment')
    if size+SECTOR>limit:raise ValueError('Truncated boot executable')
    data=read_data(size)
    if len(data)!=size:raise ValueError('Short executable data')
    return data,base,entry

def read_image(path):
    path=matching_cue(Path(path))
    cue=path if path.suffix.lower()==".cue" else None
    start=0
    recovered=False
    if path.suffix.lower()=='.cue':
        path,start,recovered=cue_track(path)
    length=path.stat().st_size
    info={'image_bytes':length,'track':path.name,'cue_recovered':recovered}
    with path.open('rb') as f:
        def raw(off,n):
            f.seek(off)
            return f.read(n)
        header=raw(0,SECTOR)
        if header.startswith(b'PS-X EXE'):
            return (*executable(header,lambda n:raw(SECTOR,n),length),info)
        for stride,skip in ((2352,24),(2352,16),(2048,0),(2336,8)):
            pvd=raw((start+16)*stride+skip,SECTOR)
            if pvd[:7]==b'\x01CD001\x01':break
        else:raise ValueError('No ISO 9660 volume descriptor. Check the data track or image format.')
        if len(pvd)!=SECTOR or int.from_bytes(pvd[128:130],'little')!=SECTOR:
            raise ValueError('Unsupported ISO block size')
        sectors=length//stride-start
        audio=audio_ranges(cue,sectors) if cue else []
        if cue:info.update(cue_file=cue.name,audio_tracks=len(audio))
        def extent(block,n):
            if block<0 or n>2099200 or block+(n+2047)//2048>sectors:
                raise ValueError('Disc extent outside image or too large')
            return b''.join(raw((start+block+i)*stride+skip,SECTOR) for i in range((n+2047)//2048))[:n]
        cdda=set()
        def directory(block,n):
            if n>1048576:raise ValueError('Directory too large')
            buf=extent(block,n)
            result={}
            i=0
            while i<n:
                size=buf[i]
                if not size:
                    i=(i//SECTOR+1)*SECTOR
                    continue
                row=buf[i:i+size]
                if size<34 or len(row)!=size or row[32]+33>size:
                    raise ValueError('Invalid ISO directory record')
                i+=size
                if row[33] in (0,1):continue
                name=row[33:33+row[32]].decode('ascii','replace').split(';')[0].rstrip('.').upper()
                xa=34+row[32]-(row[32]%2)
                if row[xa+6:xa+8]==b'XA' and row[xa+4]&0x40:
                    cdda.add((name,u32(row,2)))
                result[name]=(u32(row,2),u32(row,10),bool(row[25]&2))
            return result
        root=directory(u32(pvd,158),u32(pvd,166))
        name='PSX.EXE'
        if 'SYSTEM.CNF' in root:
            sector,n,_=root['SYSTEM.CNF']
            cnf=extent(sector,min(n,16384))
            boot=re.search(rb'(?im)^[ \t]*BOOT\s*=\s*"?cdrom\d*:[\\/]*([^;\r\n"\0]+)',cnf)
            if not boot:raise ValueError('SYSTEM.CNF contains no PS1 BOOT record')
            name=boot[1].decode('ascii','replace').strip().upper().replace('\\','/')
        parts=name.split('/')
        if len(parts)>12:raise ValueError('Invalid BOOT path')
        entries=root
        for part in parts[:-1]:
            if part not in entries or not entries[part][2]:raise ValueError('Missing boot directory')
            entries=directory(*entries[part][:2])
        if parts[-1] not in entries:raise ValueError('Boot file missing: '+name)
        block,n,is_dir=entries[parts[-1]]
        if is_dir:raise ValueError('BOOT points to a directory')
        assets={k:v[1] for k,v in root.items() if k not in ('SYSTEM.CNF',name) and not v[2]}
        for key,(lba,length_,_) in root.items():
            if (key,lba) in cdda and lba>=sectors:
                if not any(lo<=lba and lba+(length_+2047)//2048<=hi for lo,hi in audio):
                    raise ValueError('Missing or truncated CD audio. Select the complete CUE and tracks.')
                continue
            if lba+(length_+2323)//2324>sectors:raise ValueError('Truncated disc at '+key)
        info.update(track_start=start,sector_skip=skip,boot=name,boot_sector=block,boot_bytes=n,sector_bytes=stride,
                    root_files=dict(list(assets.items())[:128]),volume=pvd[40:72].decode('ascii','replace').strip())
        # Regional/translated discs can share a boot loader but differ in assets.
        if re.fullmatch(r'[A-Z]{4}[_-]\d{3}\.\d{2}',parts[-1]):
            f.seek(0)
            info['image_sha256']=hashlib.file_digest(f,'sha256').hexdigest()
        return (*executable(extent(block,SECTOR),lambda count:extent(block+1,count),n),info)
