#include "Aquarium.h"

#include <algorithm>
#include <cmath>

#include "Effects.h"
#include "Rgb565.h"
#include "assets/assets.h"

namespace {
/// Specie e abitudini di un pesce, dal più lontano al più vicino.
struct FishSpec {
    const Sprite* sprite;
    float scale;
    float haze;       ///< Quanto l'acqua lo vela, da 0 a 1.
    float speed;      ///< Andatura tipica, in pixel al secondo.
    float beat;       ///< Battiti di coda al secondo.
    float left, right, top, bottom;  ///< Zona in cui nuota.
    int leader;       ///< Pesce da seguire nel branco, -1 se è solitario.
    float offsetX, offsetY;          ///< Posizione nel branco.
};

// I pesci fino a kFarFishCount passano dietro alle piante.
constexpr size_t kFarFishCount = 9;
constexpr float kTopMargin = 30;  // Distanza dei pesci dal bordo alto dello schermo.
constexpr float kOut = 70;  // Margine fuori dallo schermo in cui i pesci si girano.
constexpr FishSpec kFish[] = {
    {&kChromis, 0.62f, 0.42f, 26, 2.6f, -kOut, 240 + kOut, 70, 190, -1, 0, 0},
    {&kChromis, 0.56f, 0.46f, 26, 2.8f, 0, 0, 0, 0, 0, 24, -13},
    {&kChromis, 0.60f, 0.42f, 26, 2.7f, 0, 0, 0, 0, 0, 29, 12},
    {&kChromis, 0.54f, 0.48f, 26, 2.9f, 0, 0, 0, 0, 0, 50, -3},
    {&kChromis, 0.58f, 0.44f, 26, 2.6f, 0, 0, 0, 0, 0, -22, 15},
    {&kChromis, 0.55f, 0.46f, 26, 2.8f, 0, 0, 0, 0, 0, 56, 19},
    {&kChromis, 0.57f, 0.45f, 26, 2.7f, 0, 0, 0, 0, 0, 10, 27},
    {&kYellowTang, 0.52f, 0.26f, 17, 1.3f, -kOut, 240 + kOut, 50, 175, -1, 0, 0},
    {&kRoyalGramma, 0.62f, 0.12f, 12, 1.8f, 62, 122, 236, 262, -1, 0, 0},
    {&kMoorishIdol, 0.72f, 0.12f, 15, 1.1f, -kOut, 240 + kOut, 70, 195, -1, 0, 0},
    {&kBlueTang, 0.74f, 0.06f, 23, 1.5f, -kOut, 240 + kOut, 45, 205, -1, 0, 0},
    {&kYellowTang, 0.80f, 0.04f, 18, 1.3f, -kOut, 240 + kOut, 60, 215, -1, 0, 0},
    {&kClownfish, 0.40f, 0.02f, 11, 2.1f, 128, 192, 238, 258, -1, 0, 0},
    {&kClownfish, 0.54f, 0.00f, 13, 1.9f, 112, 200, 214, 246, -1, 0, 0},
};

struct PlantSpec {
    const Sprite* sprite;
    int16_t x, y;  ///< Centro della base.
    float sway;    ///< Spostamento massimo della cima, in pixel.
    uint16_t periodMs;
    bool front;    ///< Davanti a tutti i pesci.
};

constexpr PlantSpec kPlants[] = {
    {&kSeaweed, 96, 296, 7, 5200, false},
    {&kAnemone, 160, 288, 5, 3900, false},
    {&kRedAlgae, 84, 316, 5, 4300, true},
    {&kSeaweed, 226, 332, 9, 6100, true},
};

struct Vent {
    float x, y;
};
constexpr Vent kVents[] = {{118, 292}, {34, 236}, {206, 246}};

constexpr uint32_t kHazeColor = rgb565::spread(rgb565::pack(8, 92, 150));
constexpr int kRaySlope = 88;  // Inclinazione dei raggi, in 256esimi di pixel per riga.
constexpr int kHorizon = 236;

constexpr int kImageLeft = Scene::kCenterX - kReefWidth / 2;

/// Trama dei riflessi in 256esimi di pixel: si ripete, quindi basta il resto.
constexpr int kCausticsWrap = kCausticsSize * 256 - 1;

/// Una riga della trama dei riflessi, interpolata tra le due righe più vicine.
class CausticRow {
public:
    explicit CausticRow(int v) {
        v &= kCausticsWrap;
        const int fraction = v & 255;
        const uint8_t* a = kCaustics + (v >> 8) * kCausticsSize;
        const uint8_t* b = kCaustics + (((v >> 8) + 1) % kCausticsSize) * kCausticsSize;
        for (int i = 0; i < kCausticsSize; ++i) {
            row_[i] = static_cast<uint8_t>((a[i] * (256 - fraction) + b[i] * fraction) >> 8);
        }
        row_[kCausticsSize] = row_[0];
    }

    uint32_t at(int u) const {
        u &= kCausticsWrap;
        const uint32_t fraction = u & 255;
        const uint8_t* p = row_ + (u >> 8);
        return (p[0] * (256 - fraction) + p[1] * fraction) >> 8;
    }

private:
    uint8_t row_[kCausticsSize + 1];
};

/// Colore e opacità di una figura in un punto.
struct Sample {
    uint32_t color;    ///< Disteso, vedi Rgb565.h.
    uint32_t opacity;  ///< Da 0 a 32.
};

/// Legge una figura tra i pixel, con coordinate in 256esimi.
inline Sample sample(const Sprite& sprite, int u, int v) {
    const int x = u >> 8;
    const int y = v >> 8;
    if (u < 0 || v < 0 || x >= sprite.width - 1 || y >= sprite.height - 1) return {0, 0};
    const size_t at = static_cast<size_t>(y * sprite.width + x);
    const uint8_t* a = sprite.alpha + at;
    const uint8_t* b = a + sprite.width;
    if ((a[0] | a[1] | b[0] | b[1]) == 0) return {0, 0};

    const uint32_t fx = (u & 255) >> 3;
    const uint32_t fy = (v & 255) >> 3;
    const uint32_t top = a[0] * (32 - fx) + a[1] * fx;
    const uint32_t bottom = b[0] * (32 - fx) + b[1] * fx;
    const uint32_t alpha = top * (32 - fy) + bottom * fy;  // Fino a 255 * 1024.

    const uint16_t* p = sprite.pixels + at;
    const uint16_t* q = p + sprite.width;
    const uint32_t color =
        rgb565::mix(rgb565::mix(rgb565::spread(p[0]), rgb565::spread(p[1]), fx),
                    rgb565::mix(rgb565::spread(q[0]), rgb565::spread(q[1]), fx), fy);
    return {color, (alpha + 4096) >> 13};
}
}  // namespace

Aquarium::Aquarium(uint32_t seed) : random_(seed) {
    static_assert(sizeof(kFish) / sizeof(kFish[0]) == kFishCount, "Un FishSpec per ogni pesce");
    clockMs_ = random_.next() % 600000;
    for (size_t i = 0; i < kFishCount; ++i) {
        const FishSpec& spec = kFish[i];
        Fish& fish = fish_[i];
        fish = {};
        fish.facingRight = random_.next() & 1;
        fish.x = random_.range(std::max(spec.left, 20.0f), std::min(spec.right, 220.0f));
        fish.y = random_.range(spec.top, spec.bottom);
        if (spec.leader >= 0) {
            const Fish& leader = fish_[static_cast<size_t>(spec.leader)];
            fish.facingRight = leader.facingRight;
            fish.x = leader.x + spec.offsetX;
            fish.y = leader.y + spec.offsetY;
        }
        fish.yaw = fish.facingRight ? kPi : 0;
        fish.speed = spec.speed;
        fish.swimPhase = random_.range(0, 2 * kPi);
        decide(i);
    }
    for (Speck& speck : specks_) {
        speck = {random_.range(kImageLeft, kImageLeft + kReefWidth), random_.range(0, kReefHeight),
                 random_.range(0.3f, 1.0f)};
    }
}

bool Aquarium::draw(const Frame& frame, uint32_t elapsedMs) {
    // Dopo una pausa l'animazione riprende da dove era, senza salti.
    elapsedMs = std::min<uint32_t>(elapsedMs, 120);
    clockMs_ += elapsedMs;
    const float seconds = static_cast<float>(elapsedMs) / 1000.0f;

    const Scene scene(frame);
    left_ = static_cast<float>(scene.left);
    top_ = static_cast<float>(scene.top);

    updateRays();
    for (size_t i = 0; i < kFishCount; ++i) updateFish(i, seconds);
    updateBubbles(seconds);

    drawReef(scene);
    for (size_t i = 0; i < kFarFishCount; ++i) drawFish(scene, i);
    drawPlants(scene, false);
    for (size_t i = kFarFishCount; i < kFishCount; ++i) drawFish(scene, i);
    drawPlants(scene, true);
    drawSpecks(scene, seconds);
    drawBubbles(scene);
    return true;
}

// --- Movimento ---------------------------------------------------------------------------

void Aquarium::decide(size_t index) {
    const FishSpec& spec = kFish[index];
    Fish& fish = fish_[index];
    fish.decisionTimer = random_.range(2.5f, 8.0f);
    fish.targetSpeed = spec.speed * random_.range(0.45f, 1.35f);
    fish.targetY = random_.range(std::max(spec.top, top_ + kTopMargin), spec.bottom);
    const bool onScreen = fish.x > 40 && fish.x < 200;
    if (onScreen && random_.next() % 6 == 0) fish.facingRight = !fish.facingRight;
}

void Aquarium::updateFish(size_t index, float seconds) {
    const FishSpec& spec = kFish[index];
    Fish& fish = fish_[index];

    fish.decisionTimer -= seconds;
    if (spec.leader >= 0) {
        // Nel branco ognuno insegue il proprio posto e si gira poco dopo il primo.
        const Fish& leader = fish_[static_cast<size_t>(spec.leader)];
        if (fish.facingRight == leader.facingRight) {
            fish.decisionTimer = random_.range(0.05f, 0.5f);
        } else if (fish.decisionTimer <= 0) {
            fish.facingRight = leader.facingRight;
        }
        const float ahead = (leader.x + spec.offsetX - fish.x) * (fish.facingRight ? 1 : -1);
        fish.targetSpeed = std::clamp(leader.speed + ahead * 0.5f, 6.0f, spec.speed * 2);
        fish.targetY = leader.y + spec.offsetY;
    } else {
        if (fish.decisionTimer <= 0) decide(index);
        // Chi esce dallo schermo in verticale esce anche da quello, più largo, orizzontale.
        const float extra = spec.left < 0 ? -left_ : 0;
        if (fish.x < spec.left - extra) fish.facingRight = true;
        if (fish.x > spec.right + extra) fish.facingRight = false;
    }

    fish.speed += (fish.targetSpeed - fish.speed) * std::min(1.0f, seconds * 1.2f);
    const float turn = (fish.facingRight ? kPi : 0) - fish.yaw;
    const float wantedRate = std::clamp(turn * 5.0f, -4.2f, 4.2f);
    fish.yawRate += (wantedRate - fish.yawRate) * std::min(1.0f, seconds * 9);
    fish.yaw += fish.yawRate * seconds;

    const float climb = std::clamp((fish.targetY - fish.y) * 0.35f, -fish.speed * 0.35f,
                                   fish.speed * 0.35f);
    fish.x -= std::cos(fish.yaw) * fish.speed * seconds;
    fish.y += climb * seconds;
    // Chi accelera o si gira batte la coda più in fretta.
    const float effort = 0.55f + 0.45f * fish.speed / spec.speed + 0.15f * std::fabs(fish.yawRate);
    fish.swimPhase = std::fmod(fish.swimPhase + spec.beat * effort * 2 * kPi * seconds, 2 * kPi);
}

void Aquarium::updateBubbles(float seconds) {
    bubbleTimer_ -= seconds;
    if (bubbleTimer_ <= 0) {
        // Le bolle escono a gruppi: brevi intervalli e ogni tanto una pausa.
        const bool pause = random_.next() % 5 == 0;
        bubbleTimer_ = pause ? random_.range(1.0f, 3.5f) : random_.range(0.1f, 0.5f);
        for (Bubble& bubble : bubbles_) {
            if (bubble.radius > 0) continue;
            const Vent& vent = kVents[(clockMs_ / 7000) % (sizeof(kVents) / sizeof(kVents[0]))];
            bubble = {vent.x + random_.range(-2, 2), vent.y, random_.range(0.9f, 2.6f),
                      random_.range(0, 2 * kPi)};
            break;
        }
    }
    for (Bubble& bubble : bubbles_) {
        if (bubble.radius <= 0) continue;
        bubble.y -= (26 + bubble.radius * 9) * seconds;
        bubble.radius += 0.12f * seconds;
        bubble.phase = std::fmod(bubble.phase + 5.5f * seconds, 2 * kPi);
        if (bubble.y < -6) bubble.radius = 0;
    }
}

void Aquarium::updateRays() {
    for (size_t i = 0; i < rays_.size(); ++i) {
        const float x = static_cast<float>(i);
        const float broad =
            wave(clockMs_, 17000, x * 0.031f) + wave(clockMs_, 23000, 2 - x * 0.047f);
        const float fine = wave(clockMs_, 9000, x * 0.115f) * wave(clockMs_, 13000, 1 - x * 0.073f);
        const float light = std::clamp(0.45f + 0.20f * broad + 0.22f * fine, 0.0f, 1.0f);
        rays_[i] = static_cast<uint8_t>(light * 255);
    }
}

uint8_t Aquarium::rayAt(int x, int y) const {
    const int i = x - kImageLeft + (y * kRaySlope >> 8);
    return rays_[static_cast<size_t>(std::clamp<int>(i, 0, static_cast<int>(rays_.size()) - 1))];
}

// --- Disegno -----------------------------------------------------------------------------

void Aquarium::drawReef(const Scene& scene) const {
    // Due copie della trama scorrono in direzioni diverse: dove sono entrambe chiare
    // si formano le linee di luce che si vedono sul fondo del mare.
    const auto drift = [this](uint32_t msPerPixel) {
        return static_cast<int>(uint64_t{clockMs_} * 256 / msPerPixel & kCausticsWrap);
    };
    const int firstU = drift(210);
    const int secondU = drift(150);
    const int firstV = drift(130);
    const int secondV = drift(170);
    const int left = std::max(scene.left, kImageLeft);
    const int right = std::min(scene.right, kImageLeft + kReefWidth);

    for (int y = std::max(scene.top, 0); y < kReefHeight; ++y) {
        uint16_t* out = scene.at(left, y);
        const uint16_t* color = kReefPixels + y * kReefWidth - kImageLeft;
        const uint8_t* lit = kReefLight + y * kReefWidth - kImageLeft;
        const uint8_t* ray = rays_.data() + (y * kRaySlope >> 8) - kImageLeft;
        const uint8_t* dither = kDither[y & 3];

        // I raggi si indeboliscono scendendo; anche il fondo ne conserva una parte.
        const uint32_t rayDepth = static_cast<uint32_t>(76 - y * 50 / kReefHeight);
        // Sulla sabbia la trama si schiaccia verso l'orizzonte, come in prospettiva.
        const int below = std::max(y - kHorizon, 0) + 14;
        const int stepU = 45 * 256 / (below + 24);
        const int rowV = y < kHorizon ? y * 256 : (kHorizon + 2400 / 14) * 256 - 2400 * 256 / below;
        const CausticRow first(rowV + firstV);
        const CausticRow second(rowV * 5 / 4 - secondV);
        int u = (left - Scene::kCenterX) * stepU;

        for (int x = left; x < right; ++x, ++out, u += stepU) {
            uint32_t level = 256 - rayDepth + (rayDepth * ray[x] >> 8);
            if (lit[x] > 8) {
                const uint32_t a = first.at(u + firstU);
                const uint32_t b = second.at(u - secondU);
                const uint32_t caustic = std::min<uint32_t>(std::min(a, b) * 2, 255);
                level -= level * ((255 - caustic) * lit[x] >> 8) * 105 >> 16;
            }
            const uint32_t scale = std::min<uint32_t>((level + dither[x & 3]) >> 3, 32);
            *out = rgb565::join(rgb565::scale(rgb565::spread(color[x]), scale));
        }
    }
}

void Aquarium::drawFish(const Scene& scene, size_t index) const {
    constexpr int kSegments = 18;
    constexpr float kPivot = 0.38f;  // Punto del corpo attorno a cui il pesce si gira.
    const FishSpec& spec = kFish[index];
    const Fish& fish = fish_[index];
    const Sprite& sprite = *spec.sprite;
    const float length = static_cast<float>(sprite.width) * spec.scale;
    if (fish.x < static_cast<float>(scene.left) - length ||
        fish.x > static_cast<float>(scene.right) + length) {
        return;
    }

    // La spina dorsale è una curva vista dall'alto: x sullo schermo, z verso il fondo.
    float x[kSegments + 1];
    float size[kSegments + 1];
    float light[kSegments + 1];
    float px = 0;
    float pz = 0;
    float pivotX = 0;
    float pivotZ = 0;
    const float strength = 0.75f + 0.25f * fish.speed / spec.speed;
    for (int i = 0; i <= kSegments; ++i) {
        const float s = static_cast<float>(i) / kSegments;
        const float flex = 0.07f + 0.85f * s * s;
        const float angle = fish.yaw + flex * strength * std::sin(fish.swimPhase - 4.2f * s) -
                            fish.yawRate * 0.30f * (s - kPivot);
        x[i] = px;
        size[i] = pz;
        // Il fianco rivolto verso l'alto dell'onda prende più luce.
        light[i] = 0.90f + 0.16f * std::sin(angle) * (std::cos(angle) > 0 ? 1.0f : -1.0f);
        if (s <= kPivot) {
            pivotX = px;
            pivotZ = pz;
        }
        px += std::cos(angle) * length / kSegments;
        pz += std::sin(angle) * length / kSegments;
    }
    for (int i = 0; i <= kSegments; ++i) {
        x[i] += fish.x - pivotX;
        size[i] = spec.scale / (1 + (size[i] - pivotZ) / (length * 3.2f));
    }

    const float climb = std::clamp((fish.targetY - fish.y) * 0.35f / fish.speed, -0.35f, 0.35f);
    const float slope = -climb * std::cos(fish.yaw);
    const float middle = static_cast<float>(sprite.height) * 0.5f;
    const float haze = spec.haze;

    // Prima le parti più lontane, così quando il pesce si gira quelle vicine le coprono.
    const bool tailFirst = size[kSegments] < size[0];
    for (int n = 0; n < kSegments; ++n) {
        const int i = tailFirst ? kSegments - 1 - n : n;
        const float from = x[i];
        const float to = x[i + 1];
        const float width = to - from;
        if (std::fabs(width) < 0.01f) continue;
        const int first = std::max(static_cast<int>(std::ceil(std::min(from, to) - 0.5f)), scene.left);
        const int last =
            std::min(static_cast<int>(std::ceil(std::max(from, to) - 0.5f)), scene.right);
        for (int column = first; column < last; ++column) {
            const float t = (static_cast<float>(column) + 0.5f - from) / width;
            const float zoom = size[i] + (size[i + 1] - size[i]) * t;
            const float center = fish.y + (static_cast<float>(column) - fish.x) * slope;
            const float top = center - middle * zoom;
            const int u = static_cast<int>((static_cast<float>(i) + t) *
                                           static_cast<float>(sprite.width) / kSegments * 256) -
                          128;
            const int stepV = static_cast<int>(256 / zoom);
            const int firstRow = std::max(static_cast<int>(std::floor(top)), scene.top);
            const int lastRow =
                std::min(static_cast<int>(std::ceil(top + 2 * middle * zoom)), scene.bottom);
            const float firstV = (static_cast<float>(firstRow) + 0.5f - top) / zoom;
            int v = static_cast<int>(firstV * 256) - 128;

            const float sun =
                0.88f + 0.16f * static_cast<float>(rayAt(column, static_cast<int>(center))) / 255;
            const float shade = (light[i] + (light[i + 1] - light[i]) * t) * sun * (1 - haze);
            const uint32_t own = static_cast<uint32_t>(std::clamp(shade * 32 + 0.5f, 0.0f, 32.0f));
            const uint32_t veil =
                std::min(static_cast<uint32_t>(haze * 32 + 0.5f), 32 - own);

            if (firstRow >= lastRow) continue;
            uint16_t* out = scene.at(column, firstRow);
            for (int row = firstRow; row < lastRow; ++row, v += stepV, out += scene.width) {
                const Sample s = sample(sprite, u, v);
                if (s.opacity == 0) continue;
                const uint32_t color =
                    ((s.color * own + kHazeColor * veil) >> 5) & rgb565::kMask;
                rgb565::blend(*out, color, s.opacity);
            }
        }
    }
}

void Aquarium::drawPlants(const Scene& scene, bool front) const {
    for (const PlantSpec& plant : kPlants) {
        if (plant.front != front) continue;
        const Sprite& sprite = *plant.sprite;
        const float height = static_cast<float>(sprite.height);
        const int top = plant.y - sprite.height;
        const float phase = static_cast<float>(plant.x);
        for (int row = 0; row < sprite.height; ++row) {
            const int y = top + row;
            if (y < scene.top || y >= scene.bottom) continue;
            // La base è ferma e la cima si muove di più, in leggero ritardo.
            const float h = 1 - static_cast<float>(row) / height;
            const float swing = wave(clockMs_, plant.periodMs, phase - h * 1.8f) +
                                0.35f * wave(clockMs_, plant.periodMs * 5 / 13, phase - h * 4.5f);
            const float still =
                static_cast<float>(plant.x) - static_cast<float>(sprite.width) * 0.5f;
            const float left = still + swing * plant.sway * h * std::sqrt(h);
            const int firstX = static_cast<int>(std::floor(left));
            const int offset = static_cast<int>((static_cast<float>(firstX) - left) * 256);
            const uint32_t own = 24U + rayAt(plant.x, y) / 36U;
            for (int i = 0; i <= sprite.width; ++i) {
                const int x = firstX + i;
                if (x < scene.left || x >= scene.right) continue;
                const Sample s = sample(sprite, i * 256 + offset, row * 256);
                if (s.opacity == 0) continue;
                rgb565::blend(*scene.at(x, y), rgb565::scale(s.color, own), s.opacity);
            }
        }
    }
}

void Aquarium::drawBubbles(const Scene& scene) const {
    constexpr uint32_t kRim = rgb565::spread(rgb565::pack(190, 238, 250));
    constexpr uint32_t kGlint = rgb565::spread(0xFFFF);
    for (const Bubble& bubble : bubbles_) {
        if (bubble.radius <= 0) continue;
        const float r = bubble.radius;
        const float centerX = bubble.x + std::sin(bubble.phase) * (0.6f + r * 0.5f);
        const int reach = static_cast<int>(r) + 2;
        const int cx = static_cast<int>(centerX);
        const int cy = static_cast<int>(bubble.y);
        for (int y = std::max(cy - reach, scene.top); y <= std::min(cy + reach, scene.bottom - 1);
             ++y) {
            for (int x = std::max(cx - reach, scene.left);
                 x <= std::min(cx + reach, scene.right - 1); ++x) {
                const float dx = static_cast<float>(x) + 0.5f - centerX;
                const float dy = static_cast<float>(y) + 0.5f - bubble.y;
                const float distance = std::sqrt(dx * dx + dy * dy);
                const float inside = std::clamp(r + 0.5f - distance, 0.0f, 1.0f);
                if (inside <= 0) continue;
                // Bordo luminoso, interno quasi trasparente e un riflesso in alto.
                const float rim = std::clamp(1 - std::fabs(distance - r + 0.4f), 0.0f, 1.0f);
                const float opacity = inside * (0.10f + 0.50f * rim * (0.7f - 0.3f * dy / r));
                uint16_t& pixel = *scene.at(x, y);
                rgb565::blend(pixel, kRim, static_cast<uint32_t>(opacity * 32));
                const float gx = dx + r * 0.35f;
                const float gy = dy + r * 0.40f;
                const float glint = std::clamp(1.1f - (gx * gx + gy * gy) * 1.6f / r, 0.0f, 0.9f);
                rgb565::blend(pixel, kGlint, static_cast<uint32_t>(glint * inside * 32));
            }
        }
    }
}

void Aquarium::drawSpecks(const Scene& scene, float seconds) {
    constexpr uint32_t kColor = rgb565::spread(rgb565::pack(200, 235, 235));
    for (Speck& speck : specks_) {
        speck.x += (2.5f + 2 * wave(clockMs_, 11000, speck.depth * 20)) * speck.depth * seconds;
        speck.y += (1.5f + 2 * wave(clockMs_, 8000, speck.depth * 33)) * speck.depth * seconds;
        if (speck.x >= kImageLeft + kReefWidth) speck.x -= kReefWidth;
        if (speck.x < kImageLeft) speck.x += kReefWidth;
        if (speck.y >= kReefHeight) speck.y -= kReefHeight;
        if (speck.y < 0) speck.y += kReefHeight;
        const int x = static_cast<int>(std::floor(speck.x));
        const int y = static_cast<int>(speck.y);
        if (x < scene.left || x >= scene.right || y < scene.top || y >= scene.bottom) continue;
        rgb565::blend(*scene.at(x, y), kColor,
                      static_cast<uint32_t>(speck.depth * 9));
    }
}
