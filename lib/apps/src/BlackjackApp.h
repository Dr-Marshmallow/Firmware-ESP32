#pragma once

#include <lvgl.h>

#include <array>

#include "App.h"
#include "AppContext.h"
#include "Blackjack.h"
#include "SavedGame.h"

/// Blackjack contro il banco, con gettoni finti che restano memorizzati.
class BlackjackApp : public App {
public:
    explicit BlackjackApp(AppContext& context);

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;

private:
    /// La carta che sta andando dal mazzo al suo posto: l'ultima di `hand`.
    struct Flight {
        const Hand* hand = nullptr;
        uint32_t elapsedMs = 0;
    };

    void startFlight();
    void advanceFlight(uint32_t elapsedMs);
    lv_area_t flightArea() const;
    lv_point_t cardPlace(const Hand& hand, size_t index) const;
    int total(const Hand& hand) const;

    void refresh();
    void showHands();
    void showMessage();
    void showButtons();
    void save();
    void drawHand(lv_layer_t* layer, const Hand& hand) const;
    void drawTable(lv_event_t* event) const;

    static void onDraw(lv_event_t* event);
    static void onButton(lv_event_t* event);

    Hal& hal_;
    int32_t savedChips_;
    SavedGame<Blackjack> saved_;
    Blackjack game_;
    uint32_t lastTickMs_ = 0;
    uint32_t overMs_ = 0;  ///< Da quanto è finita la mano.
    size_t dealerCards_ = 0;
    std::array<size_t, Blackjack::kMaxHands> playerCards_{};
    Flight flight_;

    lv_obj_t* table_ = nullptr;
    lv_obj_t* dealerLabel_ = nullptr;
    std::array<lv_obj_t*, Blackjack::kMaxHands> playerLabels_{};
    lv_obj_t* message_ = nullptr;
    lv_obj_t* chipsLabel_ = nullptr;
    std::array<lv_obj_t*, 4> buttons_{};
};
