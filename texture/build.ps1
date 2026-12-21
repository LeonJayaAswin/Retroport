$ErrorActionPreference = 'Stop'
$oldPath = $env:Path
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    $env:Path = "$(Resolve-Path tools/llvm-mingw-20261215-ucrt-x86_64/bin);C:/Program Files/Git/usr/bin;$oldPath"
    if (!(Test-Path tools/pcsx-src)) {
        Expand-Archive -LiteralPath texture/pcsx-rearmed-e18c574.zip -DestinationPath tools/pcsx-src
    }
    python texture/prepare.py
    if ($LASTEXITCODE) { throw 'Could not apply RetroPort sampler' }
    mingw32-make.exe -C tools/pcsx-src -f Makefile.libretro platform=win ARCH=x86_64 CC=clang.exe CXX=clang++.exe DYNAREC=0 BUILTIN_GPU=neon USE_MINIZ=1 HAVE_NEON_ASM=0 TARGET=retro_texture.dll -j6
    if ($LASTEXITCODE) { throw 'Core build failed' }
    Copy-Item tools/pcsx-src/retro_texture.dll native/retro_texture.dll -Force
} finally {
    Pop-Location
    $env:Path = $oldPath
}
