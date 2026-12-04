// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_DFN_H_
#define MUMBLE_DFN_H_

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/// Opaque DeepFilterNet3 state (48 kHz, mono).
typedef struct MumbleDfnState MumbleDfnState;

/// Creates a denoiser using the embedded DeepFilterNet3 model.
///
/// @param attenLimDb Maximum attenuation in dB. Values >= 100 disable the limit.
/// @returns The new state or NULL on failure.
MumbleDfnState *mumble_dfn_create(float attenLimDb);

/// @returns The number of samples that mumble_dfn_process() consumes and produces (480 for DFN3).
size_t mumble_dfn_frame_length(void);

/// Processes one frame of mumble_dfn_frame_length() samples in the range [-1, 1].
/// in and out may not overlap.
///
/// @param lsnr If not NULL, receives the model's estimate of the local signal-to-noise ratio in dB
///        (roughly -15 for noise only up to 35 for clean speech). Only written on success.
/// @returns 1 on success, 0 on failure (out is then left unspecified).
int mumble_dfn_process(MumbleDfnState *st, const float *in, float *out, float *lsnr);

/// Destroys a state created by mumble_dfn_create(). NULL is ignored.
void mumble_dfn_destroy(MumbleDfnState *st);

#ifdef __cplusplus
}
#endif

#endif // MUMBLE_DFN_H_
