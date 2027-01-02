//! The C interface of the translator (the recogniser's own is in tinyasr/src/ffi.rs and lid/ffi.rs, exported as it is).

use std::ffi::{c_char, CStr, CString};
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::path::Path;

// Linked in for its C functions.
extern crate tinyasr;

pub struct Translator(fxtranslate::engine::Engine);

unsafe fn put(e: &str, err: *mut c_char, len: usize) {
    if err.is_null() || len == 0 {
        return;
    }
    let mut n = e.len().min(len - 1);
    while !e.is_char_boundary(n) {
        n -= 1;
    }
    std::ptr::copy_nonoverlapping(e.as_ptr(), err as *mut u8, n);
    *err.add(n) = 0;
}

unsafe fn text<'a>(p: *const c_char) -> Option<&'a str> {
    if p.is_null() { None } else { CStr::from_ptr(p).to_str().ok() }
}

/// The bytes a vocabulary spells out ("<0xC2><0xAB>", characters it has no piece for) as the characters they are.
fn unspell(s: &str) -> String {
    if !s.contains("<0x") {
        return s.to_string();
    }
    let b = s.as_bytes();
    let mut o = Vec::with_capacity(b.len());
    let mut i = 0;
    while i < b.len() {
        let hex = |c: u8| (c as char).to_digit(16).map(|d| d as u8);
        if i + 6 <= b.len() && b[i..].starts_with(b"<0x") && b[i + 5] == b'>' {
            if let (Some(h), Some(l)) = (hex(b[i + 3]), hex(b[i + 4])) {
                o.push(h << 4 | l);
                i += 6;
                continue;
            }
        }
        o.push(b[i]);
        i += 1;
    }
    String::from_utf8_lossy(&o).replace('\u{fffd}', "")
}

/// One direction, from an unpacked model and its vocabularies (`trg` null: the same for both sides). Null with the
/// reason in `err`.
///
/// # Safety
/// The strings are NUL-terminated or null; `err` has `len` bytes or is null.
#[no_mangle]
pub unsafe extern "C" fn oksa_mt_load(model: *const c_char, src: *const c_char, trg: *const c_char, err: *mut c_char, len: usize) -> *mut Translator {
    let r = catch_unwind(|| -> Result<Translator, String> {
        let m = text(model).ok_or("no model file")?;
        let s = text(src).ok_or("no vocabulary file")?;
        let t = text(trg).unwrap_or(s);
        fxtranslate::engine::Engine::load_mmapped(Path::new(m), Path::new(s), Path::new(t)).map(Translator).map_err(|e| e.to_string())
    });
    match r {
        Ok(Ok(t)) => Box::into_raw(Box::new(t)),
        Ok(Err(e)) => {
            put(&e, err, len);
            std::ptr::null_mut()
        }
        Err(_) => {
            put("the translation files are damaged", err, len);
            std::ptr::null_mut()
        }
    }
}

/// The text in English (UTF-8; free it with oksa_mt_text_free), or null.
///
/// # Safety
/// `t` came from oksa_mt_load on this thread or was handed over whole; `s` is NUL-terminated.
#[no_mangle]
pub unsafe extern "C" fn oksa_mt_translate(t: *const Translator, s: *const c_char) -> *mut c_char {
    let (Some(t), Some(s)) = (t.as_ref(), text(s)) else { return std::ptr::null_mut() };
    match catch_unwind(AssertUnwindSafe(|| t.0.translate_long(s))) {
        Ok(o) => CString::new(unspell(&o).replace('\0', "")).map_or(std::ptr::null_mut(), CString::into_raw),
        Err(_) => std::ptr::null_mut(),
    }
}

/// # Safety
/// `s` came from oksa_mt_translate.
#[no_mangle]
pub unsafe extern "C" fn oksa_mt_text_free(s: *mut c_char) {
    if !s.is_null() {
        drop(CString::from_raw(s));
    }
}

/// # Safety
/// `t` came from oksa_mt_load.
#[no_mangle]
pub unsafe extern "C" fn oksa_mt_free(t: *mut Translator) {
    if !t.is_null() {
        drop(Box::from_raw(t));
    }
}

/// The kernel in use ("avx2", "ssse3", "i8mm+neon64", "neon64").
#[no_mangle]
pub extern "C" fn oksa_mt_kernel() -> *const c_char {
    static NAME: std::sync::OnceLock<CString> = std::sync::OnceLock::new();
    NAME.get_or_init(|| CString::new(fxtranslate::gemm::backend()).unwrap_or_default()).as_ptr()
}
