#include "Shell.h"

#include <utility>

#include "Draw.h"
#include "Skin.h"

namespace {
lv_obj_t* createScreen() {
    lv_obj_t* screen = lv_obj_create(nullptr);
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(screen, 0, 0);
    lv_obj_set_scrollable(screen, false);
    return screen;
}

/// Spazio sotto la barra con il titolo.
lv_obj_t* createContent(lv_obj_t* screen) {
    lv_obj_t* content = ui::createPlain(screen, lv_pct(100), 0);
    lv_obj_set_flex_grow(content, 1);
    return content;
}
}  // namespace

void Shell::begin(const AppDescriptor* apps, size_t count, LaunchHandler onLaunch,
                  BackHandler onBack, RestartHandler onRestart) {
    apps_ = apps;
    count_ = count;
    onLaunch_ = std::move(onLaunch);
    onBack_ = std::move(onBack);
    onRestart_ = std::move(onRestart);

    ui::skin().activate();
    ui::onStyleChanged([this] {
        ui::skin().activate();
        restart();
    });
    lv_display_add_event_cb(lv_display_get_default(), onResolutionChanged,
                            LV_EVENT_RESOLUTION_CHANGED, this);
    buildHome();
    lv_screen_load(home_);
}

void Shell::buildHome() {
    ui::skin().enter(nullptr);
    home_ = createScreen();
    ui::skin().createHeader(home_, "Applicazioni", false);
    time_ = ui::skin().createHeaderNote(home_, ui::skin().fonts.title, 70);
    lv_label_set_text(time_, timeText_.c_str());
    lv_obj_t* content = createContent(home_);
    lv_obj_set_scroll_dir(content, LV_DIR_VER);
    ui::skin().fillHome(content, apps_, count_, [this](lv_obj_t* parent, size_t index) {
        lv_obj_t* tile = lv_button_create(parent);
        lv_obj_set_user_data(tile, reinterpret_cast<void*>(index));
        lv_obj_add_event_cb(tile, onTileClicked, LV_EVENT_CLICKED, this);
        return tile;
    });
}

void Shell::showTime(const char* time) {
    timeText_ = time;
    if (home_) lv_label_set_text(time_, time);
}

lv_obj_t* Shell::openAppView(const AppDescriptor& app) {
    ui::skin().enter(app.id);
    appScreen_ = createScreen();
    lv_obj_t* back = ui::skin().createHeader(appScreen_, app.name, true);
    lv_obj_add_event_cb(back, onBackClicked, LV_EVENT_CLICKED, this);
    lv_obj_t* content = createContent(appScreen_);
    lv_obj_set_style_pad_all(content, ui::skin().metrics.padding, 0);

    lv_screen_load(appScreen_);
    // La schermata principale si ricrea alla chiusura: nel frattempo la memoria serve all'app.
    if (home_) lv_obj_delete_async(home_);
    home_ = nullptr;
    return content;
}

void Shell::closeAppView() {
    buildHome();
    lv_screen_load(home_);
    lv_obj_delete(appScreen_);
    appScreen_ = nullptr;
}

void Shell::restart() {
    if (!appScreen_) {
        lv_obj_t* old = home_;
        buildHome();
        lv_screen_load(home_);
        lv_obj_delete(old);
    }
    onRestart_();
}

void Shell::onTileClicked(lv_event_t* event) {
    auto* self = static_cast<Shell*>(lv_event_get_user_data(event));
    lv_obj_t* tile = lv_event_get_current_target_obj(event);
    self->onLaunch_(reinterpret_cast<size_t>(lv_obj_get_user_data(tile)));
}

void Shell::onBackClicked(lv_event_t* event) {
    static_cast<Shell*>(lv_event_get_user_data(event))->onBack_();
}

void Shell::onResolutionChanged(lv_event_t* event) {
    static_cast<Shell*>(lv_event_get_user_data(event))->restart();
}
