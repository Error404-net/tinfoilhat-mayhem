/*
 * Tinfoil Hat Competition — Mayhem external app (UI).
 *
 * STAGE 1 (rewrite/minimal-app): one trivial View, no STL/radio/baseband. Prove
 * the external-app load path works on-device, then add RF back one stage at a
 * time. The firmware-independent scoring lives in tinfoilhat_logic.hpp and is
 * kept in the tree (not yet compiled in) for the later stages.
 */
#ifndef __UI_TINFOILHAT_H__
#define __UI_TINFOILHAT_H__

#include "ui.hpp"
#include "ui_navigation.hpp"
#include "ui_widget.hpp"

#include <string>

namespace ui::external_app::tinfoilhat {

class TinfoilHatView : public View {
   public:
    TinfoilHatView(NavigationView& nav)
        : nav_{nav} {
        add_children({&title_, &subtitle_, &back_});
        back_.on_select = [this](Button&) { nav_.pop(); };
    }

    void focus() override { back_.focus(); }
    std::string title() const override { return "Tinfoil Hat"; }

   private:
    NavigationView& nav_;

    Text title_{{0, 40, screen_width, 32}, "TINFOIL HAT"};
    Text subtitle_{{0, 80, screen_width, 16}, "stage 1: it launches"};
    Button back_{{16, 220, screen_width - 32, 40}, "Back"};
};

}  // namespace ui::external_app::tinfoilhat

#endif /*__UI_TINFOILHAT_H__*/
