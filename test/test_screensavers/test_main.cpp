#include <unity.h>

#include <algorithm>
#include <vector>

#include "GameOfLife.h"
#include "ScreenSaverRegistry.h"

namespace {
constexpr uint16_t kGuard = 0xA5C3;

/// Immagine con righe di guardia sopra e sotto, per scoprire scritture fuori dai bordi.
class GuardedFrame {
public:
    GuardedFrame(int width, int height)
        : margin_(static_cast<size_t>(width) * 8),
          pixels_(margin_ * 2 + static_cast<size_t>(width * height), 0),
          frame{pixels_.data() + margin_, width, height} {
        std::fill_n(pixels_.begin(), margin_, kGuard);
        std::fill_n(pixels_.end() - static_cast<std::ptrdiff_t>(margin_), margin_, kGuard);
    }

    bool intact() const {
        const auto isGuard = [](uint16_t p) { return p == kGuard; };
        const auto margin = static_cast<std::ptrdiff_t>(margin_);
        return std::all_of(pixels_.begin(), pixels_.begin() + margin, isGuard) &&
               std::all_of(pixels_.end() - margin, pixels_.end(), isGuard);
    }

    std::vector<uint16_t> image() const {
        return {frame.pixels, frame.pixels + frame.width * frame.height};
    }

private:
    size_t margin_;
    std::vector<uint16_t> pixels_;

public:
    Frame frame;
};

int population(const GameOfLife& life, int columns, int rows) {
    int count = 0;
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) count += life.alive(column, row);
    }
    return count;
}
}  // namespace

void setUp() {}
void tearDown() {}

void test_every_screen_saver_moves_and_stays_inside_the_frame() {
    // Anche dimensioni diverse da quelle dello schermo non devono causare errori.
    constexpr int kSizes[][2] = {{240, 320}, {100, 90}, {320, 400}};
    for (size_t i = 0; i < kScreenSaverCount; ++i) {
        for (const auto& size : kSizes) {
            GuardedFrame guarded(size[0], size[1]);
            const auto saver = kScreenSavers[i].create(static_cast<uint32_t>(i) + 7);
            TEST_ASSERT_NOT_NULL(saver.get());
            TEST_ASSERT_TRUE(saver->draw(guarded.frame, 0));
            const std::vector<uint16_t> first = guarded.image();
            // Oltre tre minuti simulati: i pesci escono, si girano e rientrano.
            for (int n = 0; n < 2000; ++n) saver->draw(guarded.frame, 100);
            TEST_ASSERT_TRUE_MESSAGE(guarded.intact(), kScreenSavers[i].name);
            TEST_ASSERT_TRUE_MESSAGE(first != guarded.image(), kScreenSavers[i].name);
        }
    }
}

void test_life_blinker_oscillates() {
    GameOfLife life(1);
    life.resize(8, 8);
    for (int column = 2; column <= 4; ++column) life.setAlive(column, 3, true);
    life.step();
    TEST_ASSERT_EQUAL(3, population(life, 8, 8));
    for (int row = 2; row <= 4; ++row) TEST_ASSERT_TRUE(life.alive(3, row));
    life.step();
    for (int column = 2; column <= 4; ++column) TEST_ASSERT_TRUE(life.alive(column, 3));
}

void test_life_glider_crosses_the_edges() {
    constexpr int kSize = 8;
    constexpr int kGlider[][2] = {{1, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};
    GameOfLife life(1);
    life.resize(kSize, kSize);
    for (const auto& cell : kGlider) life.setAlive(cell[0], cell[1], true);
    // Avanza di una cella in diagonale ogni 4 generazioni: dopo 32 torna al punto di partenza.
    for (int n = 0; n < 4 * kSize; ++n) life.step();
    TEST_ASSERT_EQUAL(5, population(life, kSize, kSize));
    for (const auto& cell : kGlider) TEST_ASSERT_TRUE(life.alive(cell[0], cell[1]));
}

void test_life_restarts_when_nothing_new_happens() {
    GuardedFrame guarded(240, 320);
    GameOfLife life(3);
    life.draw(guarded.frame, 0);
    // Si svuota il piano: la popolazione estinta deve lasciare il posto a una nuova.
    life.resize(60, 80);
    int steps = 0;
    while (population(life, 60, 80) == 0 && steps < 200) {
        life.draw(guarded.frame, GameOfLife::kStepMs);
        ++steps;
    }
    TEST_ASSERT_GREATER_THAN(300, population(life, 60, 80));
}

void test_life_keeps_its_own_pace() {
    GuardedFrame guarded(240, 320);
    GameOfLife life(3);
    life.draw(guarded.frame, 0);
    TEST_ASSERT_FALSE(life.draw(guarded.frame, GameOfLife::kStepMs / 2));
    TEST_ASSERT_TRUE(life.draw(guarded.frame, GameOfLife::kStepMs / 2));
    TEST_ASSERT_EQUAL(1, life.generation());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_every_screen_saver_moves_and_stays_inside_the_frame);
    RUN_TEST(test_life_blinker_oscillates);
    RUN_TEST(test_life_glider_crosses_the_edges);
    RUN_TEST(test_life_restarts_when_nothing_new_happens);
    RUN_TEST(test_life_keeps_its_own_pace);
    return UNITY_END();
}
