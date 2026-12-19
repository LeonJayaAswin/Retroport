"""Workspace compiler driver. Only validated profiles enter code generation."""
import sys, tempfile, subprocess, shutil, traceback
from pathlib import Path
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here))
import translate, profiles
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
        (temp/'game.inc').write_text(translate.translate(body,profile))
        (temp/'generated.hpp').write_text(profiles.header(profile))
        def run(args):
            print(*args,file=log,flush=True)
            subprocess.run(args,check=True,stdout=log,stderr=log,cwd=temp)
        run([llvm/'llvm-dlltool.exe','-m','i386:x86-64','-d',root/'native/vulkan.def','-l','vulkan.a'])
        run([llvm/'clang++.exe','-std=c++17','-O2','-static','-s','-municode','-mwindows',
            '-I'+str(here),'-I'+str(tools/'Vulkan-Headers-1.3.290/include'),
            'runtime.cpp','vulkan.a','-lgdi32','-lshell32','-lwinmm','-lxinput9_1_0','-o','game.exe'])
        with (temp/'game.exe').open('ab') as f:f.write(b'RP-PONG' if pong else body[0x922c:])
        with tempfile.NamedTemporaryFile(dir=dst.parent,delete=False) as f:
            stage=Path(f.name)
        try:
            shutil.copyfile(temp/'game.exe',stage)
            stage.rename(dst)
        finally:
            stage.unlink(missing_ok=True)
        print('Compiled',1 if pong else len(translate.functions),'game routines for x64',file=log)
if __name__=='__main__':
    with (here/'build.log').open('w') as log:
        try:
            if sys.argv[1]=='--inspect':
                p,_,dest=profiles.save(sys.argv[2])
                out=Path(sys.argv[3])
                label=p['adapter'] or 'Unrecognized PS1 build'
                summary=f"{label}    /    {len(p['functions'])} candidate functions    /    {len(p['prompts'])} prompt strings"
                hint=(f"Ready for x64. {len(p['hooks'])} verified services. F1 edits bindings inside the game." if p['exportable'] else 'Blocked: '+', '.join(p['blockers']))
                out.write_text('\n'.join([str(int(p['exportable'])),summary,hint,dest.name]),encoding='ascii')
            else:build(Path(sys.argv[1]),Path(sys.argv[2]),log)
        except Exception:
            if sys.argv[1]=='--inspect':
                Path(sys.argv[3]).write_text("0\nAnalysis failed\n"+str(sys.exc_info()[1]).replace('\n',' ')+"\n",encoding='ascii',errors='replace')
            traceback.print_exc(file=log)
            raise
