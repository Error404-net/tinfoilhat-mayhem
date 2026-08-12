/*
 * Tinfoil Hat Competition — Mayhem external app (UI).
 *
 * STAGE 2 (rewrite/minimal-app): menu + Settings (persisted) + Results chart +
 * CSV save, driven by a SYNTHETIC scan. No baseband, no receiver_model, no
 * message pump yet — this isolates every non-radio suspect (File/CSV, settings,
 * chart, multi-view nav) so a launch here means only the baseband remains.
 *
 * Fixed-size data (ScanData) lives in tinfoilhat_logic.hpp (host-tested).
 */
#ifndef __UI_TINFOILHAT_H__
#define __UI_TINFOILHAT_H__

#include "app_settings.hpp"
#include "file.hpp"
#include "tinfoilhat_logic.hpp"
#include "ui.hpp"
#include "ui_navigation.hpp"
#include "ui_widget.hpp"

#include <string>

namespace ui::external_app::tinfoilhat {

namespace thl = ::ui::external_app::tinfoilhat;

// ── Reusable dual-bar chart over a ScanData (baseline vs hat per frequency) ──
class ChartWidget : public Widget {
   public:
    ChartWidget(Rect parent_rect);
    void set_data(const ScanData* d);
    void paint(Painter& painter) override;
    bool on_encoder(const EncoderEvent delta) override;

   private:
    const ScanData* data_{nullptr};
    size_t scroll_{0};
    size_t visible_columns() const;
};

// Save a ScanData to Tinfoil-Res/TH_????.csv; returns filename ("" on fail).
std::string save_test_csv(const ScanData& data);

// ── Menu (app entry) ────────────────────────────────────────────────────────
class TinfoilHatMenuView : public View {
   public:
    TinfoilHatMenuView(NavigationView& nav);
    void focus() override;
    std::string title() const override { return "TinfoilHat"; }

   private:
    NavigationView& nav_;

    Text title_{{0, 24, screen_width, 16}, "TINFOIL HAT"};
    Button btn_start_{{16, 70, screen_width - 32, 36}, "Start Test"};
    Button btn_settings_{{16, 120, screen_width - 32, 36}, "Settings"};
    Text lbl_note_{{0, 176, screen_width, 16}, "stage 2: synthetic scan"};
    Button btn_back_{{16, 230, screen_width - 32, 36}, "Back"};
};

// ── Results (chart + CSV save) ──────────────────────────────────────────────
class TinfoilHatResultsView : public View {
   public:
    TinfoilHatResultsView(NavigationView& nav, ScanData data, bool save);
    void focus() override;
    std::string title() const override { return "TinfoilHat"; }

   private:
    NavigationView& nav_;
    ScanData data_;

    void refresh_summary();

    Text lbl_name_{{0, 20, screen_width, 16}, ""};
    Text lbl_avg_{{0, 42, screen_width, 16}, ""};
    ChartWidget chart_{{0, 90, screen_width, 156}};
    Text lbl_saved_{{0, 294, screen_width, 16}, ""};
    Button btn_done_{{16, 258, screen_width - 32, 30}, "Done"};
};

// ── Settings (persisted via SettingsManager) ────────────────────────────────
class TinfoilHatSettingsView : public View {
   public:
    TinfoilHatSettingsView(NavigationView& nav);
    void focus() override;
    std::string title() const override { return "TinfoilHat"; }

   private:
    NavigationView& nav_;

    int32_t lna_gain_{32};
    int32_t vga_gain_{32};
    int32_t rf_amp_{0};
    int32_t freq_set_{0};

    app_settings::SettingsManager settings_{
        "tinfoilhat",
        app_settings::Mode::RX,
        {{"lna"sv, &lna_gain_},
         {"vga"sv, &vga_gain_},
         {"amp"sv, &rf_amp_},
         {"freq_set"sv, &freq_set_}}};

    Labels labels_{
        {{2 * 8, 40}, "LNA:", Theme::getInstance()->fg_light->foreground},
        {{2 * 8, 64}, "VGA:", Theme::getInstance()->fg_light->foreground},
        {{2 * 8, 88}, "AMP:", Theme::getInstance()->fg_light->foreground},
        {{2 * 8, 120}, "Set:", Theme::getInstance()->fg_light->foreground}};

    NumberField field_lna_{{8 * 8, 40}, 3, {0, 40}, 8, ' '};
    NumberField field_vga_{{8 * 8, 64}, 3, {0, 62}, 2, ' '};
    OptionsField field_amp_{
        {8 * 8, 88},
        7,
        {{"off", 0}, {"on +14dB", 14}}};
    OptionsField field_freqset_{
        {8 * 8, 120},
        14,
        {{"Full (50)", 0}, {"Fast (12)", 1}}};
    Button btn_back_{{16, 286, screen_width - 32, 28}, "Back"};
};

}  // namespace ui::external_app::tinfoilhat

#endif /*__UI_TINFOILHAT_H__*/
