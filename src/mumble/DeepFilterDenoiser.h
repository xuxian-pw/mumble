// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_DEEPFILTERDENOISER_H_
#define MUMBLE_MUMBLE_DEEPFILTERDENOISER_H_

#include <array>
#include <memory>

struct MumbleDfnState;

/// Noise suppression with DeepFilterNet3 (48 kHz, mono, frames of 10 ms).
class DeepFilterDenoiser {
public:
	/// Number of samples process() works on.
	static constexpr int FRAME_LENGTH = 480;

	/// Attenuation limit (in dB) at and above which the noise is removed completely.
	static constexpr int UNLIMITED_ATTENUATION = 100;

	/// Loads the embedded model. This takes a moment, so avoid calling it more often than needed.
	///
	/// @param attenLimitDb Maximum attenuation of the noise in dB, or UNLIMITED_ATTENUATION.
	/// @returns The denoiser, or nullptr if the model could not be loaded.
	static std::unique_ptr< DeepFilterDenoiser > create(int attenLimitDb);

	~DeepFilterDenoiser();
	DeepFilterDenoiser(const DeepFilterDenoiser &) = delete;
	DeepFilterDenoiser &operator=(const DeepFilterDenoiser &) = delete;

	/// Denoises FRAME_LENGTH samples in place.
	///
	/// @returns false if processing failed. The frame is then left unchanged.
	bool process(short *frame);

	/// @returns How likely the last frame passed to process() contains speech, in [0, 1].
	///          Derived from the model's local SNR estimate; 0 before the first frame and after a failure.
	float speechProbability() const;

	/// Maps a local SNR estimate in dB linearly from [MIN_LSNR, MAX_LSNR] to [0, 1], clamping values outside.
	static float speechProbability(float lsnr);

	/// Range of the local SNR estimate that DeepFilterNet reports (in dB).
	static constexpr float MIN_LSNR = -15.0f;
	static constexpr float MAX_LSNR = 35.0f;

	/// The attenuation limits offered in the settings (light, medium, strong, unlimited).
	static const std::array< int, 4 > LEVELS;

	/// @returns The entry of LEVELS closest to attenLimitDb (the milder one on a tie).
	static int nearestLevel(int attenLimitDb);

	/// Converts a sample in [-1, 1] to a short, clamping values outside of that range.
	static short toShort(float sample);

private:
	explicit DeepFilterDenoiser(MumbleDfnState *state);

	MumbleDfnState *m_state;
	std::array< float, FRAME_LENGTH > m_in;
	std::array< float, FRAME_LENGTH > m_out;
	float m_lsnr;
};

#endif // MUMBLE_MUMBLE_DEEPFILTERDENOISER_H_
