# Native homebrew exports

RetroPort.exe uses rebuild.py in this workspace for fresh exports. Existing library EXEs are reused unchanged. Import a PS-X EXE or data disc, then use View profile to find the executable body sha256 and load address. For a homebrew project with matching function signatures, create recompile/services/<sha256>.json with virtual addresses from your linker map. Example for the mapped test program:

    {"present":"0x80018104","read":"0x80018100"}

Reimport after changing the map. Each address must be aligned and inside the loaded body. The compiler replaces calls to those addresses with native services. Map only wrappers with matching semantics. SDK functions with similar names may have completely different parameters. Mapped functions return via ra. These are the supported C signatures, using 32-bit MIPS arguments a0 through a3 and return value v0.

| Key | Signature | Behavior |
|---|---|---|
| present | void present(const unsigned *pixels) | Required. Copy a contiguous 320 by 240 XRGB8888 buffer from RAM and present through Vulkan. Poll input and handle F1. |
| read | unsigned read(unsigned lba, unsigned offset, void *dst, unsigned size) | Synchronous read of logical 2048-byte data sectors. Return byte count. Invalid ranges stop execution. |
| pad | unsigned pad(void) | Current active-high player one mask. Up 16, right 32, down 64, left 128, Start 8, Cross 16384, Circle 8192, Square 32768, L1 1024. |
| exit | void exit(void) | End the game. |

Test programs may also use MIPS syscall codes 0x52500 through 0x52503 for exit, present, read and pad respectively. These are RetroPort-specific calls. The compiler follows direct branches and calls from the entry point, emits C++ labels and expressions, and builds Windows x64 machine code with Clang. It has no runtime instruction interpreter.

A read-enabled export includes one copy of the data track from INDEX 01 to the end of the track file. Allow space for that data in the EXE. Startup reads the boot payload from the embedded track. Later reads go straight to the requested sectors. Pong and Tetrade use smaller packed data sections. Original files stay in place.

## Limits

This backend covers a subset of MIPS I with direct calls and register-indirect JR and JALR jumps, up to 32768 reachable instruction addresses. Indirect jumps use the register value before the delay slot and can reach compiled instruction addresses only. The compiler discovers some targets from adjacent LUI and ORI or ADDIU instructions. Uncompiled targets stop execution. LB, LBU, LH, LHU, LW, LWL and LWR use a one-instruction load delay, including across branch delay slots. The generated code forwards partial words for paired unaligned loads. It assumes 2 MiB RAM, an initial stack at 0x801ff000 and zeroed registers otherwise. Hardware register access, BIOS calls, arbitrary SDKs, GTE, dynamic code, overlays, XA audio, Mode 2 Form 2 payloads and general PS1 GPU commands are unsupported. Static acceptance does not validate all runtime addresses or game behavior. The generic path has no game audio service yet.

## Reproduce from recompile in PowerShell

Use an unused destination directory. The test builds use a temporary synthetic ISO that is removed before playback.

    python test_static.py mapped.exe --mapped
    Start-Process -FilePath .\mapped.exe -ArgumentList '--test' -Wait
    $env:RP_STREAM_LOG='native-test.log'
    python -m unittest test_static test_disc test_profiles

Omit --mapped to exercise direct service instructions. The integration check verifies a pixel assembled across two sectors and incremented by the translated code at frames 0 and 599.

## BIOS and unaligned stores

The static backend lowers SYSCALL 0 to a native dispatcher using r4. Services 1 and 2 model entry and exit for a critical section with an initially disabled interrupt gate. This does not deliver hardware interrupts or schedule threads. Other selectors stop with a diagnostic at runtime. SWL and SWR support little-endian RAM. Run python -m unittest test_bios test_loads test_indirect for native code checks.
