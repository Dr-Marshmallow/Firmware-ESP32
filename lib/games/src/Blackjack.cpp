#include "Blackjack.h"

#include <algorithm>
#include <utility>

int Hand::total() const {
    int total = 0;
    bool ace = false;
    for (size_t i = 0; i < size_; ++i) {
        total += std::min<int>(cards_[i].rank, 10);
        ace |= cards_[i].rank == 1;
    }
    return ace && total <= 11 ? total + 10 : total;
}

Blackjack::Blackjack(uint32_t seed, int chips)
    : random_(seed), chips_(std::clamp(chips, 0, kMaxChips)) {
    for (size_t i = 0; i < deck_.size(); ++i) {
        deck_[i] = {static_cast<uint8_t>(i % 13 + 1), static_cast<Card::Suit>(i / 13)};
    }
}

void Blackjack::stack(const Card* cards, size_t count) {
    std::copy_n(cards, count, deck_.begin());
    stacked_ = true;
}

Card Blackjack::draw() { return deck_[drawn_++]; }

void Blackjack::changeBet(int delta) {
    if (phase_ != Phase::Betting || broke()) return;
    const int most = chips_ / kBetStep * kBetStep;
    bet_ = baseBet_ = std::clamp(baseBet_ + delta, kBetStep, most);
}

void Blackjack::deal() {
    if (phase_ != Phase::Betting) return;
    if (broke()) {
        chips_ = kStartChips;
        bet_ = baseBet_ = kBetStep;
        result_ = Result::None;
        player_.clear();
        dealer_.clear();
        return;
    }
    changeBet(0);  // La puntata di prima può superare i gettoni rimasti.
    chips_ -= bet_;
    begin();
}

void Blackjack::begin() {
    if (!stacked_) {
        for (size_t i = deck_.size() - 1; i > 0; --i) {
            std::swap(deck_[i], deck_[random_() % (i + 1)]);
        }
    }
    stacked_ = false;
    drawn_ = 0;
    result_ = Result::None;
    player_.clear();
    dealer_.clear();
    for (int i = 0; i < 2; ++i) {
        player_.add(draw());
        dealer_.add(draw());
    }
    phase_ = Phase::Player;
    if (player_.blackjack() || dealer_.blackjack()) settle();
}

void Blackjack::hit() {
    if (phase_ != Phase::Player) return;
    player_.add(draw());
    if (player_.total() > 21) {
        finish(Result::Bust, 0);
    } else if (player_.total() == 21) {
        stand();
    }
}

void Blackjack::stand() {
    if (phase_ != Phase::Player) return;
    phase_ = Phase::Dealer;
    waitMs_ = 0;
}

void Blackjack::doubleDown() {
    if (!canDouble()) return;
    chips_ -= bet_;
    bet_ *= 2;
    hit();
    stand();
}

void Blackjack::update(uint32_t elapsedMs) {
    if (phase_ != Phase::Dealer) return;
    waitMs_ += elapsedMs;
    if (waitMs_ < kDealerMs) return;
    waitMs_ = 0;
    if (dealer_.total() < 17) {
        dealer_.add(draw());
    } else {
        settle();
    }
}

void Blackjack::settle() {
    const int mine = player_.total();
    const int theirs = dealer_.total();
    if (player_.blackjack() != dealer_.blackjack()) {
        player_.blackjack() ? finish(Result::Blackjack, bet_ * 5 / 2) : finish(Result::Lose, 0);
    } else if (theirs > 21 || mine > theirs) {
        finish(Result::Win, bet_ * 2);
    } else if (mine == theirs) {
        finish(Result::Push, bet_);
    } else {
        finish(Result::Lose, 0);
    }
}

void Blackjack::finish(Result result, int payout) {
    result_ = result;
    chips_ = std::min(chips_ + payout, kMaxChips);
    bet_ = baseBet_;
    phase_ = Phase::Betting;
    changeBet(0);
}
