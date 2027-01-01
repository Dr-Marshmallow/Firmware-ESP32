// Generato da tools/screensaver_art/generate.py: non modificare a mano.
#pragma once

#include "../Sprite.h"

constexpr int kReefWidth = 320;
constexpr int kReefHeight = 320;
constexpr int kCausticsSize = 64;
extern const uint16_t kReefPixels[102400];  ///< Colori in piena luce.
extern const uint8_t kReefLight[102400];    ///< Quanto si vedono i riflessi.
extern const uint8_t kCaustics[4096];      ///< Trama dei riflessi.

constexpr int kHearthWidth = 320;
constexpr int kHearthHeight = 320;
constexpr int kTurbulenceSize = 128;
extern const uint16_t kHearthPixels[102400];  ///< Colori in piena luce.
extern const uint8_t kHearthSide[102400];     ///< Quanta luce viene da sinistra.
extern const uint8_t kHearthEmbers[102400];   ///< Braci e crepe incandescenti.
extern const uint8_t kHearthFront[102400];    ///< Ciò che copre le fiamme.
extern const uint8_t kTurbulence[16384];    ///< Rumore ripetibile.

extern const Sprite kClownfish;
extern const Sprite kBlueTang;
extern const Sprite kYellowTang;
extern const Sprite kMoorishIdol;
extern const Sprite kRoyalGramma;
extern const Sprite kChromis;
extern const Sprite kSeaweed;
extern const Sprite kRedAlgae;
extern const Sprite kAnemone;
