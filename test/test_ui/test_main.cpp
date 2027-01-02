// Interfaccia reale disegnata da LVGL in memoria e comandata con tocchi simulati.
// Se esiste la variabile d'ambiente SNAPSHOT_DIR, salva le schermate in formato PPM.

#include <lvgl.h>
#include <unity.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include "../support/FakeChannel.h"
#include "../support/FakeHal.h"
#include "../support/ImageMessages.h"
#include "AppContext.h"
#include "AppManager.h"
#include "AppRegistry.h"
#include "ScreenSaverRegistry.h"
#include "Shell.h"
#include "Skin.h"
#include "SystemLayer.h"

namespace {
uint16_t frame[240 * 320];

int screenWidth() { return lv_display_get_horizontal_resolution(lv_display_get_default()); }
int screenHeight() { return lv_display_get_vertical_resolution(lv_display_get_default()); }
uint32_t now = 0;
lv_point_t finger = {0, 0};
bool pressed = false;
int spread = 0;  // Distanza del secondo dito dal primo, 0 se non c'è.
lv_point_t touchError = {0, 0};  // Errore simulato del pannello touch.

/// Come la scheda, ruotando adatta le dimensioni dell'interfaccia.
class UiHal : public FakeHal {
public:
    void setRotation(uint8_t quarterTurns) override {
        FakeHal::setRotation(quarterTurns);
        const bool landscape = quarterTurns & 1;
        lv_display_set_resolution(lv_display_get_default(), landscape ? 320 : 240,
                                  landscape ? 240 : 320);
    }

    int touches(TouchPoint (&points)[2]) override {
        points[0] = {finger.x, finger.y};
        points[1] = {finger.x + spread, finger.y};
        if (!pressed) return 0;
        return spread ? 2 : 1;
    }
};

UiHal hal;
Settings settings(hal);
FakeChannel channel;
PcLink pc(channel);
AppContext context{hal, settings, pc};
Shell shell;
AppManager apps(kApps, kAppCount, context, shell);
SystemLayer systemLayer(context, apps, shell);

void run(uint32_t ms) {
    for (const uint32_t end = now + ms; now < end; now += 5) {
        pc.update(now);
        apps.update(now);
        systemLayer.update(now);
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
    static constexpr const char* kStyles[] = {"", "-mosaic", "-dashboard", "-metro", "-pocket"};
    const std::string suffix = std::string(kStyles[static_cast<int>(ui::style())]) +
                               (screenWidth() > screenHeight() ? "-landscape.ppm" : ".ppm");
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

/// Come findLabel(), ma solo dopo l'etichetta con il testo `after`.
lv_obj_t* findAfter(const char* text, const char* after, bool& passed,
                    lv_obj_t* root = lv_screen_active()) {
    if (lv_obj_check_type(root, &lv_label_class)) {
        const char* label = lv_label_get_text(root);
        if (passed && std::strcmp(label, text) == 0) return root;
        passed = passed || std::strstr(label, after);
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); ++i) {
        lv_obj_t* child = lv_obj_get_child(root, static_cast<int32_t>(i));
        if (lv_obj_t* found = findAfter(text, after, passed, child)) return found;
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

bool classic() { return ui::style() == ui::Style::Classic; }

/// Vero se l'oggetto e chi lo contiene non sono nascosti.
bool isShown(const lv_obj_t* obj) {
    for (; obj; obj = lv_obj_get_parent(obj)) {
        if (lv_obj_is_hidden(obj)) return false;
    }
    return true;
}

/// Nello stile Classica il nome e il valore stanno insieme, negli altri sono separati.
lv_obj_t* findValue(const char* name, const char* value) {
    if (classic()) return findLabel((std::string(name) + ": " + value).c_str());
    return findLabel(name) ? findLabel(value) : nullptr;
}

lv_obj_t* findSlider(int& index, lv_obj_t* root) {
    if (lv_obj_check_type(root, &lv_slider_class) && index-- == 0) return root;
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); ++i) {
        if (lv_obj_t* found = findSlider(index, lv_obj_get_child(root, static_cast<int32_t>(i)))) {
            return found;
        }
    }
    return nullptr;
}

/// Il cursore numero `index` della schermata.
lv_obj_t* sliderAt(int index) { return findSlider(index, lv_screen_active()); }

/// Niente esce in basso da ciò che si vede, e niente scorre (un pixel può essere arrotondamento).
void checkFits(lv_obj_t* root = lv_screen_active()) {
    if (lv_obj_is_hidden(root)) return;
    const lv_obj_class_t* type = lv_obj_get_class(root);
    // Con le schede di lato, le pagine del PC Deck stanno una sotto l'altra.
    const bool pages = lv_obj_get_scroll_snap_y(root) != LV_SCROLL_SNAP_NONE;
    if (type == &lv_obj_class && !pages && lv_obj_get_scroll_bottom(root) > 1) {
        const lv_obj_t* label = root;
        while (label && !lv_obj_check_type(label, &lv_label_class)) {
            label = lv_obj_get_child(label, 0);
        }
        char message[96];
        snprintf(message, sizeof(message), "stile %d, %d pixel in piu': %s",
                 static_cast<int>(ui::style()), static_cast<int>(lv_obj_get_scroll_bottom(root)),
                 label ? lv_label_get_text(label) : "");
        TEST_FAIL_MESSAGE(message);
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); ++i) {
        checkFits(lv_obj_get_child(root, static_cast<int32_t>(i)));
    }
}

void tapBack() { tap(20, 20); }

lv_obj_t* canvasOnTop() {
    lv_obj_t* top = lv_obj_get_child(lv_screen_active(), -1);
    return lv_obj_check_type(top, &lv_canvas_class) && !lv_obj_is_hidden(top) ? top : nullptr;
}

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
        int x = finger.x + touchError.x;
        int y = finger.y + touchError.y;
        hal.touchCorrection.apply(x, y, screenWidth(), screenHeight());
        data->point.x = x;
        data->point.y = y;
        data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    });

    settings.begin();
    shell.begin(
        kApps, kAppCount, [](size_t index) { apps.open(index); }, [] { apps.back(); },
        [] { apps.restart(); });
    run(200);
}
}  // namespace

void setUp() {}
void tearDown() {
    pressed = false;
    settings.saveRest({});
    if (canvasOnTop()) tap(5, 5);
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
    lv_area_t area;
    lv_obj_get_coords(sliderAt(0), &area);
    tap((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2);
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
    TEST_ASSERT_TRUE(isShown(findLabel("In attesa del PC")));
    pcSends();
    TEST_ASSERT_FALSE(isShown(findLabel("In attesa del PC")));
    run(PcLink::kTimeoutMs);
    TEST_ASSERT_TRUE(isShown(findLabel("In attesa del PC")));
}

void test_pc_deck_shows_state_and_sends_controls() {
    tapLabel("PC Deck");
    pcSends("{\"t\":\"claude\",\"error\":\"\",\"session\":{\"pct\":6,\"reset\":\"19:50, tra 4h 26m\"},"
            "\"week\":{\"pct\":63,\"reset\":\"dom 10:00, tra 4g 18h\"}}\n");
    snapshot("pc-deck-monitor");
    for (const char* text : {"47 °C", "46 °C", "23%", "18%"}) {
        TEST_ASSERT_NOT_NULL_MESSAGE(findLabel(text), text);
    }
    TEST_ASSERT_NOT_NULL(findLabel("58%"));

    tapLabel("Media");
    snapshot("pc-deck-media");
    TEST_ASSERT_NOT_NULL(findValue("Volume", "40%"));
    TEST_ASSERT_NOT_NULL(findValue("Luminosità", "70%"));
    channel.sent.clear();
    for (const char* key : {LV_SYMBOL_PREV, ui::skin().playPauseSymbol(), LV_SYMBOL_NEXT}) {
        tapLabel(key);
    }
    TEST_ASSERT_EQUAL_STRING("{\"t\":\"media\",\"v\":\"previous\"}\n"
                             "{\"t\":\"media\",\"v\":\"playpause\"}\n"
                             "{\"t\":\"media\",\"v\":\"next\"}\n",
                             channel.sent.c_str());

    channel.sent.clear();
    lv_area_t area;
    lv_obj_t* keys = lv_obj_get_parent(lv_obj_get_parent(findLabel(LV_SYMBOL_PREV)));
    TEST_ASSERT_NOT_NULL(findLabel(LV_SYMBOL_VOLUME_MAX, keys));
    lv_obj_get_coords(lv_obj_get_child(keys, 0), &area);
    tap((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2);
    TEST_ASSERT_EQUAL_STRING("{\"t\":\"mute\",\"v\":true}\n", channel.sent.c_str());

    // Dopo un tocco il cursore non torna indietro per uno stato precedente del PC.
    channel.sent.clear();
    lv_obj_t* slider = sliderAt(0);
    if (classic()) TEST_ASSERT_EQUAL(screenWidth() - 20, lv_obj_get_width(slider));
    lv_obj_get_coords(slider, &area);
    tap((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2);
    TEST_ASSERT_NOT_NULL(std::strstr(channel.sent.c_str(), "{\"t\":\"volume\",\"v\":"));
    TEST_ASSERT_NULL(findValue("Volume", "40%"));
    pcSends();
    TEST_ASSERT_NULL(findValue("Volume", "40%"));
    run(1500);
    pcSends("", 33);
    TEST_ASSERT_NOT_NULL(findValue("Volume", "33%"));
}

std::string readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

void test_pc_deck_shows_the_track() {
    tapLabel("PC Deck");
    pcSends();
    tapLabel("Media");
    TEST_ASSERT_NULL(findLabel("Bohemian"));
    pcSends("{\"t\":\"track\",\"playing\":true,\"title\":\"Bohemian Rhapsody - Remastered 2011\","
            "\"artist\":\"Queen\"}\n");
    lv_obj_t* title = findLabel("Bohemian");
    TEST_ASSERT_TRUE(isShown(title));
    TEST_ASSERT_TRUE(isShown(findLabel("Queen")));
    TEST_ASSERT_NOT_NULL(findLabel(LV_SYMBOL_PAUSE));
    checkFits();
    const bool portrait = screenHeight() > screenWidth();
    for (const std::string& message : imageMessages(70, readFile("test/data/cover.jpg"))) {
        std::string text = message;
        const size_t size = text.find(",\"size\"");
        if (size != std::string::npos) text.insert(size, ",\"cover\":true");
        channel.receive(text);
    }
    run(200);
    TEST_ASSERT_NOT_NULL(pc.cover().get());
    if (portrait) {
        lv_obj_t* row = lv_obj_get_parent(lv_obj_get_parent(title));
        TEST_ASSERT_NOT_NULL(lv_image_get_src(lv_obj_get_child(row, 0)));
    }
    snapshot("pc-deck-track");
    checkFits();

    // In pausa resta tutto, tranne il simbolo del tasto.
    pcSends("{\"t\":\"track\",\"playing\":false,\"title\":\"Bohemian Rhapsody - Remastered 2011\","
            "\"artist\":\"Queen\"}\n");
    TEST_ASSERT_NOT_NULL(findLabel(LV_SYMBOL_PLAY));
    TEST_ASSERT_NULL(findLabel(LV_SYMBOL_PAUSE));
    TEST_ASSERT_NOT_NULL(pc.cover().get());
    // In orizzontale il brano sta nella barra del titolo solo con questa scheda.
    tapLabel("Trackpad");
    run(500);
    if (!portrait) TEST_ASSERT_FALSE(isShown(title));
    tapLabel("Media");
    pcSends("{\"t\":\"track\"}\n");
    TEST_ASSERT_NULL(findLabel("Bohemian"));
    TEST_ASSERT_NULL(pc.cover().get());
    TEST_ASSERT_NOT_NULL(findLabel(ui::skin().playPauseSymbol()));
    checkFits();
}

void test_pc_deck_trackpad() {
    tapLabel("PC Deck");
    pcSends();
    tapLabel("Trackpad");
    TEST_ASSERT_NOT_NULL(findLabel("aggiorna PC Deck sul PC"));
    channel.receive("{\"t\":\"state\",\"cpu\":1,\"drag\":true}\n");
    run(100);
    snapshot("pc-deck-trackpad");
    lv_obj_t* hint = findLabel("Un dito");
    TEST_ASSERT_NOT_NULL(hint);
    lv_area_t pad;  // Le schede possono stare a sinistra.
    lv_obj_get_coords(lv_obj_get_parent(hint), &pad);
    channel.sent.clear();
    tap(pad.x1 + 110, 150);
    const std::string left = "{\"t\":\"button\",\"v\":\"left\",\"down\":";
    TEST_ASSERT_EQUAL_STRING((left + "true}\n" + left + "false}\n").c_str(), channel.sent.c_str());
    channel.sent.clear();
    spread = 60;
    touch(pad.x1 + 90, 150);
    TEST_ASSERT_NOT_NULL(findLabel("Due dita"));
    TEST_ASSERT_NULL(findLabel("Un dito"));
    release();
    TEST_ASSERT_NOT_NULL(findLabel("Un dito"));
    channel.sent.clear();
    touch(pad.x1 + 90, 180);
    touch(pad.x1 + 90, 150);
    touch(pad.x1 + 90, 100);
    release();
    TEST_ASSERT_NOT_NULL(std::strstr(channel.sent.c_str(), "{\"t\":\"scroll\",\"v\":-"));
    channel.sent.clear();
    tap(pad.x1 + 90, 150);
    spread = 0;
    TEST_ASSERT_EQUAL(0, channel.sent.find("{\"t\":\"button\",\"v\":\"right\",\"down\":true}"));
    channel.sent.clear();
    touch(pad.x1 + 50, 120);
    touch(pad.x1 + 90, 120);
    touch(pad.x1 + 140, 120);
    release();
    TEST_ASSERT_NOT_NULL(std::strstr(channel.sent.c_str(), "{\"t\":\"move\",\"x\":"));
    TEST_ASSERT_NULL(std::strstr(channel.sent.c_str(), "button"));

    // Chiudendo l'app subito dopo un tocco, il pulsante non resta premuto.
    channel.sent.clear();
    touch(pad.x1 + 110, 150);
    pressed = false;
    run(50);
    apps.close();
    run(50);
    TEST_ASSERT_EQUAL_STRING((left + "true}\n" + left + "false}\n").c_str(), channel.sent.c_str());
}

void test_pc_deck_launches_apps_and_shows_errors() {
    tapLabel("PC Deck");
    pcSends("{\"t\":\"apps\",\"names\":[\"Browser\",\"Esplora file\",\"Blocco note\",\"Calcolatrice\","
            "\"Gestione attività\",\"Terminale\",\"Claude\",\"Pannello di controllo\",\"Annulla\",\"Blocca il PC\"],"
            "\"kinds\":\"ppppppppka\"}\n");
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
    TEST_ASSERT_NOT_NULL(findLabel("Limiti di Claude"));
    TEST_ASSERT_NOT_NULL(findLabel("6%"));
    TEST_ASSERT_NOT_NULL(findLabel("Reset: dom 10:00"));
    pcSends("{\"t\":\"claude\",\"error\":\"Accesso a Claude scaduto\"}\n");
    snapshot("pc-deck-claude-error");
    TEST_ASSERT_NOT_NULL(findLabel("Accesso a Claude scaduto"));
    TEST_ASSERT_NULL(findLabel("Limiti di Claude"));
}

/// Sceglie un orientamento nelle Impostazioni, che restano aperte.
void chooseRotation(const char* name) {
    tapLabel(name);
    TEST_ASSERT_EQUAL_STRING("settings", apps.current()->id);
    TEST_ASSERT_TRUE(lv_obj_has_state(lv_obj_get_parent(findLabel(name)), LV_STATE_CHECKED));
}

void test_every_orientation_can_be_chosen_directly() {
    tapLabel("Impostazioni");
    const int start = settings.rotation();
    struct Choice {
        const char* name;
        int rotation, width;
    };
    constexpr Choice kChoices[] = {{"Orizz. capovolto", 3, 320}, {"Verticale", 0, 240},
                                   {"Vert. capovolto", 2, 240}, {"Orizzontale", 1, 320},
                                   {"Orizz. capovolto", 3, 320}, {"Orizzontale", 1, 320},
                                   {"Verticale", 0, 240}};
    for (const Choice& choice : kChoices) {
        chooseRotation(choice.name);
        TEST_ASSERT_EQUAL(choice.rotation, hal.rotation);
        TEST_ASSERT_EQUAL(choice.rotation, hal.stored["rotation"]);
        TEST_ASSERT_EQUAL(choice.width, screenWidth());
        TEST_ASSERT_EQUAL(choice.width, lv_obj_get_width(lv_screen_active()));
    }
    if (start == 1) chooseRotation("Orizzontale");
}

/// Tutto deve stare nello schermo, senza scorrere: vale per le due orientazioni.
/// La schermata principale invece può scorrere, quando le applicazioni sono tante.
void test_main_pages_fit_without_scrolling() {
    tapLabel("Impostazioni");
    checkFits();
    for (const char* page : {"Stile", "Riposo", "Sistema"}) {
        tapLabel(page);
        checkFits();
        tapBack();
    }
    tapBack();
    for (const char* page : {"LED", "Fonometro", "Piano", "Giochi"}) {
        tapLabel(page);
        checkFits();
        tapBack();
    }
    tapLabel("PC Deck");
    pcSends("{\"t\":\"claude\",\"error\":\"\",\"session\":{\"pct\":6,\"reset\":\"19:50, tra 4h 26m\"},"
            "\"week\":{\"pct\":63,\"reset\":\"dom 10:00, tra 4g 18h\"}}\n"
            "{\"t\":\"state\",\"cpu\":100,\"temp\":101,\"gpu\":100,\"gputemp\":101,\"ram\":100,"
            "\"drag\":true}\n{\"t\":\"apps\",\"names\":[\"Uno\"]}\n");
    checkFits();
}

/// Gli stili si scelgono dalle impostazioni, che restano aperte sull'elenco.
void test_style_is_chosen_from_settings() {
    const ui::Style start = ui::style();
    tapLabel("Impostazioni");
    snapshot("settings");
    tapLabel("Stile");
    for (size_t i = ui::kStyleCount; i-- > 0;) {
        const auto style = static_cast<ui::Style>(i);
        tapLabel(ui::skinOf(style).name);
        TEST_ASSERT_TRUE(style == ui::style());
        TEST_ASSERT_EQUAL(i, hal.stored["style"]);
        lv_obj_t* name = findLabel(ui::skinOf(style).name);
        TEST_ASSERT_NOT_NULL(name);
        TEST_ASSERT_TRUE(lv_obj_has_state(lv_obj_get_parent(name), LV_STATE_CHECKED));
        snapshot("style");
    }
    tapLabel(ui::skinOf(start).name);
    tapBack();
    TEST_ASSERT_NOT_NULL(findLabel("Orientamento"));
    tapBack();
    TEST_ASSERT_NULL(apps.current());
    // Riaprendole si trovano le impostazioni, non l'elenco.
    tapLabel("Impostazioni");
    TEST_ASSERT_NOT_NULL(findLabel("Orientamento"));

    Settings reloaded(hal);
    reloaded.begin();
    TEST_ASSERT_EQUAL(static_cast<int>(start), reloaded.style());
}

void test_calibration_fixes_a_shifted_touch() {
    const int width = screenWidth();
    const int height = screenHeight();
    const std::string key = "touch-" + std::to_string(settings.rotation());
    touchError = {3, 9};  // Per premere un punto bisogna toccare più in alto.
    tapLabel("Impostazioni");
    tapLabel("Calibra il tocco");
    snapshot("calibration");
    tap(120, 120);  // Lontano dal mirino: non vale.
    TEST_ASSERT_NOT_NULL(findLabel("ricominciamo"));
    tap(30, 30);
    tap(width - 31, 30);
    tap(width - 31, height - 31);
    TEST_ASSERT_NOT_NULL(findLabel("4 di 4"));
    tap(30, height - 31);
    TEST_ASSERT_NOT_NULL(findLabel("Calibrazione salvata"));
    TEST_ASSERT_EQUAL(-9, hal.touchCorrection.top);
    TEST_ASSERT_EQUAL(-3, hal.touchCorrection.left);
    TEST_ASSERT_NOT_EQUAL(0, hal.stored[key]);
    tapBack();

    tapLabel("Impostazioni");
    tapLabel("Test schermo");
    touch(60, 200);
    TEST_ASSERT_NOT_NULL(findLabel("x: 60  y: 200"));
    release();
    tapBack();
    tapBack();

    // Abbandonata a metà, resta quella di prima.
    tapLabel("Impostazioni");
    tapLabel("Calibra il tocco");
    TEST_ASSERT_EQUAL(0, hal.touchCorrection.top);
    run(21000);
    TEST_ASSERT_NOT_NULL(findLabel("annullata"));
    TEST_ASSERT_EQUAL(-9, hal.touchCorrection.top);
    tapBack();

    touchError = {0, 0};
    settings.saveTouchCorrection({});
}

void test_display_test_shows_touch_position() {
    tapLabel("Impostazioni");
    tapLabel("Test schermo");
    snapshot("display-test");
    touch(60, 200);
    TEST_ASSERT_NOT_NULL(findLabel("x: 60  y: 200"));
    release();
    tapBack();  // Torna alle impostazioni, che funzionano ancora.
    TEST_ASSERT_EQUAL_STRING("settings", apps.current()->id);
    TEST_ASSERT_NULL(findLabel("Tocca gli angoli"));
    tapLabel("Test schermo");
    TEST_ASSERT_NOT_NULL(findLabel("Tocca gli angoli"));
}

void test_system_info_opens_from_settings() {
    tapLabel("Impostazioni");
    tapLabel("Sistema");
    TEST_ASSERT_NOT_NULL(findValue("Firmware", "v0.1.0"));
    run(1500);
    snapshot("system-info");
    tapBack();
    TEST_ASSERT_NOT_NULL(findLabel("Orientamento"));
}

/// Tocca la barra con questo nome a `percent` della sua larghezza.
void tapLedSlider(const char* name, int percent) {
    lv_area_t area;
    TEST_ASSERT_NOT_NULL(findLabel(name));
    lv_obj_get_coords(sliderAt(name[0] == 'C' ? 0 : name[0] == 'S' ? 1 : 2), &area);
    tap(area.x1 + (area.x2 - area.x1) * percent / 100, (area.y1 + area.y2) / 2);
}

void test_led_color_and_intensity() {
    settings.previewLed({});
    settings.saveLed();
    tapLabel("LED");
    checkFits();
    TEST_ASSERT_EQUAL(0, hal.led.red);
    tapLabel("Accendi");
    TEST_ASSERT_GREATER_THAN(0, hal.led.red);
    tapLabel("Spegni");
    TEST_ASSERT_EQUAL(0, hal.led.red);

    const int saves = hal.saves;
    tapLedSlider("Intensità", 100);  // Regolando si accende.
    TEST_ASSERT_NOT_NULL(findLabel("Spegni"));
    TEST_ASSERT_NOT_NULL(findLabel("Intensità: 100%"));
    TEST_ASSERT_EQUAL(255, hal.led.red);
    tapLedSlider("Colore", 64);
    TEST_ASSERT_EQUAL(255, hal.led.blue);
    TEST_ASSERT_LESS_THAN(40, hal.led.red);
    snapshot("led");
    tapLedSlider("Saturazione", 0);
    TEST_ASSERT_EQUAL(255, hal.led.red);
    TEST_ASSERT_EQUAL(255, hal.led.green);
    TEST_ASSERT_EQUAL(saves, hal.saves);
    tapBack();
    TEST_ASSERT_EQUAL(saves + 1, hal.saves);
    TEST_ASSERT_EQUAL(255, hal.led.green);  // Resta acceso ad app chiusa.
}

void drag(int fromX, int toX, int y) {
    touch(fromX, y);
    touch((fromX + toX) / 2, y);
    touch(toX, y);
}

/// Copia dello schermo, per capire se l'immagine è cambiata.
std::string screenCopy() { return {reinterpret_cast<const char*>(frame), sizeof(frame)}; }

void pcSendsImage(int id, const std::string& data, const std::string& name = "") {
    for (const std::string& message : imageMessages(id, data, name)) channel.receive(message);
    while (channel.pending()) run(5);
    run(100);
}

void test_camera_shoots_and_saves() {
    const char* state = "{\"t\":\"state\",\"cpu\":1,\"camera\":true}\n";
    const auto card = std::filesystem::temp_directory_path() / "pcdeck-test-sd";
    std::filesystem::remove_all(card);
    std::filesystem::create_directories(card);
    const std::string cardPath = card.string();
    hal.sdCard = nullptr;
    run(6000);
    tapLabel("Fotocamera");
    TEST_ASSERT_NOT_NULL(findLabel("Collega la scheda al PC"));
    pcSends();
    TEST_ASSERT_NOT_NULL(findLabel("aggiorna PC Deck"));
    channel.sent.clear();
    channel.receive(state);
    run(100);
    TEST_ASSERT_NOT_NULL(findLabel("Accendo la webcam"));
    TEST_ASSERT_NOT_NULL(std::strstr(channel.sent.c_str(), "{\"t\":\"camera\",\"v\":true,\"w\":"));
    channel.receive("{\"t\":\"camera\",\"error\":\"Webcam non disponibile\"}\n");
    run(100);
    TEST_ASSERT_NOT_NULL(findLabel("Webcam non disponibile"));
    channel.receive("{\"t\":\"camera\",\"error\":\"\"}\n");

    const bool landscape = screenWidth() > screenHeight();
    const int shutterX = landscape ? 284 : 120;
    const int shutterY = landscape ? 144 : 284;
    channel.sent.clear();
    tap(shutterX, shutterY);  // Senza anteprima non si scatta.
    TEST_ASSERT_NULL(std::strstr(channel.sent.c_str(), "shoot"));

    pcSendsImage(1, readFile("test/data/camera/preview.jpg"));
    TEST_ASSERT_TRUE(lv_obj_is_hidden(findLabel("Accendo la webcam")));
    snapshot("camera");
    const std::string photo = readFile("test/data/sd/DCIM/IMG_0001.jpg");
    int id = 2;
    const auto shoot = [&] {
        channel.sent.clear();
        tap(shutterX, shutterY);
        TEST_ASSERT_NOT_NULL(std::strstr(channel.sent.c_str(), "{\"t\":\"shoot\"}"));
        TEST_ASSERT_NOT_NULL(findLabel("Scatto..."));
        pcSendsImage(id++, photo, "2027-01-01 10.00.00");
    };
    shoot();
    TEST_ASSERT_NOT_NULL(findLabel("nessuna scheda SD"));
    hal.sdCard = cardPath.c_str();
    shoot();
    TEST_ASSERT_NOT_NULL(findLabel("Foto salvata\n2027-01-01 10.00.00.jpg"));
    snapshot("camera-saved");
    TEST_ASSERT_TRUE(photo == readFile(cardPath + "/Fotocamera/2027-01-01 10.00.00.jpg"));

    channel.sent.clear();
    tapBack();
    TEST_ASSERT_NOT_NULL(std::strstr(channel.sent.c_str(), "{\"t\":\"camera\",\"v\":false}"));
    tapLabel("SD card");
    TEST_ASSERT_NOT_NULL(findLabel("1 / 1   2027-01-01 10.00.00.jpg"));
    tapBack();
    hal.sdCard = nullptr;
    std::filesystem::remove_all(card);
}

/// Suono a 1000 Hz, del livello indicato in decibel.
void playSound(double level, double seconds) {
    const double amplitude = std::pow(10, (level - Hal::kMicrophoneFullScale) / 20) * 2147483000.0;
    for (int i = 0; i < static_cast<int>(seconds * Hal::kMicrophoneRate); ++i) {
        hal.sound.push_back(static_cast<int32_t>(amplitude * std::sin(i * 0.1308996938995747)));
    }
    while (!hal.sound.empty()) run(5);
    run(50);
}

void test_sound_meter_shows_level_and_history() {
    hal.microphoneWorks = false;
    tapLabel("Fonometro");
    TEST_ASSERT_NOT_NULL(findLabel("non risponde"));
    tapBack();
    hal.microphoneWorks = true;
    tapLabel("Fonometro");
    TEST_ASSERT_TRUE(hal.microphoneOn);
    TEST_ASSERT_NOT_NULL(findLabel("Ascolto..."));
    playSound(40, 0.5);
    for (int i = 0; i < 150; ++i) {
        const double wave = 46 + 7 * std::sin(i * 0.11) + 4 * std::sin(i * 0.7);
        playSound(i > 60 && i < 75 ? wave + 30 : wave, 1);
    }
    playSound(62, 1);
    TEST_ASSERT_NOT_NULL(findLabel("62"));
    TEST_ASSERT_NOT_NULL(findLabel("Voci normali"));
    TEST_ASSERT_NOT_NULL(findLabel("Min"));
    snapshot("sound-meter");
    playSound(90, 1);
    TEST_ASSERT_NOT_NULL(findLabel("Molto forte"));
    tapBack();
    TEST_ASSERT_FALSE(hal.microphoneOn);
}

/// Volume medio del suono che l'altoparlante sta riproducendo.
double playedLevel(double seconds) {
    std::vector<int16_t> samples(static_cast<size_t>(seconds * Hal::kSpeakerRate));
    hal.speaker->render(samples.data(), samples.size());
    double sum = 0;
    for (const int16_t sample : samples) sum += static_cast<double>(sample) * sample;
    return std::sqrt(sum / static_cast<double>(samples.size()));
}

void test_piano_plays_the_touched_keys() {
    hal.speakerWorks = false;
    tapLabel("Piano");
    TEST_ASSERT_NOT_NULL(findLabel("non risponde"));
    tapBack();
    hal.speakerWorks = true;
    hal.stored.erase("piano-octave");
    hal.stored.erase("piano-volume");
    tapLabel("Piano");
    TEST_ASSERT_NOT_NULL(hal.speaker);
    TEST_ASSERT_NOT_NULL(findLabel("Ottava 4"));
    snapshot("piano");
    TEST_ASSERT_EQUAL(0, static_cast<int>(playedLevel(0.1)));

    // Due tasti bianchi insieme, poi uno nero.
    const int white = screenWidth() / 8;
    spread = 2 * white;
    touch(white / 2, screenHeight() - 20);
    TEST_ASSERT_GREATER_THAN(1000, static_cast<int>(playedLevel(0.2)));
    snapshot("piano-chord");
    release();
    spread = 0;
    playedLevel(1);
    TEST_ASSERT_LESS_THAN(5, static_cast<int>(playedLevel(0.1)));
    touch(white, screenHeight() - 100);
    TEST_ASSERT_GREATER_THAN(1000, static_cast<int>(playedLevel(0.2)));
    snapshot("piano-black");

    // Uscendo dai tasti la nota si ferma, rientrando riprende.
    finger = {white, 10};
    run(50);
    playedLevel(1);
    TEST_ASSERT_LESS_THAN(5, static_cast<int>(playedLevel(0.1)));
    finger = {white, screenHeight() - 20};
    run(50);
    TEST_ASSERT_GREATER_THAN(1000, static_cast<int>(playedLevel(0.2)));
    release();
    playedLevel(1);

    lv_area_t area;
    lv_obj_get_coords(sliderAt(0), &area);
    // Trascinando il volume fin sopra i tasti non si suona.
    touch(area.x1 + 1, (area.y1 + area.y2) / 2);
    finger.y = screenHeight() - 20;
    run(100);
    TEST_ASSERT_NOT_NULL(findLabel("Ottava 4"));
    TEST_ASSERT_LESS_THAN(5, static_cast<int>(playedLevel(0.1)));
    release();

    tapLabel(LV_SYMBOL_RIGHT);
    tapLabel(LV_SYMBOL_RIGHT);
    TEST_ASSERT_NOT_NULL(findLabel("Ottava 6"));
    tapLabel(LV_SYMBOL_RIGHT);
    TEST_ASSERT_NOT_NULL(findLabel("Ottava 6"));
    tapBack();
    TEST_ASSERT_NULL(hal.speaker);
    TEST_ASSERT_EQUAL(6, hal.stored["piano-octave"]);
    TEST_ASSERT_LESS_THAN(20, hal.stored["piano-volume"]);
}

void test_sd_card_browses_and_zooms_photos() {
    namespace fs = std::filesystem;
    const fs::path card = fs::temp_directory_path() / "pcdeck-test-photos";
    fs::remove_all(card);
    fs::copy("test/data/sd", card, fs::copy_options::recursive);
    int age = 0;
    for (const char* name : {"DCIM/IMG_0001.jpg", "DCIM/IMG_0002.JPG", "panorama.png"}) {
        fs::last_write_time(card / name,
                            fs::file_time_type::clock::now() - std::chrono::hours(++age));
    }
    const std::string cardPath = card.string();

    hal.sdCard = nullptr;
    tapLabel("SD card");
    TEST_ASSERT_NOT_NULL(findLabel("Nessuna scheda SD"));
    snapshot("sd-card-missing");
    drag(200, 60, 150);  // Senza foto i gesti non fanno nulla.
    release();
    hal.sdCard = cardPath.c_str();  // Inserita ad app aperta.
    run(3500);
    TEST_ASSERT_NOT_NULL(findLabel("1 / 3   IMG_0001.jpg"));
    TEST_ASSERT_TRUE(lv_obj_is_hidden(findLabel("Caricamento")));
    snapshot("sd-card");

    drag(200, 60, 150);
    snapshot("sd-card-drag");
    release();
    TEST_ASSERT_NOT_NULL(findLabel("2 / 3"));
    snapshot("sd-card-portrait-photo");
    drag(60, 200, 150);
    release();
    TEST_ASSERT_NOT_NULL(findLabel("1 / 3"));
    drag(60, 200, 150);  // Prima della prima c'è l'ultima, e viceversa.
    release();
    TEST_ASSERT_NOT_NULL(findLabel("3 / 3   panorama.png"));
    drag(200, 60, 150);
    release();
    TEST_ASSERT_NOT_NULL(findLabel("1 / 3"));

    // Due dita che si allontanano ingrandiscono, senza cambiare foto.
    const std::string whole = screenCopy();
    spread = 40;
    touch(155, 140);
    spread = 80;
    touch(135, 140);
    spread = 120;
    touch(115, 140);
    release();
    spread = 0;
    const std::string zoomed = screenCopy();
    TEST_ASSERT_TRUE(whole != zoomed);
    snapshot("sd-card-zoom");
    drag(200, 60, 150);  // Ingrandita, si sposta invece di cambiare.
    release();
    TEST_ASSERT_NOT_NULL(findLabel("1 / 3"));
    TEST_ASSERT_TRUE(zoomed != screenCopy());
    spread = 180;
    touch(30, 150);
    spread = 30;
    touch(105, 150);
    release();
    spread = 0;
    TEST_ASSERT_TRUE(whole == screenCopy());

    // Il doppio tocco ingrandisce e poi torna alla foto intera.
    lv_obj_t* caption = findLabel("1 / 3");
    for (const bool large : {true, false}) {
        for (int i = 0; i < 2; ++i) {
            touch(120, 150);
            pressed = false;
            run(100);
        }
        TEST_ASSERT_EQUAL(large, whole != screenCopy());
        TEST_ASSERT_FALSE(lv_obj_is_hidden(caption));
        run(600);
    }
    tap(120, 150);
    TEST_ASSERT_TRUE(lv_obj_is_hidden(caption));
    TEST_ASSERT_TRUE(lv_obj_is_hidden(lv_obj_get_parent(findLabel(LV_SYMBOL_TRASH))));
    run(600);
    tap(120, 150);

    // Si elimina solo dopo la conferma.
    const auto confirm = [] {
        tapLabel(LV_SYMBOL_TRASH);
        lv_obj_t* cancel = lv_obj_get_parent(findLabel("Annulla"));
        lv_area_t area;
        lv_obj_get_coords(findLabel("Elimina", lv_obj_get_parent(cancel)), &area);
        tap((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2);
        run(100);
    };
    tapLabel(LV_SYMBOL_TRASH);
    TEST_ASSERT_NOT_NULL(findLabel("Eliminare questa foto?\n\nIMG_0001.jpg"));
    snapshot("sd-card-delete");
    tapLabel("Annulla");
    tapLabel(LV_SYMBOL_TRASH);
    tapBack();  // Chiude solo la domanda.
    TEST_ASSERT_NOT_NULL(findLabel("1 / 3"));
    TEST_ASSERT_TRUE(fs::exists(card / "DCIM/IMG_0001.jpg"));
    confirm();
    TEST_ASSERT_FALSE(fs::exists(card / "DCIM/IMG_0001.jpg"));
    TEST_ASSERT_NOT_NULL(findLabel("1 / 2   IMG_0002.JPG"));
    drag(200, 60, 150);
    release();
    confirm();  // Era l'ultima: si torna alla prima.
    TEST_ASSERT_FALSE(fs::exists(card / "panorama.png"));
    TEST_ASSERT_NOT_NULL(findLabel("1 / 1   IMG_0002.JPG"));
    fs::remove(card / "DCIM/IMG_0002.JPG");
    confirm();
    TEST_ASSERT_NOT_NULL(findLabel("Foto non eliminata"));
    std::ofstream(card / "ultima.jpg") << "x";
    tapBack();
    tapLabel("SD card");
    confirm();
    TEST_ASSERT_NOT_NULL(findLabel("Nessuna foto"));
    fs::remove_all(card);

    // Tolta la scheda, la foto successiva non si apre e si torna ad aspettarla.
    hal.sdCard = "test/data/missing";
    tapBack();
    tapLabel("SD card");
    TEST_ASSERT_NOT_NULL(findLabel("Nessuna scheda SD"));
    hal.sdCard = "lib/hal";
    run(3500);
    TEST_ASSERT_NOT_NULL(findLabel("Nessuna foto"));
    hal.sdCard = nullptr;
}

/// Passa il tempo senza che nessuno tocchi lo schermo.
void leaveAlone(uint32_t minutes) {
    now += minutes * 60 * 1000;
    run(200);
}

void test_screen_savers_fill_the_screen_until_touched() {
    tapLabel("LED");
    for (size_t i = 0; i < kScreenSaverCount; ++i) {
        const int headerPixel = 5 * screenWidth() + 120;
        const uint16_t header = frame[headerPixel];
        Rest rest;
        rest.waitMinutes = 5;
        rest.saver = static_cast<uint8_t>(i);
        settings.saveRest(rest);
        leaveAlone(5);
        run(3000);
        snapshot(("screen-saver-" + std::to_string(i)).c_str());
        lv_obj_t* canvas = canvasOnTop();
        TEST_ASSERT_NOT_NULL_MESSAGE(canvas, kScreenSavers[i].name);
        TEST_ASSERT_EQUAL(screenWidth(), lv_obj_get_width(canvas));
        TEST_ASSERT_EQUAL(screenHeight(), lv_obj_get_height(canvas));

        // Il tocco sopra al tasto Indietro chiude lo screen saver, non l'app.
        tapBack();
        TEST_ASSERT_NULL(canvasOnTop());
        TEST_ASSERT_NOT_NULL(apps.current());
        TEST_ASSERT_EQUAL_HEX16(header, frame[headerPixel]);
    }
}

/// In Impostazioni > Riposo si può scegliere ogni screen saver.
void test_every_screen_saver_can_be_chosen() {
    tapLabel("Impostazioni");
    tapLabel("Riposo");
    for (size_t i = 0; i < kScreenSaverCount; ++i) {
        tapLabel(kScreenSavers[i].name);
        TEST_ASSERT_EQUAL(i, settings.rest().saver);
        tapLabel("Prova");
        TEST_ASSERT_NOT_NULL(canvasOnTop());
        TEST_ASSERT_TRUE(apps.keepsAwake());
        tap(screenWidth() / 2, screenHeight() / 2);  // Chiude senza cambiare le scelte.
        TEST_ASSERT_NULL(canvasOnTop());
        TEST_ASSERT_FALSE(apps.keepsAwake());
        TEST_ASSERT_EQUAL(i, settings.rest().saver);
        TEST_ASSERT_NOT_NULL(findLabel("Prova"));
    }
}

/// Il riposo si sceglie nelle impostazioni, parte in ogni app e restituisce la stessa schermata.
void test_rest_starts_and_wakes_without_pressing_anything() {
    settings.previewBrightness(70);
    settings.saveBrightness();
    tapLabel("Impostazioni");
    tapLabel("Riposo");
    tapLabel("10");  // Il primo è l'attesa.
    tapLabel("Orologio");
    bool title = false;
    lv_obj_t* five = findAfter("5", "spento", title);
    TEST_ASSERT_NOT_NULL(five);
    lv_area_t area;
    lv_obj_get_coords(five, &area);
    tap((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2);
    TEST_ASSERT_EQUAL(10, settings.rest().waitMinutes);
    TEST_ASSERT_EQUAL(3, settings.rest().saver);
    TEST_ASSERT_EQUAL(5, settings.rest().offMinutes);
    snapshot("rest");
    Settings reloaded(hal);
    reloaded.begin();
    TEST_ASSERT_EQUAL(settings.rest().pack(), reloaded.rest().pack());
    tapBack();
    tapBack();

    for (const char* name : {"", "Impostazioni", "SD card", "LED", "Piano", "PC Deck"}) {
        if (*name) tapLabel(name);
        const AppDescriptor* app = apps.current();
        const lv_obj_t* screen = lv_screen_active();
        leaveAlone(9);
        TEST_ASSERT_NULL_MESSAGE(canvasOnTop(), name);
        leaveAlone(1);
        TEST_ASSERT_NOT_NULL_MESSAGE(canvasOnTop(), name);
        TEST_ASSERT_EQUAL(70, hal.brightness);
        leaveAlone(5);
        TEST_ASSERT_EQUAL(0, hal.brightness);
        // Sotto c'è il tasto Indietro, o la prima applicazione: il tocco sveglia soltanto.
        if (*name) tapBack(); else tap(60, 90);
        TEST_ASSERT_EQUAL(70, hal.brightness);
        TEST_ASSERT_NULL(canvasOnTop());
        TEST_ASSERT_EQUAL_PTR(app, apps.current());
        TEST_ASSERT_EQUAL_PTR(screen, lv_screen_active());
        leaveAlone(9);
        TEST_ASSERT_NULL(canvasOnTop());
        if (*name) tapBack();
    }
}

void test_rest_waits_for_what_is_in_use() {
    Rest rest;
    rest.waitMinutes = 5;
    settings.saveRest(rest);
    for (const char* name : {"Fotocamera", "Fonometro"}) {
        tapLabel(name);
        leaveAlone(30);
        TEST_ASSERT_NULL_MESSAGE(canvasOnTop(), name);
        tapBack();
    }
    tapLabel("Giochi");
    tapLabel("Blackjack");
    leaveAlone(30);
    TEST_ASSERT_NULL(canvasOnTop());
    tapBack();
    leaveAlone(5);
    TEST_ASSERT_NOT_NULL(canvasOnTop());  // L'elenco dei giochi non è una partita.
    tapBack();
    tapBack();

    tapLabel("Impostazioni");
    TEST_ASSERT_FALSE(apps.keepsAwake());
    tapLabel("Calibra il tocco");
    TEST_ASSERT_TRUE(apps.keepsAwake());
    apps.close();
    run(200);

    tapLabel("PC Deck");
    pcSends();
    now += 30 * 60 * 1000;
    channel.receive("{\"t\":\"state\",\"cpu\":1}\n");
    run(200);
    TEST_ASSERT_NULL(canvasOnTop());  // La scheda Monitor resta visibile.
    rest.overMonitor = true;
    settings.saveRest(rest);
    run(200);
    TEST_ASSERT_NOT_NULL(canvasOnTop());
    tapBack();
    settings.saveRest({});
    leaveAlone(60);
    TEST_ASSERT_NULL(canvasOnTop());
}

void test_time_appears_once_the_pc_sends_it() {
    lv_obj_t* header = lv_obj_get_child(lv_screen_active(), 0);
    channel.receive("{\"t\":\"time\",\"v\":1798914570}\n");  // 2 gennaio 2027, 18:29:30.
    run(100);
    TEST_ASSERT_NOT_NULL(findLabel("18:29", header));
    run(31000);
    TEST_ASSERT_NOT_NULL(findLabel("18:30", header));
    snapshot("home-time");
    tapLabel("LED");
    tapBack();
    TEST_ASSERT_NOT_NULL(findLabel("18:30"));
    channel.receive("{\"t\":\"time\",\"v\":1798918170}\n");  // Cambio dell'ora legale.
    run(100);
    TEST_ASSERT_NOT_NULL(findLabel("19:29"));
}

/// La fascia compare sopra ogni schermata e il LED lampeggia, poi tutto torna com'era.
void test_claude_alert_blinks_until_touched() {
    settings.previewLed({true, 240, 100, 100});
    settings.saveLed();
    const Rgb chosen = hal.led;
    const auto isChosen = [&] {
        return hal.led.red == chosen.red && hal.led.green == chosen.green &&
               hal.led.blue == chosen.blue;
    };
    struct Case {
        const char* message;
        const char* title;
        bool waiting;
    };
    for (const Case& c : {Case{"permission", "Claude chiede permesso", true},
                          Case{"question", "Claude aspetta te", true},
                          Case{"done", "Claude ha finito", false}}) {
        tapLabel("LED");
        channel.receive(std::string("{\"t\":\"alert\",\"v\":\"") + c.message +
                        "\",\"folder\":\"Firmware ESP32\"}\n");
        run(100);
        snapshot(("alert-" + std::string(c.message)).c_str());
        TEST_ASSERT_NOT_NULL(findLabel(c.title, lv_layer_top()));
        TEST_ASSERT_NOT_NULL(findLabel("Firmware ESP32", lv_layer_top()));
        TEST_ASSERT_EQUAL(0, hal.led.blue);
        TEST_ASSERT_GREATER_THAN(0, hal.led.green);
        TEST_ASSERT_TRUE(c.waiting == (hal.led.red > hal.led.green));
        run(Alerts::kBlinkMs);
        TEST_ASSERT_EQUAL(0, hal.led.green);
        tapBack();  // Il tasto Indietro è sotto la fascia.
        TEST_ASSERT_NULL(findLabel(c.title, lv_layer_top()));
        TEST_ASSERT_NOT_NULL(apps.current());
        TEST_ASSERT_TRUE(isChosen());
        tapBack();
    }

    // Interrompe il riposo, e da solo dura al massimo dieci minuti.
    Rest rest;
    rest.waitMinutes = 5;
    rest.offMinutes = 5;
    settings.saveRest(rest);
    leaveAlone(5);
    leaveAlone(5);
    TEST_ASSERT_EQUAL(0, hal.brightness);
    channel.receive("{\"t\":\"alert\",\"v\":\"done\",\"folder\":\"\"}\n");
    run(100);
    TEST_ASSERT_GREATER_THAN(0, hal.brightness);
    TEST_ASSERT_NULL(canvasOnTop());
    run(Alerts::kDoneMs);
    TEST_ASSERT_NULL(findLabel("Claude", lv_layer_top()));
    TEST_ASSERT_TRUE(isChosen());
    settings.saveRest({});
    settings.previewLed({});
    settings.saveLed();
    run(100);
}

void test_app_can_close_while_a_screen_saver_runs() {
    Rest rest;
    rest.waitMinutes = 5;
    settings.saveRest(rest);
    tapLabel("LED");
    leaveAlone(5);
    TEST_ASSERT_NOT_NULL(canvasOnTop());
    apps.close();
    run(200);
    TEST_ASSERT_NULL(apps.current());
}

void test_tetris_plays_and_remembers_the_best_score() {
    hal.stored.erase("tetris-best");
    hal.blocks.clear();
    tapLabel("Giochi");
    snapshot("games");
    tapLabel("Tetris");
    for (const char* button : {LV_SYMBOL_LEFT "", LV_SYMBOL_REFRESH "", LV_SYMBOL_RIGHT ""}) {
        // Il primo simbolo LEFT è il tasto Indietro: si cerca solo nel contenuto.
        lv_obj_t* content = lv_obj_get_child(lv_screen_active(), 1);
        lv_area_t area;
        lv_obj_get_coords(findLabel(button, content), &area);
        tap((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2);
    }
    for (int i = 0; i < 4; ++i) tapLabel(LV_SYMBOL_DOWNLOAD);
    run(1000);
    snapshot("tetris");
    TEST_ASSERT_NULL(findLabel("Record 0"));

    tapLabel(LV_SYMBOL_PAUSE);
    TEST_ASSERT_FALSE(lv_obj_is_hidden(findLabel("Pausa")));
    tapLabel("Pausa");
    TEST_ASSERT_TRUE(lv_obj_is_hidden(findLabel("Pausa")));

    // Uscendo e rientrando la partita è la stessa, e aspetta in pausa.
    const auto stats = [] { return std::string(lv_label_get_text(findLabel("Record "))); };
    const auto score = [] {  // Il punteggio è la scritta appena prima del riepilogo.
        lv_obj_t* label = findLabel("Record ");
        return std::string(lv_label_get_text(
            lv_obj_get_child(lv_obj_get_parent(label), lv_obj_get_index(label) - 1)));
    };
    const std::string before = score() + stats();
    tapBack();
    tapLabel("Tetris");
    snapshot("tetris-resumed");
    TEST_ASSERT_FALSE(lv_obj_is_hidden(findLabel("Pausa")));
    run(5000);
    TEST_ASSERT_EQUAL_STRING(before.c_str(), (score() + stats()).c_str());
    tapLabel("Ricomincia");
    TEST_ASSERT_TRUE(lv_obj_is_hidden(findLabel("Pausa")));
    TEST_ASSERT_EQUAL_STRING("0", score().c_str());

    for (int i = 0; i < 60 && !findLabel("Fine partita"); ++i) tapLabel(LV_SYMBOL_DOWNLOAD);
    snapshot("tetris-over");
    TEST_ASSERT_FALSE(lv_obj_is_hidden(findLabel("Fine partita")));
    TEST_ASSERT_GREATER_THAN(0, hal.stored["tetris-best"]);
    // Una partita finita non si riprende.
    tapBack();
    tapLabel("Tetris");
    TEST_ASSERT_TRUE(lv_obj_is_hidden(findLabel("Pausa")));
    for (int i = 0; i < 60 && !findLabel("Fine partita"); ++i) tapLabel(LV_SYMBOL_DOWNLOAD);
    tapLabel("Fine partita");
    TEST_ASSERT_NULL(findLabel("Fine partita"));

    // Indietro torna prima all'elenco, poi alla schermata principale.
    tapBack();
    TEST_ASSERT_EQUAL_STRING("games", apps.current()->id);
    TEST_ASSERT_NOT_NULL(findLabel("Tetris"));
    tapBack();
    TEST_ASSERT_NULL(apps.current());
}

/// Tocca una casella di Prato fiorito.
void touchField(int x, int y, uint32_t ms) {
    const bool landscape = screenWidth() > screenHeight();
    const int cell = landscape ? 25 : 30;
    touch((landscape ? 118 : 0) + x * cell + cell / 2, (landscape ? 40 : 80) + y * cell + cell / 2);
    run(ms);
    release();
}

void test_minesweeper_reveals_and_flags() {
    hal.blocks.clear();
    tapLabel("Giochi");
    tapLabel("Prato fiorito");
    TEST_ASSERT_NOT_NULL(findLabel("Fiori: 10"));
    touchField(7, 0, 600);  // Un tocco lungo segna senza scoprire.
    TEST_ASSERT_NOT_NULL(findLabel("Fiori: 9"));
    touchField(3, 4, 0);
    run(2000);
    TEST_ASSERT_NULL(findLabel("0 s"));
    snapshot("minesweeper");

    const std::string status = lv_label_get_text(findLabel("Fiori:"));
    const std::string field = screenCopy();
    tapBack();
    run(3000);
    tapLabel("Prato fiorito");
    TEST_ASSERT_NOT_NULL(findLabel(status.c_str()));
    TEST_ASSERT_TRUE(screenCopy() == field);

    for (int i = 0; i < 64 && findLabel("Fiori:"); ++i) touchField(i % 8, i / 8, 0);
    snapshot("minesweeper-over");
    TEST_ASSERT_NULL(findLabel("Fiori:"));
    tapLabel(LV_SYMBOL_REFRESH);
    TEST_ASSERT_NOT_NULL(findLabel("Fiori: 10"));
    tapLabel("Bandierina");
    touchField(0, 0, 0);
    TEST_ASSERT_NOT_NULL(findLabel("Fiori: 9"));
    tapBack();
    tapBack();
}

void test_blackjack_plays_and_remembers_the_chips() {
    hal.stored["bj-chips"] = 250;
    hal.blocks.clear();
    tapLabel("Giochi");
    tapLabel("Blackjack");
    TEST_ASSERT_NOT_NULL(findLabel("Gettoni: 250   Puntata: 10"));
    tapLabel("+ 10");
    TEST_ASSERT_NOT_NULL(findLabel("Puntata: 20"));
    const auto shown = [](const char* text) {
        lv_obj_t* label = findLabel(text);
        return label && isShown(label) &&
               !lv_obj_has_state(lv_obj_get_parent(label), LV_STATE_DISABLED);
    };
    snapshot("blackjack-bet");
    bool saved = false;  // Dopo più mani i gettoni possono tornare quelli iniziali.
    bool divided = false;
    // Si gioca finché capita una coppia da dividere.
    for (int hand = 0; hand < 150 && !(divided && hand >= 8); ++hand) {
        tapLabel("Gioca");
        TEST_ASSERT_FALSE(shown("Carta"));
        run(1300);
        if (hand == 0) snapshot("blackjack-dealing");
        run(1500);
        const bool split = shown("Dividi");
        if (split) {
            if (!divided) snapshot("blackjack-pair");
            tapLabel("Dividi");
            run(1000);
            if (!divided) snapshot("blackjack-split");
        } else if (shown("Carta")) {
            const std::string table = screenCopy();
            tapBack();
            tapLabel("Blackjack");
            run(1000);
            TEST_ASSERT_TRUE(screenCopy() == table);  // La mano riprende da dove era.
            tapLabel("Carta");
            run(1000);
            if (hand < 4) snapshot("blackjack");
        }
        while (!findLabel("Nuova mano") || !shown("Nuova mano")) {
            if (shown("Stai")) tapLabel("Stai");
            run(100);
        }
        TEST_ASSERT_NOT_NULL(findLabel("Banco: "));
        saved = saved || hal.stored["bj-chips"] != 250;
        const std::string chips = "Gettoni: " + std::to_string(hal.stored["bj-chips"]) + " ";
        TEST_ASSERT_NOT_NULL(findLabel(chips.c_str()));
        snapshot(split ? "blackjack-split-over" : "blackjack-over");
        divided = divided || split;
        tapLabel("Nuova mano");
        TEST_ASSERT_NULL(findLabel("Banco: "));
        if (findLabel("Ricomincia")) tapLabel("Ricomincia");
        TEST_ASSERT_NOT_NULL(findLabel("Fai la tua puntata"));
    }
    TEST_ASSERT_TRUE(divided);
    tapBack();
    TEST_ASSERT_NOT_NULL(findLabel("Blackjack"));
    TEST_ASSERT_TRUE(saved);
    tapBack();
}

/// Le prove che dipendono dall'aspetto dell'interfaccia.
void runStyled() {
    RUN_TEST(test_home_lists_every_app);
    RUN_TEST(test_every_app_opens_and_closes);
    RUN_TEST(test_brightness_slider_applies_and_saves_on_exit);
    RUN_TEST(test_pc_deck_waits_for_the_pc);
    RUN_TEST(test_pc_deck_shows_state_and_sends_controls);
    RUN_TEST(test_pc_deck_shows_the_track);
    RUN_TEST(test_pc_deck_trackpad);
    RUN_TEST(test_pc_deck_launches_apps_and_shows_errors);
    RUN_TEST(test_pc_deck_shows_claude_limits);
    RUN_TEST(test_main_pages_fit_without_scrolling);
    RUN_TEST(test_calibration_fixes_a_shifted_touch);
    RUN_TEST(test_display_test_shows_touch_position);
    RUN_TEST(test_system_info_opens_from_settings);
    RUN_TEST(test_led_color_and_intensity);
    RUN_TEST(test_rest_starts_and_wakes_without_pressing_anything);
    RUN_TEST(test_time_appears_once_the_pc_sends_it);
    RUN_TEST(test_claude_alert_blinks_until_touched);
    RUN_TEST(test_camera_shoots_and_saves);
    RUN_TEST(test_sound_meter_shows_level_and_history);
    RUN_TEST(test_piano_plays_the_touched_keys);
    RUN_TEST(test_sd_card_browses_and_zooms_photos);
    RUN_TEST(test_tetris_plays_and_remembers_the_best_score);
    RUN_TEST(test_minesweeper_reveals_and_flags);
    RUN_TEST(test_blackjack_plays_and_remembers_the_chips);
}

void chooseInSettings(const char* rotation) {
    tapLabel("Impostazioni");
    chooseRotation(rotation);
    tapBack();
}

void runAll() {
    runStyled();
    RUN_TEST(test_every_orientation_can_be_chosen_directly);
    RUN_TEST(test_style_is_chosen_from_settings);
    RUN_TEST(test_screen_savers_fill_the_screen_until_touched);
    RUN_TEST(test_every_screen_saver_can_be_chosen);
    RUN_TEST(test_app_can_close_while_a_screen_saver_runs);
    RUN_TEST(test_rest_waits_for_what_is_in_use);
}

int main() {
    begin();
    UNITY_BEGIN();
    runAll();
    // Di nuovo tutto, in orizzontale.
    chooseInSettings("Orizzontale");
    runAll();
    for (size_t i = 1; i < ui::kStyleCount; ++i) {
        ui::setStyle(static_cast<ui::Style>(i));
        run(100);
        std::printf("Stile %s\n", ui::skin().name);
        runStyled();
        chooseInSettings("Verticale");
        runStyled();
        RUN_TEST(test_style_is_chosen_from_settings);
        chooseInSettings("Orizzontale");
    }
    return UNITY_END();
}
