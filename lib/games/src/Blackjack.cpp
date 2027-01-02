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

void Blackjack::enter(Phase phase) {
    phase_ = phase;
    waitMs_ = 0;
}

void Blackjack::clearTable() {
    hands_ = {};
    handCount_ = 1;
    active_ = 0;
    dealer_.clear();
    won_ = 0;
}

int Blackjack::bet() const {
    if (phase_ == Phase::Betting) return baseBet_;
    int total = 0;
    for (size_t i = 0; i < handCount_; ++i) total += hands_[i].bet;
    return total;
}

bool Blackjack::canDouble() const {
    const PlayerHand& hand = hands_[active_];
    return phase_ == Phase::Player && hand.cards.size() == 2 && chips_ >= hand.bet;
}

bool Blackjack::canSplit() const {
    const PlayerHand& hand = hands_[active_];
    return phase_ == Phase::Player && handCount_ == 1 && hand.cards.size() == 2 &&
           std::min<int>(hand.cards[0].rank, 10) == std::min<int>(hand.cards[1].rank, 10) &&
           chips_ >= hand.bet;
}

void Blackjack::changeBet(int delta) {
    if (phase_ != Phase::Betting || broke()) return;
    const int most = chips_ / kBetStep * kBetStep;
    baseBet_ = std::clamp(baseBet_ + delta, kBetStep, most);
}

void Blackjack::deal() {
    if (phase_ != Phase::Betting) return;
    if (broke()) {
        chips_ = kStartChips;
        baseBet_ = kBetStep;
        return;
    }
    if (!stacked_) {
        for (size_t i = deck_.size() - 1; i > 0; --i) {
            std::swap(deck_[i], deck_[random_() % (i + 1)]);
        }
    }
    stacked_ = false;
    drawn_ = 0;
    clearTable();
    hands_[0].bet = baseBet_;
    chips_ -= baseBet_;
    enter(Phase::Dealing);
}

void Blackjack::nextHand() {
    if (phase_ != Phase::Over) return;
    clearTable();
    enter(Phase::Betting);
    changeBet(0);  // La puntata di prima può superare i gettoni rimasti.
}

void Blackjack::hit() {
    if (phase_ != Phase::Player) return;
    hands_[active_].cards.add(draw());
    enter(Phase::Dealing);
}

void Blackjack::stand() {
    if (phase_ == Phase::Player) finishHand();
}

void Blackjack::doubleDown() {
    if (!canDouble()) return;
    PlayerHand& hand = hands_[active_];
    chips_ -= hand.bet;
    hand.bet *= 2;
    hand.closed = true;
    hit();
}

void Blackjack::split() {
    if (!canSplit()) return;
    PlayerHand& first = hands_[0];
    PlayerHand& second = hands_[1];
    chips_ -= first.bet;
    second.bet = first.bet;
    first.closed = second.closed = first.cards[0].rank == 1;
    second.cards.add(first.cards.takeLast());
    handCount_ = 2;
    enter(Phase::Dealing);  // Ogni mano riceve la seconda carta quando tocca a lei.
}

void Blackjack::update(uint32_t elapsedMs) {
    if (phase_ != Phase::Dealing && phase_ != Phase::Dealer) return;
    waitMs_ += elapsedMs;
    if (waitMs_ < (phase_ == Phase::Dealing ? kCardMs : kDealerMs)) return;
    waitMs_ = 0;
    if (phase_ == Phase::Dealing) {
        continueDealing();
    } else if (dealer_.total() < 17) {
        dealer_.add(draw());
    } else {
        settle();
    }
}

void Blackjack::continueDealing() {
    PlayerHand& hand = hands_[active_];
    if (dealer_.size() < 2) {
        // Prime quattro carte: una a te e una al banco, due volte.
        (hand.cards.size() == dealer_.size() ? hand.cards : dealer_).add(draw());
    } else if (hand.cards.size() < 2) {
        hand.cards.add(draw());
    } else if (handCount_ == 1 && (hand.cards.blackjack() || dealer_.blackjack())) {
        settle();
    } else if (hand.closed || hand.cards.total() >= 21) {
        finishHand();
    } else {
        enter(Phase::Player);
    }
}

void Blackjack::finishHand() {
    if (active_ + 1 < handCount_) {
        ++active_;
        enter(Phase::Dealing);
        return;
    }
    // Se hai sballato con tutte le mani, il banco non gioca.
    for (size_t i = 0; i < handCount_; ++i) {
        if (hands_[i].cards.total() <= 21) {
            enter(Phase::Dealer);
            return;
        }
    }
    settle();
}

void Blackjack::settle() {
    int paid = 0;
    for (size_t i = 0; i < handCount_; ++i) paid += payout(hands_[i]);
    won_ = paid - bet();
    chips_ = std::min(chips_ + paid, kMaxChips);
    enter(Phase::Over);
}

int Blackjack::payout(PlayerHand& hand) const {
    const int mine = hand.cards.total();
    const int theirs = dealer_.total();
    // Un 21 con le prime due carte dopo una divisione vale come gli altri.
    const bool natural = handCount_ == 1 && hand.cards.blackjack();
    if (mine > 21) {
        hand.result = Result::Bust;
        return 0;
    }
    if (natural && !dealer_.blackjack()) {
        hand.result = Result::Blackjack;
        return hand.bet * 5 / 2;
    }
    if (theirs > 21 || mine > theirs) {
        hand.result = Result::Win;
        return hand.bet * 2;
    }
    if (mine == theirs && natural == dealer_.blackjack()) {
        hand.result = Result::Push;
        return hand.bet;
    }
    hand.result = Result::Lose;
    return 0;
}
