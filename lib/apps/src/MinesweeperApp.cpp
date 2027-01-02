#include "MinesweeperApp.h"

#include <algorithm>
#include <cstring>

#include "Draw.h"
#include "GameLook.h"
#include "Skin.h"
#include "UiLayout.h"

namespace {
constexpr char kBestKey[] = "flowers-best";
void drawFlower(lv_layer_t* layer, int cx, int cy, int size) {
    constexpr int kPetals[][2] = {{0, -10}, {10, -3}, {6, 8}, {-6, 8}, {-10, -3}};
    const int petal = size * 11 / 100;
    for (const auto& at : kPetals) {
        const int x = cx + at[0] * size / 50;
        const int y = cy + at[1] * size / 50;
        ui::drawBox(layer, {x - petal, y - petal, x + petal, y + petal},
                    lv_color_hex(gameLook().petals), LV_RADIUS_CIRCLE);
    }
    const int heart = size / 10;
    ui::drawBox(layer, {cx - heart, cy - heart, cx + heart, cy + heart},
                lv_color_hex(gameLook().heart), LV_RADIUS_CIRCLE);
}

void drawFlag(lv_layer_t* layer, int cx, int cy, int size) {
    const int half = size * 28 / 100;
    ui::drawBox(layer, {cx - half / 2, cy - half, cx - half / 2 + 1, cy + half},
            lv_color_hex(gameLook().pole));
    lv_draw_triangle_dsc_t dsc;
    lv_draw_triangle_dsc_init(&dsc);
    dsc.color = lv_color_hex(gameLook().flag);
    dsc.p[0] = {static_cast<lv_value_precise_t>(cx - half / 2 + 2),
                static_cast<lv_value_precise_t>(cy - half)};
    dsc.p[1] = {static_cast<lv_value_precise_t>(cx + half),
                static_cast<lv_value_precise_t>(cy - half / 2)};
    dsc.p[2] = {static_cast<lv_value_precise_t>(cx - half / 2 + 2),
                static_cast<lv_value_precise_t>(cy)};
    lv_draw_triangle(layer, &dsc);
}
}  // namespace

MinesweeperApp::MinesweeperApp(AppContext& context)
    : hal_(context.hal),
      saved_(hal_, "mines-game", 1),
      game_(lv_tick_get()),
      bestSeconds_(hal_.loadInt(kBestKey, 0)) {
    Progress progress{game_, 0};
    if (saved_.load(progress) && !progress.game.finished()) {
        game_ = progress.game;
        playedMs_ = progress.playedMs;
    }
}

void MinesweeperApp::onStart(lv_obj_t* parent) {
    lv_obj_set_style_pad_all(parent, 0, 0);
    lv_obj_set_scrollable(parent, false);
    const bool landscape = ui::isLandscape();
    cell_ = landscape ? 25 : 30;

    status_ = lv_label_create(parent);
    lv_obj_set_pos(status_, 8, 2);

    const auto addButton = [&](const char* text, lv_event_cb_t callback, int x, int y, int width) {
        lv_obj_t* button = lv_button_create(parent);
        lv_obj_set_pos(button, x, y);
        lv_obj_set_size(button, width, landscape ? 44 : 34);
        lv_obj_set_style_pad_hor(button, 0, 0);
        ui::skin().makeSecondary(button);
        lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, this);
        lv_obj_t* label = lv_label_create(button);
        lv_label_set_text(label, text);
        if (std::strcmp(text, LV_SYMBOL_REFRESH) == 0) {
            lv_obj_set_style_text_font(label, ui::skin().fonts.smallIcon, 0);
        }
        lv_obj_center(label);
        return button;
    };
    lv_obj_t* flag = landscape ? addButton("Bandierina", onFlagClicked, 6, 104, 104)
                               : addButton("Bandierina", onFlagClicked, 104, 2, 88);
    lv_obj_set_checkable(flag, true);
    if (flagging_) lv_obj_add_state(flag, LV_STATE_CHECKED);
    landscape ? addButton(LV_SYMBOL_REFRESH " Nuova", onNewClicked, 6, 152, 104)
              : addButton(LV_SYMBOL_REFRESH, onNewClicked, 196, 2, 40);

    field_ = lv_obj_create(parent);
    lv_obj_remove_style_all(field_);
    lv_obj_set_pos(field_, landscape ? 118 : 0, landscape ? 0 : 40);
    lv_obj_set_size(field_, Minesweeper::kColumns * cell_, Minesweeper::kRows * cell_);
    lv_obj_set_scrollable(field_, false);
    lv_obj_add_event_cb(field_, onDraw, LV_EVENT_DRAW_MAIN, this);
    lv_obj_add_event_cb(field_, onFieldTouched, LV_EVENT_SHORT_CLICKED, this);
    lv_obj_add_event_cb(field_, onFieldTouched, LV_EVENT_LONG_PRESSED, this);
    showStatus();
}

void MinesweeperApp::onTick(uint32_t nowMs) {
    const uint32_t elapsed = std::min<uint32_t>(nowMs - lastTickMs_, 200);
    lastTickMs_ = nowMs;
    if (game_.state() != Minesweeper::State::Playing) return;
    playedMs_ += elapsed;
    if (playedMs_ / 1000 != shownSeconds_) showStatus();
}

void MinesweeperApp::showStatus() {
    shownSeconds_ = playedMs_ / 1000;
    const auto seconds = static_cast<unsigned>(shownSeconds_);
    const char* separator = ui::isLandscape() ? "\n\n" : "\n";
    switch (game_.state()) {
        case Minesweeper::State::Won:
            lv_label_set_text_fmt(status_, "Hai vinto!%s%u s, rec. %d", separator, seconds,
                                  static_cast<int>(bestSeconds_));
            break;
        case Minesweeper::State::Lost:
            lv_label_set_text_fmt(status_, "Hai perso%s%u s", separator, seconds);
            break;
        default:
            lv_label_set_text_fmt(status_, "Fiori: %d%s%u s", game_.flagsLeft(), separator,
                                  seconds);
    }
}

void MinesweeperApp::touched(bool flag) {
    if (game_.finished()) return;
    lv_point_t point;
    lv_indev_get_point(lv_indev_active(), &point);
    lv_area_t area;
    lv_obj_get_coords(field_, &area);
    const int x = (point.x - area.x1) / cell_;
    const int y = (point.y - area.y1) / cell_;
    if (flag && !game_.open(std::clamp(x, 0, Minesweeper::kColumns - 1),
                            std::clamp(y, 0, Minesweeper::kRows - 1))) {
        game_.toggleFlag(x, y);
    } else {
        game_.reveal(x, y);
    }
    if (game_.state() == Minesweeper::State::Won) {
        const auto seconds = static_cast<int32_t>(std::max<uint32_t>(playedMs_ / 1000, 1));
        if (bestSeconds_ == 0 || seconds < bestSeconds_) {
            bestSeconds_ = seconds;
            hal_.saveInt(kBestKey, seconds);
        }
    }
    save();
    showStatus();
    lv_obj_invalidate(field_);
}

void MinesweeperApp::draw(lv_event_t* event) const {
    lv_layer_t* layer = lv_event_get_layer(event);
    lv_area_t area;
    lv_obj_get_coords(field_, &area);
    const GameLook& look = gameLook();
    if (look.fieldLines) ui::drawBox(layer, area, lv_color_hex(look.fieldLines));
    for (int y = 0; y < Minesweeper::kRows; ++y) {
        for (int x = 0; x < Minesweeper::kColumns; ++x) {
            const int left = area.x1 + x * cell_;
            const int top = area.y1 + y * cell_;
            const int cx = left + cell_ / 2;
            const int cy = top + cell_ / 2;
            const bool open = game_.open(x, y);
            const bool showFlower = game_.finished() && game_.flower(x, y);
            const uint32_t closed = (x + y) & 1 ? look.grassOdd : look.grassEven;
            const uint32_t ground =
                open ? (game_.flower(x, y) ? look.trampled : look.ground) : closed;
            const lv_area_t cell = {left, top, left + cell_ - 2, top + cell_ - 2};
            ui::drawBox(layer, cell, lv_color_hex(ground), look.cellRadius);
            if (!open && look.grassShade) {
                const lv_color_t shade = lv_color_hex(look.grassShade);
                ui::drawBox(layer, {cell.x1 + 1, cell.y2 - 1, cell.x2, cell.y2}, shade);
                ui::drawBox(layer, {cell.x2 - 1, cell.y1 + 1, cell.x2, cell.y2}, shade);
            }
            if (showFlower) {
                drawFlower(layer, cx, cy, cell_);
            } else if (game_.flagged(x, y)) {
                drawFlag(layer, cx, cy, cell_);
            } else if (const int count = open ? game_.neighbours(x, y) : 0) {
                lv_draw_label_dsc_t dsc;
                lv_draw_label_dsc_init(&dsc);
                const char text[] = {static_cast<char>('0' + count), '\0'};
                dsc.text = text;
                dsc.text_local = true;  // LVGL ne fa una copia: disegna più tardi.
                dsc.font = ui::skin().fonts.title;
                dsc.color = lv_color_hex(look.numbers[count - 1]);
                dsc.align = LV_TEXT_ALIGN_CENTER;
                const int half = lv_font_get_line_height(dsc.font) / 2;
                const lv_area_t place = {left, cy - half, left + cell_ - 2, cy + half};
                lv_draw_label(layer, &dsc, &place);
            }
        }
    }
}

void MinesweeperApp::onDraw(lv_event_t* event) {
    static_cast<MinesweeperApp*>(lv_event_get_user_data(event))->draw(event);
}

void MinesweeperApp::onFieldTouched(lv_event_t* event) {
    auto* self = static_cast<MinesweeperApp*>(lv_event_get_user_data(event));
    self->touched(self->flagging_ || lv_event_get_code(event) == LV_EVENT_LONG_PRESSED);
}

void MinesweeperApp::onFlagClicked(lv_event_t* event) {
    auto* self = static_cast<MinesweeperApp*>(lv_event_get_user_data(event));
    self->flagging_ = lv_obj_has_state(lv_event_get_current_target_obj(event), LV_STATE_CHECKED);
}

void MinesweeperApp::onNewClicked(lv_event_t* event) {
    auto* self = static_cast<MinesweeperApp*>(lv_event_get_user_data(event));
    self->game_.restart();
    self->playedMs_ = 0;
    self->save();
    self->showStatus();
    lv_obj_invalidate(self->field_);
}
