// Interfaccia reale disegnata da LVGL in memoria e comandata con tocchi simulati.
// Se esiste la variabile d'ambiente SNAPSHOT_DIR, salva le schermate in formato PPM.

#include <lvgl.h>
#include <unity.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../support/FakeChannel.h"
#include "../support/FakeHal.h"
#include "AppContext.h"
#include "AppManager.h"
#include "AppRegistry.h"
#include "ScreenSaverRegistry.h"
#include "Shell.h"

namespace {
uint16_t frame[240 * 320];

int screenWidth() { return lv_display_get_horizontal_resolution(lv_display_get_default()); }
int screenHeight() { return lv_display_get_vertical_resolution(lv_display_get_default()); }
uint32_t now = 0;
lv_point_t finger = {0, 0};
bool pressed = false;

/// Come la scheda, ruotando adatta le dimensioni dell'interfaccia.
class UiHal : public FakeHal {
public:
    void setRotation(uint8_t quarterTurns) override {
        FakeHal::setRotation(quarterTurns);
        const bool landscape = quarterTurns & 1;
        lv_display_set_resolution(lv_display_get_default(), landscape ? 320 : 240,
                                  landscape ? 240 : 320);
    }
};

UiHal hal;
Settings settings(hal);
FakeChannel channel;
PcLink pc(channel);
AppContext context{hal, settings, pc};
Shell shell;
AppManager apps(kApps, kAppCount, context, shell);

void run(uint32_t ms) {
    for (const uint32_t end = now + ms; now < end; now += 5) {
        pc.update(now);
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
    const std::string suffix = screenWidth() > screenHeight() ? "-landscape.ppm" : ".ppm";
    std::FILE* file = std::fopen((std::string(dir) + "/" + name + suffix).c_str(), "wb");
    TEST_ASSERT_NOT_NULL(file);
    std::fprintf(file, "P6 %d %d 255\n", screenWidth(), screenHeight());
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
    // Con molte app la schermata principale scorre.
    lv_obj_scroll_to_view_recursive(label, LV_ANIM_OFF);
    lv_area_t area;
    lv_obj_get_coords(label, &area);
    tap((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2);
}

void tapBack() { tap(20, 20); }

void begin() {
    lv_init();
    lv_tick_set_cb([] { return now; });
    lv_log_register_print_cb([](lv_log_level_t, const char* message) { std::puts(message); });

    lv_display_t* display = lv_display_create(240, 320);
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
        kApps, kAppCount, [](size_t index) { apps.open(index); }, [] { apps.close(); },
        [] {
            settings.rotate();
            apps.restart();
        });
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
    settings.previewBrightness(Settings::kDefaultBrightness);
    settings.saveBrightness();
    const int saves = hal.saves;
    tapLabel("Impostazioni");
    tap(screenWidth() / 2, 100);
    const int preview = hal.brightness;
    TEST_ASSERT_INT_WITHIN(8, 55, preview);
    TEST_ASSERT_EQUAL(saves, hal.saves);
    tapBack();
    TEST_ASSERT_EQUAL(saves + 1, hal.saves);
    TEST_ASSERT_EQUAL(preview, hal.stored["brightness"]);
}

/// Simula il programma sul PC, che invia lo stato ogni secondo.
void pcSends(const std::string& extra = "", int volume = 40) {
    channel.receive("{\"t\":\"state\",\"cpu\":23,\"ram\":58,\"temp\":47,\"gpu\":18,"
                    "\"gputemp\":46,\"vol\":" +
                    std::to_string(volume) + ",\"mute\":false,\"bri\":70}\n" + extra);
    run(100);
}

void test_pc_deck_waits_for_the_pc() {
    run(PcLink::kTimeoutMs + 100);
    tapLabel("PC Deck");
    snapshot("pc-deck-waiting");
    TEST_ASSERT_FALSE(lv_obj_is_hidden(findLabel("In attesa del PC")));
    pcSends();
    TEST_ASSERT_TRUE(lv_obj_is_hidden(findLabel("In attesa del PC")));
    run(PcLink::kTimeoutMs);
    TEST_ASSERT_FALSE(lv_obj_is_hidden(findLabel("In attesa del PC")));
}

void test_pc_deck_shows_state_and_sends_controls() {
    tapLabel("PC Deck");
    pcSends();
    snapshot("pc-deck-controls");
    TEST_ASSERT_NOT_NULL(findLabel("Volume: 40%"));
    TEST_ASSERT_NOT_NULL(findLabel("Luminosità: 70%"));
    TEST_ASSERT_NOT_NULL(findLabel("47 °C   23%"));
    TEST_ASSERT_NOT_NULL(findLabel("46 °C   18%"));
    TEST_ASSERT_NOT_NULL(findLabel("58%"));

    channel.sent.clear();
    tapLabel(LV_SYMBOL_VOLUME_MAX);
    TEST_ASSERT_EQUAL_STRING("{\"t\":\"mute\",\"v\":true}\n", channel.sent.c_str());

    // Dopo un tocco il cursore non torna indietro per uno stato precedente del PC.
    channel.sent.clear();
    lv_area_t area;
    lv_obj_t* slider = lv_obj_get_sibling(lv_obj_get_parent(findLabel(LV_SYMBOL_VOLUME_MAX)), -1);
    lv_obj_get_coords(slider, &area);
    tap((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2);
    TEST_ASSERT_NOT_NULL(std::strstr(channel.sent.c_str(), "{\"t\":\"volume\",\"v\":"));
    TEST_ASSERT_NULL(findLabel("Volume: 40%"));
    pcSends();
    TEST_ASSERT_NULL(findLabel("Volume: 40%"));
    run(1500);
    pcSends("", 33);
    TEST_ASSERT_NOT_NULL(findLabel("Volume: 33%"));
}

void test_pc_deck_launches_apps_and_shows_errors() {
    tapLabel("PC Deck");
    pcSends("{\"t\":\"apps\",\"names\":[\"Browser\",\"Esplora file\",\"Blocco note\",\"Calcolatrice\"]}\n");
    tapLabel("App");
    snapshot("pc-deck-apps");
    channel.sent.clear();
    tapLabel("Blocco note");
    TEST_ASSERT_EQUAL_STRING("{\"t\":\"launch\",\"v\":2}\n", channel.sent.c_str());
    pcSends("{\"t\":\"error\",\"text\":\"Blocco note non si avvia\"}\n");
    lv_obj_t* notice = findLabel("non si avvia");
    TEST_ASSERT_FALSE(lv_obj_is_hidden(notice));
    run(4200);
    TEST_ASSERT_TRUE(lv_obj_is_hidden(notice));
}

void test_pc_deck_shows_claude_limits() {
    tapLabel("PC Deck");
    pcSends(
        "{\"t\":\"claude\",\"error\":\"\",\"session\":{\"pct\":6,\"reset\":\"19:50, tra 4h 26m\"},"
        "\"week\":{\"pct\":63,\"reset\":\"dom 10:00, tra 4g 18h\"}}\n");
    tapLabel("Claude");
    snapshot("pc-deck-claude");
    TEST_ASSERT_NOT_NULL(findLabel("6%"));
    TEST_ASSERT_NOT_NULL(findLabel("Reset: dom 10:00, tra 4g 18h"));
    pcSends("{\"t\":\"claude\",\"error\":\"Accesso a Claude scaduto\"}\n");
    TEST_ASSERT_FALSE(lv_obj_is_hidden(findLabel("Accesso a Claude scaduto")));
}

void test_rotate_button_turns_the_screen_and_keeps_the_app_open() {
    tapLabel("PC Deck");
    for (const int width : {320, 240, 320, 240}) {
        tap(screenWidth() - 20, 20);
        TEST_ASSERT_EQUAL(width, screenWidth());
        TEST_ASSERT_EQUAL_STRING("pc-deck", apps.current()->id);
        TEST_ASSERT_EQUAL(width, lv_obj_get_width(lv_screen_active()));
    }
    TEST_ASSERT_EQUAL(0, hal.stored["rotation"]);
}

/// Tutto deve stare nello schermo, senza scorrere: vale per le due orientazioni.
void test_main_pages_fit_without_scrolling() {
    lv_obj_t* grid = lv_obj_get_parent(lv_obj_get_parent(findLabel("PC Deck")));
    TEST_ASSERT_LESS_OR_EQUAL(0, lv_obj_get_scroll_bottom(grid));
    tapLabel("PC Deck");
    pcSends("{\"t\":\"claude\",\"error\":\"\",\"session\":{\"pct\":6,\"reset\":\"19:50\"},"
            "\"week\":{\"pct\":63,\"reset\":\"dom 10:00\"}}\n");
    lv_obj_t* meters = lv_obj_get_parent(lv_obj_get_parent(lv_obj_get_parent(findLabel("RAM"))));
    TEST_ASSERT_LESS_OR_EQUAL(0, lv_obj_get_scroll_bottom(lv_obj_get_parent(meters)));
    tapLabel("Claude");
    lv_obj_t* week = lv_obj_get_parent(findLabel("Reset: dom 10:00"));
    TEST_ASSERT_LESS_OR_EQUAL(0, lv_obj_get_scroll_bottom(lv_obj_get_parent(week)));
}

void test_display_test_shows_touch_position() {
    tapLabel("Test schermo");
    touch(60, 200);
    TEST_ASSERT_NOT_NULL(findLabel("x: 60  y: 200"));
}

void test_screen_savers_fill_the_screen_until_touched() {
    tapLabel("Screen saver");
    for (size_t i = 0; i < kScreenSaverCount; ++i) {
        lv_obj_t* choice = findLabel(kScreenSavers[i].name);
        TEST_ASSERT_NOT_NULL(choice);
        const int headerPixel = 5 * screenWidth() + 120;
        const uint16_t header = frame[headerPixel];
        tapLabel(kScreenSavers[i].name);
        run(3000);
        snapshot(("screen-saver-" + std::to_string(i)).c_str());
        lv_obj_t* canvas = lv_obj_get_child(lv_screen_active(), -1);
        TEST_ASSERT_FALSE(lv_obj_is_hidden(canvas));
        TEST_ASSERT_EQUAL(screenWidth(), lv_obj_get_width(canvas));
        TEST_ASSERT_EQUAL(screenHeight(), lv_obj_get_height(canvas));

        // Il tocco sopra al tasto Indietro chiude lo screen saver, non l'app.
        tapBack();
        TEST_ASSERT_TRUE(lv_obj_is_hidden(canvas));
        TEST_ASSERT_NOT_NULL(apps.current());
        TEST_ASSERT_EQUAL_HEX16(header, frame[headerPixel]);
    }
}

void test_app_can_close_while_a_screen_saver_runs() {
    tapLabel("Screen saver");
    tapLabel(kScreenSavers[0].name);
    apps.close();
    run(200);
    TEST_ASSERT_NULL(apps.current());
}

void runAll() {
    RUN_TEST(test_home_lists_every_app);
    RUN_TEST(test_every_app_opens_and_closes);
    RUN_TEST(test_brightness_slider_applies_and_saves_on_exit);
    RUN_TEST(test_pc_deck_waits_for_the_pc);
    RUN_TEST(test_pc_deck_shows_state_and_sends_controls);
    RUN_TEST(test_pc_deck_launches_apps_and_shows_errors);
    RUN_TEST(test_pc_deck_shows_claude_limits);
    RUN_TEST(test_main_pages_fit_without_scrolling);
    RUN_TEST(test_display_test_shows_touch_position);
    RUN_TEST(test_screen_savers_fill_the_screen_until_touched);
    RUN_TEST(test_app_can_close_while_a_screen_saver_runs);
}

int main() {
    begin();
    UNITY_BEGIN();
    runAll();
    RUN_TEST(test_rotate_button_turns_the_screen_and_keeps_the_app_open);
    // Di nuovo tutto, in orizzontale.
    tap(screenWidth() - 20, 20);
    runAll();
    return UNITY_END();
}
