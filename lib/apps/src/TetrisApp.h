#pragma once

#include <lvgl.h>

#include <memory>

#include "App.h"
#include "AppContext.h"
#include "SavedGame.h"
#include "Tetris.h"

/// Tetris con pulsanti sullo schermo. Le regole sono in Tetris.
class TetrisApp : public App {
public:
    explicit TetrisApp(AppContext& context);

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;

private:
    enum Command : uint8_t { Nothing, Left, Right, Down, Rotate, Drop };

    /// Riquadro di caselle disegnato in memoria.
    struct Grid {
        lv_obj_t* canvas = nullptr;
        std::unique_ptr<uint16_t[]> pixels;
        int columns = 0, rows = 0, cell = 0;

        bool create(lv_obj_t* parent, int columns, int rows, int cell);
        void fill(int x, int y, Tetris::Piece piece);
        void outline(int x, int y, Tetris::Piece piece);
        void clear();
    };

    void addButton(lv_obj_t* parent, Command command, const char* symbol, const lv_area_t& area);
    lv_obj_t* addPanelLabel(lv_obj_t* parent, int32_t x, int32_t y);
    void perform(Command command);
    void setPaused(bool paused);
    void showMessage(const char* text, int32_t offset);
    void restart();
    void redraw();
    void saveBest();

    static void onPressed(lv_event_t* event);
    static void onReleased(lv_event_t* event);
    static void onPauseClicked(lv_event_t* event);
    static void onMessageClicked(lv_event_t* event);
    static void onRestartClicked(lv_event_t* event);

    Hal& hal_;
    SavedGame<Tetris> saved_;
    Tetris game_;
    bool resumed_ = false;  ///< La partita era già iniziata.
    uint32_t best_;
    uint32_t savedBest_;
    bool paused_ = false;

    Command held_ = Nothing;  ///< Pulsante tenuto premuto, che si ripete.
    uint32_t repeatAtMs_ = 0;
    uint32_t lastTickMs_ = 0;
    uint32_t drawnRevision_ = 0;
    uint32_t unsavedMs_ = 0;

    Grid board_;
    Grid next_;
    lv_obj_t* score_ = nullptr;
    lv_obj_t* stats_ = nullptr;
    lv_obj_t* message_ = nullptr;
    lv_obj_t* restart_ = nullptr;
};
