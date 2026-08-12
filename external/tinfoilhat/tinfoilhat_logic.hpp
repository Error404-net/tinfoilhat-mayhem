/*
 * Tinfoil Hat Competition — pure scoring/CSV logic (fixed-size).
 *
 * Firmware-INDEPENDENT: STL-light (fixed arrays + std::string for CSV lines),
 * no PortaPack headers, no std::vector. Single source of truth for the numbers,
 * reused by the Mayhem UI and the host self-check (test/test_tinfoilhat_logic.cpp).
 *
 * Fixed-size on purpose: an external app runs in a constrained M0 environment;
 * there are exactly 50 frequencies, so there is no reason to heap-allocate them.
 */
#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// Namespace MUST be ui::external_app::tinfoilhat — the firmware's external.ld
// pulls app code into the .ppma by matching mangled section names against
// *ui*external_app*tinfoilhat*. Header stays firmware-independent regardless.
namespace ui::external_app::tinfoilhat {

// ── Bands (flyer: HF 2-30, VHF 30-300, UHF 300-3000, SHF 3000-5900 MHz) ──────
enum class Band { HF = 0, VHF = 1, UHF = 2, SHF = 3 };
static constexpr size_t BAND_COUNT = 4;

inline const char* band_name(Band b) {
    switch (b) {
        case Band::HF: return "HF";
        case Band::VHF: return "VHF";
        case Band::UHF: return "UHF";
        default: return "SHF";
    }
}

inline Band band_for(uint32_t mhz) {
    if (mhz < 30) return Band::HF;
    if (mhz < 300) return Band::VHF;
    if (mhz < 3000) return Band::UHF;
    return Band::SHF;
}

// ── Frequency lists ─────────────────────────────────────────────────────────
static constexpr size_t MAX_FREQS = 50;

inline constexpr std::array<uint16_t, 50> FREQS_MHZ = {{
    2, 7, 14, 21, 27,                                     // HF (5)
    40, 55, 88, 98, 108, 137, 144, 162, 174, 220, 260,    // VHF (11)
    315, 350, 433, 470, 512, 600, 700, 800, 850, 868,     // UHF ...
    900, 915, 1090, 1176, 1227, 1575, 1710, 1800, 1900,   // ...
    2100, 2400, 2412, 2437, 2450,                         // UHF (24)
    3500, 4900, 5180, 5200, 5240, 5320, 5500, 5600, 5745, 5800  // SHF (10)
}};

inline constexpr std::array<uint16_t, 12> FREQS_FAST_MHZ = {{
    27, 88, 137, 433, 850, 915, 1575, 1800, 2437, 5180, 5320, 5800}};

// ── One test run: fixed-size, no dynamic allocation ─────────────────────────
struct ScanData {
    uint16_t freqs[MAX_FREQS]{};
    float baseline_db[MAX_FREQS]{};
    float hat_db[MAX_FREQS]{};
    bool valid[MAX_FREQS]{};
    uint8_t count{0};
    char contestant[24]{""};
    char category[8]{"Classic"};

    // Signed on purpose: negative attenuation (foil resonance amplifying) is
    // real and must drag the average down; never clamp.
    float attenuation(size_t i) const { return baseline_db[i] - hat_db[i]; }

    // Populate freqs from the full (50) or fast (12) list; clears measurements.
    void load_freqs(bool fast) {
        count = (uint8_t)(fast ? FREQS_FAST_MHZ.size() : FREQS_MHZ.size());
        for (size_t i = 0; i < count; ++i) {
            freqs[i] = fast ? FREQS_FAST_MHZ[i] : FREQS_MHZ[i];
            baseline_db[i] = 0.f;
            hat_db[i] = 0.f;
            valid[i] = false;
        }
    }
};

// ── Scoring ─────────────────────────────────────────────────────────────────
inline float mean_attenuation(const ScanData& d) {
    float sum = 0.f;
    int n = 0;
    for (size_t i = 0; i < d.count; ++i)
        if (d.valid[i]) { sum += d.attenuation(i); ++n; }
    return n ? sum / n : 0.f;
}

inline float band_mean(const ScanData& d, Band band) {
    float sum = 0.f;
    int n = 0;
    for (size_t i = 0; i < d.count; ++i)
        if (d.valid[i] && band_for(d.freqs[i]) == band) { sum += d.attenuation(i); ++n; }
    return n ? sum / n : 0.f;
}

inline int best_index(const ScanData& d) {
    int best = -1;
    for (size_t i = 0; i < d.count; ++i)
        if (d.valid[i] && (best < 0 || d.attenuation(i) > d.attenuation(best))) best = (int)i;
    return best;
}

inline int worst_index(const ScanData& d) {
    int worst = -1;
    for (size_t i = 0; i < d.count; ++i)
        if (d.valid[i] && (worst < 0 || d.attenuation(i) < d.attenuation(worst))) worst = (int)i;
    return worst;
}

// ── CSV formatting (std::string is firmware-shared; no app-unique templates) ─
inline std::string fmt1(float v) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%.1f", v);
    return buf;
}

inline std::string format_row(uint16_t mhz, float baseline, float hat) {
    return fmt1((float)mhz) + "," + fmt1(baseline) + "," + fmt1(hat) + "," + fmt1(baseline - hat);
}

inline std::string format_summary(const std::string& label, float value) {
    return label + ",,," + fmt1(value);
}

inline std::string format_freq_summary(const std::string& label, uint16_t mhz, float value) {
    return label + "," + fmt1((float)mhz) + ",," + fmt1(value);
}

}  // namespace ui::external_app::tinfoilhat
