#pragma once

#include <cstddef>
#include <cstdint>

/// Suono da riprodurre con l'altoparlante.
class AudioSource {
public:
    virtual ~AudioSource() = default;

    /// Scrive i prossimi campioni. Sulla scheda la chiama di continuo un altro task: non deve
    /// aspettare né usare LVGL.
    virtual void render(int16_t* samples, size_t count) = 0;
};
