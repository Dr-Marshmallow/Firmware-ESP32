#include "LvglPort.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <lvgl.h>

#include "UsbChannel.h"

namespace {
TouchCorrection touchCorrection;
TouchPoint touches[2];
int touchCount = 0;

constexpr size_t kBufferLines = 40;
constexpr size_t kBufferBytes = Display::kWidth * kBufferLines * sizeof(uint16_t);

void flush(lv_display_t* lvDisplay, const lv_area_t* area, uint8_t* pixels) {
    auto* display = static_cast<Display*>(lv_display_get_user_data(lvDisplay));
    // Con due buffer LVGL disegna in uno mentre il DMA invia l'altro: prima di
    // avviare un nuovo invio, e quindi liberare il buffer precedente, si aspetta
    // la fine di quello in corso.
    display->waitDMA();
    display->pushImageDMA(area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area),
                          reinterpret_cast<const lgfx::swap565_t*>(pixels));
    lv_display_flush_ready(lvDisplay);
}

void readTouch(lv_indev_t* indev, lv_indev_data_t* data) {
    auto* display = static_cast<Display*>(lv_indev_get_user_data(indev));
    lgfx::touch_point_t points[2];
    touchCount = display->getTouch(points, 2);
    for (int i = 0; i < touchCount; ++i) {
        touches[i] = {points[i].x, points[i].y};
        touchCorrection.apply(touches[i].x, touches[i].y, display->width(), display->height());
    }
    if (touchCount > 0) {
        data->point.x = touches[0].x;
        data->point.y = touches[0].y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

uint32_t tick() { return millis(); }

void log(lv_log_level_t, const char* message) { usbSerial.print(message); }
}  // namespace

void lvglPortSetTouchCorrection(const TouchCorrection& correction) {
    touchCorrection = correction;
}

int lvglPortTouches(TouchPoint (&points)[2]) {
    points[0] = touches[0];
    points[1] = touches[1];
    return touchCount;
}

void lvglPortRotate(Display& display, uint8_t quarterTurns) {
    display.waitDMA();
    display.setRotation(quarterTurns);
    // Il pannello ruota da solo: a LVGL servono solo le nuove dimensioni.
    lv_display_set_resolution(lv_display_get_default(), display.width(), display.height());
    // Capovolgendo lo schermo le dimensioni non cambiano, ma va ridisegnato.
    lv_obj_invalidate(lv_screen_active());
}

bool lvglPortBegin(Display& display) {
    void* buffer1 = heap_caps_malloc(kBufferBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    void* buffer2 = heap_caps_malloc(kBufferBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!buffer1 || !buffer2) {
        heap_caps_free(buffer1);
        heap_caps_free(buffer2);
        return false;
    }

    lv_init();
    lv_log_register_print_cb(log);
    lv_tick_set_cb(tick);

    // Il bus SPI è dedicato al display: la transazione resta sempre aperta.
    display.startWrite();

    lv_display_t* lvDisplay = lv_display_create(Display::kWidth, Display::kHeight);
    lv_display_set_color_format(lvDisplay, LV_COLOR_FORMAT_RGB565_SWAPPED);
    lv_display_set_user_data(lvDisplay, &display);
    lv_display_set_flush_cb(lvDisplay, flush);
    lv_display_set_buffers(lvDisplay, buffer1, buffer2, kBufferBytes,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_indev_t* indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_user_data(indev, &display);
    lv_indev_set_read_cb(indev, readTouch);
    return true;
}
