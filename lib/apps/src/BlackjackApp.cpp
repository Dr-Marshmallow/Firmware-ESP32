#include "BlackjackApp.h"

#include <algorithm>

#include "Draw.h"
#include "GameLook.h"
#include "Skin.h"
#include "UiLayout.h"

namespace {
constexpr char kChipsKey[] = "bj-chips";
constexpr int kCardWidth = 42;
constexpr int kCardHeight = 56;
constexpr int kCardGap = 4;
constexpr int kDealerY = 20;

// Altezza della riga del giocatore: in orizzontale c'è meno spazio.
int playerY() { return ui::isLandscape() ? 120 : 140; }

lv_point_precise_t point(int x, int y) {
    return {static_cast<lv_value_precise_t>(x), static_cast<lv_value_precise_t>(y)};
}

void drawCircle(lv_layer_t* layer, int x, int y, int radius, lv_color_t color) {
    ui::drawBox(layer, {x - radius, y - radius, x + radius, y + radius}, color, LV_RADIUS_CIRCLE);
}

void drawTriangle(lv_layer_t* layer, lv_point_precise_t a, lv_point_precise_t b,
                  lv_point_precise_t c, lv_color_t color) {
    lv_draw_triangle_dsc_t dsc;
    lv_draw_triangle_dsc_init(&dsc);
    dsc.color = color;
    dsc.p[0] = a;
    dsc.p[1] = b;
    dsc.p[2] = c;
    lv_draw_triangle(layer, &dsc);
}

/// Seme largo circa 20 pixel: i font della scheda non lo comprendono. Con `inset` è più piccolo
/// di altrettanti pixel per lato.
void drawSuit(lv_layer_t* layer, int x, int y, Card::Suit suit, lv_color_t color, int inset = 0) {
    switch (suit) {
        case Card::Hearts:
            drawCircle(layer, x - 5, y - 4, 5 - inset, color);
            drawCircle(layer, x + 5, y - 4, 5 - inset, color);
            drawTriangle(layer, point(x - 10 + 2 * inset, y - 1), point(x + 10 - 2 * inset, y - 1),
                         point(x, y + 10 - 3 * inset / 2), color);
            if (inset) ui::drawBox(layer, {x - 4, y - 3, x + 4, y - 1}, color);
            break;
        case Card::Diamonds: {
            const int half = 8 - 3 * inset / 2;
            const int height = 11 - 2 * inset;
            drawTriangle(layer, point(x - half, y), point(x + half, y), point(x, y - height),
                         color);
            drawTriangle(layer, point(x - half, y), point(x + half, y), point(x, y + height),
                         color);
            break;
        }
        case Card::Spades:
            drawCircle(layer, x - 5, y + 3, 5, color);
            drawCircle(layer, x + 5, y + 3, 5, color);
            drawTriangle(layer, point(x - 10, y + 1), point(x + 10, y + 1), point(x, y - 11),
                         color);
            drawTriangle(layer, point(x - 4, y + 11), point(x + 4, y + 11), point(x, y + 2),
                         color);
            break;
        case Card::Clubs:
            drawCircle(layer, x, y - 5, 5, color);
            drawCircle(layer, x - 6, y + 3, 5, color);
            drawCircle(layer, x + 6, y + 3, 5, color);
            drawTriangle(layer, point(x - 4, y + 11), point(x + 4, y + 11), point(x, y), color);
            break;
    }
}

/// Fondo di una carta, con il suo bordo.
void drawCardShape(lv_layer_t* layer, int x, int y, uint32_t border, int32_t width,
                   uint32_t color) {
    const GameLook& look = gameLook();
    const lv_area_t area = {x, y, x + kCardWidth - 1, y + kCardHeight - 1};
    ui::drawBox(layer, area, lv_color_hex(border), look.cardRadius);
    ui::drawBox(layer, {area.x1 + width, area.y1 + width, area.x2 - width, area.y2 - width},
                lv_color_hex(color), std::max<int32_t>(look.cardRadius - width, 0));
}

void drawCard(lv_layer_t* layer, int x, int y, const Card& card) {
    static const char* const kRanks[] = {"",  "A", "2", "3",  "4", "5", "6",
                                         "7", "8", "9", "10", "J", "Q", "K"};
    // Il bordo scuro separa le carte quando si sovrappongono.
    const GameLook& look = gameLook();
    drawCardShape(layer, x, y, look.cardBorder, look.cardBorderWidth, look.card);
    const bool red = card.suit == Card::Hearts || card.suit == Card::Diamonds;
    const lv_color_t color = lv_color_hex(red ? look.red : look.black);
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.text = kRanks[card.rank];
    dsc.font = ui::skin().fonts.text;
    dsc.color = color;
    const lv_area_t place = {x + 5, y + 3, x + kCardWidth - 2, y + 22};
    lv_draw_label(layer, &dsc, &place);
    const int suitX = x + kCardWidth / 2 + 4;
    const int suitY = y + kCardHeight / 2 + 9;
    drawSuit(layer, suitX, suitY, card.suit, color);
    if (red && look.hollowRed) {
        drawSuit(layer, suitX, suitY, card.suit, lv_color_hex(look.card), 2);
    }
}

void drawCardBack(lv_layer_t* layer, int x, int y) {
    const GameLook& look = gameLook();
    drawCardShape(layer, x, y, look.cardBorder, look.cardBorderWidth, look.backBorder);
    ui::drawBox(layer, {x + 3, y + 3, x + kCardWidth - 4, y + kCardHeight - 4},
                lv_color_hex(look.back), std::max<int32_t>(look.cardRadius - 2, 0));
}

void drawHand(lv_layer_t* layer, int x, int y, int width, const Hand& hand, bool hideSecond) {
    if (hand.size() == 0) return;
    // Tante carte si sovrappongono per restare nello spazio.
    const int others = std::max(static_cast<int>(hand.size()) - 1, 1);
    const int step = std::min(kCardWidth + kCardGap, (width - kCardWidth) / others);
    for (size_t i = 0; i < hand.size(); ++i) {
        const int left = x + static_cast<int>(i) * step;
        if (hideSecond && i == 1) {
            drawCardBack(layer, left, y);
        } else {
            drawCard(layer, left, y, hand[i]);
        }
    }
}

const char* describe(Blackjack::Result result) {
    switch (result) {
        case Blackjack::Result::Win: return "Hai vinto!";
        case Blackjack::Result::Blackjack: return "Blackjack!";
        case Blackjack::Result::Push: return "Pareggio";
        case Blackjack::Result::Lose: return "Vince il banco";
        case Blackjack::Result::Bust: return "Hai sballato";
        case Blackjack::Result::None: break;
    }
    return "";
}
}  // namespace

BlackjackApp::BlackjackApp(AppContext& context)
    : hal_(context.hal),
      savedChips_(hal_.loadInt(kChipsKey, Blackjack::kStartChips)),
      game_(lv_tick_get(), savedChips_) {}

void BlackjackApp::onStart(lv_obj_t* parent) {
    lv_obj_set_style_pad_all(parent, 0, 0);
    lv_obj_set_scrollable(parent, false);
    const bool landscape = ui::isLandscape();
    const int tableWidth = landscape ? 216 : 240;

    table_ = lv_obj_create(parent);
    lv_obj_remove_style_all(table_);
    lv_obj_set_pos(table_, 0, 0);
    lv_obj_set_size(table_, tableWidth, playerY() + kCardHeight);
    lv_obj_add_event_cb(table_, onDraw, LV_EVENT_DRAW_MAIN, this);

    const auto addLabel = [parent](int y) {
        lv_obj_t* label = lv_label_create(parent);
        lv_obj_set_pos(label, 8, y);
        return label;
    };
    dealerLabel_ = addLabel(0);
    message_ = addLabel(landscape ? 77 : 86);
    lv_obj_set_style_text_font(message_, ui::skin().fonts.title, 0);
    lv_obj_set_style_text_color(message_, ui::skin().colors.highlight, 0);
    playerLabel_ = addLabel(playerY() - 19);
    chipsLabel_ = addLabel(playerY() + kCardHeight + (landscape ? 4 : 8));

    for (size_t i = 0; i < buttons_.size(); ++i) {
        const int at = static_cast<int>(i);
        lv_obj_t* button = lv_button_create(parent);
        if (landscape) {
            lv_obj_set_pos(button, 222, 4 + at * 65);
            lv_obj_set_size(button, 92, 60);
        } else {
            lv_obj_set_pos(button, 6 + at * 70, 226);
            lv_obj_set_size(button, at == 2 ? 88 : 66, 50);  // "Raddoppia" è più lungo.
        }
        lv_obj_set_style_pad_hor(button, 0, 0);
        lv_obj_set_user_data(button, reinterpret_cast<void*>(i));
        lv_obj_add_event_cb(button, onButton, LV_EVENT_CLICKED, this);
        lv_obj_center(lv_label_create(button));
        buttons_[i] = button;
    }
    refresh();
}

void BlackjackApp::onTick(uint32_t nowMs) {
    const uint32_t elapsed = std::min<uint32_t>(nowMs - lastTickMs_, 200);
    lastTickMs_ = nowMs;
    if (game_.phase() != Blackjack::Phase::Dealer) return;
    const size_t cards = game_.dealer().size();
    game_.update(elapsed);
    if (game_.dealer().size() != cards || game_.phase() != Blackjack::Phase::Dealer) refresh();
}

void BlackjackApp::onStop() { saveChips(); }

void BlackjackApp::refresh() {
    const bool betting = game_.phase() == Blackjack::Phase::Betting;
    const bool started = game_.player().size() > 0;

    if (!started) {
        lv_label_set_text(dealerLabel_, "Banco");
        lv_label_set_text(playerLabel_, "Tu");
    } else {
        if (game_.holeHidden()) {
            lv_label_set_text(dealerLabel_, "Banco");
        } else {
            lv_label_set_text_fmt(dealerLabel_, "Banco: %d", game_.dealer().total());
        }
        lv_label_set_text_fmt(playerLabel_, "Tu: %d", game_.player().total());
    }
    lv_label_set_text(message_, game_.broke() ? "Gettoni finiti"
                                : started     ? describe(game_.result())
                                              : "Fai la tua puntata");
    lv_label_set_text_fmt(chipsLabel_, "Gettoni: %d   Puntata: %d", game_.chips(), game_.bet());

    const char* const bettingTexts[] = {"- 10", "+ 10", game_.broke() ? "Ricomincia" : "Gioca"};
    const char* const playingTexts[] = {"Carta", "Stai", "Raddoppia"};
    const bool enabled[] = {
        betting ? !game_.broke() && game_.bet() > Blackjack::kBetStep
                : game_.phase() == Blackjack::Phase::Player,
        betting ? game_.bet() + Blackjack::kBetStep <= game_.chips()
                : game_.phase() == Blackjack::Phase::Player,
        betting || game_.canDouble(),
    };
    for (size_t i = 0; i < buttons_.size(); ++i) {
        lv_label_set_text(lv_obj_get_child(buttons_[i], 0),
                          betting ? bettingTexts[i] : playingTexts[i]);
        lv_obj_set_state(buttons_[i], LV_STATE_DISABLED, !enabled[i]);
    }
    lv_obj_invalidate(table_);
    if (betting) saveChips();
}

void BlackjackApp::saveChips() {
    if (game_.chips() == savedChips_) return;
    savedChips_ = game_.chips();
    hal_.saveInt(kChipsKey, savedChips_);
}

void BlackjackApp::drawTable(lv_event_t* event) const {
    lv_layer_t* layer = lv_event_get_layer(event);
    lv_area_t area;
    lv_obj_get_coords(table_, &area);
    const int width = lv_area_get_width(&area) - 16;
    drawHand(layer, area.x1 + 8, area.y1 + kDealerY, width, game_.dealer(), game_.holeHidden());
    drawHand(layer, area.x1 + 8, area.y1 + playerY(), width, game_.player(), false);
}

void BlackjackApp::onDraw(lv_event_t* event) {
    static_cast<BlackjackApp*>(lv_event_get_user_data(event))->drawTable(event);
}

void BlackjackApp::onButton(lv_event_t* event) {
    auto* self = static_cast<BlackjackApp*>(lv_event_get_user_data(event));
    Blackjack& game = self->game_;
    const auto button =
        reinterpret_cast<uintptr_t>(lv_obj_get_user_data(lv_event_get_current_target_obj(event)));
    const bool betting = game.phase() == Blackjack::Phase::Betting;
    switch (button) {
        case 0: betting ? game.changeBet(-Blackjack::kBetStep) : game.hit(); break;
        case 1: betting ? game.changeBet(Blackjack::kBetStep) : game.stand(); break;
        default: betting ? game.deal() : game.doubleDown(); break;
    }
    self->refresh();
}
