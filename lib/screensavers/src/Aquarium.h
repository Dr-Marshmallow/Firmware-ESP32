#pragma once

#include <array>

#include "Random.h"
#include "Scene.h"
#include "ScreenSaver.h"
#include "Sprite.h"

/**
 * Acquario tropicale.
 *
 * Il fondale è un'immagine fissa, su cui la luce filtrata dall'acqua si muove. Le
 * figure sono viste di lato: i pesci vengono piegati lungo il corpo per nuotare e
 * girarsi, le piante ondeggiano riga per riga.
 */
class Aquarium : public ScreenSaver {
public:
    explicit Aquarium(uint32_t seed);

    bool draw(const Frame& frame, uint32_t elapsedMs) override;

private:
    static constexpr size_t kFishCount = 14;
    static constexpr size_t kBubbleCount = 22;
    static constexpr size_t kSpeckCount = 34;

    struct Fish {
        float x, y;           ///< Centro del corpo, in pixel.
        float speed;          ///< Pixel al secondo.
        float targetSpeed;    ///< Velocità a cui tende.
        float targetY;        ///< Quota verso cui nuota.
        float yaw;            ///< 0 guarda a sinistra, pi greco a destra.
        float yawRate;        ///< Radianti al secondo.
        bool facingRight;     ///< Direzione scelta: `yaw` la raggiunge girandosi.
        float swimPhase;      ///< Fase del battito della coda.
        float decisionTimer;  ///< Secondi alla prossima decisione.
    };

    struct Bubble {
        float x, y;
        float radius;  ///< 0 se non c'è.
        float phase;
    };

    struct Speck {
        float x, y;
        float depth;
    };

    void decide(size_t index);
    void updateFish(size_t index, float seconds);
    void updateBubbles(float seconds);
    void updateRays();

    void drawReef(const Scene& scene) const;
    void drawFish(const Scene& scene, size_t index) const;
    void drawPlants(const Scene& scene, bool front) const;
    void drawBubbles(const Scene& scene) const;
    void drawSpecks(const Scene& scene, float seconds);

    /// Luce dei raggi di sole in un punto, tra 0 e 255.
    uint8_t rayAt(int x, int y) const;

    Random random_;
    uint32_t clockMs_ = 0;
    float left_ = 0;  ///< Bordi dello schermo nella scena.
    float top_ = 0;
    float bubbleTimer_ = 0;
    std::array<Fish, kFishCount> fish_;
    std::array<Bubble, kBubbleCount> bubbles_{};
    std::array<Speck, kSpeckCount> specks_;
    std::array<uint8_t, 432> rays_{};  ///< Raggi lungo la superficie.
};
