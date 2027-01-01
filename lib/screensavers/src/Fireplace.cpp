#include "Fireplace.h"

#include <algorithm>
#include <cmath>

#include "Effects.h"
#include "Rgb565.h"
#include "assets/assets.h"

namespace {
constexpr float kCenterX = 119;    // Centro del fuoco, in pixel.
constexpr float kBaseY = 240;      // Altezza da cui salgono le fiamme.
constexpr float kHalfWidth = 54;   // Metà larghezza della base.
constexpr float kFullHeight = 102; // Altezza di una fiamma piena.
constexpr float kProfileReach = 1.6f;  // Il profilo copre da -1,6 a 1,6 mezze larghezze.
constexpr int kLayers = 2;
constexpr int kImageLeft = Scene::kCenterX - kHearthWidth / 2;

/// Una lingua di fuoco: posizione e ampiezza in mezze larghezze, altezza tra 0 e 1.
struct Tongue {
    float center, width, height;
    uint16_t swayMs, pulseMs;
};
constexpr Tongue kTongues[kLayers][5] = {
    {{-0.62f, 0.20f, 0.50f, 3100, 1900},
     {-0.26f, 0.25f, 0.84f, 4300, 2300},
     {0.08f, 0.27f, 1.00f, 3700, 2900},
     {0.42f, 0.23f, 0.74f, 4700, 1700},
     {0.72f, 0.17f, 0.42f, 2900, 2100}},
    {{-0.48f, 0.19f, 0.62f, 3500, 1600},
     {-0.10f, 0.23f, 0.78f, 3900, 2600},
     {0.24f, 0.21f, 0.86f, 4100, 1800},
     {0.58f, 0.18f, 0.52f, 3300, 2400},
     {-0.80f, 0.13f, 0.30f, 2700, 2000}},
};

/// Colore del fuoco già moltiplicato per la sua opacità: si somma allo sfondo attenuato.
struct FireColor {
    uint32_t color;  ///< Disteso, vedi Rgb565.h.
    uint8_t opacity; ///< Da 0 a 32.
};

using FirePalette = std::array<FireColor, 64>;

FirePalette makePalette() {
    struct Stop {
        float at, r, g, b;
    };
    constexpr Stop kStops[] = {{0.00f, 0, 0, 0},        {0.16f, 58, 9, 2},
                               {0.36f, 190, 48, 6},     {0.56f, 250, 112, 18},
                               {0.78f, 255, 184, 62},   {1.00f, 255, 240, 176}};
    FirePalette palette{};
    size_t stop = 0;
    for (size_t i = 0; i < palette.size(); ++i) {
        const float at = static_cast<float>(i) / static_cast<float>(palette.size() - 1);
        while (at > kStops[stop + 1].at) ++stop;
        const Stop& a = kStops[stop];
        const Stop& b = kStops[stop + 1];
        const float t = (at - a.at) / (b.at - a.at);
        const float r = a.r + (b.r - a.r) * t;
        const auto channel = [t](float from, float to) {
            return static_cast<uint8_t>(from + (to - from) * t);
        };
        // Il rosso è il componente più forte: con questa opacità la somma non trabocca.
        const auto opacity = static_cast<uint8_t>(std::min(std::ceil(r / 8) + 1, 32.0f));
        palette[i] = {rgb565::spread(rgb565::pack(channel(a.r, b.r), channel(a.g, b.g),
                                                  channel(a.b, b.b))),
                      i == 0 ? uint8_t{0} : opacity};
    }
    return palette;
}

const FirePalette kPalette = makePalette();

/// Aggiunge a un pixel il fuoco di intensità `heat`, tra 0 e 255.
inline void burn(uint16_t& pixel, uint32_t heat) {
    const FireColor& fire = kPalette[heat >> 2];
    if (fire.opacity == 0) return;
    const uint32_t behind = rgb565::scale(rgb565::spread(pixel), 32U - fire.opacity);
    pixel = rgb565::join(behind + fire.color);
}

/// Come burn(), ma non scurisce mai: una scintilla davanti alle fiamme non si vede.
inline void glint(uint16_t& pixel, uint32_t heat) {
    constexpr uint16_t kGreen = 0x07E0;
    uint16_t lit = pixel;
    burn(lit, heat);
    if ((lit & kGreen) > (pixel & kGreen)) pixel = lit;
}

/// Rumore tra 0 e 255 in un punto, con coordinate in 256esimi. Si ripete all'infinito.
inline int turbulence(int u, int v) {
    constexpr int kWrap = kTurbulenceSize - 1;
    const int x = u >> 8 & kWrap;
    const int y = v >> 8 & kWrap;
    const int fx = u & 255;
    const int fy = v & 255;
    const uint8_t* a = kTurbulence + y * kTurbulenceSize;
    const uint8_t* b = kTurbulence + ((y + 1) & kWrap) * kTurbulenceSize;
    const int next = (x + 1) & kWrap;
    const int top = a[x] * (256 - fx) + a[next] * fx;
    const int bottom = b[x] * (256 - fx) + b[next] * fx;
    return (top * (256 - fy) + bottom * fy) >> 16;
}

/// Spostamento nel rumore dopo `clockMs`, in 256esimi.
int scroll(uint32_t clockMs, uint32_t texelsPerSecond) {
    const uint64_t distance = uint64_t{clockMs} * texelsPerSecond * 256 / 1000;
    return static_cast<int>(distance % (kTurbulenceSize * 256));
}
}  // namespace

Fireplace::Fireplace(uint32_t seed) : random_(seed) { clockMs_ = random_.next() % 600000; }

bool Fireplace::draw(const Frame& frame, uint32_t elapsedMs) {
    // Dopo una pausa l'animazione riprende da dove era, senza salti.
    elapsedMs = std::min<uint32_t>(elapsedMs, 120);
    clockMs_ += elapsedMs;
    updateHeat();
    updateSparks(static_cast<float>(elapsedMs) / 1000.0f);

    const Scene scene(frame);
    drawHearth(scene);
    drawFlames(scene);
    drawSparks(scene);
    return true;
}

int Fireplace::flicker(int side) const {
    // Un tremolio rapido e leggero sopra a uno lento.
    const int fast = turbulence(scroll(clockMs_, 9), side * 40 * 256);
    const int slow = turbulence(scroll(clockMs_, 2), (side * 40 + 20) * 256);
    return 176 + fast * 44 / 255 + slow * 36 / 255;
}

// --- Fiamme ------------------------------------------------------------------------------

void Fireplace::updateProfile(int layer, Profile& profile) const {
    // Altezza delle fiamme lungo la base: la somma delle lingue, che oscillano e pulsano.
    profile.fill(0);
    for (const Tongue& tongue : kTongues[layer]) {
        const float phase = tongue.center * 9;
        const float center = tongue.center + 0.09f * wave(clockMs_, tongue.swayMs, phase);
        const float pulse = 0.14f * wave(clockMs_, tongue.pulseMs, phase) +
                            0.10f * wave(clockMs_, tongue.pulseMs * 3 / 7, phase);
        const float height = tongue.height * (0.80f + pulse);
        for (size_t i = 0; i < kProfileSize; ++i) {
            const float u =
                (static_cast<float>(i) / (kProfileSize - 1) * 2 - 1) * kProfileReach - center;
            const float shape = u / tongue.width;
            const float value = height / (1 + shape * shape * shape * shape);
            profile[i] = std::max(profile[i], value);
        }
    }
}

void Fireplace::updateHeat() {
    heat_.fill(0);
    for (int layer = 0; layer < kLayers; ++layer) {
        Profile profile;
        updateProfile(layer, profile);
        // Le fiamme dietro sono più scure e lente di quelle davanti.
        const float strength = layer == 0 ? 0.80f : 1.0f;
        const int seed = layer * 61 * 256;
        const int bend = scroll(clockMs_, layer == 0 ? 26 : 31);
        const int detail = scroll(clockMs_, layer == 0 ? 47 : 56);

        for (int row = 0; row < kRows; ++row) {
            const float y = static_cast<float>(kFireTop + row * 2);
            const float h = (kBaseY - y) / kFullHeight;
            const float swing = 0.16f + 0.62f * std::max(h, 0.0f);
            const float roughness = 0.38f + 0.75f * std::max(h, 0.0f);
            // Vicino alla legna la fiamma è quasi trasparente.
            const float base = std::clamp((h + 0.10f) * 5.0f, 0.0f, 1.0f);
            for (int column = 0; column < kColumns; ++column) {
                const int bendNoise = turbulence(column * 130 + seed, row * 105 + bend);
                const float x = static_cast<float>(kFireLeft + column * 2);
                const float u = (x - kCenterX) / kHalfWidth +
                                (static_cast<float>(bendNoise) / 255 - 0.5f) * swing;
                const float at = (u / kProfileReach + 1) * 0.5f * (kProfileSize - 1);
                if (at < 0 || at >= kProfileSize - 1) continue;
                const auto i = static_cast<size_t>(at);
                const float height = profile[i] + (profile[i + 1] - profile[i]) *
                                                      (at - static_cast<float>(i));
                if (height < 0.03f) continue;

                const int fine =
                    turbulence(column * 400 + bendNoise * 14 + seed, row * 190 + detail);
                const float noise = static_cast<float>(fine) / 255 - 0.5f;
                const float body = 1 - h / height + noise * roughness * 1.7f;
                if (body <= 0) continue;
                // Creste sottili e luminose, come veli di gas visti di taglio.
                const float ridge = 1 - std::fabs(noise) * 2;
                const float core = std::min(body * 1.45f, 1.0f);
                const float heat = core * (0.50f + 0.50f * ridge * ridge) * base * strength;
                uint8_t& cell = heat_[static_cast<size_t>(row * kColumns + column)];
                // I due strati si sommano senza superare il massimo.
                const float sum = heat + static_cast<float>(cell) / 255 * (1 - heat * 0.75f);
                cell = static_cast<uint8_t>(std::min(sum, 1.0f) * 255);
            }
        }
    }
}

void Fireplace::drawFlames(const Scene& scene) const {
    const int top = std::max(kFireTop, scene.top);
    const int bottom = std::min(kFireTop + (kRows - 1) * 2, scene.bottom);
    const int left = std::max(kFireLeft, scene.left);
    const int right = std::min(kFireLeft + (kColumns - 1) * 2, scene.right);
    for (int y = top; y < bottom; ++y) {
        const uint8_t* a = heat_.data() + (y - kFireTop) / 2 * kColumns;
        const uint8_t* b = (y - kFireTop) & 1 ? a + kColumns : a;
        const uint8_t* front = kHearthFront + y * kHearthWidth - kImageLeft;
        const uint8_t* dither = kDither[y & 3];
        uint16_t* out = scene.at(left, y);
        for (int x = left; x < right; ++x, ++out) {
            const int column = (x - kFireLeft) / 2;
            const int next = column + ((x - kFireLeft) & 1);
            uint32_t heat = (a[column] + a[next] + b[column] + b[next] + 2U) >> 2;
            if (heat == 0) continue;
            heat = heat * (255U - front[x]) / 255;
            if (heat == 0) continue;
            heat = std::min<uint32_t>(heat + (dither[x & 3] >> 1), 255);
            burn(*out, heat);
        }
    }
}

// --- Focolare e scintille ----------------------------------------------------------------

void Fireplace::drawHearth(const Scene& scene) const {
    const int left = std::max(scene.left, kImageLeft);
    const int right = std::min(scene.right, kImageLeft + kHearthWidth);
    const int rightLight = flicker(0);
    const int leftLight = flicker(1);
    const int breath = scroll(clockMs_, 5);

    for (int y = std::max(scene.top, 0); y < kHearthHeight; ++y) {
        uint16_t* out = scene.at(left, y);
        const uint16_t* color = kHearthPixels + y * kHearthWidth - kImageLeft;
        const uint8_t* side = kHearthSide + y * kHearthWidth - kImageLeft;
        const uint8_t* embers = kHearthEmbers + y * kHearthWidth - kImageLeft;
        const uint8_t* dither = kDither[y & 3];
        for (int x = left; x < right; ++x, ++out) {
            const int light = rightLight + ((leftLight - rightLight) * side[x] >> 8);
            const auto level = static_cast<uint32_t>(light + dither[x & 3]) >> 3;
            *out = rgb565::join(
                rgb565::scale(rgb565::spread(color[x]), std::min<uint32_t>(level, 32)));
            if (embers[x] > 6) {
                // Le braci si ravvivano e si spengono a chiazze.
                const int pulse = 95 + turbulence(x * 150 + breath, y * 150 - breath) * 160 / 255;
                burn(*out, static_cast<uint32_t>(embers[x] * pulse >> 8) * 190 >> 8);
            }
        }
    }
}

void Fireplace::updateSparks(float seconds) {
    sparkTimer_ -= seconds;
    if (sparkTimer_ <= 0) {
        // Qualche scintilla isolata e, ogni tanto, uno scoppiettio.
        const bool crackle = random_.next() % 7 == 0;
        sparkTimer_ = crackle ? random_.range(1.0f, 3.0f) : random_.range(0.25f, 1.1f);
        int count = crackle ? 6 : 1;
        const float x = kCenterX + random_.range(-34, 34);
        for (Spark& spark : sparks_) {
            if (count == 0) break;
            if (spark.life > 0) continue;
            spark = {x + random_.range(-5, 5), kBaseY - random_.range(10, 40),
                     random_.range(35, 85), 1, random_.range(0, 2 * kPi)};
            --count;
        }
    }
    for (Spark& spark : sparks_) {
        if (spark.life <= 0) continue;
        spark.life -= seconds * 0.75f;
        spark.y -= spark.speed * seconds;
        spark.x += 16 * std::sin(spark.phase + spark.life * 9) * seconds;
        spark.speed *= 1 - 0.35f * seconds;
    }
}

void Fireplace::drawSparks(const Scene& scene) const {
    for (const Spark& spark : sparks_) {
        if (spark.life <= 0) continue;
        const int x = static_cast<int>(spark.x);
        const int y = static_cast<int>(spark.y);
        if (x <= scene.left || x >= scene.right - 1 || y <= scene.top || y >= scene.bottom - 1) {
            continue;
        }
        const auto heat = static_cast<uint32_t>(std::min(spark.life * 1.6f, 1.0f) * 235);
        uint16_t* pixel = scene.at(x, y);
        // Salendo nella canna fumaria le scintille spariscono dietro alla facciata.
        const int column = x - kImageLeft;
        if (y >= 0 && column >= 0 && column < kHearthWidth &&
            kHearthFront[y * kHearthWidth + column] > 230) {
            continue;
        }
        glint(pixel[0], heat);
        for (const int neighbour : {-1, 1, -scene.width, scene.width}) {
            glint(pixel[neighbour], heat / 3);
        }
    }
}
