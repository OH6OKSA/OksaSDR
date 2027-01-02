//! fxtranslate: a Rust reimplementation of the Firefox Translations inference
//! engine, validated against the reference C++ engine.
//!
//! - [`trace`] reads the oracle produced by the C++ `TraceRecorder`.
//! - [`model`] reads the marian binary model, giving the logical int8 weights
//!   the packed trace can't.
//! - [`ops`] holds the CPU ops — float, structural, gather, batched matmul, and
//!   the shifted int8 affine.
//! - [`weights`] resolves model parameters; [`spm`] tokenizes; [`shortlist`]
//!   reads the lexical shortlist; [`engine`] runs the transformer and greedy decode.
//!
//! The trace-comparison harness (tolerance comparator, graph-replay bisector) and
//! the diagnostic binary live in the separate `fxtranslate-oracle` dev crate.

// Tolerance comparator, built only for `cargo test` so the ops unit tests can
// assert against it. The public comparison harness lives in `fxtranslate-oracle`.
#[cfg(test)]
mod compare;
pub mod engine;
/// Accelerated int8 GEMM (`gemm::PreparedB`): the vendored gemmology SIMD kernel
/// via FFI (`gemmology` feature, native) or the pure-Rust wasm SIMD128 kernel
/// (wasm32 + `simd128`). Present under either so the engine has one fast-path
/// surface; when neither is live it is a scalar-returning stub.
#[cfg(any(feature = "gemmology", fast_gemm))]
pub mod gemm;
pub mod model;
pub mod ops;
pub mod segment;
pub mod shortlist;
pub mod spm;
pub mod trace;
pub mod weights;

// OksaSDR: the crate's model discovery, its cache and its HTTP client (cache, fetch, lang, loader, remote, route) are left
// out of this copy: the app downloads its packs itself, and no build option can bring the network code in.
