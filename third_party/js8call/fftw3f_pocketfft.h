// OksaSDR: the few float FFTW calls JS8Call's decoder makes, done with
// pocketfft (BSD-3, header-only; Max-Planck-Society), so the app needs no
// single-precision FFTW build on iOS, Android and Windows.
#pragma once

#include "pocketfft_hdronly.h"

#include <complex>
#include <cstddef>

typedef float fftwf_complex[2];

#ifndef FFTW_FORWARD
#define FFTW_FORWARD (-1)
#define FFTW_BACKWARD (+1)
#endif
#ifndef FFTW_ESTIMATE
#define FFTW_ESTIMATE (1U << 6)
#define FFTW_MEASURE (0U)
#define FFTW_PATIENT (1U << 5)
#define FFTW_ESTIMATE_PATIENT (1U << 7)
#endif

struct oksa_fftwf_plan {
    int kind;          // 0 complex, 1 real to complex
    std::size_t n;
    void *in;
    void *out;
    bool forward;
};
typedef oksa_fftwf_plan *fftwf_plan;

inline fftwf_plan fftwf_plan_dft_1d(int n, fftwf_complex *in, fftwf_complex *out, int sign, unsigned)
{
    return new oksa_fftwf_plan{0, static_cast<std::size_t>(n), in, out, sign == FFTW_FORWARD};
}

inline fftwf_plan fftwf_plan_dft_r2c_1d(int n, float *in, fftwf_complex *out, unsigned)
{
    return new oksa_fftwf_plan{1, static_cast<std::size_t>(n), in, out, true};
}

inline void fftwf_execute(const fftwf_plan p)
{
    if (!p || p->n == 0) {
        return;
    }
    // FFTW is unnormalized: scale 1 both ways.
    const pocketfft::shape_t shape{p->n};
    const pocketfft::shape_t axes{0};
    if (p->kind == 0) {
        const pocketfft::stride_t stride{static_cast<std::ptrdiff_t>(sizeof(std::complex<float>))};
        pocketfft::c2c(shape, stride, stride, axes, p->forward,
                       reinterpret_cast<const std::complex<float> *>(p->in),
                       reinterpret_cast<std::complex<float> *>(p->out), 1.0f);
    } else {
        const pocketfft::stride_t strideIn{static_cast<std::ptrdiff_t>(sizeof(float))};
        const pocketfft::stride_t strideOut{static_cast<std::ptrdiff_t>(sizeof(std::complex<float>))};
        pocketfft::r2c(shape, strideIn, strideOut, 0, true,
                       reinterpret_cast<const float *>(p->in),
                       reinterpret_cast<std::complex<float> *>(p->out), 1.0f);
    }
}

inline void fftwf_destroy_plan(fftwf_plan p)
{
    delete p;
}
