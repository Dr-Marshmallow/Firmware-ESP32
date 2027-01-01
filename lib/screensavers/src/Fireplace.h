#pragma once

#include <array>

#include "Random.h"
#include "Scene.h"
#include "ScreenSaver.h"

/**
 * Caminetto acceso.
 *
 * Il focolare è un'immagine fissa, illuminata da due lati che tremolano ognuno per
 * conto proprio. Le fiamme sono calcolate a metà risoluzione come una mappa di
 * calore, mossa da rumore che scorre verso l'alto.
 */
class Fireplace : public ScreenSaver {
public:
    explicit Fireplace(uint32_t seed);

    bool draw(const Frame& frame, uint32_t elapsedMs) override;

private:
    // Zona delle fiamme sullo schermo, in pixel, e mappa di calore a metà risoluzione.
    static constexpr int kFireLeft = 48;
    static constexpr int kFireTop = 100;
    static constexpr int kColumns = 73;
    static constexpr int kRows = 74;
    static constexpr size_t kProfileSize = 96;
    static constexpr size_t kSparkCount = 14;

    struct Spark {
        float x, y;
        float speed;
        float life;  ///< Da 1 a 0; 0 se non c'è.
        float phase;
    };

    using Profile = std::array<float, kProfileSize>;

    void updateProfile(int layer, Profile& profile) const;
    void updateHeat();
    void updateSparks(float seconds);

    void drawHearth(const Scene& scene) const;
    void drawFlames(const Scene& scene) const;
    void drawSparks(const Scene& scene) const;

    /// Intensità della luce da un lato, tra 0 e 256.
    int flicker(int side) const;

    Random random_;
    uint32_t clockMs_ = 0;
    float sparkTimer_ = 0;
    std::array<uint8_t, kColumns * kRows> heat_{};
    std::array<Spark, kSparkCount> sparks_{};
};
