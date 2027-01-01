// Fonometro: livelli, curva A e storia, con suoni generati dal test.

#include <unity.h>

#include <cmath>
#include <vector>

#include "SoundMeter.h"

namespace {
constexpr float kFullScale = 120;

/// Sinusoide con ampiezza in decibel rispetto al massimo.
void play(SoundMeter& meter, double frequency, double level, double seconds) {
    const double amplitude = std::pow(10, level / 20) * 2147483000.0;
    std::vector<int32_t> samples(static_cast<size_t>(seconds * SoundMeter::kSampleRate));
    for (size_t i = 0; i < samples.size(); ++i) {
        samples[i] = static_cast<int32_t>(
            amplitude * std::sin(6.283185307179586 * frequency * static_cast<double>(i) /
                                 SoundMeter::kSampleRate));
    }
    meter.add(samples.data(), samples.size());
}

float levelAt(double frequency, double level) {
    SoundMeter meter(kFullScale);
    play(meter, frequency, level, 2);
    return meter.current();
}

void test_level_of_a_reference_tone() {
    TEST_ASSERT_FLOAT_WITHIN(0.1F, 120, levelAt(1000, 0));
    TEST_ASSERT_FLOAT_WITHIN(0.1F, 94, levelAt(1000, -26));
    TEST_ASSERT_FLOAT_WITHIN(0.2F, 40, levelAt(1000, -80));
    TEST_ASSERT_EQUAL_FLOAT(SoundMeter::kMinLevel, levelAt(1000, -110));
}

void test_a_weighting_matches_the_standard() {
    // Valori della norma IEC 61672-1.
    TEST_ASSERT_FLOAT_WITHIN(0.3F, 100 - 26.2F, levelAt(63, -20));
    TEST_ASSERT_FLOAT_WITHIN(0.3F, 100 - 16.1F, levelAt(125, -20));
    TEST_ASSERT_FLOAT_WITHIN(0.3F, 100 - 3.2F, levelAt(500, -20));
    TEST_ASSERT_FLOAT_WITHIN(0.3F, 100 + 1.2F, levelAt(2000, -20));
    TEST_ASSERT_FLOAT_WITHIN(0.5F, 100 + 1.0F, levelAt(4000, -20));
    TEST_ASSERT_FLOAT_WITHIN(1.5F, 100 - 1.1F, levelAt(8000, -20));
}

void test_history_keeps_the_last_three_minutes() {
    SoundMeter meter(kFullScale);
    play(meter, 1000, -60, 0.5);  // Disturbo iniziale: non conta.
    TEST_ASSERT_FALSE(meter.ready());
    TEST_ASSERT_EQUAL(0, meter.historySize());
    play(meter, 1000, -60, 2);
    TEST_ASSERT_TRUE(meter.ready());
    TEST_ASSERT_EQUAL(2, meter.historySize());
    TEST_ASSERT_FLOAT_WITHIN(0.5F, 60, meter.history(0));
    for (int i = 0; i < 181; ++i) play(meter, 1000, i < 180 ? -40 : -30, 1);
    TEST_ASSERT_EQUAL(183, meter.historyRevision());
    TEST_ASSERT_EQUAL(SoundMeter::kHistorySeconds, meter.historySize());
    TEST_ASSERT_FLOAT_WITHIN(0.5F, 80, meter.history(0));
    TEST_ASSERT_FLOAT_WITHIN(0.5F, 90, meter.history(SoundMeter::kHistorySeconds - 1));
}
}  // namespace

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_level_of_a_reference_tone);
    RUN_TEST(test_a_weighting_matches_the_standard);
    RUN_TEST(test_history_keeps_the_last_three_minutes);
    return UNITY_END();
}
