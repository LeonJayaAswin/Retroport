# RetroPort AI

## Run locally

Install Node.js 22 or later. On Windows double-click **Start Web Studio.cmd** and keep its console open. Alternatively run `node server.mjs` in this directory and visit http://127.0.0.1:4173 in Edge or Chrome. Stop the server with Ctrl+C. Linux can use the same Node command but has not been tested. No npm install is needed for normal use.

Choose Neon Drift or Solar Catch, press Launch game, then Space. Move with A and D. Dodge the red blocks or catch the gold cells. After losing press Space to reset, then Space to start. Escape exits. Use Controls to reassign keys or standard gamepad buttons. Press a button on a connected controller to activate it.

Import build reads an authorized unpacked PS-X EXE locally. The files in games are console-format data, never launch them from Explorer. Browser IndexedDB stores copies of imports. Settings are keyed by SHA-256 in local storage. Clearing site data removes both. Report downloads the current analysis and profile including PC details. Review it before sharing. Diagnostics lists opcode counts and failures. Texture converter accepts standalone direct-color 16-bit TIM files and saves PNG. It treats zero as transparent and ignores the semi-transparency flag.

### Optional AI

With an existing Ollama installation and model running locally on port 11434, set RETRO_MODEL to its model name before running node server.mjs. Ask local AI sends only instruction counts, dependencies and up to eight errors to the local model. It cannot modify translations. Without a model, use deterministic diagnostics. No model is bundled or required.

## Supported interface

This is a restricted PS1-style homebrew runtime. Both original games contain MIPS game logic and GP0 drawing commands. They require RetroPort-specific I/O and are not standalone console games. A standard header alone does not make a game compatible. There is no BIOS, disc reader, audio, DMA, GTE, general GPU emulation, PS2/PS3 backend, native PC executable generation or commercial game compatibility.

core.mjs reads a 2048-byte PS-X EXE header, maps a word-aligned payload into 2 MiB of zeroed RAM, initializes PC, GP and stack from the header and follows direct control flow. The decoder translates each reachable word into a JavaScript operation with predecoded operands, stored by physical PC. Execution dispatches these operations with one branch and load delay slot. No imported bytes are evaluated as host code. This uses a browser and Canvas 2D in place of the proposed C++/LLVM/Vulkan stack. No cycle timing, exceptions, BSS metadata processing or reserved-field validation. Keep data outside code. Support is conservative and both conditional paths are checked. A first-frame pass does not guarantee later execution.

Supported instructions include NOP, SLL, SRL, SRA, ADDU, SUBU, AND, OR, XOR, SLT, SLTU, J, BEQ, BNE, ADDIU, SLTI, SLTIU, ANDI, ORI, XORI, LUI, LW and SW. Limit builds to 65536 reachable instructions, 200000 steps and 4096 draw commands per frame. Use aligned 32-bit accesses. End loops with a jump and a delay slot. A frame store yields to the host and resumes at the following instruction.

| Address | Direction | Meaning |
| --- | --- | --- |
| 0x1f801810 | SW | GP0 02 fill, 60 solid rectangle, 68 pixel. Send opcode in top byte and BGR24 below, then packed y:x, then height:width except for pixel. Visible surface 320 × 240. |
| 0x1f802000 | LW | Active high bits 0 through 9 for Cross, Circle, Square, Triangle, Left, Right, Up, Down, L1, R1 |
| 0x1f802004 | SW | Present frame, value ignored |
| 0x1f802008 | SW | Prompt 0 clears, 1 start, 2 reset, 3 through 12 show the corresponding control |
| 0x1f80200c | LW | Mouse delta or right stick, signed X in low byte, signed Y in next byte |
| 0x1f802010 | SW | Display signed score |

The frame rate controls simulation speed. Gameplay speed may drop on slow displays. GPU inventory via nvidia-smi is optional. WebGL availability does not establish Vulkan support. CPU ms measures translated frame execution, excluding drawing. FPS and peak intervals use the latest reporting window. Heap size is browser-dependent. No system CPU or GPU utilization sampling.

## Develop and verify

- Run `python build.py` to rebuild both games. Change the Python assembler inputs or write your own program targeting the ports above.
- Run `node inspect.mjs "tests/web-games/Neon Drift.exe"` for machine-readable analysis. Exit codes are 0 for first frame verified, 1 for compatibility issues and 2 for invalid input.
- Run `node --test test.mjs` for deterministic engine checks.
- Browser regression requires Playwright and Edge. Start the server with PORT set to 4174, then run `node browser.cjs` with Playwright on the Node module path. This writes studio.png and uses a temporary browser profile.
- Windows verification on Node 24 passed nine tests including 20000 combined game frames. Headless Edge verified saved keyboard input, canvas movement, both games, JSON export, an independent generated build, simulated gamepad prompts, removal, rejected code and TIM to PNG. The final short sample measured 56 FPS and 0.164 ms average translated execution per frame. Physical controllers, Linux and live model output remain unverified.

