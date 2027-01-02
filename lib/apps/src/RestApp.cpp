#include "RestApp.h"

#include <iterator>

#include "ChoiceList.h"
#include "Draw.h"
#include "Skin.h"
#include "UiLayout.h"

namespace {
constexpr uint8_t kMinutes[] = {0, 5, 10, 30};
constexpr const char* kNames[] = {"Mai", "5", "10", "30"};
}  // namespace

void RestApp::onStart(lv_obj_t* parent) {
    ui::Skin& skin = ui::skin();
    const bool landscape = ui::isLandscape();
    const int32_t gap = LV_MIN(skin.metrics.gap, landscape ? 3 : 6);
    lv_obj_set_style_pad_hor(parent, skin.metrics.padding, 0);
    lv_obj_set_style_pad_ver(parent, LV_MIN(skin.metrics.padding, landscape ? 3 : 6), 0);
    lv_obj_set_style_pad_gap(parent, gap, 0);
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);

    const auto addGroup = [&](const char* title, size_t count, int columns) {
        lv_obj_t* grid = skin.createSection(parent, title, false);
        const int rows = (static_cast<int>(count) + columns - 1) / columns;
        lv_obj_set_flex_grow(lv_obj_get_parent(grid), static_cast<uint8_t>(2 * rows));
        ui::setGrid(grid, columns, rows, LV_MIN(gap, 4));
        return grid;
    };

    const int saverColumns = landscape ? static_cast<int>(kScreenSaverCount) : 2;
    lv_obj_t* wait = addGroup("Dopo quanti minuti", kTimes, kTimes);
    lv_obj_t* saver = addGroup("Screen saver", kScreenSaverCount, saverColumns);
    lv_obj_t* off = addGroup("E schermo spento dopo altri", kTimes, kTimes);
    // Il primo pulsante riguarda la scheda Monitor di PC Deck.
    lv_obj_t* last = ui::createFlow(parent, LV_FLEX_FLOW_ROW, lv_pct(100), 0, LV_MIN(gap, 4));
    lv_obj_set_flex_grow(last, 2);
    for (size_t i = 0; i < kTimes; ++i) {
        wait_[i] = addButton(wait, kNames[i], i, kTimes, onWaitClicked);
        off_[i] = addButton(off, kNames[i], i, kTimes, onOffClicked);
    }
    for (size_t i = 0; i < LV_MIN(kScreenSaverCount, kMaxSavers); ++i) {
        saver_[i] = addButton(saver, kScreenSavers[i].name, i, saverColumns, onSaverClicked);
    }
    if (landscape) {
        // In una riga sola i nomi non entrano in colonne uguali: ognuno ha lo spazio che gli serve.
        const lv_font_t* font =
            lv_obj_get_style_text_font(lv_obj_get_child(saver_[0], 0), LV_PART_MAIN);
        const size_t count = LV_MIN(kScreenSaverCount, kMaxSavers);
        int32_t total = 0;
        for (size_t i = 0; i < count; ++i) {
            columns_[i] = ui::textWidth(kScreenSavers[i].name, font) + 5;
            total += columns_[i] + gap;
        }
        lv_obj_update_layout(parent);
        const bool tight = total > lv_obj_get_content_width(saver);
        for (size_t i = 0; i < count; ++i) {
            lv_obj_set_style_pad_hor(saver_[i], 0, 0);
            if (tight) {  // Con i caratteri più larghi si avvicinano le lettere.
                lv_obj_set_style_text_letter_space(lv_obj_get_child(saver_[i], 0), -1, 0);
                columns_[i] -= static_cast<int32_t>(lv_strlen(kScreenSavers[i].name));
            }
            columns_[i] = LV_GRID_FR(columns_[i]);
        }
        columns_[count] = LV_GRID_TEMPLATE_LAST;
        lv_obj_set_style_grid_column_dsc_array(saver, columns_, 0);
    }
    monitor_ = addButton(last, "", 0, 1, onMonitorClicked);
    try_ = skin.createButton(last, "Prova");
    lv_obj_add_event_cb(try_, onTryClicked, LV_EVENT_CLICKED, this);
    for (lv_obj_t* button : {monitor_, try_}) {
        lv_obj_set_size(button, 0, lv_pct(100));
        lv_obj_set_flex_grow(button, button == try_ ? 2 : 5);
    }
    show();
}

lv_obj_t* RestApp::addButton(lv_obj_t* grid, const char* text, size_t index, int columns,
                             lv_event_cb_t onClicked) {
    lv_obj_t* button = ui::skin().createButton(grid, text);
    ui::skin().makeSecondary(button);
    ui::placeInGrid(button, index, columns);
    lv_obj_set_user_data(button, reinterpret_cast<void*>(index));
    lv_obj_add_event_cb(button, onClicked, LV_EVENT_CLICKED, this);
    return button;
}

void RestApp::show() {
    const Rest& rest = settings_.rest();
    for (size_t i = 0; i < kTimes; ++i) {
        lv_obj_set_state(wait_[i], LV_STATE_CHECKED, kMinutes[i] == rest.waitMinutes);
        lv_obj_set_state(off_[i], LV_STATE_CHECKED, kMinutes[i] == rest.offMinutes);
        lv_obj_set_disabled(off_[i], rest.waitMinutes == 0);
    }
    for (size_t i = 0; i < kMaxSavers; ++i) {
        if (saver_[i]) lv_obj_set_state(saver_[i], LV_STATE_CHECKED, i == rest.saver);
    }
    lv_obj_set_state(monitor_, LV_STATE_CHECKED, rest.overMonitor);
    lv_label_set_text_fmt(lv_obj_get_child(monitor_, 0), "Con Monitor aperto:\n%s",
                          rest.overMonitor ? "riposa" : "resta acceso");
}

// --- Eventi ------------------------------------------------------------------------------

void RestApp::onWaitClicked(lv_event_t* event) {
    auto* self = static_cast<RestApp*>(lv_event_get_user_data(event));
    Rest rest = self->settings_.rest();
    rest.waitMinutes = kMinutes[ui::choiceIndex(event)];
    self->settings_.saveRest(rest);
    self->show();
}

void RestApp::onSaverClicked(lv_event_t* event) {
    auto* self = static_cast<RestApp*>(lv_event_get_user_data(event));
    Rest rest = self->settings_.rest();
    rest.saver = static_cast<uint8_t>(ui::choiceIndex(event));
    self->settings_.saveRest(rest);
    self->show();
}

void RestApp::onOffClicked(lv_event_t* event) {
    auto* self = static_cast<RestApp*>(lv_event_get_user_data(event));
    Rest rest = self->settings_.rest();
    rest.offMinutes = kMinutes[ui::choiceIndex(event)];
    self->settings_.saveRest(rest);
    self->show();
}

void RestApp::onMonitorClicked(lv_event_t* event) {
    auto* self = static_cast<RestApp*>(lv_event_get_user_data(event));
    Rest rest = self->settings_.rest();
    rest.overMonitor = !rest.overMonitor;
    self->settings_.saveRest(rest);
    self->show();
}

void RestApp::onTryClicked(lv_event_t* event) {
    auto* self = static_cast<RestApp*>(lv_event_get_user_data(event));
    if (self->player_.play(self->settings_.rest().saver, self->clock_)) return;
    lv_label_set_text(lv_obj_get_child(self->try_, 0), "Memoria piena");
}
