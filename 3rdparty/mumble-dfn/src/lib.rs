// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

//! C interface to DeepFilterNet3 for the Mumble client, see include/mumble_dfn.h.
//!
//! libDF's own `capi` is not used: `df_create` needs a model file on disk and panics (aborting
//! the process across `extern "C"`) on any error. Here the model is embedded, and every exported
//! function catches panics and reports failure instead.

use std::os::raw::{c_float, c_int};
use std::panic::{catch_unwind, AssertUnwindSafe};

use df::tract::{DfParams, DfTract, ReduceMask, RuntimeParams};
use ndarray::{ArrayView2, ArrayViewMut2};

static MODEL: &[u8] = include_bytes!("../../DeepFilterNet/models/DeepFilterNet3_onnx.tar.gz");

/// Hop size of the DeepFilterNet3 model (10 ms at 48 kHz).
const FRAME_LENGTH: usize = 480;

pub struct MumbleDfnState {
    model: DfTract,
}

fn create(atten_lim_db: f32) -> Option<Box<MumbleDfnState>> {
    let params = DfParams::from_bytes(MODEL).ok()?;
    // Same runtime parameters as libDF's capi and the deep-filter command line tool (without post filter).
    let runtime = RuntimeParams::default_with_ch(1)
        .with_atten_lim(atten_lim_db)
        .with_thresholds(-15., 35., 35.)
        .with_post_filter(0.)
        .with_mask_reduce(ReduceMask::MAX);
    let model = DfTract::new(params, &runtime).ok()?;
    if model.hop_size != FRAME_LENGTH {
        return None;
    }
    Some(Box::new(MumbleDfnState { model }))
}

#[no_mangle]
pub extern "C" fn mumble_dfn_create(atten_lim_db: c_float) -> *mut MumbleDfnState {
    match catch_unwind(|| create(atten_lim_db)) {
        Ok(Some(st)) => Box::into_raw(st),
        _ => std::ptr::null_mut(),
    }
}

#[no_mangle]
pub extern "C" fn mumble_dfn_frame_length() -> usize {
    FRAME_LENGTH
}

/// # Safety
/// `st` must come from `mumble_dfn_create()`; `input` and `output` must point to
/// `FRAME_LENGTH` floats each and may not overlap; `lsnr` must be NULL or point to one float.
#[no_mangle]
pub unsafe extern "C" fn mumble_dfn_process(
    st: *mut MumbleDfnState,
    input: *const c_float,
    output: *mut c_float,
    lsnr: *mut c_float,
) -> c_int {
    if st.is_null() || input.is_null() || output.is_null() {
        return 0;
    }
    let result = catch_unwind(AssertUnwindSafe(|| {
        let st = &mut *st;
        let noisy = ArrayView2::from_shape_ptr((1, FRAME_LENGTH), input);
        let enh = ArrayViewMut2::from_shape_ptr((1, FRAME_LENGTH), output);
        st.model.process(noisy, enh).ok()
    }));
    match result {
        Ok(Some(snr)) => {
            if !lsnr.is_null() {
                *lsnr = snr;
            }
            1
        }
        _ => 0,
    }
}

/// # Safety
/// `st` must come from `mumble_dfn_create()` (or be NULL) and may not be used afterwards.
#[no_mangle]
pub unsafe extern "C" fn mumble_dfn_destroy(st: *mut MumbleDfnState) {
    if !st.is_null() {
        let _ = catch_unwind(AssertUnwindSafe(|| drop(Box::from_raw(st))));
    }
}
