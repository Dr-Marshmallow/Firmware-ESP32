#include "SoundMeterApp.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "Draw.h"
#include "UiLayout.h"

namespace {
constexpr int kPlotMin = 30;
constexpr int kPlotMax = 110;
constexpr int kPlotStep = 20;
constexpr int32_t kAxisWidth = 28;
constexpr int32_t kAxisHeight = 24;
constexpr int32_t kPlotTop = 8;  ///< Mezza riga di testo: le etichette sono centrate sulle linee.
constexpr int kBarSeconds = 5;

struct Range {
    int below;
    const char* name;
};
constexpr Range kRanges[] = {{40, "Silenzio"},
                             {55, "Tranquillo"},
                             {70, "Voci normali"},
                             {85, "Rumoroso"},
                             {1000, "Molto forte"}};

const char* describe(int decibels) {
    return std::find_if(std::begin(kRanges), std::end(kRanges) - 1, [decibels](const Range& range) {
               return decibels < range.below;
           })->name;
}

int rounded(float level) { return static_cast<int>(std::lround(level)); }

}  // namespace

void SoundMeterApp::onStart(lv_obj_t* parent) {
    lv_obj_set_scrollable(parent, false);
    if (!hal_.startMicrophone()) {
        lv_obj_t* label = lv_label_create(parent);
        lv_label_set_text(label, "Il microfono della scheda non risponde");
        lv_obj_set_width(label, lv_pct(90));
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(label);
        return;
    }
    meter_ = std::make_unique<SoundMeter>(Hal::kMicrophoneFullScale);
    view_ = ui::skin().createSoundView(parent);
    lv_obj_update_layout(parent);
    addAxes();
    lv_obj_add_event_cb(
        view_.plot,
        [](lv_event_t* event) {
            static_cast<SoundMeterApp*>(lv_event_get_user_data(event))
                ->drawPlot(lv_event_get_layer(event));
        },
        LV_EVENT_DRAW_MAIN, this);
}

void SoundMeterApp::addAxes() {
    const ui::Skin& skin = ui::skin();
    const int32_t width = lv_obj_get_content_width(view_.plot);
    const int32_t height = lv_obj_get_content_height(view_.plot);
    const int32_t plotWidth = width - kAxisWidth;
    const int32_t plotHeight = height - kAxisHeight - kPlotTop;
    const int32_t lineHeight = lv_font_get_line_height(skin.fonts.small);
    constexpr int kRows = (kPlotMax - kPlotMin) / kPlotStep;
    for (int i = 0; i <= kRows; ++i) {
        lv_obj_t* label = ui::createLabel(view_.plot, "", skin.fonts.small, skin.colors.text);
        lv_label_set_text_fmt(label, "%d", kPlotMax - i * kPlotStep);
        lv_obj_set_width(label, kAxisWidth - 4);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(label, 0, kPlotTop + plotHeight * i / kRows - lineHeight / 2);
    }
    static constexpr const char* kTimes[] = {"-3 min", "-2", "-1", "ora"};
    for (int i = 0; i < 4; ++i) {
        lv_obj_t* label =
            ui::createLabel(view_.plot, kTimes[i], skin.fonts.small, skin.colors.text);
        lv_obj_update_layout(label);
        const int32_t labelWidth = lv_obj_get_width(label);
        const int32_t x = kAxisWidth + plotWidth * i / 3 - labelWidth / 2;
        lv_obj_set_pos(label, std::min(x, width - labelWidth), height - lineHeight);
    }
}

void SoundMeterApp::drawPlot(lv_layer_t* layer) const {
    const ui::Skin& skin = ui::skin();
    lv_area_t area;
    lv_obj_get_content_coords(view_.plot, &area);
    area.x1 += kAxisWidth;
    area.y1 += kPlotTop;
    area.y2 -= kAxisHeight;
    const int32_t width = lv_area_get_width(&area);
    const int32_t height = lv_area_get_height(&area);
    for (int value = kPlotMin; value <= kPlotMax; value += kPlotStep) {
        const int32_t y = area.y2 - height * (value - kPlotMin) / (kPlotMax - kPlotMin);
        ui::drawBox(layer, {area.x1, y, area.x2, y}, skin.colors.line);
    }

    // L'ultimo secondo sta sul bordo destro, i precedenti scorrono verso sinistra.
    const auto size = static_cast<int>(meter_->historySize());
    constexpr int kSeconds = SoundMeter::kHistorySeconds;
    const auto yOf = [&](float level) {
        const float clamped = std::clamp(level, static_cast<float>(kPlotMin),
                                         static_cast<float>(kPlotMax));
        return static_cast<float>(area.y2) -
               static_cast<float>(height) * (clamped - kPlotMin) / (kPlotMax - kPlotMin);
    };
    if (skin.barPlot()) {
        constexpr int kBars = kSeconds / kBarSeconds;
        for (int bar = 0; bar < kBars && bar * kBarSeconds < size; ++bar) {
            float level = 0;
            for (int i = bar * kBarSeconds; i < std::min((bar + 1) * kBarSeconds, size); ++i) {
                level = std::max(level, meter_->history(static_cast<size_t>(size - 1 - i)));
            }
            const int32_t right = area.x2 - width * bar / kBars;
            const int32_t left = area.x2 - width * (bar + 1) / kBars + 2;
            ui::drawBox(layer, {left, static_cast<int32_t>(yOf(level)), right, area.y2},
                        skin.levelColor(ui::soundLevel(rounded(level))));
        }
        return;
    }
    const auto xOf = [&](int index) {
        return static_cast<float>(area.x2) -
               static_cast<float>(width * (size - 1 - index)) / static_cast<float>(kSeconds - 1);
    };
    for (int i = 1; i < size; ++i) {
        ui::drawLine(layer, xOf(i - 1), yOf(meter_->history(static_cast<size_t>(i - 1))), xOf(i),
                     yOf(meter_->history(static_cast<size_t>(i))), skin.accent(), 2);
    }
}

void SoundMeterApp::onTick(uint32_t) {
    if (!meter_) return;
    int32_t samples[256];
    // Al massimo un decimo di secondo alla volta, per non fermare l'interfaccia.
    for (int i = 0; i < 20; ++i) {
        const size_t count = hal_.readMicrophone(samples, std::size(samples));
        meter_->add(samples, count);
        if (count < std::size(samples)) break;
    }
    if (currentRevision_ != meter_->currentRevision()) showLevel();
    if (historyRevision_ != meter_->historyRevision()) showHistory();
}

void SoundMeterApp::onStop() {
    if (meter_) hal_.stopMicrophone();
}

void SoundMeterApp::showLevel() {
    currentRevision_ = meter_->currentRevision();
    const int decibels = rounded(meter_->current());
    ui::skin().showSound(view_, decibels, describe(decibels));
}

void SoundMeterApp::showHistory() {
    historyRevision_ = meter_->historyRevision();
    const size_t size = meter_->historySize();
    lv_obj_invalidate(view_.plot);

    float low = meter_->history(0);
    float high = low;
    for (size_t i = 1; i < size; ++i) {
        low = std::min(low, meter_->history(i));
        high = std::max(high, meter_->history(i));
    }
    ui::skin().showSoundRange(view_, rounded(low), rounded(high));
}
