// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "DeepFilterDenoiser.h"

#include <mumble_dfn.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

constexpr float DeepFilterDenoiser::MIN_LSNR;
constexpr float DeepFilterDenoiser::MAX_LSNR;

const std::array< int, 4 > DeepFilterDenoiser::LEVELS = { 12, 18, 24, UNLIMITED_ATTENUATION };

std::unique_ptr< DeepFilterDenoiser > DeepFilterDenoiser::create(int attenLimitDb) {
	if (mumble_dfn_frame_length() != static_cast< std::size_t >(FRAME_LENGTH)) {
		return nullptr;
	}

	MumbleDfnState *state = mumble_dfn_create(static_cast< float >(attenLimitDb));
	if (!state) {
		return nullptr;
	}

	return std::unique_ptr< DeepFilterDenoiser >(new DeepFilterDenoiser(state));
}

DeepFilterDenoiser::DeepFilterDenoiser(MumbleDfnState *state) : m_state(state), m_in(), m_out(), m_lsnr(MIN_LSNR) {
}

DeepFilterDenoiser::~DeepFilterDenoiser() {
	mumble_dfn_destroy(m_state);
}

bool DeepFilterDenoiser::process(short *frame) {
	for (std::size_t i = 0; i < m_in.size(); ++i) {
		m_in[i] = static_cast< float >(frame[i]) / 32768.0f;
	}

	float lsnr = MIN_LSNR;
	if (!mumble_dfn_process(m_state, m_in.data(), m_out.data(), &lsnr)) {
		m_lsnr = MIN_LSNR;
		return false;
	}

	if (!std::all_of(m_out.begin(), m_out.end(), [](float sample) { return std::isfinite(sample); })) {
		m_lsnr = MIN_LSNR;
		return false;
	}

	m_lsnr = std::isfinite(lsnr) ? lsnr : MIN_LSNR;

	for (std::size_t i = 0; i < m_out.size(); ++i) {
		frame[i] = toShort(m_out[i]);
	}

	return true;
}

float DeepFilterDenoiser::speechProbability() const {
	return speechProbability(m_lsnr);
}

float DeepFilterDenoiser::speechProbability(float lsnr) {
	const float probability = (lsnr - MIN_LSNR) / (MAX_LSNR - MIN_LSNR);
	return std::min(std::max(probability, 0.0f), 1.0f);
}

int DeepFilterDenoiser::nearestLevel(int attenLimitDb) {
	attenLimitDb = std::min(attenLimitDb, static_cast< int >(UNLIMITED_ATTENUATION));

	int nearest = LEVELS.front();
	for (int level : LEVELS) {
		if (std::abs(level - attenLimitDb) < std::abs(nearest - attenLimitDb)) {
			nearest = level;
		}
	}
	return nearest;
}

short DeepFilterDenoiser::toShort(float sample) {
	const float scaled  = std::round(sample * 32768.0f);
	const float lowest  = static_cast< float >(std::numeric_limits< short >::min());
	const float highest = static_cast< float >(std::numeric_limits< short >::max());
	return static_cast< short >(std::min(std::max(scaled, lowest), highest));
}
