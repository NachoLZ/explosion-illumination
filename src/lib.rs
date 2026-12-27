// SPDX-License-Identifier: MIT
//! The mod is in `main.cpp`; this exports its entry point so Cargo can build it as a PengVIn mod.
use std::ffi::c_void;

unsafe extern "C" {
    fn explosion_illumination_entry(host: *const c_void, callbacks: *mut c_void) -> bool;
}

/// # Safety
/// Called once by PengVIn's mod host with its ABI v1 tables.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn pengvin_mod_entry(host: *const c_void, callbacks: *mut c_void) -> bool {
    // SAFETY: both pointers are passed on as the host gave them.
    unsafe { explosion_illumination_entry(host, callbacks) }
}
