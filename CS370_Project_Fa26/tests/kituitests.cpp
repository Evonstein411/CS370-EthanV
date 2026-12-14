// Headless checks for kitUI overlay widgets (dropdown popups drawn above the whole HUD).
// Widget construction and HUD hit-testing need no window or GL context; drawing is not tested.

#include <cstdio>
#include <string>
#include <vector>

#include "../kitUI/hud.h"
#include "../kitUI/widgets.h"

namespace {
    int failures = 0;
    void check(bool ok, const char* what) {
        std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
        if (!ok) ++failures;
    }
    struct Box : Widget {
        explicit Box(float x, float y, float w, float h) : Widget(w, h) { this->x = x; this->y = y; }
        void draw_self(const RenderContext&) override {}
    };
}

int main() {
    Panel* panel = new Panel(300.0f, 300.0f);
    Box* dropdown = new Box(10, 10, 200, 30);
    Box* popup = new Box(0, 30, 150, 200);     // child of the dropdown, extends over later rows
    Box* laterRow = new Box(10, 50, 250, 30);  // later sibling row under the popup
    panel->add_child(dropdown);
    dropdown->add_child(popup);
    panel->add_child(laterRow);
    HUD& hud = HUD::instance();

    // closed popup: hidden, so the later row is hit
    popup->hide();
    check(hud.find_topmost_widget(50, 60) == laterRow, "closed popup: click reaches the row underneath");

    // open popup as an overlay
    popup->show();
    popup->overlay = true;
    popup->set_priority(100);
    check(hud.find_topmost_widget(50, 60) == popup, "open overlay popup is hit before the later row it covers");
    check(hud.find_topmost_widget(50, 20) == dropdown, "outside the popup the dropdown itself is still hit");
    check(hud.find_topmost_widget(50, 230) == popup, "popup area past the later row hits the popup");

    // a child of the popup (an option button) wins over the popup
    Box* option = new Box(0, 20, 150, 30);   // absolute y 60..90
    popup->add_child(option);
    check(hud.find_topmost_widget(50, 70) == option, "option button inside the overlay popup is hit");

    // two overlays: higher priority is drawn later and hit first
    Box* top = new Box(40, 60, 50, 50);
    panel->add_child(top);
    top->overlay = true;
    top->set_priority(200);
    check(hud.find_topmost_widget(50, 70) == top, "higher-priority overlay is hit first");
    top->hide();
    check(hud.find_topmost_widget(50, 70) == option, "hidden overlay is ignored");

    // overlay hidden through an ancestor
    panel->hide();
    check(hud.find_topmost_widget(50, 70) == nullptr, "overlay under a hidden ancestor is ignored");
    panel->show();

    // clearing the flag restores normal order (later row drawn after the dropdown wins)
    popup->overlay = false;
    Widget* hit = hud.find_topmost_widget(50, 60);
    check(hit == laterRow, "without the overlay flag the later row wins again (the old bug)");

    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
