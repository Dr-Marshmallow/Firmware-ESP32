#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>

/// Una carta: valore da 1 (asso) a 13 (re).
struct Card {
    enum Suit : uint8_t { Hearts, Diamonds, Clubs, Spades };
    uint8_t rank;
    Suit suit;
};

/// Carte in mano a un giocatore.
class Hand {
public:
    /// Con un mazzo solo, 11 carte non superano 21: con una in più si sballa di certo.
    static constexpr size_t kMaxCards = 12;

    void clear() { size_ = 0; }
    void add(Card card) {
        if (size_ < kMaxCards) cards_[size_++] = card;
    }
    size_t size() const { return size_; }
    const Card& operator[](size_t i) const { return cards_[i]; }

    /// Punteggio migliore: l'asso vale 11 finché non fa sballare.
    int total() const;
    bool blackjack() const { return size_ == 2 && total() == 21; }

private:
    std::array<Card, kMaxCards> cards_{};
    size_t size_ = 0;
};

/**
 * Regole del blackjack con gettoni finti: un mazzo rimescolato a ogni mano, il banco si
 * ferma a 17, il blackjack paga 3 a 2. Non si possono dividere le coppie.
 */
class Blackjack {
public:
    static constexpr int kStartChips = 100;
    static constexpr int kBetStep = 10;
    static constexpr int kMaxChips = 1000000;
    static constexpr uint32_t kDealerMs = 700;  ///< Attesa tra una carta del banco e l'altra.

    enum class Phase : uint8_t { Betting, Player, Dealer };
    enum class Result : uint8_t { None, Win, Blackjack, Push, Lose, Bust };

    Blackjack(uint32_t seed, int chips);

    // Comandi: fuori dal proprio momento non fanno nulla.
    void changeBet(int delta);
    void deal();  ///< Inizia una mano; senza gettoni ne dà di nuovi.
    void hit();
    void stand();
    void doubleDown();  ///< Raddoppia la puntata, prende una carta e si ferma.

    void update(uint32_t elapsedMs);

    Phase phase() const { return phase_; }
    Result result() const { return result_; }  ///< Dell'ultima mano.
    int chips() const { return chips_; }       ///< Esclusa la puntata in gioco.
    int bet() const { return bet_; }
    bool broke() const { return phase_ == Phase::Betting && chips_ < kBetStep; }
    bool canDouble() const {
        return phase_ == Phase::Player && player_.size() == 2 && chips_ >= bet_;
    }
    const Hand& player() const { return player_; }
    const Hand& dealer() const { return dealer_; }
    bool holeHidden() const { return phase_ == Phase::Player; }  ///< Seconda carta coperta.

    /// Prepara le prossime carte: serve ai test.
    void stack(const Card* cards, size_t count);

private:
    Card draw();
    void begin();
    void settle();
    void finish(Result result, int payout);

    std::minstd_rand random_;
    std::array<Card, 52> deck_{};
    size_t drawn_ = 0;
    bool stacked_ = false;

    Hand player_, dealer_;
    Phase phase_ = Phase::Betting;
    Result result_ = Result::None;
    int chips_;
    int bet_ = kBetStep;
    int baseBet_ = kBetStep;  ///< Puntata scelta, prima di un eventuale raddoppio.
    uint32_t waitMs_ = 0;
};
