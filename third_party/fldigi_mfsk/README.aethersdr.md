# fldigi's MFSK (Olivia) library, as OksaSDR uses it

Pawel Jalocha's MFSK transmitter and receiver (the code behind Olivia,
December 2004) as fldigi carries it, copied unchanged for OksaSDR's Olivia
text mode (roadmap 453, asked by Ian Gilchrist VK1HF).

Upstream: https://github.com/w1hkj/fldigi, `src/include/jalocha/`
Commit: `61b97f4133c488063f3de1795c894d22d5032e8a`
License: GNU GPL version 3 or later, as fldigi is distributed (fldigi's
COPYING); OksaSDR is GPL-3.0 as well. The files carry their authors'
own lines: Pawel Jalocha (the MFSK code, the FFT, the FHT, the Gray
code, the low-pass filter) and David Freese W1HKJ (`pj_fifo.h`, 2019).

Copied files: `pj_mfsk.h`, `pj_struc.h`, `pj_fht.h`, `pj_cmpx.h`,
`pj_fft.h`, `pj_gray.h`, `pj_lowpass3.h`, `pj_fifo.h`.

OksaSDR's own code around them (`src/core/OliviaCodec.*`) follows
fldigi's `src/olivia/olivia.cxx` for the parameters: 8 kHz internal
rate, the first carrier from the centre frequency, the start and end
tones at the band's edges, 7-bit ASCII.
