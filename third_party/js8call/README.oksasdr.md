# JS8 modem and message layer for OksaSDR (roadmap 468)

Ported from **JS8Call-improved** (https://github.com/JS8Call-improved/JS8Call-improved,
commit a455f086c3b80aadeb7c66a8e68fb2ae31d52a18, 2026-11-30), the active
continuation of JS8Call by Jordan Sherer KN4CRD and contributors.
GNU GPL v3 or later, as OksaSDR.

Files taken: `JS8_Mode/` (JS8.cpp/h, FrequencyTracker, bp_math.h,
coherent_likelihood.h, whitening_processor.h, decoder_aided_redemod.h,
ldpc_feedback.h, optional_work.h, soft_combiner.h, sic_refinement.h,
DecodedText), `JS8_Include/commons.h`, `JS8_Main/Varicode.*`, `JS8_JSC/JSC.*`,
and `vendor/CRCpp/CRC.h` (CRCpp by Daniel Bahr, BSD-3-Clause, licence in the file).

OksaSDR changes, each marked "OksaSDR" in the code:
- **No Boost:** CRC-12 (`boost::augmented_crc<12, 0xc06>`) written out (the
  encoded tones of four messages checked bit for bit against the original),
  `boost::math::ccmath::round` replaced, the sync candidates' multi-index
  container replaced by a vector (normalised to the 40th percentile, strongest
  first, near duplicates within Mode::AZ removed: the same selection).
- **No Eigen:** the baseline's Vandermonde system (square) solved by Gaussian
  elimination.
- **No single-precision FFTW:** `fftw3f_pocketfft.h` gives the few `fftwf_*`
  calls the decoder makes on **pocketfft** (header `pocketfft_hdronly.h`,
  Max-Planck-Society, BSD-3-Clause, `LICENSE.pocketfft.md`), so iOS, Android
  and Windows need no float FFTW build.
- **JSC dictionary as a resource:** the 262 144-word tables (14 MB of C++
  source, some 20 MB compiled with relocations) are read on first use from
  `jsc.qz` (1.8 MB, qCompress of a compact "JSC4" blob made by the compiler
  from JSC_map.cpp / JSC_list.cpp: map words in order with their sizes, the
  list as 3-byte indices into the map plus its one size exception, the prefix
  table in full). Frames built and decoded from it match the compiled tables.
- **MSVC:** `Costas::array` is a table and a constexpr function, not a
  constexpr lambda that captured a constexpr local (MSVC: error C2326,
  "function cannot access 'COSTAS'"); the same arrays.
- `JSC_checker` (a spell-check helper for the desktop's text box) left out.

Measured with JS8Call-improved's own diagnostic harness (synthesised Normal
frames with AWGN): the same decode limit as the original (-17.5 dB in its
scale decoded by both, -18 by neither).
