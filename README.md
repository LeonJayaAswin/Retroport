# RetroPort

RetroPort is a Windows x64 game library for PlayStation 1 discs. Import a folder, choose a game, and play with a keyboard, mouse buttons, or an Xbox-compatible controller. RetroPort can also compile supported homebrew games into standalone Windows executables.

| Choose | What happens |
| --- | --- |
| **Play disc** | Opens your original disc image with PCSX-ReARMed and Vulkan. Includes memory cards, quick saves, and in-game button replacement. |
| **Export EXE** | Translates supported MIPS code into C++ and builds a native x64 game. Available only for compatible profiles. The exported game runs without an emulator. |
| **Play** | Launches a previously exported Windows game. RetroPort reuses the existing build on repeat imports. |

## Quick start

You need Windows x64, a Vulkan-capable graphics driver, and Python 3.11 or newer available as `python` for imports and compilation. Keep the repository in a writable folder so RetroPort can store profiles and exports.

```powershell
git clone https://github.com/LeonJayaAswin/Retroport.git
Set-Location Retroport
python --version
.\RetroPort.exe
```

1. Choose **Import folder** or press **Ctrl+Shift+O**. You can also drag a folder onto the library. **Ctrl+O** imports a single file.
2. Select a game and choose **Play disc**. For games with native export support, look beside **Game files** for this button.
3. Press **F1** inside the game to customize controls.

To try the included homebrew first, select [games/Pong](games/Pong) or [games/Tetrade](games/Tetrade). For your own games, use disc images you have the right to use.

Keep `RetroPortPlayer.exe`, `native/`, `recompile/`, and `tools/` alongside `RetroPort.exe`. The desktop app does not require a web server. The [web prototype](WEB-README.md) has separate instructions.

## Importing discs

The scanner searches subfolders for CUE, BIN, ISO, IMG, and PS-X EXE files. It prefers a complete CUE and groups its tracks into one library entry. Distinct discs appear separately. For example, select the top-level folder in this layout:

```text
My Game/
  Disc 1/
    My Game (Disc 1).cue
    My Game (Disc 1) (Track 1).bin
    My Game (Disc 1) (Track 2).bin
  Disc 2/
    My Game (Disc 2).cue
    My Game (Disc 2).bin
```

Keep the original files together after import. RetroPort links to them in place. It can recover some stale paths in single-track CUE sheets without editing the source. Missing tracks, ambiguous references, and damaged images may still need attention.

- **Open folder** locates the export or linked source. Reimport a moved disc to reconnect it.
- **View profile** opens the analysis report, including the library ID and any native compilation blockers.
- **Delete game** removes the library entry after confirmation. It leaves the original disc, exports, controls, and saves on disk.

## Disc player controls

| PS1 input | Keyboard or mouse | Xbox |
| --- | --- | --- |
| Directional pad | W, A, S, D | D-pad or left stick |
| Cross / Circle | Left / right mouse button | A / B |
| Square / Triangle | Shift / I | X / Y |
| L1 / R1 | Q / E | LB / RB |
| L2 / R2 | Z / C | LT / RT |
| Start / Select | Enter / Backspace | Menu / View |

Mouse support covers button presses. Movement and aiming depend on the game's original controls.

| Shortcut | Action |
| --- | --- |
| **F1** | Open the binding editor. Click a binding or select it with arrows and Enter, then press the new input. |
| **F2** | Pause or resume. |
| **F3** | Teach RetroPort a missed button icon. |
| **F4** | Toggle the bottom control strip. Also available under **View → Show bottom controls**. |
| **F5** | Quick save during gameplay. Inside the F1 editor, reset bindings to defaults. |
| **F9** | Load the latest quick save after confirmation. |
| **Esc** | Cancel binding capture, close the active menu, or exit gameplay. |

### In-game button icons

RetroPort draws replacements over recognized PS1 symbols as it renders each frame. The displayed keys follow your current bindings and active input device. The optional bottom strip starts hidden and remembers your preference per disc.

The offline classifier compares colored shapes with examples of Cross, Circle, Square, and Triangle. The player also recognizes specific Silent Hill button graphics. Detection varies by artwork, resolution, and background.

If a prompt is missed, press **F3**, drag tightly around the icon, choose the original PS1 button with the arrow keys, and press **Enter**. The saved example matches similar artwork at that screen position for that game. Press **F3**, then **Delete** to remove the last example.

### Saves and backups

Use **memory card 1** in the game's own Save and Load menus for regular progress. RetroPort checks for card changes every 120 frames and writes changes on exit and before quick saves or loads.

For a snapshot, use **Saves → Quick save**. After reopening the same disc, use **Load quick save** or **Load previous quick save**. Loading restores gameplay while preserving newer memory card data. Keep regular card saves too, since snapshots depend on the emulator core.

| Location | Contents |
| --- | --- |
| `%LOCALAPPDATA%\RetroPort\Cards\` | Per-disc memory cards (`.mcr`), snapshots (`.quick`, `.slot1` through `.slot5`), previous versions (`.bak`), controls (`.ini`), and taught icons (`.icons`) |
| `%LOCALAPPDATA%\RetroPort\` | Library index for this installation and native game settings |
| `profiles/` | Generated game analysis reports |
| `exports/` | Standalone Windows builds, organized by game |

Close the player before backing up the Cards folder.

## Compatibility

| Game or build | Verified behavior |
| --- | --- |
| Tetrade v1.0 | Native gameplay, scoring, audio, and rebinding |
| PSX Pong | Native paddle movement, opponent behavior, scoring, and rebinding |
| Silent Hill NTSC (ESP) | Disc playback through the opening street and 16 button replacements on the controls screen |
| Resident Evil 2 (USA), Disc 1 | Multi-track import, opening gameplay, and quick-save restoration across restarts |

These are specific test results. Full playthroughs, every regional revision, physical Xbox hardware, and universal PS1 compatibility have not been verified. PS2 is unsupported.

### Native exports

**Export EXE** uses a compatible translation profile and the bundled LLVM-MinGW toolchain. Native builds have their own controls and save behavior. The disc player's quick saves and icon teaching apply only to **Play disc**.

The [homebrew compiler guide](recompile/services/README.md) covers supported MIPS instructions, service mappings, disc streaming, and limitations. An unsupported native instruction can block export even when the original disc plays successfully.

## Troubleshooting

| Symptom | What to try |
| --- | --- |
| Folder scan finds nothing | Extract archives first. Check for supported disc files and run `python --version`. |
| Missing or ambiguous track | Keep all tracks beside their CUE. For multi-track discs, verify each filename in the CUE. Check `recompile/build.log` immediately after scanning. |
| Disc boots incorrectly | Try a compatible BIOS dump from your own console in `%LOCALAPPDATA%\RetroPort\BIOS\`. The player checks for `scph5500.bin`, `scph5501.bin`, `scph5502.bin`, or `scph1001.bin`. |
| Vulkan initialization fails | Check that the graphics driver supports Vulkan. |
| Quick save fails to load | Confirm the correct disc is selected. Try **Load previous quick save** or load memory card 1 through the game. |

## Build and test

Run PowerShell from the repository root with the library and player closed. The scripts use the LLVM-MinGW toolchain and Vulkan headers under `tools/`.

```powershell
.\recompile\emu.ps1
.\recompile\studio.ps1
Copy-Item .\RetroPortNative.exe .\RetroPort.exe -Force
```

The first script builds the disc player. The second builds the library using the existing `recompile/player.exe` resource. To regenerate the Tetrade resource, run `.\recompile\build.ps1` before building the library.

Run the import and profile regression tests:

```powershell
Push-Location recompile
python -m unittest test_folder_scan test_disc test_profiles
Pop-Location
```

For integration tests with your own matching discs, see the instructions in [check_icons.py](tests/check_icons.py) and [check_saves.py](tests/check_saves.py). The save test runs separate write and read processes using isolated test data.

## Credits

- [PCSX-ReARMed](https://github.com/libretro/pcsx_rearmed) powers disc playback. See the [included license](native/PCSX-COPYING.txt).
- [Tetrade v1.0](https://github.com/Logan-Campbell/Tetrade/releases/tag/v1.0) by Logan Campbell. See the [MIT notice](Tetrade-LICENSE.txt). Upstream credits include Sara Garrard for music and Kenney Vleugels and FilmCow for sound effects.
- [PSX Pong](https://github.com/martpalder/psx-pong) provides the Pong homebrew example.
