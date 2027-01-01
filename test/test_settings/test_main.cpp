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

void test_rotation_is_restored_saved_and_wraps() {
    FakeHal hal;
    hal.stored["rotation"] = 2;
    Settings settings(hal);
    settings.begin();
    TEST_ASSERT_EQUAL(2, hal.rotation);
    settings.rotate();
    TEST_ASSERT_EQUAL(3, hal.stored["rotation"]);
    settings.rotate();
    TEST_ASSERT_EQUAL(0, hal.rotation);
    TEST_ASSERT_EQUAL(0, settings.rotation());
}

void test_touch_correction_is_kept_for_each_rotation() {
    FakeHal hal;
    Settings settings(hal);
    settings.begin();
    settings.saveTouchCorrection({1, -2, -14, -15});
    settings.rotate();
    TEST_ASSERT_EQUAL(-14, hal.touchCorrection.top);  // Mai calibrata: usa l'altra.
    settings.saveTouchCorrection({0, 0, -9, -9});
    Settings again(hal);
    for (int i = 0; i < 3; ++i) settings.rotate();
    again.begin();
    TEST_ASSERT_EQUAL(1, hal.touchCorrection.left);
    TEST_ASSERT_EQUAL(-2, hal.touchCorrection.right);
    TEST_ASSERT_EQUAL(-14, hal.touchCorrection.top);
    TEST_ASSERT_EQUAL(-15, hal.touchCorrection.bottom);
}

void test_touch_correction_changes_gradually_and_stays_on_screen() {
    const TouchCorrection correction{10, -10, -5, -5};
    int x = 30, y = 30;
    correction.apply(x, y, 240, 320);
    TEST_ASSERT_EQUAL(40, x);
    TEST_ASSERT_EQUAL(25, y);
    x = 120, y = 2;
    correction.apply(x, y, 240, 320);
    TEST_ASSERT_INT_WITHIN(1, 120, x);
    TEST_ASSERT_EQUAL(0, y);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_uses_default_when_nothing_is_saved);
    RUN_TEST(test_applies_saved_brightness);
    RUN_TEST(test_never_makes_the_screen_unreadable);
    RUN_TEST(test_saves_only_when_changed);
    RUN_TEST(test_rotation_is_restored_saved_and_wraps);
    RUN_TEST(test_touch_correction_is_kept_for_each_rotation);
    RUN_TEST(test_touch_correction_changes_gradually_and_stays_on_screen);
    return UNITY_END();
}
