#include <unity.h>

#include "../support/FakeHal.h"
#include "Settings.h"

void setUp() {}
void tearDown() {}

void test_uses_default_when_nothing_is_saved() {
    FakeHal hal;
    Settings settings(hal);
    settings.begin();
    TEST_ASSERT_EQUAL(Settings::kDefaultBrightness, hal.brightness);
}

void test_applies_saved_brightness() {
    FakeHal hal;
    hal.stored["brightness"] = 35;
    Settings settings(hal);
    settings.begin();
    TEST_ASSERT_EQUAL(35, hal.brightness);
}

void test_never_makes_the_screen_unreadable() {
    FakeHal hal;
    hal.stored["brightness"] = 0;
    Settings settings(hal);
    settings.begin();
    TEST_ASSERT_EQUAL(Settings::kMinBrightness, hal.brightness);
    settings.previewBrightness(500);
    TEST_ASSERT_EQUAL(Settings::kMaxBrightness, hal.brightness);
}

void test_saves_only_when_changed() {
    FakeHal hal;
    Settings settings(hal);
    settings.begin();
    settings.previewBrightness(40);
    settings.previewBrightness(50);
    TEST_ASSERT_EQUAL(0, hal.saves);
    settings.saveBrightness();
    settings.saveBrightness();
    TEST_ASSERT_EQUAL(1, hal.saves);
    TEST_ASSERT_EQUAL(50, hal.stored["brightness"]);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_uses_default_when_nothing_is_saved);
    RUN_TEST(test_applies_saved_brightness);
    RUN_TEST(test_never_makes_the_screen_unreadable);
    RUN_TEST(test_saves_only_when_changed);
    return UNITY_END();
}
