#include <unity.h>

#include <algorithm>
#include <set>

#include "Blackjack.h"
#include "Minesweeper.h"
#include "Tetris.h"

namespace {
int filled(const Tetris& game) {
    int count = 0;
    for (int y = 0; y < Tetris::kRows; ++y) {
        for (int x = 0; x < Tetris::kColumns; ++x) count += game.at(x, y) != Tetris::None;
    }
    return count;
}

int leftmost(const Tetris& game) {
    int x = Tetris::kColumns;
    for (const auto& cell : game.cells()) x = std::min(x, cell.x);
    return x;
}

/// Ricomincia finché non cade il pezzo voluto.
Tetris startWith(Tetris::Piece piece) {
    for (uint32_t seed = 1;; ++seed) {
        Tetris game(seed);
        if (game.piece() == piece) return game;
    }
}
}  // namespace

void setUp() {}
void tearDown() {}

void test_every_bag_has_the_seven_pieces() {
    Tetris game(3);
    for (int bag = 0; bag < 5; ++bag) {
        std::set<int> seen;
        for (int i = 0; i < 7; ++i) {
            seen.insert(game.piece());
            for (int y = 0; y < Tetris::kRows; ++y) {
                for (int x = 0; x < Tetris::kColumns; ++x) game.setCell(x, y, Tetris::None);
            }
            game.hardDrop();
        }
        TEST_ASSERT_EQUAL(7, seen.size());
    }
}

void test_piece_stays_between_the_walls() {
    Tetris game = startWith(Tetris::T);
    while (game.moveLeft()) {
    }
    TEST_ASSERT_EQUAL(0, leftmost(game));
    while (game.moveRight()) {
    }
    TEST_ASSERT_EQUAL(Tetris::kColumns - 3, leftmost(game));
}

void test_four_rotations_return_to_the_start() {
    for (const auto piece : {Tetris::I, Tetris::T, Tetris::S, Tetris::Z, Tetris::J, Tetris::L}) {
        Tetris game = startWith(piece);
        for (int i = 0; i < 5; ++i) game.softDrop();
        const auto before = game.cells();
        for (int i = 0; i < 4; ++i) TEST_ASSERT_TRUE(game.rotate());
        auto sorted = [](Tetris::Cells cells) {
            std::set<int> places;
            for (const auto& cell : cells) places.insert(cell.y * 100 + cell.x);
            return places;
        };
        TEST_ASSERT_TRUE(sorted(before) == sorted(game.cells()));
    }
}

void test_rotation_kicks_off_the_wall() {
    Tetris game = startWith(Tetris::I);
    for (int i = 0; i < 5; ++i) game.softDrop();
    game.rotate();
    while (game.moveLeft()) {
    }
    TEST_ASSERT_TRUE(game.rotate());
    TEST_ASSERT_EQUAL(0, leftmost(game));
}

void test_piece_falls_and_locks_with_time() {
    Tetris game = startWith(Tetris::O);
    const int y = game.cells()[0].y;
    game.update(999);
    TEST_ASSERT_EQUAL(y, game.cells()[0].y);
    game.update(1);
    TEST_ASSERT_EQUAL(y + 1, game.cells()[0].y);
    while (game.softDrop()) {
    }
    game.update(Tetris::kLockMs - 1);
    TEST_ASSERT_EQUAL(0, filled(game));
    game.update(1);
    TEST_ASSERT_EQUAL(4, filled(game));
}

void test_moving_cannot_delay_the_lock_forever() {
    Tetris game = startWith(Tetris::O);
    while (game.softDrop()) {
    }
    for (int i = 0; i < 60 && filled(game) == 0; ++i) {
        i & 1 ? game.moveLeft() : game.moveRight();
        game.update(100);
    }
    TEST_ASSERT_EQUAL(4, filled(game));
}

void test_landing_cells_match_the_hard_drop() {
    Tetris game = startWith(Tetris::J);
    const auto landing = game.landingCells();
    game.hardDrop();
    for (const auto& cell : landing) TEST_ASSERT_EQUAL(Tetris::J, game.at(cell.x, cell.y));
}

void test_full_rows_disappear_and_score() {
    Tetris game = startWith(Tetris::I);
    // Quattro righe piene tranne l'ultima colonna, più una casella sopra.
    for (int y = 16; y < 20; ++y) {
        for (int x = 0; x < 9; ++x) game.setCell(x, y, Tetris::L);
    }
    game.setCell(0, 15, Tetris::S);
    for (int i = 0; i < 3; ++i) game.softDrop();
    game.rotate();
    while (game.moveRight()) {
    }
    const uint32_t before = game.score();
    game.hardDrop();
    TEST_ASSERT_EQUAL(4, game.lines());
    TEST_ASSERT_GREATER_OR_EQUAL(before + 800, game.score());
    TEST_ASSERT_EQUAL(1, filled(game));
    TEST_ASSERT_EQUAL(Tetris::S, game.at(0, 19));
}

void test_level_rises_every_ten_lines() {
    Tetris game(1);
    for (int i = 0; i < 10; ++i) {
        for (int y = 0; y < Tetris::kRows; ++y) {
            for (int x = 0; x < Tetris::kColumns; ++x) {
                game.setCell(x, y, y == 19 ? Tetris::O : Tetris::None);
            }
        }
        game.hardDrop();
    }
    TEST_ASSERT_EQUAL(10, game.lines());
    TEST_ASSERT_EQUAL(2, game.level());
}

void test_game_ends_and_restarts() {
    Tetris game(5);
    for (int i = 0; i < 200 && !game.over(); ++i) game.hardDrop();
    TEST_ASSERT_TRUE(game.over());
    const uint32_t score = game.score();
    game.hardDrop();
    game.update(5000);
    TEST_ASSERT_FALSE(game.moveLeft() || game.rotate() || game.softDrop());
    TEST_ASSERT_EQUAL(score, game.score());
    game.restart();
    TEST_ASSERT_FALSE(game.over());
    TEST_ASSERT_EQUAL(0, game.score());
    TEST_ASSERT_EQUAL(0, filled(game));
}

/// Migliaia di mosse a caso: nessuna deve uscire dal campo o bloccare il gioco.
void test_random_play_never_breaks_the_rules() {
    std::minstd_rand random(9);
    Tetris game(9);
    for (int i = 0; i < 50000; ++i) {
        switch (random() % 6) {
            case 0: game.moveLeft(); break;
            case 1: game.moveRight(); break;
            case 2: game.rotate(); break;
            case 3: game.softDrop(); break;
            case 4: game.update(300); break;
            default: if (random() % 8 == 0) game.hardDrop();
        }
        if (game.over()) {
            game.restart();
            continue;
        }
        for (const auto& cell : game.cells()) {
            TEST_ASSERT_TRUE(cell.x >= 0 && cell.x < Tetris::kColumns && cell.y < Tetris::kRows);
            TEST_ASSERT_EQUAL(Tetris::None, game.at(cell.x, cell.y));
        }
    }
}

// --- Prato fiorito -----------------------------------------------------------------------

void test_first_touch_is_always_safe() {
    for (uint32_t seed = 1; seed < 200; ++seed) {
        Minesweeper game(seed);
        game.reveal(0, 0);
        TEST_ASSERT_TRUE(game.open(1, 1));  // Attorno al primo tocco non ci sono fiori.
        TEST_ASSERT_FALSE(game.state() == Minesweeper::State::Lost);
        int flowers = 0;
        for (int i = 0; i < 64; ++i) flowers += game.flower(i % 8, i / 8);
        TEST_ASSERT_EQUAL(Minesweeper::kFlowers, flowers);
    }
}

void test_opening_every_safe_cell_wins() {
    Minesweeper game(4);
    game.reveal(3, 3);
    for (int i = 0; i < 64; ++i) {
        if (!game.flower(i % 8, i / 8)) game.reveal(i % 8, i / 8);
    }
    TEST_ASSERT_TRUE(game.state() == Minesweeper::State::Won);
    game.restart();
    TEST_ASSERT_TRUE(game.state() == Minesweeper::State::Ready);
    TEST_ASSERT_FALSE(game.open(3, 3));
}

void test_flags_protect_and_flowers_lose() {
    Minesweeper game(4);
    game.reveal(3, 3);
    int flower = 0;
    while (!game.flower(flower % 8, flower / 8)) ++flower;
    game.toggleFlag(flower % 8, flower / 8);
    TEST_ASSERT_EQUAL(Minesweeper::kFlowers - 1, game.flagsLeft());
    game.reveal(flower % 8, flower / 8);
    TEST_ASSERT_TRUE(game.state() == Minesweeper::State::Playing);
    game.toggleFlag(flower % 8, flower / 8);
    game.reveal(flower % 8, flower / 8);
    TEST_ASSERT_TRUE(game.state() == Minesweeper::State::Lost);
    game.reveal(-1, 9);  // Fuori dal prato: non succede nulla.
}

void test_touching_a_satisfied_number_opens_its_neighbours() {
    Minesweeper game(4);
    game.reveal(3, 3);
    for (int i = 0; i < 64; ++i) {
        if (game.flower(i % 8, i / 8)) game.toggleFlag(i % 8, i / 8);
    }
    for (int pass = 0; pass < 8; ++pass) {
        for (int i = 0; i < 64; ++i) {
            if (game.open(i % 8, i / 8)) game.reveal(i % 8, i / 8);
        }
    }
    TEST_ASSERT_FALSE(game.state() == Minesweeper::State::Lost);
}

// --- Blackjack ---------------------------------------------------------------------------

/// Mano con carte decise: tu, banco, tu, banco, poi le successive.
Blackjack dealt(std::initializer_list<int> ranks, int chips = 100) {
    Blackjack game(1, chips);
    std::array<Card, 12> cards{};
    size_t count = 0;
    for (const int rank : ranks) cards[count++] = {static_cast<uint8_t>(rank), Card::Spades};
    game.stack(cards.data(), count);
    game.deal();
    return game;
}

void finishDealer(Blackjack& game) {
    for (int i = 0; i < 20; ++i) game.update(Blackjack::kDealerMs);
    TEST_ASSERT_TRUE(game.phase() == Blackjack::Phase::Betting);
}

void test_aces_count_one_or_eleven() {
    Hand hand;
    hand.add({1, Card::Hearts});
    hand.add({1, Card::Clubs});
    TEST_ASSERT_EQUAL(12, hand.total());
    hand.add({9, Card::Clubs});
    TEST_ASSERT_EQUAL(21, hand.total());
    TEST_ASSERT_FALSE(hand.blackjack());
    hand.add({13, Card::Clubs});
    TEST_ASSERT_EQUAL(21, hand.total());
}

void test_blackjack_pays_three_to_two() {
    Blackjack game = dealt({1, 9, 13, 9});
    TEST_ASSERT_TRUE(game.result() == Blackjack::Result::Blackjack);
    TEST_ASSERT_EQUAL(115, game.chips());
    game = dealt({1, 1, 13, 13});
    TEST_ASSERT_TRUE(game.result() == Blackjack::Result::Push);
    TEST_ASSERT_EQUAL(100, game.chips());
    game = dealt({10, 1, 10, 13});
    TEST_ASSERT_TRUE(game.result() == Blackjack::Result::Lose);
}

void test_dealer_draws_to_seventeen() {
    Blackjack game = dealt({10, 10, 9, 2, 4, 5});
    TEST_ASSERT_TRUE(game.holeHidden());
    game.stand();
    finishDealer(game);
    TEST_ASSERT_EQUAL(21, game.dealer().total());
    TEST_ASSERT_TRUE(game.result() == Blackjack::Result::Lose);
    TEST_ASSERT_EQUAL(90, game.chips());

    game = dealt({10, 10, 8, 7});
    game.stand();
    finishDealer(game);
    TEST_ASSERT_EQUAL(2, game.dealer().size());
    TEST_ASSERT_TRUE(game.result() == Blackjack::Result::Win);
    TEST_ASSERT_EQUAL(110, game.chips());
}

void test_going_over_twenty_one_loses_at_once() {
    Blackjack game = dealt({10, 10, 6, 7, 10});
    game.hit();
    TEST_ASSERT_TRUE(game.result() == Blackjack::Result::Bust);
    TEST_ASSERT_EQUAL(90, game.chips());
}

void test_double_down_doubles_only_this_hand() {
    Blackjack game = dealt({5, 10, 6, 7, 10});
    TEST_ASSERT_TRUE(game.canDouble());
    game.doubleDown();
    finishDealer(game);
    TEST_ASSERT_EQUAL(120, game.chips());
    TEST_ASSERT_EQUAL(10, game.bet());
    // Raddoppiando e sballando si perde tutto.
    game = dealt({10, 10, 6, 7, 10});
    game.doubleDown();
    TEST_ASSERT_TRUE(game.result() == Blackjack::Result::Bust);
    TEST_ASSERT_EQUAL(80, game.chips());
}

void test_bets_stay_within_the_chips() {
    Blackjack game(1, 35);
    for (int i = 0; i < 9; ++i) game.changeBet(10);
    TEST_ASSERT_EQUAL(30, game.bet());
    for (int i = 0; i < 9; ++i) game.changeBet(-10);
    TEST_ASSERT_EQUAL(10, game.bet());
    Blackjack poor(1, 5);
    TEST_ASSERT_TRUE(poor.broke());
    poor.deal();
    TEST_ASSERT_EQUAL(Blackjack::kStartChips, poor.chips());
    TEST_ASSERT_TRUE(poor.phase() == Blackjack::Phase::Betting);
}

/// Molte mani a caso: i gettoni non diventano mai negativi e ogni mano finisce.
void test_random_hands_always_end() {
    std::minstd_rand random(2);
    Blackjack game(7, 100);
    for (int hand = 0; hand < 20000; ++hand) {
        game.changeBet(static_cast<int>(random() % 5) * 10 - 20);
        game.deal();
        while (game.phase() == Blackjack::Phase::Player) {
            switch (random() % 4) {
                case 0: game.stand(); break;
                case 1: game.doubleDown(); break;
                default: game.hit();
            }
        }
        finishDealer(game);
        TEST_ASSERT_GREATER_OR_EQUAL(0, game.chips());
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_first_touch_is_always_safe);
    RUN_TEST(test_opening_every_safe_cell_wins);
    RUN_TEST(test_flags_protect_and_flowers_lose);
    RUN_TEST(test_touching_a_satisfied_number_opens_its_neighbours);
    RUN_TEST(test_aces_count_one_or_eleven);
    RUN_TEST(test_blackjack_pays_three_to_two);
    RUN_TEST(test_dealer_draws_to_seventeen);
    RUN_TEST(test_going_over_twenty_one_loses_at_once);
    RUN_TEST(test_double_down_doubles_only_this_hand);
    RUN_TEST(test_bets_stay_within_the_chips);
    RUN_TEST(test_random_hands_always_end);
    RUN_TEST(test_every_bag_has_the_seven_pieces);
    RUN_TEST(test_piece_stays_between_the_walls);
    RUN_TEST(test_four_rotations_return_to_the_start);
    RUN_TEST(test_rotation_kicks_off_the_wall);
    RUN_TEST(test_piece_falls_and_locks_with_time);
    RUN_TEST(test_moving_cannot_delay_the_lock_forever);
    RUN_TEST(test_landing_cells_match_the_hard_drop);
    RUN_TEST(test_full_rows_disappear_and_score);
    RUN_TEST(test_level_rises_every_ten_lines);
    RUN_TEST(test_game_ends_and_restarts);
    RUN_TEST(test_random_play_never_breaks_the_rules);
    return UNITY_END();
}
