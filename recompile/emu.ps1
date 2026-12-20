param([string]$OutputName='RetroPortPlayer.exe')
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$env:Path="$(Resolve-Path ../tools/llvm-mingw-20261215-ucrt-x86_64/bin);$env:Path"
clang++.exe -std=c++17 -O2 -static -s -municode -mwindows -I../tools -I../tools/Vulkan-Headers-1.3.290/include emu.cpp ../native/vulkan.a -lgdi32 -lshell32 -lole32 -lwinmm -lxinput9_1_0 -o "../$OutputName"
if($LASTEXITCODE){throw "Player build failed"}
