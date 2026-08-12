/*
 * Tinfoil Hat Competition — Mayhem external app (implementation).
 *
 * STAGE 2: menu + Settings + Results/chart + CSV, driven by a synthetic scan.
 * No baseband/receiver_model/message pump — those return in Stage 3.
 */
#include "ui_tinfoilhat.hpp"

#include "baseband_api.hpp"
#include "portapack.hpp"
#include "rtc_time.hpp"
#include "string_format.hpp"
#include "ui_font_fixed_8x16.hpp"

#include <algorithm>
#include <cstdio>

using namespace portapack;

namespace ui::external_app::tinfoilhat {

// ── CSV ─────────────────────────────────────────────────────────────────────
static bool write_csv(const std::filesystem::path& path, const ScanData& data) {
    File f;
    if (f.create(path)) return false;  // Optional<Error> truthy => failed

    std::string name = data.contestant[0] ? std::string(data.contestant) : path.stem().string();
    f.write_line("# contestant=" + name);
    f.write_line(std::string("# category=") + data.category);
    f.write_line("# timestamp=" + to_string_datetime(rtc_time::now()));
    f.write_line("frequency_mhz,baseline_dbm,hat_dbm,attenuation_db");

    for (size_t i = 0; i < data.count; ++i)
        f.write_line(thl::format_row(data.freqs[i], data.baseline_db[i], data.hat_db[i]));

    f.write_line(thl::format_summary("AVERAGE", thl::mean_attenuation(data)));

    const thl::Band bands[] = {thl::Band::HF, thl::Band::VHF, thl::Band::UHF, thl::Band::SHF};
    const char* blabel[] = {"BAND_HF", "BAND_VHF", "BAND_UHF", "BAND_SHF"};
    for (int b = 0; b < 4; ++b)
        f.write_line(thl::format_summary(blabel[b], thl::band_mean(data, bands[b])));

    int bi = thl::best_index(data);
    int wi = thl::worst_index(data);
    if (bi >= 0)
        f.write_line(thl::format_freq_summary("BEST", data.freqs[bi], data.attenuation(bi)));
    if (wi >= 0)
        f.write_line(thl::format_freq_summary("WORST", data.freqs[wi], data.attenuation(wi)));
    return true;
}

std::string save_test_csv(const ScanData& data) {
    ensure_directory(u"Tinfoil-Res");
    auto path = next_filename_matching_pattern(u"Tinfoil-Res/TH_????.csv");
    if (path.empty()) return "";
    if (!write_csv(path, data)) return "";
    return path.filename().string();
}

// ── ChartWidget ─────────────────────────────────────────────────────────────
ChartWidget::ChartWidget(Rect parent_rect)
    : Widget{parent_rect} {
    set_focusable(true);
}

void ChartWidget::set_data(const ScanData* d) {
    data_ = d;
    scroll_ = 0;
    set_dirty();
}

size_t ChartWidget::visible_columns() const {
    size_t v = screen_rect().width() / 14;
    return v ? v : 1;
}

bool ChartWidget::on_encoder(const EncoderEvent delta) {
    if (!data_ || data_->count == 0) return false;
    int n = (int)data_->count;
    int s = (int)scroll_ + delta;
    if (s < 0) s = 0;
    if (s > n - 1) s = n - 1;
    scroll_ = (size_t)s;
    set_dirty();
    return true;
}

void ChartWidget::paint(Painter& painter) {
    const auto r = screen_rect();
    painter.fill_rectangle(r, Color::black());
    if (!data_ || data_->count == 0) {
        painter.draw_string({r.left() + 4, r.top() + 4}, font::fixed_8x16,
                            Color::white(), Color::black(), "No data");
        return;
    }
    const int bottom = r.bottom() - 12;
    const int h = bottom - (r.top() + 2);
    const size_t n = data_->count;
    const size_t vis = visible_columns();
    const int colw = r.width() / (int)vis;
    const float DB_LO = -110.f, DB_HI = -10.f;

    auto y_db = [&](float db) {
        float t = (db - DB_LO) / (DB_HI - DB_LO);
        t = std::max(0.f, std::min(1.f, t));
        return bottom - (int)(t * h);
    };

    for (size_t c = 0; c < vis; ++c) {
        size_t i = scroll_ + c;
        if (i >= n) break;
        const int x = r.left() + (int)c * colw;
        const int bw = colw / 2 - 1;
        const int yb = y_db(data_->baseline_db[i]);
        const int yh = y_db(data_->hat_db[i]);
        painter.fill_rectangle({x + 1, yb, bw, bottom - yb}, Color(120, 120, 120));
        painter.fill_rectangle({x + 1 + bw, yh, bw, bottom - yh}, Color::green());

        if ((c % 2) == 0) {
            painter.draw_string({x, bottom + 1}, font::fixed_8x16, Color(150, 150, 150),
                                Color::black(), to_string_dec_uint(data_->freqs[i]));
        }
    }
}

// ── Menu ────────────────────────────────────────────────────────────────────
TinfoilHatMenuView::TinfoilHatMenuView(NavigationView& nav)
    : nav_{nav} {
    add_children({&title_, &btn_start_, &btn_settings_, &lbl_note_, &btn_back_});

    btn_start_.on_select = [this](Button&) { nav_.push<TinfoilHatScanView>(); };
    btn_settings_.on_select = [this](Button&) { nav_.push<TinfoilHatSettingsView>(); };
    btn_back_.on_select = [this](Button&) { nav_.pop(); };
}

void TinfoilHatMenuView::focus() {
    btn_start_.focus();
}

// ── Scan ────────────────────────────────────────────────────────────────────
TinfoilHatScanView::TinfoilHatScanView(NavigationView& nav)
    : nav_{nav} {
    add_children({&lbl_step_, &lbl_prompt1_, &lbl_prompt2_, &field_category_, &progress_,
                  &lbl_freq_, &lbl_power_, &btn_ok_, &btn_cancel_});

    data_.load_freqs(freq_set_ == 1);

    btn_ok_.on_select = [this](Button&) { on_ok(); };
    btn_cancel_.on_select = [this](Button&) { nav_.pop(); };

    update_ui_for_step();
}

TinfoilHatScanView::~TinfoilHatScanView() {
    receiver_model.disable();
    baseband::shutdown();
}

void TinfoilHatScanView::focus() {
    btn_ok_.focus();
}

void TinfoilHatScanView::configure_radio() {
    baseband::run_image(portapack::spi_flash::image_tag_nfm_audio);
    receiver_model.set_modulation(ReceiverModel::Mode::NarrowbandFMAudio);
    receiver_model.set_nbfm_configuration(2);  // 16k; sets sampling_rate+bandwidth internally
    receiver_model.set_lna(lna_gain_);
    receiver_model.set_vga(vga_gain_);
    receiver_model.set_rf_amp(rf_amp_ != 0);
    receiver_model.enable();
}

void TinfoilHatScanView::tune_current() {
    receiver_model.set_target_frequency((rf::Frequency)data_.freqs[idx_] * 1000000);
    settle_count_ = 0;
    avg_count_ = 0;
    avg_accum_ = 0;
    lbl_freq_.set("F " + to_string_dec_uint(data_.freqs[idx_]) + "M");
}

void TinfoilHatScanView::begin_phase(bool baseline) {
    step_ = baseline ? Step::ScanBaseline : Step::ScanHat;
    idx_ = 0;
    progress_.set_max(data_.count);
    progress_.set_value(0);
    scanning_ = true;
    update_ui_for_step();
    tune_current();
}

void TinfoilHatScanView::on_ok() {
    switch (step_) {
        case Step::Setup:
            std::snprintf(data_.category, sizeof(data_.category), "%s",
                          field_category_.selected_index() == 1 ? "Hybrid" : "Classic");
            configure_radio();
            begin_phase(true);
            break;
        case Step::HatPrompt:
            begin_phase(false);
            break;
        case Step::Done: {
            // replace() destroys this view before constructing the next, so copy
            // data_ to a local (survives on the stack) — passing the member
            // directly would be a use-after-free.
            ScanData finished = data_;
            nav_.replace<TinfoilHatResultsView>(std::move(finished), true);
            break;
        }
        default:
            break;  // ignore while scanning
    }
}

void TinfoilHatScanView::on_stats(const ChannelStatistics& stats) {
    if (!scanning_) return;
    if (settle_count_ < SETTLE_MSGS) {
        settle_count_++;
        return;
    }
    avg_accum_ += stats.max_db;
    avg_count_++;
    lbl_power_.set("P " + to_string_dec_int(stats.max_db) + "dB");
    if (avg_count_ < AVG_MSGS) return;

    const float avg = (float)(avg_accum_ / (int)AVG_MSGS) + CALIBRATION_OFFSET_DB;
    if (step_ == Step::ScanBaseline) {
        data_.baseline_db[idx_] = avg;
    } else {
        data_.hat_db[idx_] = avg;
        data_.valid[idx_] = true;
    }

    idx_++;
    progress_.set_value(idx_);
    if (idx_ >= data_.count) {
        scanning_ = false;
        if (step_ == Step::ScanBaseline) {
            step_ = Step::HatPrompt;
        } else {
            // Don't navigate from inside the message handler (would free this
            // view mid-dispatch). Stop the radio and wait for an OK press.
            receiver_model.disable();
            step_ = Step::Done;
        }
        update_ui_for_step();
        return;
    }
    tune_current();
}

void TinfoilHatScanView::update_ui_for_step() {
    const bool setup = (step_ == Step::Setup);
    const bool scanning = (step_ == Step::ScanBaseline || step_ == Step::ScanHat);

    field_category_.hidden(!setup);
    lbl_prompt1_.hidden(scanning);
    lbl_prompt2_.hidden(scanning);
    progress_.hidden(setup);
    lbl_freq_.hidden(!scanning);
    lbl_power_.hidden(!scanning);
    btn_ok_.hidden(scanning);

    switch (step_) {
        case Step::Setup:
            lbl_step_.set("1/2 BASELINE");
            lbl_prompt1_.set("Remove hat.");
            lbl_prompt2_.set("Pick cat, OK.");
            break;
        case Step::ScanBaseline:
            lbl_step_.set("SCAN BASELINE");
            break;
        case Step::HatPrompt:
            lbl_step_.set("2/2 HAT SCAN");
            lbl_prompt1_.set("Place hat on head.");
            lbl_prompt2_.set("Press OK.");
            break;
        case Step::ScanHat:
            lbl_step_.set("SCAN HAT");
            break;
        case Step::Done:
            lbl_step_.set("DONE");
            lbl_prompt1_.set("Test finished.");
            lbl_prompt2_.set("OK = results.");
            break;
    }
    set_dirty();
}

// ── Results ─────────────────────────────────────────────────────────────────
TinfoilHatResultsView::TinfoilHatResultsView(NavigationView& nav, ScanData data, bool save)
    : nav_{nav}, data_{data} {
    add_children({&lbl_name_, &lbl_avg_, &chart_, &lbl_saved_, &btn_done_});

    chart_.set_data(&data_);

    if (save) {
        std::string fname = save_test_csv(data_);
        lbl_saved_.set(fname.empty() ? "SAVE FAIL" : ("Saved: " + fname));
    } else {
        lbl_saved_.set(data_.contestant);
    }

    refresh_summary();
    btn_done_.on_select = [this](Button&) { nav_.pop(); };
}

void TinfoilHatResultsView::focus() {
    chart_.focus();
}

void TinfoilHatResultsView::refresh_summary() {
    lbl_name_.set(std::string(data_.contestant) + " [" + data_.category + "]");
    lbl_avg_.set("Avg " + to_string_dec_int((int)thl::mean_attenuation(data_)) + "dB");
}

// ── Settings ────────────────────────────────────────────────────────────────
TinfoilHatSettingsView::TinfoilHatSettingsView(NavigationView& nav)
    : nav_{nav} {
    add_children({&labels_, &field_lna_, &field_vga_, &field_amp_,
                  &field_freqset_, &btn_back_});

    field_lna_.set_value(lna_gain_);
    field_vga_.set_value(vga_gain_);
    field_amp_.set_by_value(rf_amp_);
    field_freqset_.set_by_value(freq_set_);

    field_lna_.on_change = [this](int32_t v) { lna_gain_ = v; };
    field_vga_.on_change = [this](int32_t v) { vga_gain_ = v; };
    field_amp_.on_change = [this](size_t, OptionsField::value_t v) { rf_amp_ = v; };
    field_freqset_.on_change = [this](size_t, OptionsField::value_t v) { freq_set_ = v; };

    btn_back_.on_select = [this](Button&) { nav_.pop(); };
}

void TinfoilHatSettingsView::focus() {
    field_lna_.focus();
}

}  // namespace ui::external_app::tinfoilhat
