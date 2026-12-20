$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$bin=Join-Path (Resolve-Path '../tools/llvm-mingw-20261215-ucrt-x86_64') 'bin'
$env:Path="$bin;$env:Path"
windres.exe -i code.rc -o code.o
if($LASTEXITCODE){throw "Resource compile failed"}
clang++.exe -std=c++17 -O2 -static -s -municode -mwindows studio.cpp code.o -lbcrypt -lole32 -luuid -lcomdlg32 -lgdi32 -lgdiplus -lcomctl32 -lshell32 -o ../RetroPortNative.exe
if($LASTEXITCODE){throw "Studio build failed"}
