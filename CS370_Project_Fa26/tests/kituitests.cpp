// Headless checks for kitUI overlay widgets (dropdown popups drawn above the whole HUD),
// scrolling popup lists, menu dropdowns and tool strips.
// Widget construction and HUD hit-testing need no window or GL context; drawing is not tested.

#include <cstdio>
#include <string>
#include <vector>

#include "../kitUI/hud.h"
#include "../kitUI/widgets.h"
#include "../common/GLFWutils.h"

namespace {
    int failures = 0;
    void click(float x, float y) {
        HUD::instance().mouse_button(x, y, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
        HUD::instance().mouse_button(x, y, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
    }
    float cx(const Widget* w) { return w->abs_x() + w->w * 0.5f; }
    float cy(const Widget* w) { return w->abs_y() + w->h * 0.5f; }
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

    panel->hide();   // keep the overlay fixtures out of the way
    hud.set_screen_size(1640, 960);

    // ---- scrolling popup list -------------------------------------------------------------
    std::vector<std::string> many;
    for (int i = 0; i < 30; ++i) many.push_back("mesh" + std::to_string(i));
    int sel = 0;
    auto* dd = new Dropdown(20.0f, 100.0f, 200.0f, 52.0f, "", many, &sel);
    dd->open_popup();
    PopupList* list = dd->popup;
    check(list && list->is_open() && list->overlay, "dropdown popup opens as an overlay");
    check(list->visibleRows == 10 && list->scrollable(), "30 options show 10 rows and a scrollbar");
    check(hud.find_topmost_widget(cx(list->items[0]), cy(list->items[0])) == list->items[0], "first visible row is hit");
    check(list->items[15]->hidden, "rows past the window are hidden");
    bool hiddenHit = false;
    for (float y = list->abs_y(); y < list->abs_y() + list->h; y += 5.0f)
        if (hud.find_topmost_widget(cx(list), y) == list->items[15]) hiddenHit = true;
    check(!hiddenHit, "a hidden row is never hit");
    const float row0x = cx(list->items[0]), row0y = cy(list->items[0]);
    hud.cursor(row0x, row0y);
    check(hud.scroll(-3.0f) && list->first == 3, "wheel down over the popup scrolls 3 rows");
    check(hud.find_topmost_widget(row0x, row0y) == list->items[3], "after scrolling the top slot hits item 3");
    click(row0x, row0y);
    check(sel == 3 && !list->is_open() && !dd->open, "clicking a scrolled row selects it and closes the popup");

    dd->open_popup();
    check(list->first == 3 || (3 >= list->first && 3 < list->first + list->visibleRows), "reopening keeps the selection visible");
    const float barX = list->abs_x() + list->w - 6.0f;
    click(barX, list->abs_y() + list->h - 4.0f);
    check(list->first == 20, "clicking the bottom of the scrollbar scrolls to the end");
    dd->close_popup();
    hud.cursor(cx(dd), cy(dd));
    check(!hud.scroll(1.0f), "wheel over a closed dropdown is not consumed (the camera zooms)");

    // footer "+ Add..."
    int adds = 0;
    dd->onAdd = [&adds] { ++adds; };
    dd->open_popup();
    check(list->footer != nullptr && !list->footer->hidden, "onAdd adds a footer row");
    check(list->footer->abs_y() + list->footer->h <= list->abs_y() + list->h + 0.5f, "footer sits inside the popup");
    click(cx(list->footer), cy(list->footer));
    check(adds == 1 && !list->is_open(), "footer runs the add flow and closes the popup");

    // near the bottom of the window the popup flips upward and stays on screen
    int sel2 = 0;
    auto* low = new Dropdown(20.0f, 880.0f, 200.0f, 52.0f, "", many, &sel2);
    low->open_popup();
    check(low->popup->flippedUp, "popup near the bottom flips upward");
    check(low->popup->abs_y() >= 0.0f && low->popup->abs_y() + low->popup->h <= low->abs_y() + 0.5f, "flipped popup stays on screen above the box");
    low->close_popup();
    hud.destroy_widget(low);

    // ---- menu dropdown ---------------------------------------------------------------------
    int counts[3] = {0, 0, 0};
    auto* menu = new MenuDropdown(110.0f, 52.0f, "Add");
    menu->x = 400.0f; menu->y = 10.0f;
    menu->add_item("Object", [&counts] { ++counts[0]; });
    menu->add_item("Light",  [&counts] { ++counts[1]; });
    menu->add_item("Camera", [&counts] { ++counts[2]; });
    click(cx(menu), cy(menu));
    check(menu->is_open() && menu->popup->item_count() == 3, "clicking the menu button opens its 3 items");
    check(menu->popup->overlay, "menu popup uses the overlay path");
    Button* lightItem = menu->popup->items[1];
    click(cx(lightItem), cy(lightItem));
    check(counts[1] == 1 && counts[0] == 0 && counts[2] == 0, "clicking an item runs only its action");
    check(!menu->is_open(), "menu closes after an action");
    click(cx(menu), cy(menu));
    click(1500.0f, 900.0f);
    check(!menu->is_open(), "clicking elsewhere closes the menu");
    click(cx(menu), cy(menu));
    click(cx(menu), cy(menu));
    check(!menu->is_open(), "clicking the menu button again closes it");

    // ---- tool strip ------------------------------------------------------------------------
    int gizmo = 0;        // stands in for the model's gizmo mode, which W/E/R change
    bool local = false;   // and the X toggle
    auto* strip = new ToolStrip();
    strip->x = 900.0f; strip->y = 80.0f;
    strip->add_tool("Move", [&gizmo] { gizmo = 0; }, [&gizmo] { return gizmo == 0; });
    strip->add_tool("Rot",  [&gizmo] { gizmo = 1; }, [&gizmo] { return gizmo == 1; });
    strip->add_tool("Scl",  [&gizmo] { gizmo = 2; }, [&gizmo] { return gizmo == 2; });
    strip->add_separator();
    strip->add_tool("World", [&local] { local = !local; }, [&local] { return local; },
                    [&local] { return std::string(local ? "Local" : "World"); });
    strip->layout();
    check(strip->is_active(0) && !strip->is_active(1), "initial gizmo mode is highlighted");
    gizmo = 1;            // a hotkey (E) changed the mode outside the strip
    strip->refresh();
    check(strip->is_active(1) && !strip->is_active(0), "strip follows a mode changed by a hotkey");
    click(cx(strip->tools[2].button), cy(strip->tools[2].button));
    strip->refresh();
    check(gizmo == 2 && strip->is_active(2), "clicking a tool runs it and highlights it");
    local = true;         // X
    strip->refresh();
    check(strip->tools[3].button->label == "Local" && strip->is_active(3), "toggle label and highlight follow state");

    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
