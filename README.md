# RetroPort Native for Windows

Open RetroPort.exe from this workspace and choose **Import game**. Select games/template.cue to try PSX Pong or games/TETRADE_PSX.cue to try Tetrade. The new **View profile** button opens the analysis JSON. Ready builds can be exported to a new Windows EXE. Blocked builds list missing capabilities without launching an emulator. Keep the recompile and tools folders beside the app. The standalone game EXEs can be moved independently.

## Game library

Select a game on the left and a build on the right. Play launches the selected EXE, and Open folder highlights it in Explorer. Use the arrows to page through longer lists. Drop a PS1 file on the window or press Ctrl+O to import. Reimporting the same game matches the PS1 payload fingerprint, even when its filename has changed.

The library remembers imports, new exports, paths and selection under %LOCALAPPDATA%\RetroPort\library-*.txt for this installation folder. Known older builds are matched using recompile/existing.txt. Arbitrary EXEs elsewhere on the PC are not scanned. A missing or modified EXE stays listed with playback disabled. Import the source again if it moved, then use Export EXE to create a fresh build. F1 opens the controls in supported games.

## Compatibility

| Game | Windows output | Controls |
|---|---|---|
| [PSX Pong](https://github.com/martpalder/psx-pong) | exports/Pong/Pong.exe | Up and Down move your paddle. Press F1 to bind keys, mouse buttons or Xbox controls. The opponent is computer controlled. |
| [Tetrade v1.0](https://github.com/Logan-Campbell/Tetrade) | exports/Regression/Tetrade.exe | See below. |
| [MyFate](https://github.com/wildmonkeydan/MyFate) | Analysis only | The current engine lacks model rendering, disc asset loading and a verified adapter. |

## How automatic profiles work

The analyzer reads an unpacked PS-X EXE or searches BIN/ISO images for the first such executable. CUE input uses the first local binary track. It does not resolve every disc layout, compressed executable, overlay or BIOS dependency. Direct call destinations are candidates, including potential false positives from data. Scanning is bounded to the first 256 KiB of code and a subset of call targets. Each report under profiles is named by payload SHA-256.

A local nearest-neighbor model uses register and opcode n-grams from 61 labeled Tetrade and Pong function windows. A nearest example is a hypothesis. A similarity score is not a probability. Unseen functions can share prologues. The compiler requires a supported game loop and checks service signatures independently. Pong uses the generated service table and translates the original game loop including movement, opponent logic, collisions and scoring. Supported variants include relocated host services and constrained changes to ball speed. Tetrade uses reviewed offsets and allows bounded title prompt variations. New engines still require developer work.

During export the tool finds prompt strings, checks the nearby controller mask where recognized, and emits numeric text-to-action mappings. Windows draws the current device keycap or Xbox button in place of the supported prompt. Pong has no built-in control prompts and gets an in-game strip from the detected pad actions. This does not recognize icons baked into arbitrary bitmap textures or movies.

## Testing the current version

Run from the workspace root in PowerShell. Python and the included compiler are required for profile generation and recompilation.

- `python recompile/profiles.py --train` rebuilds the model from the two game builds and Pong developer map.
- `python recompile/profiles.py games/template.cue games/TETRADE_PSX.cue games/hellocpp.cue` prints adapter and compatibility results.
- `python recompile/test_profiles.py -v` checks inference, relocated calls, altered and damaged inputs, prompt-to-mask mapping, MyFate classification, and the native Pong test results.
- `Start-Process ./exports/Pong/Pong.exe -ArgumentList '--test' -Wait` validates paddle movement, points, keyboard, mouse and simulated Xbox. Each game writes test artifacts beside its EXE. Keep test games in separate directories.
- `./recompile/test-library.ps1` tests reimport, export and startup selection using the supplied Pong builds. It creates a new Windows EXE and adds it to the library.
- Rebuild the studio with `./recompile/studio.ps1`, then copy RetroPortNative.exe to RetroPort.exe. The cached portable template supports only original Tetrade away from the full workspace.

## Tetrade v1.0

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

The original profile matches the 634880-byte Tetrade v1.0 PS-X EXE payload by SHA-256. The developer's C source was used to identify game structures and services. The translator consumes the original machine words. It does not compile the developer's main.c.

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

The game test writes native-test.log, test-keys.ini and native-*.bmp beside the game. It uses isolated settings, synthetic Windows input and simulated Xbox button masks. It verifies remapping, menu navigation, Marathon score, audio data and Vulkan presentation. The final run ended at frame index 599 with score 88. A physical Xbox controller, subjective audio quality, two-player gameplay and other machines have not been independently verified.

PS2 is unsupported. Other games require new code boundaries, SDK mappings, tests and asset profiles. Earlier emulation binaries are separated in legacy-emulation.

## Credits

[Tetrade v1.0](https://github.com/Logan-Campbell/Tetrade/releases/tag/v1.0) by Logan Campbell. MIT notice in Tetrade-LICENSE.txt. Upstream credits include Sara Garrard for music and Kenney Vleugels and FilmCow for sound effects. Test files are for your local use.
