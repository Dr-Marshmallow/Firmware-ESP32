#include "SoundMeterApp.h"

#include <algorithm>
#include <cmath>

#include "UiFonts.h"
#include "UiLayout.h"

namespace {
constexpr int32_t kChartMin = 30;
constexpr int32_t kChartMax = 110;
constexpr int32_t kChartStep = 20;
constexpr int32_t kAxisWidth = 28;
constexpr int32_t kAxisHeight = 20;
constexpr int32_t kHeadWidth = 104;   ///< Del valore, in orizzontale.
constexpr int32_t kHeadHeight = 78;   ///< Del valore, in verticale.
constexpr int32_t kSummaryHeight = 20;

struct Range {
    float below;
    const char* name;
    lv_palette_t color;
};
constexpr Range kRanges[] = {
    {40, "Silenzio", LV_PALETTE_GREEN},
    {55, "Tranquillo", LV_PALETTE_GREEN},
    {70, "Voci normali", LV_PALETTE_LIGHT_GREEN},
    {85, "Rumoroso", LV_PALETTE_AMBER},
    {1000, "Molto forte", LV_PALETTE_RED},
};

const Range& rangeOf(float level) {
    return *std::find_if(std::begin(kRanges), std::end(kRanges) - 1,
                         [level](const Range& range) { return level < range.below; });
}

int rounded(float level) { return static_cast<int>(std::lround(level)); }

lv_obj_t* createLabel(lv_obj_t* parent, const char* text, const lv_font_t* font) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    return label;
}
}  // namespace

void SoundMeterApp::onStart(lv_obj_t* parent) {
    lv_obj_set_scrollable(parent, false);
    lv_obj_set_style_pad_all(parent, 8, 0);
    if (!hal_.startMicrophone()) {
        lv_obj_t* label = createLabel(parent, "Il microfono della scheda non risponde", &ui_font_14);
        lv_obj_set_width(label, lv_pct(90));
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(label);
        return;
    }
    meter_ = std::make_unique<SoundMeter>(Hal::kMicrophoneFullScale);

    lv_obj_update_layout(parent);
    const bool landscape = ui::isLandscape();
    const int32_t width = lv_obj_get_content_width(parent);
    const int32_t height = lv_obj_get_content_height(parent);

    lv_obj_t* head = lv_obj_create(parent);
    lv_obj_remove_style_all(head);
    lv_obj_set_size(head, landscape ? kHeadWidth : width, landscape ? height : kHeadHeight);
    level_ = createLabel(head, "--", &lv_font_montserrat_48);
    unit_ = createLabel(head, "dB", &ui_font_20);
    description_ = createLabel(head, "Ascolto...", &ui_font_14);
    summary_ = createLabel(landscape ? head : parent, "", &ui_font_14);
    if (landscape) {
        lv_obj_align(level_, LV_ALIGN_TOP_MID, 0, 6);
        lv_obj_align(unit_, LV_ALIGN_TOP_MID, 0, 58);
        lv_obj_align(description_, LV_ALIGN_TOP_MID, 0, 86);
        lv_obj_align(summary_, LV_ALIGN_BOTTOM_LEFT, 6, 0);
        createChart(parent, width - kHeadWidth, height);
        lv_obj_align(lv_obj_get_parent(chart_), LV_ALIGN_RIGHT_MID, 0, 0);
    } else {
        lv_obj_align(level_, LV_ALIGN_TOP_MID, -14, 0);
        lv_obj_align_to(unit_, level_, LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -6);
        lv_obj_align(description_, LV_ALIGN_BOTTOM_MID, 0, -4);
        lv_obj_align(summary_, LV_ALIGN_BOTTOM_MID, 0, 0);
        createChart(parent, width, height - kHeadHeight - kSummaryHeight - 4);
        lv_obj_align(lv_obj_get_parent(chart_), LV_ALIGN_TOP_MID, 0, kHeadHeight);
    }
}

void SoundMeterApp::createChart(lv_obj_t* parent, int32_t width, int32_t height) {
    lv_obj_t* frame = lv_obj_create(parent);
    lv_obj_remove_style_all(frame);
    lv_obj_set_size(frame, width, height);

    // Mezza riga di testo sopra il grafico: la prima etichetta è centrata sulla linea più alta.
    constexpr int32_t kTop = 8;
    const int32_t plotWidth = width - kAxisWidth;
    const int32_t plotHeight = height - kAxisHeight - kTop;
    chart_ = lv_chart_create(frame);
    lv_obj_set_size(chart_, plotWidth, plotHeight);
    lv_obj_set_pos(chart_, kAxisWidth, kTop);
    lv_obj_set_style_pad_all(chart_, 0, 0);
    lv_obj_set_style_radius(chart_, 0, 0);
    lv_obj_set_style_border_width(chart_, 0, 0);
    lv_obj_set_style_size(chart_, 0, 0, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(chart_, 2, LV_PART_ITEMS);
    lv_chart_set_type(chart_, LV_CHART_TYPE_LINE);
    lv_chart_set_update_mode(chart_, LV_CHART_UPDATE_MODE_SHIFT);
    lv_chart_set_point_count(chart_, SoundMeter::kHistorySeconds);
    lv_chart_set_axis_range(chart_, LV_CHART_AXIS_PRIMARY_Y, kChartMin, kChartMax);
    constexpr int32_t kRows = (kChartMax - kChartMin) / kChartStep;
    lv_chart_set_div_line_count(chart_, kRows + 1, 4);
    series_ = lv_chart_add_series(chart_, lv_palette_main(LV_PALETTE_BLUE),
                                  LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_all_values(chart_, series_, LV_CHART_POINT_NONE);

    const int32_t lineHeight = lv_font_get_line_height(&ui_font_14);
    for (int32_t i = 0; i <= kRows; ++i) {
        lv_obj_t* label = createLabel(frame, "", &ui_font_14);
        lv_label_set_text_fmt(label, "%d", static_cast<int>(kChartMax - i * kChartStep));
        lv_obj_set_width(label, kAxisWidth - 4);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(label, 0, kTop + plotHeight * i / kRows - lineHeight / 2);
    }
    static constexpr const char* kTimes[] = {"-3 min", "-2", "-1", "ora"};
    for (int32_t i = 0; i < 4; ++i) {
        lv_obj_t* label = createLabel(frame, kTimes[i], &ui_font_14);
        lv_obj_update_layout(label);
        const int32_t labelWidth = lv_obj_get_width(label);
        const int32_t x = kAxisWidth + plotWidth * i / 3 - labelWidth / 2;
        lv_obj_set_pos(label, std::min(x, width - labelWidth), height - lineHeight);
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
    const Range& range = rangeOf(meter_->current());
    lv_label_set_text_fmt(level_, "%d", rounded(meter_->current()));
    lv_obj_set_style_text_color(level_, lv_palette_main(range.color), 0);
    lv_label_set_text_static(description_, range.name);
    if (!ui::isLandscape()) {
        lv_obj_align_to(unit_, level_, LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -6);
    }
}

void SoundMeterApp::showHistory() {
    historyRevision_ = meter_->historyRevision();
    const size_t size = meter_->historySize();
    lv_chart_set_next_value(chart_, series_, rounded(meter_->history(size - 1)));

    float low = meter_->history(0);
    float high = low;
    for (size_t i = 1; i < size; ++i) {
        low = std::min(low, meter_->history(i));
        high = std::max(high, meter_->history(i));
    }
    lv_label_set_text_fmt(summary_, ui::isLandscape() ? "Min %d\nMax %d" : "Min %d     Max %d",
                          rounded(low), rounded(high));
}
