"""Folder discovery for the Windows library. Never write to a source folder."""
from pathlib import Path
import os,re
import disc,profiles

def collect(root):
    errors=[]
    seen=set()
    results=[]
    def issue(path,reason):
        errors.append(f'{path.name} - {reason}')
    def add(path):
        p,_,dest=profiles.save(path)
        if dest.name not in seen:
            results.append((path,p,dest))
            seen.add(dest.name)
    def failed(err):
        issue(Path(err.filename or root),'Cannot read folder')
    for current,dirs,names in os.walk(root,onerror=failed):
        here=Path(current)
        def local(p):
            try:return not p.is_symlink() and not (p.stat().st_file_attributes & 1024 if os.name=='nt' else False)
            except OSError:return False
        dirs[:]=sorted((d for d in dirs if local(here/d)),key=str.casefold)
        files=[here/n for n in sorted(names,key=str.casefold) if local(here/n)]
        sheets=[p for p in files if p.suffix.lower()=='.cue']
        images=[p for p in files if p.suffix.lower() in ('.bin','.iso','.img')]
        used=set()
        for sheet in sheets:
            names=set()
            groups=[]
            try:
                groups=disc.cue_groups(sheet)
                for group in groups:
                    head=group.splitlines()[0]
                    m=re.fullmatch(r'(?:"([^"]+)"|(\S+))\s+BINARY\s*',head,re.I)
                    if not m:raise ValueError('Invalid track header')
                    name=m[1] or m[2]
                    names.add(name.replace('\\','/').split('/')[-1].casefold())
                    if len(groups)>1 and any(x in name for x in '/\\:'):
                        raise ValueError('Multi-track CUE must reference local track names')
                track,start,recovered=disc.cue_track(sheet)
                names.add(track.name.casefold())
                if recovered and (start or len(groups)!=1 or len(re.findall(r"(?im)^\s*TRACK\s+",groups[0]))!=1):
                    raise ValueError('Cannot safely recover track offsets')
                add(sheet)
                used.update(names)
            except (ValueError,OSError,IndexError,KeyError) as e:
                # Only bypass an unusable single-file sheet when the raw
                # image independently passes the full PS1 boot checks.
                if len(groups)<=1 and len(sheets)==1 and len(images)==1:
                    try:
                        text=groups[0] if groups else ''
                        if re.search(r'(?im)^\s*TRACK\s+\d+\s+AUDIO|^\s*INDEX\s+01\s+(?!00:00:00)',text):
                            raise ValueError('Nontrivial track layout')
                        add(images[0])
                        used.add(images[0].name.casefold())
                        continue
                    except (ValueError,OSError,IndexError,KeyError):pass
                used.update(names)
                if len(groups)<=1 and not names.intersection(p.name.casefold() for p in images) and len(images)>1:
                    used.update(p.name.casefold() for p in images)
                issue(sheet,e)
        for p in images+[p for p in files if p.suffix.lower()=='.exe']:
            if p.name.casefold() in used:continue
            try:
                if p.suffix.lower()=='.exe':
                    with p.open('rb') as f:
                        if f.read(8)!=b'PS-X EXE':continue
                add(p)
            except (ValueError,OSError,IndexError,KeyError) as e:
                issue(p,e)
    if not results and not errors:
        errors.append('No PS1 image found. Extract archives first. Choose a folder with CUE, BIN, IMG, ISO or PS-X EXE files.')
    return results,errors

def write_report(folder,out):
    games,errors=collect(folder)
    def clean(text):return str(text).replace("\n"," ").replace("\r"," ").replace("\0"," ")
    lines=[str(len(games)),clean(errors[0]) if errors else '']
    for source,p,dest in games:
        info=p['disc']
        lines.extend([str(source.relative_to(folder)),str(int(p['exportable'])),dest.name,p['sha256'],
                      clean(info.get('boot',source.name))+' / '+str(info['image_bytes']//1000000)+' MB'])
    out.write_text('\n'.join(lines)+'\n',encoding='utf-8')
    return errors
