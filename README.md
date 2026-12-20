# RetroPort Native for Windows

Open RetroPort.exe from this workspace and choose **Import game**. Select games/Pong/template.cue to try PSX Pong or games/Tetrade/TETRADE_PSX.cue to try Tetrade. The new **View profile** button opens the analysis JSON. Ready builds can be exported to a new Windows EXE. Games without a native adapter can use Play disc. Keep the recompile and tools folders beside the app. The standalone game EXEs can be moved independently.

## Play an original disc

Select any imported game with a linked source and choose **Play disc**. For native-ready games this button is beside Game files. Previously exported native games keep their own controls. RetroPortPlayer.exe opens the original image using the included PCSX-ReARMed core and Vulkan. Keep native/pcsx_rearmed_libretro.dll and native/PCSX-COPYING.txt with the application. No disc export or additional game copy is needed. Keep your original files in place. Disc playback uses the full 4:3 image. For Silent Hill NTSC (ESP), open Opciones > Configurar controles to see the active bindings in place of recognized PS1 graphics. The player matches the 320x240 button sprites at render time. Unrecognized artwork and the original files remain unchanged. See tests/check_icons.py for regression checks.

Disc playback runs an offline nearest-neighbor classifier on colored button shapes. It compares connected colored regions with generated examples of Cross, Square, Circle and Triangle, including different stroke weights and sizes. The shape and color must agree. Exact matches from Silent Hill still take priority. This does not recognize every style, plain text, or moving prompt. No images are sent to a server.

**Teach a missed icon** by pressing F3 when the icon is visible. Drag tightly around it, choose its original PS1 button with the arrows and press Enter. F3 then Delete removes the most recent example. Esc cancels. RetroPort saves up to 64 small grayscale samples per game in %LOCALAPPDATA%/RetroPort/Cards alongside the control settings. These examples match a similar image in the same screen position. Use F1 to change which keyboard, mouse or controller input the icon displays.

Use WASD for directions, left mouse for Cross, right mouse for Circle, Shift for Square, I for Triangle, Enter for Start, Backspace for Select, Q/E for L1/R1 and Z/C for L2/R2. Xbox uses the left stick or D-pad, A/B/X/Y, Menu/View, bumpers and triggers. Mouse buttons are supported, mouse look is not.

### Disc player saves and controls

Choose **View > Show bottom controls** or press **F4** to toggle the optional control strip. The player remembers this per disc. Recognized in-game icons are independent of the strip.

Use **Saves > Quick save** (F5 during play) to capture the game at its current position. **Load quick save** (F9) resumes it after confirmation, even after restarting RetroPort. **Load previous quick save** restores the prior snapshot. In the F1 binding editor, F5 still resets bindings. Close the editor before using the gameplay shortcuts.

Use the game's Save and Load commands with memory card 1 for regular game saves. The player checks for card changes every 120 frames and writes them on exit and before quick save/load. Loading a snapshot preserves newer card data. Avoid saving or loading a snapshot while a game is writing its card. Files are stored under %LOCALAPPDATA%/RetroPort/Cards by disc ID. The .mcr file is the card, .quick is the snapshot, and .bak holds the previous version. Keep regular game saves as well, since snapshots depend on the emulator core.

F1 opens the binding menu and pauses gameplay. Click a binding or select it with arrows and Enter, then press the new input. F5 restores defaults. Esc closes the menu or exits the game. F2 toggles pause. Memory cards and binding files live in %LOCALAPPDATA%/RetroPort/Cards per library ID. The core can run with built-in BIOS emulation. Some discs may need a compatible BIOS dump from your own console in %LOCALAPPDATA%/RetroPort/BIOS.

Build the player with recompile/emu.ps1 and the library with recompile/studio.ps1. The latter writes RetroPortNative.exe. Install it as RetroPort.exe next to the player. Native exports continue to use the compiler separately.

## Import a folder

Click **Import folder**, press **Ctrl+Shift+O**, or drag one folder onto the library. RetroPort searches subfolders for CUE, BIN, ISO, IMG and PS-X EXE files. Leave the original folder in place. Complete sheets take precedence over loose tracks. Separate discs are listed individually and matching library IDs reuse existing entries. For a stale single-track CUE, a matching local filename or a single independently verified data image can recover playback. Missing audio, ambiguous references and archives may need attention. Check recompile/build.log for skipped items immediately after the scan. Ctrl+O still imports an individual file.

## Game library

Select a game on the left. Choose **Export EXE** once, then **Play** whenever you want. The app keeps a single Windows game per PS1 payload and reuses that EXE on repeat imports. **Open folder** shows the selected Windows game or its source if you haven't exported yet. Drop a PS1 file onto the window or press Ctrl+O to import.

**Delete game** asks for confirmation and removes the entry from the library. Files, controls and saved data stay on disk. Reimport the original CUE or BIN to restore the entry. If you want to free disk space, use **Open folder** to locate the Windows EXE before removing the entry. Keep your original BIN and CUE together.

Each supplied disc has a folder under games. Each Windows game has a folder under exports. External imports remain in their original location. Test captures, maps and web fixtures live under tests. The library index is stored under %LOCALAPPDATA%\\RetroPort and is specific to this installation folder. RetroPort checks the fingerprint of a Windows game before launching it.

## Native homebrew

Fresh exports use embedded data streams. See the [homebrew compiler guide](recompile/services/README.md) for supported MIPS instructions, service mappings, limits and tests.

## Compatibility

| Game | Windows output | Controls |
|---|---|---|
| [PSX Pong](https://github.com/martpalder/psx-pong) | exports/Pong/Pong.exe | Up and Down move your paddle. Press F1 to bind keys, mouse buttons or Xbox controls. The opponent is computer controlled. |
| [Tetrade v1.0](https://github.com/Logan-Campbell/Tetrade) | exports/Tetrade/Tetrade.exe | See below. |
| [MyFate](https://github.com/wildmonkeydan/MyFate) | Analysis only | The current engine lacks model rendering and a verified adapter for its disc and graphics calls. |

## How automatic profiles work

The analyzer reads a standalone PS-X EXE or resolves the boot target in SYSTEM.CNF from the ISO 9660 filesystem of a BIN/ISO image. It supports 2048, 2336 and raw 2352-byte Mode 1 and Mode 2 data sectors. CUE input selects a local data track and applies INDEX 01. A stale path in a single-file sheet can resolve to a same-stem sibling BIN. Original files are never rewritten. It does not resolve every disc layout, compressed executable, overlay or BIOS dependency. Direct call destinations are candidates, including potential false positives from data. Scanning is bounded to the first 256 KiB of code and a subset of call targets. Reports use the executable payload fingerprint, or the data track fingerprint for unported titles with serial-number boot names. Analysis only means the image was read but there is no validated native export. Run python recompile/test_disc.py to check disc handling.

A local nearest-neighbor model uses register and opcode n-grams from 61 labeled Tetrade and Pong function windows. A nearest example is a hypothesis. A similarity score is not a probability. Unseen functions can share prologues. The compiler requires a supported game loop and checks service signatures independently. Pong uses the generated service table and translates the original game loop including movement, opponent logic, collisions and scoring. Supported variants include relocated host services and constrained changes to ball speed. Tetrade uses reviewed offsets and allows bounded title prompt variations. New engines still require developer work.

During export the tool finds prompt strings, checks the nearby controller mask where recognized, and emits numeric text-to-action mappings. Windows draws the current device keycap or Xbox button in place of the supported prompt. Pong has no built-in control prompts and gets an in-game strip from the detected pad actions. This does not recognize icons baked into arbitrary bitmap textures or movies.

## Testing the current version

Run from the workspace root in PowerShell. Python and the included compiler are required for profile generation and recompilation.

- `python recompile/profiles.py --train` rebuilds the model from the two game builds and Pong developer map.
- `python recompile/profiles.py games/Pong/template.cue games/Tetrade/TETRADE_PSX.cue games/MyFate/hellocpp.cue` prints adapter and compatibility results.
- `python recompile/test_profiles.py -v` checks inference, relocated calls, altered and damaged inputs, prompt-to-mask mapping, MyFate classification, and the native Pong test results.
- `Start-Process ./exports/Pong/Pong.exe -ArgumentList '--test' -Wait` validates paddle movement, points, keyboard, mouse and simulated Xbox. Each game writes test artifacts beside its EXE. Keep test games in separate directories.
- `./recompile/test-library.ps1` uses an isolated test folder to check export, delete confirmation, persistence and reuse.
- Rebuild the studio with `./recompile/studio.ps1`, then copy RetroPortNative.exe to RetroPort.exe. The cached portable template supports only original Tetrade away from the full workspace.

## Tetrade v1.0

Open RetroPort.exe, import games/Tetrade/TETRADE_PSX.cue, choose Export EXE if needed. Wait for the Play button. The original BIN must be next to the CUE. The standalone result is also ready in exports/Tetrade/Tetrade.exe. Windows x64 and a working Vulkan driver are required. No PS1 firmware, emulator, Node.js, Python or compiler is needed to play.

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

- Start-Process ./RetroPort.exe -ArgumentList '--export games/Tetrade/TETRADE_PSX.cue exports/Tetrade/Tetrade.exe' -Wait
- Start-Process ./exports/Tetrade/Tetrade.exe -ArgumentList '--test' -Wait
- python recompile/verify.py

The game test writes native-test.log, test-keys.ini and native-*.bmp beside the game. It uses isolated settings, synthetic Windows input and simulated Xbox button masks. It verifies remapping, menu navigation, Marathon score, audio data and Vulkan presentation. The final run ended at frame index 599 with score 88. A physical Xbox controller, subjective audio quality, two-player gameplay and other machines have not been independently verified.

PS2 is unsupported. Other games require new code boundaries, SDK mappings, tests and asset profiles. Earlier emulation binaries are separated in legacy-emulation.

## Credits

[Tetrade v1.0](https://github.com/Logan-Campbell/Tetrade/releases/tag/v1.0) by Logan Campbell. MIT notice in Tetrade-LICENSE.txt. Upstream credits include Sara Garrard for music and Kenney Vleugels and FilmCow for sound effects. Test files are for your local use.
