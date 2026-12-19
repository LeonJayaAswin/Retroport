$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$bin=Join-Path (Resolve-Path '../tools/llvm-mingw-20261215-ucrt-x86_64') 'bin'
$env:Path="$bin;$env:Path"
$functions=[regex]::Matches((Get-Content display.hpp -Raw),'\bvk[A-Z]\w+(?=\()').Value | Sort-Object -Unique
@('LIBRARY vulkan-1.dll','EXPORTS')+$functions | Set-Content vulkan.def -Encoding ascii
llvm-dlltool.exe -m i386:x86-64 -d vulkan.def -l vulkan.a
if($LASTEXITCODE){exit 1}
windres.exe -i core.rc -o core.o
if($LASTEXITCODE){exit 1}
clang++.exe -std=c++17 -O2 -static -s -municode -mwindows -I../tools -I../tools/Vulkan-Headers-1.3.290/include main.cpp core.o vulkan.a -lcomdlg32 -lgdi32 -lshell32 -lole32 -lwinmm -lxinput9_1_0 -o ../RetroPort.exe
exit $LASTEXITCODE

