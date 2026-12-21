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
| **Tab** (hold) | Fast-forward through long intros and loading screens with muted audio. Release for normal speed. A custom Tab binding takes priority. |
| **F1** | Open the binding editor. Click a binding or select it with arrows and Enter, then press the new input. |
| **F2** | Pause or resume. |
| **F3** | Teach RetroPort a missed button icon. |
| **F4** | Toggle the bottom control strip. Also available under **View → Show bottom controls**. |
| **F5** | Quick save during gameplay. Inside the F1 editor, reset bindings to defaults. |
| **F9** | Load the latest quick save after confirmation. |
| **Esc** | Open the pause menu, resume gameplay, or go back in a submenu. |

For Crash Bandicoot (Europe, Australia), press Start (Enter) on the title menu, then Cross (left click or Xbox A) on N. Sanity Beach. Leaving the title menu idle starts a cinematic after a loading screen. The pause menu shows your current Start and Cross bindings.

### Pause menu

During disc play, press **Esc** or **F2** to freeze gameplay and audio, including in fullscreen. Click a row or use Up and Down to select it. Left and Right cycle display modes, texture settings and the control strip. Press Enter to select. The game stays paused through display changes. New texture sampling takes effect when gameplay resumes.

Choose **Save game** or **Load game** to see Quick save and five numbered slots with screenshots and timestamps. Select a slot with the mouse or use the arrow keys and Enter. Esc returns to the pause menu. Saving keeps the game paused. Confirming a load resumes the saved position in the current display mode.

Choose **Quit game** and confirm to exit. The warning defaults to **Cancel**. Press Esc to dismiss it. Save first through **Save game**, F5 or F6 if you want to keep your current position.

### Display and texture filtering

Choose **View** while playing a disc. RetroPort remembers window mode and filtering separately for each game. Press **F12** to reopen the View menu when the window frame is hidden.

| Shortcut | Action |
| --- | --- |
| **F10** | Toggle a borderless window. Hold Alt and drag with the left mouse button to move it. |
| **F11** or **Alt+Enter** | Toggle monitor-sized fullscreen. The player preserves 4:3 with side bars on widescreen displays. |
| **F8** | Cycle through Original pixels, Smooth filtering, Enhanced 2x, and AI textures 2x. |
| **F12** | Open display options from any window mode during gameplay. |

**Original pixels** uses nearest-neighbor scaling. **Smooth filtering** blends adjacent pixels. **Enhanced 2x** requests higher rendering resolution from the emulator and filters the result. Low-resolution frames can also use Scale2x edge smoothing. The higher resolution can improve 3D edges, but original textures, videos, and pre-rendered backgrounds retain their source detail. If a game slows down or shows graphical glitches, switch back to Original pixels. These settings apply to **Play disc**.

**AI textures 2x** uses a small trained model to reconstruct samples from neighboring texture pixels on 3D polygons before shading. It keeps the same render resolution as Enhanced 2x. Expect subtle changes on clothing and surfaces. Sprites, video and flat background images receive no dedicated enhancement. This mode costs extra CPU time and requires the [modified graphics core](texture/README.md) in native/retro_texture.dll.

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
