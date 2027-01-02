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
constexpr int kMargin = 8;
constexpr int kDealerY = 20;
constexpr int kMessageY = kDealerY + kCardHeight + 2;
constexpr int kHandsGap = 8;  ///< Tra le due mani di una coppia divisa.
constexpr uint32_t kFlightMs = 300;
static_assert(kFlightMs < Blackjack::kCardMs);
/// Il tasto per proseguire aspetta un momento: un tocco di troppo non nasconde il risultato.
constexpr uint32_t kResultMs = 600;

// Altezza della riga del giocatore: in orizzontale c'è meno spazio.
int playerY() { return ui::isLandscape() ? 121 : 140; }
int tableWidth() { return ui::isLandscape() ? 216 : 240; }
/// Il mazzo sta in alto a destra.
int deckX() { return tableWidth() - kMargin - kCardWidth; }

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

/// Posto vuoto, dove arriverà una carta.
void drawSlot(lv_layer_t* layer, int x, int y) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_opa = LV_OPA_TRANSP;
    dsc.border_width = 1;
    dsc.border_color = ui::skin().colors.muted;
    dsc.border_opa = LV_OPA_50;
    dsc.radius = gameLook().cardRadius;
    const lv_area_t area = {x, y, x + kCardWidth - 1, y + kCardHeight - 1};
    lv_draw_rect(layer, &dsc, &area);
}

const char* describe(Blackjack::Result result) {
    switch (result) {
        case Blackjack::Result::Win: return "Hai vinto!";
        case Blackjack::Result::Blackjack: return "Blackjack!";
        case Blackjack::Result::Push: return "Pareggio";
        case Blackjack::Result::Lose: return "Hai perso";
        case Blackjack::Result::Bust: return "Hai sballato";
        case Blackjack::Result::None: break;
    }
    return "";
}

/// Esito di una delle due mani, da scrivere accanto al punteggio.
const char* describeShort(Blackjack::Result result) {
    switch (result) {
        case Blackjack::Result::Win:
        case Blackjack::Result::Blackjack: return "vinta";
        case Blackjack::Result::Push: return "pari";
        default: return "persa";
    }
}
}  // namespace

BlackjackApp::BlackjackApp(AppContext& context)
    : hal_(context.hal),
      savedChips_(hal_.loadInt(kChipsKey, Blackjack::kStartChips)),
      saved_(hal_, "bj-game", 1),
      game_(lv_tick_get(), savedChips_) {
    Blackjack interrupted = game_;
    if (!saved_.load(interrupted) || interrupted.chips() != savedChips_) return;
    game_ = interrupted;
    game_.nextHand();  // Se era finita, si riparte dalla puntata.
    dealerCards_ = game_.dealer().size();
    for (size_t i = 0; i < playerCards_.size(); ++i) playerCards_[i] = game_.player(i).size();
}

void BlackjackApp::onStart(lv_obj_t* parent) {
    lv_obj_set_style_pad_all(parent, 0, 0);
    lv_obj_set_scrollable(parent, false);
    const bool landscape = ui::isLandscape();

    table_ = lv_obj_create(parent);
    lv_obj_remove_style_all(table_);
    lv_obj_set_pos(table_, 0, 0);
    lv_obj_set_size(table_, tableWidth(), playerY() + kCardHeight + 4);
    lv_obj_add_event_cb(table_, onDraw, LV_EVENT_DRAW_MAIN, this);

    const auto addLabel = [parent](int y) {
        lv_obj_t* label = lv_label_create(parent);
        lv_obj_set_pos(label, kMargin, y);
        return label;
    };
    dealerLabel_ = addLabel(0);
    for (lv_obj_t*& label : playerLabels_) label = addLabel(playerY() - (landscape ? 18 : 19));
    chipsLabel_ = addLabel(playerY() + kCardHeight + (landscape ? 4 : 8));

    message_ = addLabel(kMessageY);
    lv_label_set_text(message_, "");
    lv_obj_set_style_text_align(message_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_radius(message_, gameLook().cardRadius, 0);

    for (size_t i = 0; i < buttons_.size(); ++i) {
        lv_obj_t* button = lv_button_create(parent);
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
    advanceFlight(elapsed);

    const Blackjack::Phase phase = game_.phase();
    if (phase == Blackjack::Phase::Over) {
        const bool waiting = overMs_ < kResultMs;
        overMs_ += elapsed;
        if (waiting && overMs_ >= kResultMs) showButtons();
        return;
    }
    const size_t active = game_.activeHand();
    game_.update(elapsed);
    startFlight();
    if (flight_.hand && flight_.elapsedMs == 0) {
        refresh();
    } else if (game_.phase() != phase || game_.activeHand() != active) {
        overMs_ = 0;
        refresh();
    }
}

void BlackjackApp::onStop() { save(); }

// --- Carte in volo -----------------------------------------------------------------------

/// Se una mano ha una carta in più, la fa partire dal mazzo.
void BlackjackApp::startFlight() {
    const auto check = [this](const Hand& hand, size_t& known) {
        if (hand.size() > known) flight_ = {&hand, 0};
        known = hand.size();
    };
    check(game_.dealer(), dealerCards_);
    for (size_t i = 0; i < playerCards_.size(); ++i) check(game_.player(i), playerCards_[i]);
}

void BlackjackApp::advanceFlight(uint32_t elapsedMs) {
    if (!flight_.hand) return;
    lv_area_t dirty = flightArea();
    flight_.elapsedMs += elapsedMs;
    if (flight_.elapsedMs >= kFlightMs) {
        flight_.hand = nullptr;
        refresh();
        return;
    }
    lv_obj_invalidate_area(table_, &dirty);
    dirty = flightArea();
    lv_obj_invalidate_area(table_, &dirty);
}

lv_area_t BlackjackApp::flightArea() const {
    const lv_point_t to = cardPlace(*flight_.hand, flight_.hand->size() - 1);
    // Rallenta arrivando.
    const auto left = static_cast<int32_t>(kFlightMs - std::min(flight_.elapsedMs, kFlightMs));
    constexpr auto kTotal = static_cast<int32_t>(kFlightMs * kFlightMs);
    lv_area_t area;
    lv_obj_get_coords(table_, &area);
    area.x1 += to.x + (deckX() - to.x) * left * left / kTotal;
    area.y1 += to.y + (kDealerY - to.y) * left * left / kTotal;
    area.x2 = area.x1 + kCardWidth - 1;
    area.y2 = area.y1 + kCardHeight - 1;
    return area;
}

/// Angolo di una carta rispetto al tavolo.
lv_point_t BlackjackApp::cardPlace(const Hand& hand, size_t index) const {
    int x = kMargin;
    int y = playerY();
    int width = tableWidth() - 2 * kMargin;
    if (&hand == &game_.dealer()) {
        y = kDealerY;
        width -= kCardWidth + kMargin;  // Accanto c'è il mazzo.
    } else if (game_.handCount() > 1) {
        width = (width - kHandsGap) / 2;
        if (&hand == &game_.player(1)) x += width + kHandsGap;
    }
    // Tante carte si sovrappongono per restare nello spazio.
    const int others = std::max(static_cast<int>(hand.size()) - 1, 1);
    const int step = std::min(kCardWidth + kCardGap, (width - kCardWidth) / others);
    return {x + static_cast<int>(index) * step, y};
}

/// Punteggio delle carte già arrivate.
int BlackjackApp::total(const Hand& hand) const {
    Hand arrived = hand;
    if (&hand == flight_.hand) arrived.takeLast();
    return arrived.total();
}

// --- Scritte e pulsanti --------------------------------------------------------------------

void BlackjackApp::refresh() {
    showHands();
    showMessage();
    showButtons();
    lv_label_set_text_fmt(chipsLabel_, "Gettoni: %d   Puntata: %d", game_.chips(), game_.bet());
    lv_obj_invalidate(table_);
    save();
}

void BlackjackApp::showHands() {
    const int dealer = total(game_.dealer());
    if (game_.holeHidden() || dealer == 0) {
        lv_label_set_text(dealerLabel_, "Banco");
    } else {
        lv_label_set_text_fmt(dealerLabel_, "Banco: %d", dealer);
    }

    const bool divided = game_.handCount() > 1;
    const bool over = game_.phase() == Blackjack::Phase::Over;
    for (size_t i = 0; i < playerLabels_.size(); ++i) {
        lv_obj_t* label = playerLabels_[i];
        lv_obj_set_hidden(label, i >= game_.handCount());
        const int mine = total(game_.player(i));
        if (!divided) {
            mine ? lv_label_set_text_fmt(label, "Tu: %d", mine) : lv_label_set_text(label, "Tu");
        } else if (over) {
            lv_label_set_text_fmt(label, "%d: %s", mine, describeShort(game_.result(i)));
        } else {
            lv_label_set_text_fmt(label, "Mano %d: %d", static_cast<int>(i) + 1, mine);
        }
        if (divided) lv_obj_set_x(label, cardPlace(game_.player(i), 0).x);
    }
}

void BlackjackApp::showMessage() {
    const ui::Skin& skin = ui::skin();
    const GameLook& look = gameLook();
    const bool over = game_.phase() == Blackjack::Phase::Over;
    const int won = game_.won();

    switch (game_.phase()) {
        case Blackjack::Phase::Betting:
            lv_label_set_text(message_, game_.broke() ? "Gettoni finiti" : "Fai la tua puntata");
            break;
        case Blackjack::Phase::Dealing:
            // Le carte chieste arrivano mentre tocca ancora a te.
            if (game_.dealer().size() < 2 || flight_.hand == &game_.dealer()) {
                lv_label_set_text(message_, "Nuova mano");
            } else if (game_.handCount() > 1) {
                lv_label_set_text(message_, game_.activeHand() == 0 ? "Mano 1" : "Mano 2");
            }
            break;
        case Blackjack::Phase::Player:
            lv_label_set_text(message_, game_.handCount() == 1    ? "Tocca a te"
                                        : game_.activeHand() == 0 ? "Gioca la mano 1"
                                                                  : "Gioca la mano 2");
            break;
        case Blackjack::Phase::Dealer: lv_label_set_text(message_, "Gioca il banco"); break;
        case Blackjack::Phase::Over: {
            const char* text = game_.handCount() == 1 ? describe(game_.result())
                               : won > 0              ? "Hai vinto!"
                               : won < 0              ? "Hai perso"
                                                      : "Pareggio";
            won ? lv_label_set_text_fmt(message_, "%s  %+d", text, won)
                : lv_label_set_text(message_, text);
            break;
        }
    }

    // Il risultato è una fascia colorata, il resto una scritta.
    lv_obj_set_style_bg_opa(message_, over ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(
        message_, lv_color_hex(won > 0 ? look.win : won < 0 ? look.lose : look.push), 0);
    lv_obj_set_style_text_color(message_, over ? lv_color_hex(look.onResult) : skin.colors.highlight,
                                0);
    const lv_font_t* font = over ? skin.fonts.title : skin.fonts.text;
    const int32_t width = tableWidth() - 2 * kMargin;
    const int32_t height = ui::isLandscape() ? 25 : 38;
    lv_obj_set_style_text_font(message_, font, 0);
    lv_obj_set_width(message_, LV_SIZE_CONTENT);
    lv_obj_update_layout(message_);
    if (lv_obj_get_width(message_) > width) {
        // Con vincite a molte cifre serve il carattere più piccolo.
        font = skin.fonts.text;
        lv_obj_set_style_text_font(message_, font, 0);
    }
    lv_obj_set_width(message_, width);
    lv_obj_set_height(message_, height);
    lv_obj_set_style_pad_top(message_, (height - lv_font_get_line_height(font)) / 2, 0);
}

void BlackjackApp::showButtons() {
    using Phase = Blackjack::Phase;
    const Phase phase = game_.phase();
    const bool betting = phase == Phase::Betting;
    const bool mine = phase == Phase::Player;
    struct Button {
        const char* text;  ///< Se manca, il pulsante è nascosto.
        bool enabled;
    };
    std::array<Button, 4> shown{};
    if (betting && game_.broke()) {
        shown[2] = {"Ricomincia", true};
    } else if (betting) {
        shown[0] = {"- 10", game_.bet() > Blackjack::kBetStep};
        shown[1] = {"+ 10", game_.bet() + Blackjack::kBetStep <= game_.chips()};
        shown[2] = {"Gioca", true};
    } else if (phase == Phase::Over) {
        shown[2] = {"Nuova mano", overMs_ >= kResultMs};
    } else {
        shown[0] = {"Carta", mine};
        shown[1] = {"Stai", mine};
        shown[2] = {"Raddoppia", game_.canDouble()};
        if (game_.canSplit()) shown[3] = {"Dividi", true};
    }

    // In verticale una riga, con larghezze secondo i testi; in orizzontale una colonna a destra.
    constexpr int32_t kGap = 4;
    const bool landscape = ui::isLandscape();
    int32_t count = 0;
    int32_t texts = 0;
    for (size_t i = 0; i < buttons_.size(); ++i) {
        lv_obj_set_hidden(buttons_[i], !shown[i].text);
        if (!shown[i].text) continue;
        lv_obj_t* label = lv_obj_get_child(buttons_[i], 0);
        lv_label_set_text(label, shown[i].text);
        lv_obj_update_layout(label);
        texts += lv_obj_get_width(label);
        ++count;
    }
    const int32_t free = ui::screenWidth() - 2 * kGap - (count - 1) * kGap - texts;
    const int32_t height = (196 - (count - 1) * kGap) / count;
    int32_t at = kGap;
    for (size_t i = 0; i < buttons_.size(); ++i) {
        if (!shown[i].text) continue;
        lv_obj_set_state(buttons_[i], LV_STATE_DISABLED, !shown[i].enabled);
        if (landscape) {
            lv_obj_set_pos(buttons_[i], 220, at - 2);
            lv_obj_set_size(buttons_[i], 96, height);
            at += height + kGap;
        } else {
            const int32_t text = lv_obj_get_width(lv_obj_get_child(buttons_[i], 0));
            const int32_t width = text + free / count;
            lv_obj_set_pos(buttons_[i], at, 226);
            lv_obj_set_size(buttons_[i], width, 50);
            at += width + kGap;
        }
    }
}

void BlackjackApp::save() {
    // I gettoni hanno anche una voce propria, valida pure se cambia il formato della partita.
    if (game_.chips() != savedChips_) {
        savedChips_ = game_.chips();
        hal_.saveInt(kChipsKey, savedChips_);
    }
    saved_.save(game_);
}

// --- Tavolo --------------------------------------------------------------------------------

void BlackjackApp::drawHand(lv_layer_t* layer, const Hand& hand) const {
    lv_area_t area;
    lv_obj_get_coords(table_, &area);
    const bool dealer = &hand == &game_.dealer();
    for (size_t i = 0; i < hand.size(); ++i) {
        const lv_point_t place = cardPlace(hand, i);
        const int x = area.x1 + place.x;
        const int y = area.y1 + place.y;
        if (&hand == flight_.hand && i + 1 == hand.size()) continue;
        if (dealer && i == 1 && game_.holeHidden()) {
            drawCardBack(layer, x, y);
        } else {
            drawCard(layer, x, y, hand[i]);
        }
    }
}

void BlackjackApp::drawTable(lv_event_t* event) const {
    lv_layer_t* layer = lv_event_get_layer(event);
    lv_area_t area;
    lv_obj_get_coords(table_, &area);

    if (game_.phase() == Blackjack::Phase::Betting || game_.dealer().size() < 2) {
        for (int i = 0; i < 2; ++i) {
            const int x = area.x1 + kMargin + i * (kCardWidth + kCardGap);
            drawSlot(layer, x, area.y1 + kDealerY);
            drawSlot(layer, x, area.y1 + playerY());
        }
    }
    for (const int offset : {4, 2, 0}) {
        drawCardBack(layer, area.x1 + deckX() + offset, area.y1 + kDealerY - offset);
    }
    drawHand(layer, game_.dealer());
    for (size_t i = 0; i < game_.handCount(); ++i) drawHand(layer, game_.player(i));

    const bool playing =
        game_.phase() == Blackjack::Phase::Player || game_.phase() == Blackjack::Phase::Dealing;
    if (game_.handCount() > 1 && playing) {
        // Una linea sotto la mano di turno.
        const int width = (tableWidth() - 2 * kMargin - kHandsGap) / 2;
        const int x = area.x1 + cardPlace(game_.player(game_.activeHand()), 0).x;
        const int y = area.y1 + playerY() + kCardHeight + 1;
        ui::drawBox(layer, {x, y, x + width - 1, y + 2}, ui::skin().colors.highlight);
    }
    if (flight_.hand) {
        const lv_area_t flying = flightArea();
        drawCardBack(layer, flying.x1, flying.y1);
    }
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
        case 2:
            if (betting) {
                game.deal();
            } else if (game.phase() == Blackjack::Phase::Over) {
                game.nextHand();
            } else {
                game.doubleDown();
            }
            break;
        default:
            game.split();
            // Cambia solo posto: non arriva dal mazzo.
            self->playerCards_ = {game.player(0).size(), game.player(1).size()};
            break;
    }
    self->startFlight();
    if (game.phase() == Blackjack::Phase::Over) self->overMs_ = 0;
    self->refresh();
}
