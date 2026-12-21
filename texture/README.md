# RetroPort texture sampler

The source for native/retro_texture.dll consists of the included [PCSX-ReARMed archive](pcsx-rearmed-e18c574.zip) from [upstream](https://github.com/libretro/pcsx_rearmed/tree/e18c57469424764a191275868fa292da5899cb42), the three headers in this directory and the changes applied by prepare.py. See [GPL v2](COPYING) and individual source notices. Distribute the corresponding sources with the DLL.

Close the player. Run `powershell -ExecutionPolicy Bypass -File texture/build.ps1` from the project root with Python 3, Git for Windows and the project LLVM-MinGW toolchain installed. Start with an absent tools/pcsx-src directory for a clean build. The script reuses that directory on subsequent runs. To rebuild the host run `powershell -ExecutionPolicy Bypass -File recompile/emu.ps1 RetroPortPlayer.exe`.

## Model

train.cpp fits local linear regressions on 320,000 generated patches. Nine gradient classes each have four half-texel positions. The runtime uses the quantized coefficients in weights.h. To retrain from the project root with LLVM-MinGW on PATH run

```powershell
clang++.exe -std=c++17 -O3 -static texture/train.cpp -o tools/train.exe
./tools/train.exe | Set-Content texture/weights.h -Encoding ascii
```

The training program reports error on 20,000 held-out synthetic patches. This measures reconstruction on generated data only. The renderer samples decoded 4, 8 and 16-bit triangle textures before lighting and blending. It leaves the original VRAM pass intact and avoids mixing transparent texels or different mask bits.

## Gameplay checks

Run `python tests/check_texture.py` after collecting local before and after captures. It verifies the paired logs and generates tests/texture/compare.html from the lossless PNGs. Game files, saves and screenshots are local only. Use identical save states and inputs for both runs, with Enhanced 2x as the baseline.
