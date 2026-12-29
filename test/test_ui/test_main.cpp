// Interfaccia reale disegnata da LVGL in memoria e comandata con tocchi simulati.
// Se esiste la variabile d'ambiente SNAPSHOT_DIR, salva le schermate in formato PPM.

#include <lvgl.h>
#include <unity.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../support/FakeHal.h"
#include "AppContext.h"
#include "AppManager.h"
#include "AppRegistry.h"
#include "Shell.h"

namespace {
constexpr int kWidth = 240;
constexpr int kHeight = 320;

uint16_t frame[kWidth * kHeight];
uint32_t now = 0;
lv_point_t finger = {0, 0};
bool pressed = false;

FakeHal hal;
Settings settings(hal);
AppContext context{hal, settings};
Shell shell;
AppManager apps(kApps, kAppCount, context, shell);

void run(uint32_t ms) {
    for (const uint32_t end = now + ms; now < end; now += 5) {
        apps.update(now);
        lv_timer_handler();
    }
}

void touch(int x, int y) {
    finger = {x, y};
    pressed = true;
    run(100);
}

void release() {
    pressed = false;
    run(300);
}

void tap(int x, int y) {
    touch(x, y);
    release();
}

void snapshot(const char* name) {
    const char* dir = std::getenv("SNAPSHOT_DIR");
    if (!dir) return;
    std::FILE* file = std::fopen((std::string(dir) + "/" + name + ".ppm").c_str(), "wb");
    TEST_ASSERT_NOT_NULL(file);
    std::fprintf(file, "P6 %d %d 255\n", kWidth, kHeight);
    for (const uint16_t p : frame) {
        const unsigned char rgb[] = {static_cast<unsigned char>((p >> 11) * 255 / 31),
                                     static_cast<unsigned char>((p >> 5 & 63) * 255 / 63),
                                     static_cast<unsigned char>((p & 31) * 255 / 31)};
        std::fwrite(rgb, 1, 3, file);
    }
    std::fclose(file);
}

/// Cerca un'etichetta con questo testo nella schermata attiva.
lv_obj_t* findLabel(const char* text, lv_obj_t* root = lv_screen_active()) {
    if (lv_obj_check_type(root, &lv_label_class) && std::strstr(lv_label_get_text(root), text)) {
        return root;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); ++i) {
        if (lv_obj_t* found = findLabel(text, lv_obj_get_child(root, static_cast<int32_t>(i)))) {
            return found;
        }
    }
    return nullptr;
}

void tapLabel(const char* text) {
    lv_obj_t* label = findLabel(text);
    TEST_ASSERT_NOT_NULL_MESSAGE(label, text);
    lv_area_t area;
    lv_obj_get_coords(label, &area);
    tap((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2);
}

void tapBack() { tap(20, 20); }

void begin() {
    lv_init();
    lv_tick_set_cb([] { return now; });
    lv_log_register_print_cb([](lv_log_level_t, const char* message) { std::puts(message); });

    lv_display_t* display = lv_display_create(kWidth, kHeight);
    lv_display_set_flush_cb(
        display, [](lv_display_t* d, const lv_area_t*, uint8_t*) { lv_display_flush_ready(d); });
    lv_display_set_buffers(display, frame, nullptr, sizeof(frame), LV_DISPLAY_RENDER_MODE_DIRECT);

    lv_indev_t* indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, [](lv_indev_t*, lv_indev_data_t* data) {
        data->point = finger;
        data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    });

    settings.begin();
    shell.begin(
        kApps, kAppCount, [](size_t index) { apps.open(index); }, [] { apps.close(); });
    run(200);
}
}  // namespace

void setUp() {}
void tearDown() {
    pressed = false;
    apps.close();
    run(300);
}

void test_home_lists_every_app() {
    snapshot("home");
    for (size_t i = 0; i < kAppCount; ++i) {
        TEST_ASSERT_NOT_NULL_MESSAGE(findLabel(kApps[i].name), kApps[i].name);
    }
}

void test_every_app_opens_and_closes() {
    for (size_t i = 0; i < kAppCount; ++i) {
        tapLabel(kApps[i].name);
        TEST_ASSERT_EQUAL_PTR(&kApps[i], apps.current());
        run(1500);
        snapshot(kApps[i].id);
        tapBack();
        TEST_ASSERT_NULL(apps.current());
    }
}

void test_brightness_slider_applies_and_saves_on_exit() {
    tapLabel("Impostazioni");
    tap(120, 100);
    const int preview = hal.brightness;
    TEST_ASSERT_INT_WITHIN(8, 55, preview);
    TEST_ASSERT_EQUAL(0, hal.saves);
    tapBack();
    TEST_ASSERT_EQUAL(1, hal.saves);
    TEST_ASSERT_EQUAL(preview, hal.stored["brightness"]);
}

void test_display_test_shows_touch_position() {
    tapLabel("Test schermo");
    touch(60, 250);
    TEST_ASSERT_NOT_NULL(findLabel("x: 60  y: 250"));
}

int main() {
    begin();
    UNITY_BEGIN();
    RUN_TEST(test_home_lists_every_app);
    RUN_TEST(test_every_app_opens_and_closes);
    RUN_TEST(test_brightness_slider_applies_and_saves_on_exit);
    RUN_TEST(test_display_test_shows_touch_position);
    return UNITY_END();
}
