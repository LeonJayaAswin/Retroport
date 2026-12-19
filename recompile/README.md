# RetroPort Native • Tetrade v1.0

Open RetroPort.exe, import games/TETRADE_PSX.cue, choose Export EXE and pick an unused name. Wait for the Play button. The original BIN must be next to the CUE. The standalone result is also ready in exports/Tetrade.exe. Windows x64 and a working Vulkan driver are required. No PS1 firmware, emulator, Node.js, Python or compiler is needed to play.

## Playing and binding

Press Enter at the title, then X or Enter to select Marathon. Wait for the three-second countdown. Press F1 inside the game to pause execution and edit the controls. Up and Down select the action, Left and Right pick the keyboard/mouse or Xbox column, and Enter starts capture. Press a key, mouse button or Xbox button. Duplicates swap. Escape cancels capture or returns to play. F5 resets all mappings in the menu. The window close button exits. Changes are stored in %LOCALAPPDATA%\RetroPort\Tetrade.ini.

| Action | Keyboard and mouse | Xbox |
|---|---|---|
| Start / pause | Enter | Menu |
| Move | Left and Right | D-pad or left stick |
| Hard and soft drop | Up and Down | D-pad or left stick |
| Counterclockwise / confirm | X | A |
| Clockwise / back | Z | B |
| Hold | C or middle mouse | X or LB |

The title prompt and in-game action strip use the live bindings. Press an Xbox button to switch prompts. Mouse support covers buttons, not pointer steering. Player two has fixed Numpad 0, WASD and G H J K, or a second XInput device. Player one takes priority on overlapping keyboard keys. F1 and Escape are reserved. No controller driver for non-XInput devices is included.

## How the native compiler works

The supported profile matches the original 634880-byte Tetrade v1.0 PS-X EXE payload by SHA-256. The developer's C source was used to identify game structures and services. The translator consumes the original machine words. It does not compile the developer's main.c.

1. The C++ front end validates the build. Unrecognized games and revisions are blocked. No fallback to emulation exists.
2. In the project workspace recompile/rebuild.py runs translate.py on the selected binary and uses the local Clang toolchain. This requires Python on PATH, the supplied LLVM-MinGW toolchain and Vulkan headers. The driver runs in a fresh staging directory. See recompile/build.log.
3. The translator converts 3908 instruction slots (including NOPs) at 0x80010000 through 0x80013d0f into 31 C++ functions, including the main loop, player logic, collision, rotation, scoring, menu and both game modes. Branches become direct labels and jumps. Game calls become direct C++ calls. The fixed build has empty branch delay slots and schedules around load delays. This is a specialized translator, not a general MIPS decoder.
4. Native code preserves 32-bit arithmetic and address-based game state in a checked array. The original instruction stream is excluded. Windows implementations replace SDK services including sprite and text drawing, ADPCM decoding and mixing, polling and timing. The CPU composes the frame and Vulkan presents it. The rendered output and audio may differ from console hardware.
5. An exported PE contains compiled code and data from payload offset 0x922c onward. No instruction dispatch loop, executable extraction, BIOS or PCSX core runs in the game. Away from the workspace, the portable exporter reuses a cached native code build after verifying the exact same game revision and adds the selected build's data. It cannot compile a new game from scratch.

## Verification and rebuilding

From the project root use PowerShell. Run ./recompile/build.ps1 to regenerate the game and portable template, then ./recompile/studio.ps1 to produce RetroPortNative.exe. The default RetroPort.exe is a copy of this new front end. recompile/game.inc is the inspectable generated C++.

- Start-Process ./RetroPort.exe -ArgumentList '--export games/TETRADE_PSX.cue exports/Fresh.exe' -Wait
- Start-Process ./exports/Tetrade.exe -ArgumentList '--test' -Wait
- python recompile/verify.py

The game test writes native-test.log, test-keys.ini and native-*.bmp beside the game. It uses isolated settings, synthetic Windows input and simulated Xbox button masks. It verifies remapping, menu navigation, Marathon score, audio data and Vulkan presentation. The final run ended at frame index 599 with score 88. A physical Xbox controller, subjective audio quality, two-player gameplay and other machines have not been independently verified. recompile/ui-test.ps1 exercises the dialogs and requires an unused default destination in games.

No general AI prompt recognizer or PS2 recompiler is included. Prompt replacement is at Tetrade's text-rendering calls. Other games require new code boundaries, SDK mappings, tests and asset profiles. Earlier emulation binaries are separated in legacy-emulation.

## Credits

[Tetrade v1.0](https://github.com/Logan-Campbell/Tetrade/releases/tag/v1.0) by Logan Campbell. MIT notice in Tetrade-LICENSE.txt. Upstream credits include Sara Garrard for music and Kenney Vleugels and FilmCow for sound effects. Test files are for your local use.
