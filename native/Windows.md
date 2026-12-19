# RetroPort for Windows x64

Double-click RetroPort.exe. A Vulkan-capable Windows graphics driver is required on both the exporting PC and the playing PC. No Node, browser, Python, external emulator installation or compiler is required to play.

1. Click **Import game** and select your own unpacked PS1 image. For a BIN/CUE set, select the CUE. Leave all tracks beside it with their original names. The supplied test image is games/TETRADE_PSX.cue.
2. Click **Export EXE**, pick a new filename and wait until Play becomes available. Existing files are protected. For large discs allow time for copying.
3. Click **Play** or open the exported EXE anywhere. The game files are included. Leave free space in Windows TEMP for an extracted copy of the disc and core on every launch. Temporary files are removed on normal exit.
4. In Tetrade, press Enter at the title and again at player selection. If the board says PAUSED, press Enter to resume. The right board is for another player and can continue to say PRESS START.

| PS1 | Keyboard |
|---|---|
| D-pad | Arrow keys |
| Start / Select | Enter / Backspace |
| Cross / Circle | X / Z |
| Square / Triangle | S / A |
| L1 / R1 | Q / W |
| L2 / R2 | 1 / 2 |
| Pause player / Exit | Space / Escape |

One XInput controller is mapped to the corresponding face buttons, shoulders, triggers and D-pad. Click the game window for focus. Cards are stored per packaged disc under %LOCALAPPDATA%\RetroPort\Cards. Normal exit and periodic checkpoints write the first virtual card. Avoid running two copies of one game simultaneously.

## Compatibility

The C++17 Win32 application embeds PCSX-ReARMed, an open-source PS1 emulator. Each output is a separate Windows PE with a bundled core, original game bytes and a checksum. It runs the original game through emulation. No source reconstruction, x86 game recompilation or native PS1 GPU shader conversion occurs. The core rasterizes in software. RetroPort converts pixels and scales them to 4:3 on CPU, then transfers frames into Vulkan swapchain images for presentation. Audio uses Windows waveOut.

Tested format is BIN with a CUE. Single BIN, ISO, CHD, PBP and PS-X EXE are also selectable and depend on core support. Export validates container basics and track references, not bootability. No encrypted content, disc swapping, compressed archives, analog controller mode, PS2 or PS3 support. The older browser-specific games require their custom bridge and are not standard PS1 games.

A built-in high-level BIOS replacement is used by default. If a game fails to boot, check the CUE and try a compatible BIOS dumped from your own console. Optional 512 KiB files scph5500.bin, scph5501.bin, scph5502.bin or scph1001.bin can go under %LOCALAPPDATA%\RetroPort\BIOS. BIOS files are never embedded. Only use trusted inputs. This prototype is unsigned.

## Rebuild and reproduce

Run native/build.ps1 in PowerShell in the supplied workspace. It uses the portable LLVM-MinGW 20261215 x64 UCRT compiler, Vulkan-Headers 1.3.290 and libretro.h from tools, and embeds native/pcsx_rearmed_libretro.dll via windres. Native builds are separate from the previous web project. To use that earlier project see WEB-README.md.

- From cmd.exe run `start /wait "" RetroPort.exe --export games\TETRADE_PSX.cue exports\Another.exe`. Use an existing output folder and unused filename.
- Run native/check.ps1 for export, overwrite prevention, bad inputs and checksum tests. Each run leaves a unique test directory.
- Run native/ui-test.ps1 to exercise the actual desktop dialogs with default output in games. Requires exports/Tetrade.exe from the same build and an unused default filename.
- Run `start /wait "" exports\Tetrade.exe --test` to simulate Tetrade-specific input, log 600 frames, save BMP snapshots and use a separate test card. This overwrites test.log and frame captures beside the tested EXE.
- Final local run on NVIDIA RTX 5050 Laptop GPU produced 457 non-null video presentations, 24 sampled image changes and 440936 stereo sample frames. The core can duplicate or skip video. The final capture showed active play at score 16. The audio device opened and a 131072-byte test card was restored. Physical controllers, audible sound quality, other GPUs, optional BIOS files and other games were not verified.

## Components and provenance

- [PCSX-ReARMed source](https://github.com/libretro/pcsx_rearmed) and [Windows x64 nightly binary](https://buildbot.libretro.com/nightly/windows/x86_64/latest/pcsx_rearmed_libretro.dll.zip). See native/PCSX-COPYING.txt. Core SHA-256 F2819BF5FD70655D9F364CEC101738940BEF156906BAB959F8C7F25D4406FFA4.
- [Tetrade v1.0 by Logan Campbell](https://github.com/Logan-Campbell/Tetrade/releases/tag/v1.0). Local test files are separate from the exporter. BIN SHA-256 2F41FEBA2023CBDCD9C1C3D4CFC3D8D1A7F1A2DE0AFEA2E7A050B84640D6EAF8.
- [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215), [Khronos Vulkan headers](https://github.com/KhronosGroup/Vulkan-Headers/tree/v1.3.290), [libretro API](https://github.com/libretro/libretro-common/blob/master/include/libretro.h).

For personal local testing. No third-party game redistribution rights are granted. Before distributing any binaries, resolve game permissions and applicable component license and corresponding-source requirements. The local nightly DLL is pinned by hash, not by verified matching source revision.
