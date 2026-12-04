// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "DeepFilterDenoiser.h"

#include <mumble_dfn.h>

#include <QElapsedTimer>
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace {
constexpr int FRAME = DeepFilterDenoiser::FRAME_LENGTH;

double energy(const std::vector< short > &samples, std::size_t from) {
	double sum = 0.0;
	for (std::size_t i = from; i < samples.size(); ++i) {
		sum += static_cast< double >(samples[i]) * samples[i];
	}
	return sum;
}

/// White noise with an amplitude of 0.1 (full scale = 1), always the same for a given length.
std::vector< short > whiteNoise(int frames) {
	std::mt19937 rng(4711);
	std::uniform_real_distribution< float > dist(-0.1f, 0.1f);
	std::vector< short > samples(static_cast< std::size_t >(frames * FRAME));
	for (short &sample : samples) {
		sample = DeepFilterDenoiser::toShort(dist(rng));
	}
	return samples;
}

/// Processes 200 frames of white noise and returns by how many dB the last 100 frames were attenuated.
double noiseAttenuationDb(int attenLimitDb) {
	std::unique_ptr< DeepFilterDenoiser > denoiser = DeepFilterDenoiser::create(attenLimitDb);
	if (!denoiser) {
		return std::nan("");
	}

	const int frames                 = 200;
	const std::vector< short > input = whiteNoise(frames);
	std::vector< short > output      = input;
	for (int i = 0; i < frames; ++i) {
		if (!denoiser->process(output.data() + i * FRAME)) {
			return std::nan("");
		}
	}

	const std::size_t secondHalf = static_cast< std::size_t >(frames / 2 * FRAME);
	const double outputEnergy    = std::max(energy(output, secondHalf), 1.0);
	return 10.0 * std::log10(energy(input, secondHalf) / outputEnergy);
}
} // namespace

class TestDeepFilterDenoiser : public QObject {
	Q_OBJECT
private slots:
	void create();
	void silenceStaysSilent();
	void attenuatesNoise_data();
	void attenuatesNoise();
	void strongerLevelsAttenuateMore();
	void fullScaleInput();
	void toShort_data();
	void toShort();
	void nearestLevel_data();
	void nearestLevel();
	void speechProbability_data();
	void speechProbability();
	void noiseHasLowSpeechProbability();
};

void TestDeepFilterDenoiser::create() {
	QElapsedTimer timer;
	timer.start();
	std::unique_ptr< DeepFilterDenoiser > denoiser = DeepFilterDenoiser::create(18);
	qInfo("Loading the model took %lld ms", static_cast< long long >(timer.elapsed()));

	QVERIFY(denoiser);
	QCOMPARE(DeepFilterDenoiser::FRAME_LENGTH, 480);
	QCOMPARE(mumble_dfn_frame_length(), static_cast< std::size_t >(480));
}

void TestDeepFilterDenoiser::silenceStaysSilent() {
	std::unique_ptr< DeepFilterDenoiser > denoiser = DeepFilterDenoiser::create(18);
	QVERIFY(denoiser);

	std::vector< short > frame(FRAME);
	for (int i = 0; i < 100; ++i) {
		std::fill(frame.begin(), frame.end(), static_cast< short >(0));
		// process() fails on NaN or infinite output.
		QVERIFY(denoiser->process(frame.data()));
		for (short sample : frame) {
			QVERIFY(std::abs(sample) <= 1);
		}
	}
}

void TestDeepFilterDenoiser::attenuatesNoise_data() {
	QTest::addColumn< int >("level");
	QTest::addColumn< double >("minAttenuationDb");

	QTest::newRow("12 dB") << 12 << 10.0;
	QTest::newRow("unlimited") << int(DeepFilterDenoiser::UNLIMITED_ATTENUATION) << 10.0;
}

void TestDeepFilterDenoiser::attenuatesNoise() {
	QFETCH(int, level);
	QFETCH(double, minAttenuationDb);

	const double attenuation = noiseAttenuationDb(level);
	qInfo("Attenuation at level %d: %.1f dB", level, attenuation);
	QVERIFY(attenuation >= minAttenuationDb);

	if (level == DeepFilterDenoiser::UNLIMITED_ATTENUATION) {
		QVERIFY(attenuation > noiseAttenuationDb(12));
	}
}

void TestDeepFilterDenoiser::strongerLevelsAttenuateMore() {
	const double light  = noiseAttenuationDb(12);
	const double medium = noiseAttenuationDb(18);
	const double strong = noiseAttenuationDb(24);
	qInfo("Attenuation at 12/18/24 dB: %.1f/%.1f/%.1f dB", light, medium, strong);

	QVERIFY(light < medium);
	QVERIFY(medium < strong);
}

void TestDeepFilterDenoiser::fullScaleInput() {
	std::unique_ptr< DeepFilterDenoiser > denoiser = DeepFilterDenoiser::create(18);
	QVERIFY(denoiser);

	// 1 kHz square wave at full scale.
	std::vector< short > frame(FRAME);
	for (int i = 0; i < 100; ++i) {
		for (std::size_t j = 0; j < frame.size(); ++j) {
			frame[j] = (j / 24) % 2 ? std::numeric_limits< short >::min() : std::numeric_limits< short >::max();
		}
		QVERIFY(denoiser->process(frame.data()));
	}
}

void TestDeepFilterDenoiser::toShort_data() {
	QTest::addColumn< float >("sample");
	QTest::addColumn< short >("expected");

	QTest::newRow("zero") << 0.0f << short(0);
	QTest::newRow("half") << 0.5f << short(16384);
	QTest::newRow("minus one") << -1.0f << short(-32768);
	QTest::newRow("one") << 1.0f << short(32767);
	QTest::newRow("above range") << 1.5f << short(32767);
	QTest::newRow("below range") << -1.5f << short(-32768);
}

void TestDeepFilterDenoiser::toShort() {
	QFETCH(float, sample);
	QFETCH(short, expected);

	QCOMPARE(DeepFilterDenoiser::toShort(sample), expected);
}

void TestDeepFilterDenoiser::nearestLevel_data() {
	QTest::addColumn< int >("stored");
	QTest::addColumn< int >("expected");

	QTest::newRow("light") << 12 << 12;
	QTest::newRow("medium") << 18 << 18;
	QTest::newRow("strong") << 24 << 24;
	QTest::newRow("unlimited") << 100 << 100;
	QTest::newRow("above unlimited") << 1000 << 100;
	QTest::newRow("below light") << 0 << 12;
	QTest::newRow("negative") << -30 << 12;
	QTest::newRow("tie picks milder") << 15 << 12;
	QTest::newRow("closer to medium") << 16 << 18;
	QTest::newRow("closer to strong") << 50 << 24;
	QTest::newRow("closer to unlimited") << 70 << 100;
}

void TestDeepFilterDenoiser::nearestLevel() {
	QFETCH(int, stored);
	QFETCH(int, expected);

	QCOMPARE(DeepFilterDenoiser::nearestLevel(stored), expected);
}

void TestDeepFilterDenoiser::speechProbability_data() {
	QTest::addColumn< float >("lsnr");
	QTest::addColumn< float >("expected");

	QTest::newRow("noise only") << -15.0f << 0.0f;
	QTest::newRow("below range") << -40.0f << 0.0f;
	QTest::newRow("middle") << 10.0f << 0.5f;
	QTest::newRow("clean speech") << 35.0f << 1.0f;
	QTest::newRow("above range") << 60.0f << 1.0f;
}

void TestDeepFilterDenoiser::speechProbability() {
	QFETCH(float, lsnr);
	QFETCH(float, expected);

	QCOMPARE(DeepFilterDenoiser::speechProbability(lsnr), expected);
}

void TestDeepFilterDenoiser::noiseHasLowSpeechProbability() {
	std::unique_ptr< DeepFilterDenoiser > denoiser = DeepFilterDenoiser::create(18);
	QVERIFY(denoiser);
	QCOMPARE(denoiser->speechProbability(), 0.0f);

	std::vector< short > samples = whiteNoise(200);
	for (int i = 0; i < 200; ++i) {
		QVERIFY(denoiser->process(samples.data() + i * FRAME));
	}

	// Stationary noise is recognized as such once the model has settled.
	qInfo("Speech probability of white noise: %.2f", static_cast< double >(denoiser->speechProbability()));
	QVERIFY(denoiser->speechProbability() < 0.3f);
}

QTEST_APPLESS_MAIN(TestDeepFilterDenoiser)
#include "TestDeepFilterDenoiser.moc"
