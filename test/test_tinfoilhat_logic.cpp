// Host self-check for tinfoilhat_logic.hpp — no firmware toolchain needed.
//   g++ -std=c++17 test/test_tinfoilhat_logic.cpp -o /tmp/thtest && /tmp/thtest
#include "../external/tinfoilhat/tinfoilhat_logic.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>

using namespace ui::external_app::tinfoilhat;

static bool close(float a, float b) { return std::fabs(a - b) < 0.05f; }

// Build a ScanData from parallel {freq, baseline, hat, valid} rows.
struct Row { uint16_t f; float base; float hat; bool valid; };
static ScanData mk(std::initializer_list<Row> rows) {
    ScanData d{};
    for (auto& r : rows) {
        size_t i = d.count++;
        d.freqs[i] = r.f;
        d.baseline_db[i] = r.base;
        d.hat_db[i] = r.hat;
        d.valid[i] = r.valid;
    }
    return d;
}

int main() {
    // Frequency table: 50 entries, sorted, in-range, distinct.
    assert(FREQS_MHZ.size() == MAX_FREQS);
    for (size_t i = 0; i < FREQS_MHZ.size(); ++i) {
        assert(FREQS_MHZ[i] >= 2 && FREQS_MHZ[i] <= 5900);
        if (i) assert(FREQS_MHZ[i] > FREQS_MHZ[i - 1]);  // strictly increasing => distinct
    }
    assert(FREQS_FAST_MHZ.size() == 12);

    // load_freqs populates the fixed arrays.
    ScanData ld{};
    ld.load_freqs(false);
    assert(ld.count == 50 && ld.freqs[0] == 2 && ld.freqs[49] == 5800);
    ld.load_freqs(true);
    assert(ld.count == 12 && ld.freqs[0] == 27);

    // Band classification boundaries.
    assert(band_for(2) == Band::HF);
    assert(band_for(29) == Band::HF);
    assert(band_for(30) == Band::VHF);
    assert(band_for(299) == Band::VHF);
    assert(band_for(300) == Band::UHF);
    assert(band_for(2999) == Band::UHF);
    assert(band_for(3000) == Band::SHF);
    assert(band_for(5900) == Band::SHF);

    // Attenuation is signed; negatives survive. (baseline - hat)
    {
        ScanData d = mk({{100, -70, -85, true}});
        assert(close(d.attenuation(0), 15));
        ScanData a = mk({{100, -70, -66, true}});
        assert(close(a.attenuation(0), -4));  // amplified => negative
    }

    // Mean, best, worst over a mixed set (one negative drags the mean down).
    // attenuations: +15, -4, +20  => mean 10.333
    ScanData r = mk({{100, -70, -85, true}, {200, -70, -66, true}, {300, -80, -100, true}});
    assert(close(mean_attenuation(r), 10.333f));
    assert(best_index(r) == 2);   // +20
    assert(worst_index(r) == 1);  // -4

    // Invalid entries are ignored by scoring.
    r.freqs[r.count] = 400; r.baseline_db[r.count] = -10; r.hat_db[r.count] = -99;
    r.valid[r.count] = false; r.count++;                 // would be +89 if counted
    assert(close(mean_attenuation(r), 10.333f));
    assert(best_index(r) == 2);

    // Band means: HF +10 ; UHF +15, +25 => 20 ; VHF none => 0.
    ScanData br = mk({{10, -50, -60, true}, {700, -70, -85, true}, {2400, -70, -95, true}});
    assert(close(band_mean(br, Band::HF), 10));
    assert(close(band_mean(br, Band::UHF), 20));
    assert(close(band_mean(br, Band::VHF), 0));

    // CSV formatting.
    assert(format_row(2412, -72.3f, -83.1f) == "2412.0,-72.3,-83.1,10.8");
    assert(format_summary("AVERAGE", 18.4f) == "AVERAGE,,,18.4");
    assert(format_freq_summary("BEST", 2437, 31.2f) == "BEST,2437.0,,31.2");

    std::printf("ALL TESTS PASSED\n");
    return 0;
}
