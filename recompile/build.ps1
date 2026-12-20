$ErrorActionPreference='Stop'
Set-Location "$PSScriptRoot/.."
$bin=Join-Path (Resolve-Path 'tools/llvm-mingw-20261215-ucrt-x86_64') 'bin'
$env:Path="$bin;$env:Path"
python recompile/translate.py games/Tetrade/TETRADE_PSX.bin
if($LASTEXITCODE){throw "Translation failed"}
llvm-dlltool.exe -m i386:x86-64 -d native/vulkan.def -l recompile/vulkan.a
if($LASTEXITCODE){throw "Vulkan imports failed"}
clang++.exe -std=c++17 -O2 -static -s -municode -mwindows "-Itools/Vulkan-Headers-1.3.290/include" recompile/runtime.cpp recompile/vulkan.a -lgdi32 -lshell32 -lwinmm -lxinput9_1_0 -o recompile/player.exe
if($LASTEXITCODE){throw "C++ build failed"}
python -c "from pathlib import Path; Path('recompile/Tetrade-test.exe').write_bytes(Path('recompile/player.exe').read_bytes()+Path('recompile/data.bin').read_bytes())"

