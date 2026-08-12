/*
 * Tinfoil Hat Competition — Mayhem external app registration.
 *
 * STAGE 1 (rewrite/minimal-app): the smallest possible external app — one View
 * with a title + Back button, no baseband, no STL, no radio. The goal is to
 * prove the external-app load/link path works on-device before adding any RF
 * functionality back. See the staged plan in the branch description.
 *
 * Builds to tinfoilhat.ppma. Copy it to the SD card's /APPS/ folder; it appears
 * in the Games menu. No firmware reflash required.
 */
// Include order matters: external_app.hpp must come LAST. It depends on
// app_location_t (from standalone_app.hpp) which only gets pulled in through
// ui_navigation.hpp's own include chain. Mirrors external/level/main.cpp.
#include "ui.hpp"
#include "ui_tinfoilhat.hpp"
#include "ui_navigation.hpp"
#include "external_app.hpp"

namespace ui::external_app::tinfoilhat {
void initialize_app(ui::NavigationView& nav) {
    nav.push<TinfoilHatMenuView>();
}
}  // namespace ui::external_app::tinfoilhat

extern "C" {

__attribute__((section(".external_app.app_tinfoilhat.application_information"), used))
application_information_t _application_information_tinfoilhat = {
    /*.memory_location = */ (uint8_t*)0x00000000,
    /*.externalAppEntry = */ ui::external_app::tinfoilhat::initialize_app,
    /*.header_version = */ CURRENT_HEADER_VERSION,
    /*.app_version = */ VERSION_MD5,

    /*.app_name = */ "Tinfoil Hat",
    /*.bitmap_data = */
    {
        // 16x16 1bpp classic tinfoil hat: pyramid cone + brim + oval head.
        0x80, 0x00,
        0xC0, 0x01,
        0xE0, 0x03,
        0xF0, 0x07,
        0xF8, 0x0F,
        0xFC, 0x1F,
        0xFE, 0x3F,
        0xFF, 0xFF,
        0x00, 0x00,
        0xF0, 0x0F,
        0xF8, 0x1F,
        0xF8, 0x1F,
        0xF0, 0x0F,
        0x00, 0x00,
        0x00, 0x00,
        0x00, 0x00},
    /*.icon_color = */ ui::Color::white().v,
    /*.menu_location = */ app_location_t::GAMES,
    /*.desired_menu_position = */ -1,

    // STAGE 3: bundle the NFM-audio baseband (RSSI source). A non-zero tag makes
    // export_external_apps.py append the M4 image, so memory_location becomes
    // 0x10080000 + baseband_size and the app loads ABOVE the baseband. Required
    // for RX: run_image(nfm_audio) then reloads that same image at scan time.
    // This is the prime crash suspect vs the launching Stage 2 (no baseband).
    /*.m4_app_tag = */ {'P', 'N', 'F', 'M'},  // NFM audio baseband
    /*.m4_app_offset = */ 0x00000000,         // filled at compile time
};
}
