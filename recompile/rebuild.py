"""Workspace compiler driver. Only validated profiles enter code generation."""
import sys, tempfile, subprocess, shutil, traceback
from pathlib import Path
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here))
import translate, profiles, static_mips, disc, hashlib
root=here.parent
tools=root/'tools'
llvm=tools/'llvm-mingw-20261215-ucrt-x86_64'/'bin'
def build(src,dst,log):
    profile,body,path=profiles.save(src)
    print('Profile:',path,file=log)
    if not profile['exportable']: raise ValueError(', '.join(profile['blockers']))
    pong=profile['adapter']=='Pong'
    if dst.exists(): raise FileExistsError(dst)
    with tempfile.TemporaryDirectory(dir=here) as scratch:
        temp=Path(scratch)
        for name in ('runtime.cpp','controls.hpp','gamehost.hpp'):
            shutil.copyfile(here/name,temp/name)
        generic=profile['adapter']=='Static MIPS'
        meta=profile['disc']
        header=profiles.header(profile)
        if generic:
            code,count,_=static_mips.compile_game(body,int(profile['load'],16),int(profile['entry'],16),profile['hooks'])
            header+=f"#define RP_STATIC 1\nconstexpr unsigned rpBase={profile['load']};\n"
        else:
            code=translate.translate(body,profile)
            count=1 if pong else len(translate.functions)
        stream=generic and 2 in profile['services']
        if stream:
            stride,skip=meta['sector_bytes'],meta['sector_skip']
            start=meta['track_start']*stride
            length=meta['image_bytes']-start
            if length%stride:raise ValueError('Partial disc sector')
            boot=(meta['boot_sector']+1)*2048
        else:
            payload=body if generic else body[0x3b0 if pong else 0x922c:]
            stride,skip,boot=2048,0,0
            length=(len(payload)+2047)//2048*2048
        size=len(body) if stream else len(payload)
        header+=f'#define RP_STREAM 1\nconstexpr unsigned long long rpBytes={length}ull,rpOffset={boot}ull,rpSize={size}ull,rpSector={stride},rpSkip={skip};\n'
        (temp/'game.inc').write_text(code)
        (temp/'generated.hpp').write_text(header)
        def run(args):
            print(*args,file=log,flush=True)
            subprocess.run(args,check=True,stdout=log,stderr=log,cwd=temp)
        run([llvm/'llvm-dlltool.exe','-m','i386:x86-64','-d',root/'native/vulkan.def','-l','vulkan.a'])
        run([llvm/'clang++.exe','-std=c++17','-O2','-static','-s','-municode','-mwindows',
            '-I'+str(here),'-I'+str(tools/'Vulkan-Headers-1.3.290/include'),
            'runtime.cpp','vulkan.a','-lgdi32','-lshell32','-lwinmm','-lxinput9_1_0','-o','game.exe'])
        with (temp/'game.exe').open('ab') as f:
            if stream:
                track=disc.cue_track(src)[0] if src.suffix.lower()=='.cue' else src
                digest=hashlib.sha256()
                with track.open('rb') as image:
                    pos=0
                    while chunk:=image.read(1024*1024):
                        digest.update(chunk)
                        f.write(chunk[max(0,start-pos):])
                        pos+=len(chunk)
                if digest.hexdigest()!=meta['image_sha256']:
                    raise ValueError('Disc changed during export')
            else:
                f.write(payload)
                f.write(bytes(length-len(payload)))
            f.write(b'RPSTRM01')
        with tempfile.NamedTemporaryFile(dir=dst.parent,delete=False) as f:
            stage=Path(f.name)
        try:
            shutil.copyfile(temp/'game.exe',stage)
            stage.rename(dst)
        finally:
            stage.unlink(missing_ok=True)
        print('Compiled',count,'instructions' if generic else 'game routines for x64',file=log)
if __name__=='__main__':
    with (here/'build.log').open('w') as log:
        try:
            if sys.argv[1]=='--folder':
                import folder_scan
                for error in folder_scan.write_report(Path(sys.argv[2]),Path(sys.argv[3])):
                    print(error,file=log)
            elif sys.argv[1]=='--inspect':
                p,_,dest=profiles.save(sys.argv[2])
                out=Path(sys.argv[3])
                label=p['adapter'] or 'Unrecognized PS1 build'
                summary=f"{label}    /    {len(p['functions'])} candidate functions    /    {len(p['prompts'])} prompt strings"
                hint=(f"Ready for x64. {len(p['hooks'])} mapped services. F1 edits bindings inside the game." if p['exportable'] else 'Blocked: '+', '.join(p['blockers']))
                if not p['exportable'] and p['disc'].get('boot'):
                    boot=p['disc']['boot'][:30]
                    hint=f"{boot}  /  {p['disc']['image_bytes']/1e6:.1f} MB  /  "+("Recovered local BIN" if p['disc']['cue_recovered'] else "Disc read successfully")
                out.write_text('\n'.join([str(int(p['exportable'])),summary,hint,dest.name,p['sha256'],p['disc'].get('cue_file','')]),encoding='utf-8')
            else:build(Path(sys.argv[1]),Path(sys.argv[2]),log)
        except Exception:
            if sys.argv[1]=='--inspect':
                Path(sys.argv[3]).write_text("0\nAnalysis failed\n"+str(sys.exc_info()[1]).replace('\n',' ')+"\n",encoding='ascii',errors='replace')
            traceback.print_exc(file=log)
            raise
