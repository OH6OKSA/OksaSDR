# Local patches to the vendored RADE tree

`COMMIT` records the upstream commit this tree was vendored from:
`freedv/rade_c` tag **v2.0.0** (2026-12-17), RADE V1 and V2 in one library
(`rade_open()` with `RADE_MODE_V2` for V2). The two phase renormalization fixes
that used to be cherry-picked here (`freedv/rade_c` `5cb24369` and `a2d77e85`,
#6398) are in v2.0.0's history, so they need no local patch any more;
`tests/rade_phase_renorm_test.cpp` still guards them.

| File | Change | Why |
|---|---|---|
| `oksasdr_config/config.h` (new, empty) | On the RADE sources' include path | rade_c v2.0.0's sources include `config.h` unconditionally, which rade_c's build takes from Opus's autotools tree; ours is built with CMake and writes none. Empty, Opus's headers take their generic C paths (`opus_select_arch()` 0), as this app's RADE did before |
| `src/rade_api.h`, `src/rade_speech.h` | `RADE_EXPORT` empty on Windows unless `RADE_BUILD_DLL`; `<stddef.h>` for `<sys/types.h>` on Windows (rade_api.h) | RADE is linked as a static library: MSVC refuses `__declspec(dllimport) __stdcall` on the declarations (error C2062 in RADEEngine.cpp). Kept from the earlier vendored copy; lost once in the v2.0.0 re-vendor (the Christmas build's first Windows run) |
| `src/rade_rx_v2.c` | Its `_Static_assert` only where the C compiler has it (not MSVC's C mode without `/std:c11`) | MSVC: error C2143 at `sizeof` (Windows run #14); the IEEE 754 check holds on every platform built |
| `cmake/BuildOpus.cmake` | Runs `cmake/PatchOpus.cmake` (copied from rade_c v2.0.0) as the Opus `PATCH_COMMAND` | The RADE V2 decoder's conv layers take up to 1792 inputs: Opus's `MAX_CONV_INPUTS_ALL` is raised to 2048, as rade_c's own build does with Opus 1.6.1 |

These files are AetherSDR / OksaSDR additions, not from rade_c: `rade_text.c/h`
(RADE V1's end-of-over callsign), `mpdecode_core.*`, `gp_interleaver.*`,
`HRA_56_56.*`, `ldpc_codes.*` (codec2's LDPC for it), `comp.h`,
`debug_alloc.h`, `ulog.h`. RADE V2's callsign travels on its own text channel:
`third_party/radae_v2_text` (freedv-backend v2.0.0).
