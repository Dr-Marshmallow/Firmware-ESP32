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
    Card takeLast() { return cards_[--size_]; }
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
 * ferma a 17, il blackjack paga 3 a 2. Una coppia si può dividere una volta in due mani, ognuna
 * con la stessa puntata; agli assi divisi spetta una sola carta.
 */
class Blackjack {
public:
    static constexpr int kStartChips = 100;
    static constexpr int kBetStep = 10;
    static constexpr int kMaxChips = 1000000;
    static constexpr size_t kMaxHands = 2;
    static constexpr uint32_t kCardMs = 400;    ///< Attesa dopo ogni carta distribuita.
    static constexpr uint32_t kDealerMs = 800;  ///< Attesa tra una mossa del banco e l'altra.

    enum class Phase : uint8_t {
        Betting,  ///< Tavolo vuoto: si sceglie la puntata.
        Dealing,  ///< È appena arrivata una carta, o sta per arrivare.
        Player,
        Dealer,
        Over,  ///< Le carte restano sul tavolo fino a nextHand().
    };
    enum class Result : uint8_t { None, Win, Blackjack, Push, Lose, Bust };

    Blackjack(uint32_t seed, int chips);

    // Comandi: fuori dal proprio momento non fanno nulla.
    void changeBet(int delta);
    void deal();  ///< Inizia una mano; senza gettoni ne dà di nuovi.
    void hit();
    void stand();
    void doubleDown();  ///< Raddoppia la puntata, prende una carta e si ferma.
    void split();       ///< Divide la coppia in due mani.
    void nextHand();    ///< Toglie le carte dal tavolo e torna alla puntata.

    void update(uint32_t elapsedMs);

    Phase phase() const { return phase_; }
    int chips() const { return chips_; }  ///< Escluse le puntate in gioco.
    int bet() const;                      ///< Somma delle puntate in gioco, o quella scelta.
    int won() const { return won_; }      ///< Gettoni guadagnati o persi con l'ultima mano.
    bool broke() const { return phase_ == Phase::Betting && chips_ < kBetStep; }
    bool canDouble() const;
    bool canSplit() const;

    size_t handCount() const { return handCount_; }
    size_t activeHand() const { return active_; }
    const Hand& player(size_t index = 0) const { return hands_[index].cards; }
    Result result(size_t index = 0) const { return hands_[index].result; }
    const Hand& dealer() const { return dealer_; }
    /// Seconda carta del banco coperta.
    bool holeHidden() const { return phase_ == Phase::Dealing || phase_ == Phase::Player; }

    /// Prepara le prossime carte: serve ai test.
    void stack(const Card* cards, size_t count);

private:
    struct PlayerHand {
        Hand cards;
        int bet = 0;
        Result result = Result::None;
        bool closed = false;  ///< Non può più ricevere carte.
    };

    Card draw();
    void clearTable();
    void enter(Phase phase);
    void continueDealing();
    void finishHand();
    void settle();
    int payout(PlayerHand& hand) const;

    std::minstd_rand random_;
    std::array<Card, 52> deck_{};
    size_t drawn_ = 0;
    bool stacked_ = false;

    std::array<PlayerHand, kMaxHands> hands_{};
    size_t handCount_ = 1;
    size_t active_ = 0;
    Hand dealer_;
    Phase phase_ = Phase::Betting;
    int chips_;
    int baseBet_ = kBetStep;  ///< Puntata scelta per ogni mano.
    int won_ = 0;
    uint32_t waitMs_ = 0;
};
