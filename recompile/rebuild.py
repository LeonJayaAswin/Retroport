"""Workspace compiler driver. Only an exact reviewed PS1 game image can enter codegen."""
import sys, tempfile, subprocess, shutil, traceback
from pathlib import Path
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here))
import translate
root=here.parent
tools=root/'tools'
llvm=tools/'llvm-mingw-20261215-ucrt-x86_64'/'bin'
def build(src,dst,log):
    body=translate.extract(src)
    if dst.exists(): raise FileExistsError(dst)
    with tempfile.TemporaryDirectory(dir=here) as scratch:
        temp=Path(scratch)
        for name in ('runtime.cpp','controls.hpp','gamehost.hpp'):
            shutil.copyfile(here/name,temp/name)
        (temp/'game.inc').write_text(translate.translate(body))
        def run(args):
            print(*args,file=log,flush=True)
            subprocess.run(args,check=True,stdout=log,stderr=log,cwd=temp)
        run([llvm/'llvm-dlltool.exe','-m','i386:x86-64','-d',root/'native/vulkan.def','-l','vulkan.a'])
        run([llvm/'clang++.exe','-std=c++17','-O2','-static','-s','-municode','-mwindows',
            '-I'+str(here),'-I'+str(tools/'Vulkan-Headers-1.3.290/include'),
            'runtime.cpp','vulkan.a','-lgdi32','-lshell32','-lwinmm','-lxinput9_1_0','-o','game.exe'])
        with (temp/'game.exe').open('ab') as f:f.write(body[0x922c:])
        with tempfile.NamedTemporaryFile(dir=dst.parent,delete=False) as f:
            stage=Path(f.name)
        try:
            shutil.copyfile(temp/'game.exe',stage)
            stage.rename(dst)
        finally:
            stage.unlink(missing_ok=True)
        print('Compiled',len(translate.functions),'game routines for x64',file=log)
if __name__=='__main__':
    with (here/'build.log').open('w') as log:
        try:build(Path(sys.argv[1]),Path(sys.argv[2]),log)
        except Exception:
            traceback.print_exc(file=log)
            raise
