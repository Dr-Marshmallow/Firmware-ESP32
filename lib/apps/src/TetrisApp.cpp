#include "TetrisApp.h"

#include <algorithm>
#include <new>

#include "UiFonts.h"
#include "UiLayout.h"

namespace {
constexpr char kBestKey[] = "tetris-best";
constexpr uint32_t kRepeatDelayMs = 200;
constexpr uint32_t kRepeatMs = 55;

constexpr uint16_t rgb(int r, int g, int b) {
    return static_cast<uint16_t>((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
}

struct Colors {
    uint16_t light, face, dark;
};
constexpr Colors shades(int r, int g, int b) {
    return {rgb(r + (255 - r) / 2, g + (255 - g) / 2, b + (255 - b) / 2), rgb(r, g, b),
            rgb(r / 2, g / 2, b / 2)};
}
/// Nell'ordine di Tetris::Piece; la prima è lo sfondo.
constexpr Colors kColors[] = {
    {rgb(28, 34, 42), rgb(12, 16, 22), rgb(28, 34, 42)},
    shades(0, 188, 212),  shades(253, 203, 30), shades(156, 60, 190), shades(76, 175, 80),
    shades(229, 57, 53),  shades(48, 98, 226),  shades(251, 130, 10),
};
}  // namespace

// --- Riquadri ----------------------------------------------------------------------------

bool TetrisApp::Grid::create(lv_obj_t* parent, int wantedColumns, int wantedRows, int size) {
    columns = wantedColumns;
    rows = wantedRows;
    cell = size;
    const int width = columns * cell;
    const int height = rows * cell;
    canvas = lv_canvas_create(parent);
    pixels.reset(new (std::nothrow) uint16_t[static_cast<size_t>(width * height)]());
    if (!pixels) return false;
    lv_canvas_set_buffer(canvas, pixels.get(), width, height, LV_COLOR_FORMAT_RGB565);
    return true;
}

void TetrisApp::Grid::fill(int x, int y, Tetris::Piece piece) {
    if (x < 0 || x >= columns || y < 0 || y >= rows) return;
    const Colors& colors = kColors[piece];
    const int stride = columns * cell;
    uint16_t* corner = pixels.get() + y * cell * stride + x * cell;
    for (int row = 0; row < cell; ++row) {
        for (int column = 0; column < cell; ++column) {
            uint16_t color = colors.face;
            if (row == cell - 1 || column == cell - 1) {
                color = colors.dark;
            } else if (piece != Tetris::None && (row == 0 || column == 0)) {
                color = colors.light;
            }
            corner[row * stride + column] = color;
        }
    }
}

void TetrisApp::Grid::outline(int x, int y, Tetris::Piece piece) {
    if (y < 0) return;
    const int stride = columns * cell;
    uint16_t* corner = pixels.get() + y * cell * stride + x * cell;
    const int last = cell - 2;
    for (int i = 0; i <= last; ++i) {
        for (const int at : {i, last * stride + i, i * stride, i * stride + last}) {
            corner[at] = kColors[piece].dark;
        }
    }
}

void TetrisApp::Grid::clear() {
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) fill(x, y, Tetris::None);
    }
}

// --- Applicazione ------------------------------------------------------------------------

TetrisApp::TetrisApp(AppContext& context)
    : hal_(context.hal),
      game_(lv_tick_get()),
      best_(static_cast<uint32_t>(hal_.loadInt(kBestKey, 0))),
      savedBest_(best_) {}

void TetrisApp::onStart(lv_obj_t* parent) {
    lv_obj_set_style_pad_all(parent, 0, 0);
    lv_obj_set_scrollable(parent, false);

    // In verticale i comandi stanno in basso; in orizzontale ai due lati, sotto i pollici.
    const bool landscape = ui::isLandscape();
    const int cell = landscape ? 10 : 11;
    const int boardX = landscape ? 110 : 8;
    const int panelX = landscape ? 6 : 130;
    const int nextX = landscape ? 220 : panelX;
    const int nextY = landscape ? 20 : 132;

    lv_obj_t* caption = addPanelLabel(parent, nextX, nextY - 20);
    lv_label_set_text(caption, "Segue");
    if (!board_.create(parent, Tetris::kColumns, Tetris::kRows, cell) ||
        !next_.create(parent, 4, 2, cell)) {
        lv_label_set_text(caption, "Memoria\ninsufficiente");
        return;
    }
    lv_obj_set_pos(board_.canvas, boardX, 0);
    lv_obj_set_pos(next_.canvas, nextX, nextY);

    score_ = addPanelLabel(parent, panelX, 0);
    lv_obj_set_style_text_font(score_, &ui_font_20, 0);
    stats_ = addPanelLabel(parent, panelX, 26);

    lv_obj_t* pause = lv_button_create(parent);
    lv_obj_set_pos(pause, landscape ? 272 : 188, landscape ? 4 : 180);
    lv_obj_set_size(pause, 42, 38);
    lv_obj_set_style_bg_color(pause, lv_palette_darken(LV_PALETTE_BLUE_GREY, 3), 0);
    lv_obj_add_event_cb(pause, onPauseClicked, LV_EVENT_CLICKED, this);
    lv_obj_t* pauseIcon = lv_label_create(pause);
    lv_label_set_text(pauseIcon, LV_SYMBOL_PAUSE);
    lv_obj_center(pauseIcon);

    struct Place {
        Command command;
        const char* symbol;
        lv_area_t portrait, landscape;
    };
    static constexpr Place kPlaces[] = {
        {Left, LV_SYMBOL_LEFT, {4, 226, 48, 276}, {4, 84, 52, 138}},
        {Right, LV_SYMBOL_RIGHT, {51, 226, 95, 276}, {56, 84, 104, 138}},
        {Down, LV_SYMBOL_DOWN, {98, 226, 142, 276}, {4, 142, 104, 196}},
        {Rotate, LV_SYMBOL_REFRESH, {145, 226, 189, 276}, {216, 50, 316, 120}},
        {Drop, LV_SYMBOL_DOWNLOAD, {192, 226, 236, 276}, {216, 126, 316, 196}},
    };
    for (const Place& place : kPlaces) {
        addButton(parent, place.command, place.symbol,
                  landscape ? place.landscape : place.portrait);
    }

    message_ = lv_label_create(parent);
    lv_obj_set_width(message_, Tetris::kColumns * cell);
    lv_obj_set_style_text_align(message_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(message_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(message_, LV_OPA_80, 0);
    lv_obj_set_style_pad_ver(message_, 24, 0);
    lv_obj_set_clickable(message_, true);
    lv_obj_add_event_cb(message_, onMessageClicked, LV_EVENT_CLICKED, this);
    lv_obj_align_to(message_, board_.canvas, LV_ALIGN_CENTER, 0, 0);
    setPaused(paused_);
    redraw();  // Se la partita è finita, cambia anche il messaggio.
}

void TetrisApp::onTick(uint32_t nowMs) {
    // Dopo una pausa del sistema il pezzo non deve cadere di colpo.
    const uint32_t elapsed = std::min<uint32_t>(nowMs - lastTickMs_, 100);
    lastTickMs_ = nowMs;
    if (!message_ || paused_) return;

    if (held_ != Nothing && static_cast<int32_t>(lv_tick_get() - repeatAtMs_) >= 0) {
        repeatAtMs_ = lv_tick_get() + kRepeatMs;
        perform(held_);
    }
    game_.update(elapsed);
    // Comprende le mosse dei pulsanti, anche quella che conclude la partita.
    if (game_.revision() != drawnRevision_) redraw();
}

void TetrisApp::onStop() {
    saveBest();
    // La vista può essere ricreata dopo una rotazione: si riprende quando si è pronti.
    paused_ = !game_.over();
    held_ = Nothing;
    message_ = nullptr;
}

void TetrisApp::addButton(lv_obj_t* parent, Command command, const char* symbol,
                          const lv_area_t& area) {
    lv_obj_t* button = lv_button_create(parent);
    lv_obj_set_pos(button, area.x1, area.y1);
    lv_obj_set_size(button, area.x2 - area.x1, area.y2 - area.y1);
    lv_obj_set_user_data(button, reinterpret_cast<void*>(static_cast<uintptr_t>(command)));
    // Il comando parte appena si tocca, senza aspettare che si alzi il dito.
    lv_obj_add_event_cb(button, onPressed, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(button, onReleased, LV_EVENT_RELEASED, this);
    lv_obj_add_event_cb(button, onReleased, LV_EVENT_PRESS_LOST, this);
    lv_obj_t* icon = lv_label_create(button);
    lv_label_set_text(icon, symbol);
    lv_obj_set_style_text_font(icon, &ui_font_20, 0);
    lv_obj_center(icon);
}

lv_obj_t* TetrisApp::addPanelLabel(lv_obj_t* parent, int32_t x, int32_t y) {
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    return label;
}

void TetrisApp::perform(Command command) {
    switch (command) {
        case Left: game_.moveLeft(); break;
        case Right: game_.moveRight(); break;
        case Down: game_.softDrop(); break;
        case Rotate: game_.rotate(); break;
        case Drop: game_.hardDrop(); break;
        case Nothing: break;
    }
}

void TetrisApp::setPaused(bool paused) {
    paused_ = paused;
    held_ = Nothing;
    lv_label_set_text(message_, "Pausa\n\nTocca qui per\ncontinuare");
    lv_obj_set_hidden(message_, !paused);
}

void TetrisApp::redraw() {
    drawnRevision_ = game_.revision();
    for (int y = 0; y < Tetris::kRows; ++y) {
        for (int x = 0; x < Tetris::kColumns; ++x) board_.fill(x, y, game_.at(x, y));
    }
    if (!game_.over()) {
        for (const auto& cell : game_.landingCells()) {
            board_.outline(cell.x, cell.y, game_.piece());
        }
        for (const auto& cell : game_.cells()) board_.fill(cell.x, cell.y, game_.piece());
    }
    next_.clear();
    for (const auto& cell : Tetris::shape(game_.next(), 0)) {
        next_.fill(cell.x + (game_.next() == Tetris::O), cell.y, game_.next());
    }
    lv_obj_invalidate(board_.canvas);
    lv_obj_invalidate(next_.canvas);

    best_ = std::max(best_, game_.score());
    lv_label_set_text_fmt(score_, "%u", static_cast<unsigned>(game_.score()));
    lv_label_set_text_fmt(stats_, "Record %u\nLivello %u\nRighe %u", static_cast<unsigned>(best_),
                          static_cast<unsigned>(game_.level()),
                          static_cast<unsigned>(game_.lines()));
    if (game_.over()) {
        saveBest();
        held_ = Nothing;
        lv_label_set_text(message_, "Fine partita\n\nTocca qui per\nrigiocare");
        lv_obj_set_hidden(message_, false);
    }
}

void TetrisApp::saveBest() {
    if (best_ == savedBest_) return;
    hal_.saveInt(kBestKey, static_cast<int32_t>(best_));
    savedBest_ = best_;
}

void TetrisApp::onPressed(lv_event_t* event) {
    auto* self = static_cast<TetrisApp*>(lv_event_get_user_data(event));
    if (self->paused_ || self->game_.over()) return;
    const auto command = static_cast<Command>(reinterpret_cast<uintptr_t>(
        lv_obj_get_user_data(lv_event_get_current_target_obj(event))));
    self->perform(command);
    // Rotazione e caduta valgono una volta per tocco.
    if (command == Left || command == Right || command == Down) {
        self->held_ = command;
        self->repeatAtMs_ = lv_tick_get() + kRepeatDelayMs;
    }
}

void TetrisApp::onReleased(lv_event_t* event) {
    static_cast<TetrisApp*>(lv_event_get_user_data(event))->held_ = Nothing;
}

void TetrisApp::onPauseClicked(lv_event_t* event) {
    auto* self = static_cast<TetrisApp*>(lv_event_get_user_data(event));
    if (!self->game_.over()) self->setPaused(!self->paused_);
}

void TetrisApp::onMessageClicked(lv_event_t* event) {
    auto* self = static_cast<TetrisApp*>(lv_event_get_user_data(event));
    if (self->game_.over()) {
        self->game_.restart();
        self->redraw();
    }
    self->setPaused(false);
}
