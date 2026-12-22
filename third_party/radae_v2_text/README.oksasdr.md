# RADE V2 text channel (callsign streamed during the over)

From freedv-backend v2.0.0 (https://github.com/freedv/freedv-backend, commit
43761e38920012c790c4941e39e1b0b2a2cefd59, BSD licence: `LICENSE`), the wire
format FreeDV 3.0 transmits and receives on RADE V2's data symbol
(`rade_tx_set_data_symbol()` / `rade_rx_get_data_symbol()`):

| Here | There |
|---|---|
| `rade_v2_text.cpp`, `rade_v2_text.h` | `src/pipeline/rade_text.cpp`, `rade_text.h` |
| `ldpc_code.h`, `ldpc_decode.*`, `ldpc_encode.*`, `HRA_56_56.h` | `src/pipeline/` |
| `audio_spin_mutex.h`, `freedv_sanitizers.h` | `src/util/` |

Changes, all mechanical:

- `rade_text_*`, `rade_text_t` and `on_text_rx_t` are renamed `rade_v2_text_*`,
  `rade_v2_text_t` and `on_v2_text_rx_t` (and the header guard), because RADE
  V1's end-of-over callsign code in `third_party/radae/src/rade_text.c` exports
  the same names and both are linked into one program.
- The includes of `../util/logging/ulog.h` and `../util/audio_spin_mutex.h` are
  `ulog_shim.h` (its log lines compile to nothing) and `audio_spin_mutex.h`.
