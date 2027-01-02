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
    settings.setRotation(3);
    TEST_ASSERT_EQUAL(3, hal.stored["rotation"]);
    settings.setRotation(0);
    TEST_ASSERT_EQUAL(0, hal.rotation);
    TEST_ASSERT_EQUAL(0, settings.rotation());
}

void expectLed(const LedLight& light, int red, int green, int blue) {
    const Rgb power = light.output();
    TEST_ASSERT_EQUAL(red, power.red);
    TEST_ASSERT_EQUAL(green, power.green);
    TEST_ASSERT_EQUAL(blue, power.blue);
}

void test_led_output_follows_color_and_intensity() {
    LedLight light{true, 0, 100, 100};
    expectLed(light, 255, 0, 0);
    light.hue = 60;
    expectLed(light, 255, 255, 0);
    light.hue = 120;
    expectLed(light, 0, 255, 0);
    light.hue = 240;
    expectLed(light, 0, 0, 255);
    light.hue = 300;
    expectLed(light, 255, 0, 255);
    light.saturation = 0;
    expectLed(light, 255, 255, 255);
    light.intensity = LedLight::kMinIntensity;
    expectLed(light, 1, 1, 1);
    light.on = false;
    expectLed(light, 0, 0, 0);
}

void test_led_is_restored_and_saved_once() {
    FakeHal hal;
    Settings settings(hal);
    settings.begin();
    TEST_ASSERT_EQUAL(0, hal.led.red);  // Spento, anche se prima del riavvio era acceso.
    settings.previewLed({true, 359, 42, 77});
    TEST_ASSERT_EQUAL(0, hal.saves);
    settings.saveLed();
    settings.saveLed();
    TEST_ASSERT_EQUAL(1, hal.saves);
    Settings again(hal);
    again.begin();
    TEST_ASSERT_TRUE(again.led().on);
    TEST_ASSERT_EQUAL(359, again.led().hue);
    TEST_ASSERT_EQUAL(42, again.led().saturation);
    TEST_ASSERT_EQUAL(77, again.led().intensity);
    TEST_ASSERT_GREATER_THAN(0, hal.led.red);
}

void test_touch_correction_is_kept_for_each_rotation() {
    FakeHal hal;
    Settings settings(hal);
    settings.begin();
    settings.saveTouchCorrection({1, -2, -14, -15});
    settings.setRotation(1);
    TEST_ASSERT_EQUAL(-14, hal.touchCorrection.top);  // Mai calibrata: usa l'altra.
    settings.saveTouchCorrection({0, 0, -9, -9});
    Settings again(hal);
    settings.setRotation(0);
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

void test_rest_is_kept_and_starts_off() {
    FakeHal hal;
    Settings settings(hal);
    settings.begin();
    TEST_ASSERT_EQUAL(0, settings.rest().waitMinutes);
    settings.saveRest({10, 3, 30, true});
    const int saves = hal.saves;
    settings.saveRest({10, 3, 30, true});
    TEST_ASSERT_EQUAL(saves, hal.saves);

    Settings restarted(hal);
    restarted.begin();
    TEST_ASSERT_EQUAL(10, restarted.rest().waitMinutes);
    TEST_ASSERT_EQUAL(3, restarted.rest().saver);
    TEST_ASSERT_EQUAL(30, restarted.rest().offMinutes);
    TEST_ASSERT_TRUE(restarted.rest().overMonitor);
}

void test_screen_turns_off_without_losing_the_brightness() {
    FakeHal hal;
    Settings settings(hal);
    settings.begin();
    settings.previewBrightness(35);
    settings.setScreenOn(false);
    TEST_ASSERT_EQUAL(0, hal.brightness);
    settings.setScreenOn(true);
    TEST_ASSERT_EQUAL(35, hal.brightness);
    TEST_ASSERT_EQUAL(35, settings.brightness());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_uses_default_when_nothing_is_saved);
    RUN_TEST(test_applies_saved_brightness);
    RUN_TEST(test_never_makes_the_screen_unreadable);
    RUN_TEST(test_saves_only_when_changed);
    RUN_TEST(test_rotation_is_restored_saved_and_wraps);
    RUN_TEST(test_led_output_follows_color_and_intensity);
    RUN_TEST(test_led_is_restored_and_saved_once);
    RUN_TEST(test_touch_correction_is_kept_for_each_rotation);
    RUN_TEST(test_touch_correction_changes_gradually_and_stays_on_screen);
    RUN_TEST(test_rest_is_kept_and_starts_off);
    RUN_TEST(test_screen_turns_off_without_losing_the_brightness);
    return UNITY_END();
}
