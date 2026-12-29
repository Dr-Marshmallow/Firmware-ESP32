#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

/// Display ILI9341 e touch FT6336U della Freenove FNK0104B.
class Display : public lgfx::LGFX_Device {
public:
    static constexpr int32_t kWidth = 240;
    static constexpr int32_t kHeight = 320;

    Display();

    /// Accende lo schermo. Restituisce false se il controller touch non risponde.
    bool begin();

private:
    /// Sequenza di avvio ILI9341_2 usata da Freenove: quella omonima di LovyanGFX
    /// 1.3.2 non invia le curve di gamma.
    struct Panel : public lgfx::Panel_ILI9341_Base {
        const uint8_t* getInitCommands(uint8_t listno) const override;
    };

    lgfx::Bus_SPI bus_;
    Panel panel_;
    lgfx::Light_PWM light_;
    lgfx::Touch_FT5x06 touch_;
};
