// Headless checks for kitUI overlay widgets (dropdown popups drawn above the whole HUD),
// scrolling popup lists, menu dropdowns and tool strips.
// Widget construction and HUD hit-testing need no window or GL context; drawing is not tested.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <cmath>
#include <string>
#include <vector>

#include "../kitUI/hud.h"
#include "../editor/contentdrawer.h"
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
        explicit Box(float x, float y, float w, float h) : Widget(w, h) { this->x = x; this->y = y; prefW = w; prefH = h; }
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
    int gizmo = 0;        // stands in for the model's gizmo mode, which E/R/T change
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


    // ---- checkbox --------------------------------------------------------------------------
    bool flag = false;
    int changes = 0;
    bool lastValue = false;
    auto* cb = new Checkbox(28.0f, &flag);
    cb->x = 1200.0f; cb->y = 700.0f;
    cb->on_change = [&](bool v) { ++changes; lastValue = v; };
    click(cx(cb), cy(cb));
    check(flag && cb->is_checked() && changes == 1 && lastValue, "checkbox click checks it and reports true");
    click(cx(cb), cy(cb));
    check(!flag && changes == 2 && !lastValue, "second click unchecks it and reports false");
    bool external = true;
    auto* cb2 = new Checkbox(28.0f);
    cb2->x = 1250.0f; cb2->y = 700.0f;
    cb2->getter = [&external] { return external; };
    cb2->on_change = [&external](bool v) { external = v; };
    check(cb2->is_checked(), "getter checkbox shows the outside state");
    click(cx(cb2), cy(cb2));
    check(!external && !cb2->is_checked(), "getter checkbox writes through on_change");

    // ---- panel chrome: close button + View menu state ------------------------------------
    DockPanel::set_work_area(70.0f, 960.0f);
    auto* dp = new DockPanel(100.0f, 100.0f, 300.0f, 200.0f, "Props");
    dp->content->add(new Box(0, 0, 250, 120), 0, 0);
    dp->layout();
    int closes = 0;
    dp->on_close = [&closes] { ++closes; };
    auto* view = new MenuDropdown(110.0f, 52.0f, "View");
    view->x = 520.0f; view->y = 10.0f;
    view->set_items({{"Props", [dp] { dp->toggle(); }, [dp] { return dp->is_open(); }}});
    view->open_menu();
    check(view->popup->item_checked(0), "View menu shows the open panel checked");
    view->close_menu();
    const float hh = dp->header_height();
    click(dp->abs_x() + dp->w - hh * 0.5f, dp->abs_y() + hh * 0.5f);
    check(!dp->is_open() && closes == 1, "X hides the panel and reports the close");
    view->open_menu();
    check(!view->popup->item_checked(0), "View menu check follows a panel closed with X");
    Button* propsItem = view->popup->items[0];
    click(cx(propsItem), cy(propsItem));
    check(dp->is_open(), "View menu item reopens the panel");
    check(dp->x == 100.0f && dp->y == 100.0f, "reopened panel keeps its position");

    // ---- panel move / resize with clamping --------------------------------------------------
    auto drag = [&hud](float x0, float y0, float x1, float y1) {
        hud.mouse_button(x0, y0, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
        hud.cursor(x1, y1);
        hud.mouse_button(x1, y1, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
    };
    drag(dp->abs_x() + 120.0f, dp->abs_y() + hh * 0.5f, dp->abs_x() + 170.0f, dp->abs_y() + hh * 0.5f + 30.0f);
    check(dp->x == 150.0f && dp->y == 130.0f && dp->userPlaced, "dragging the header moves the panel");
    drag(dp->abs_x() + 120.0f, dp->abs_y() + hh * 0.5f, -2000.0f, -2000.0f);
    check(dp->x == 0.0f && dp->y == 70.0f, "move clamps to the left edge and below the top bar");
    drag(dp->abs_x() + 120.0f, dp->abs_y() + hh * 0.5f, 5000.0f, 5000.0f);
    check(dp->x + dp->w <= 1640.0f && dp->y + dp->h <= 960.0f, "move clamps inside the bottom-right corner");
    dp->move_to(200.0f, 150.0f);
    const float rightEdge = dp->abs_x() + dp->w - 2.0f;
    drag(rightEdge, dp->abs_y() + dp->h * 0.5f, rightEdge + 100.0f, dp->abs_y() + dp->h * 0.5f);
    check(!dp->autoSize && dp->w > 300.0f, "dragging the right edge widens the panel");
    drag(dp->abs_x() + dp->w - 2.0f, dp->abs_y() + dp->h * 0.5f, 99999.0f, dp->abs_y() + dp->h * 0.5f);
    check(dp->x + dp->w == 1640.0f, "right edge resize clamps to the screen");
    drag(dp->abs_x() + dp->w - 2.0f, dp->abs_y() + dp->h * 0.5f, -99999.0f, dp->abs_y() + dp->h * 0.5f);
    check(dp->w == dp->min_width(), "resize never goes below the minimum width");
    const float bottomY = dp->abs_y() + dp->h - 2.0f, cornerX = dp->abs_x() + dp->w - 2.0f;
    drag(cornerX, bottomY, cornerX + 80.0f, bottomY + 60.0f);
    check(dp->w == dp->min_width() + 80.0f && dp->h > 200.0f, "corner drag resizes width and height together");
    drag(dp->abs_x() + dp->w - 2.0f, dp->abs_y() + dp->h - 2.0f, 99999.0f, 99999.0f);
    check(dp->y + dp->h <= 960.0f, "bottom resize clamps to the work area");

    // ---- docked drawer resize clamping -----------------------------------------------------
    auto* drawerPanel = new DockPanel(0.0f, 0.0f, 400.0f, 230.0f, "Content");
    drawerPanel->dock = DockPanel::Dock::Bottom;
    drawerPanel->autoSize = false;
    drawerPanel->resizeEdges = DockPanel::EDGE_TOP;
    drawerPanel->minH = 120.0f;
    drawerPanel->maxH = 500.0f;
    drawerPanel->layout();
    check(drawerPanel->x == 0.0f && drawerPanel->w == 1640.0f && drawerPanel->y == 960.0f - 230.0f, "docked drawer spans the bottom edge");
    drag(820.0f, drawerPanel->abs_y() + 2.0f, 820.0f, -5000.0f);
    check(drawerPanel->panelH == 500.0f && drawerPanel->y == 460.0f, "dragging the drawer handle up clamps to the max height");
    drag(820.0f, drawerPanel->abs_y() + 2.0f, 820.0f, 5000.0f);
    check(drawerPanel->panelH == 120.0f, "dragging it down clamps to the min height");
    drawerPanel->set_collapsed(true);
    check(drawerPanel->h == drawerPanel->header_height() && drawerPanel->panelH == 120.0f, "collapse keeps the remembered height");
    drawerPanel->set_collapsed(false);
    drawerPanel->close();

    // ---- scrolling panel body hit-testing --------------------------------------------------
    auto* list2 = new DockPanel(700.0f, 100.0f, 300.0f, 300.0f, "List");
    std::vector<Box*> rowsBoxes;
    for (int i = 0; i < 20; ++i) {
        auto* b = new Box(0, 0, 200, 40);
        list2->content->add(b, 0, i);
        rowsBoxes.push_back(b);
    }
    list2->resize_to(300.0f, 300.0f);
    check(list2->scrollY.max() > 0.0f, "20 rows in a 300 px panel scroll");
    check(hud.find_topmost_widget(cx(rowsBoxes[0]), cy(rowsBoxes[0])) == rowsBoxes[0], "visible row in the body is hit");
    hud.cursor(list2->abs_x() + 100.0f, list2->abs_y() + 150.0f);
    check(hud.scroll(-2.0f) && list2->scrollY.offset == 2.0f * DockPanel::SCROLL_STEP, "wheel over the body scrolls the panel");
    const float r0x = cx(rowsBoxes[0]), r0y = cy(rowsBoxes[0]);
    check(r0y < list2->body_y() && hud.find_topmost_widget(r0x, r0y) != rowsBoxes[0], "a row scrolled under the header is not hit");
    Box* lastRow = rowsBoxes[19];
    check(cy(lastRow) > list2->abs_y() + list2->h || hud.find_topmost_widget(cx(lastRow), cy(lastRow)) != lastRow, "a row below the body is not hit");
    list2->scroll_to(list2->scrollY.max());
    check(hud.find_topmost_widget(cx(lastRow), cy(lastRow)) == lastRow, "after scrolling to the end the last row is hit");
    list2->close();
    dp->close();


    // ---- panel top clamp ---------------------------------------------------------------------
    {
        DockPanel::set_work_area(0.0f, 960.0f);
        DockPanel::set_reserved(280.0f, 46.0f);   // the top bar's menus: x < 280, y < 46
        auto* tp = new DockPanel(600.0f, 300.0f, 300.0f, 200.0f, "Top");
        tp->content->add(new Box(0, 0, 100, 40), 0, 0);
        tp->layout();
        tp->move_to(600.0f, -500.0f);
        check(tp->y == 0.0f, "away from the menus a panel can reach the very top (y = 0)");
        tp->move_to(100.0f, -500.0f);
        check(tp->y == 46.0f, "over the menus a panel stops just below them");
        tp->move_to(270.0f, -5.0f);
        check(tp->y == 46.0f, "a panel that only overlaps the menus' edge by a few pixels still stops below");
        tp->move_to(285.0f, -5.0f);
        check(tp->y == 0.0f, "right of the menus the top is free again");
        tp->close();
        DockPanel::set_reserved(0.0f, 0.0f);
    }

    // ---- resize cursor zones reported by the HUD ---------------------------------------------
    {
        auto* cz = new DockPanel(1000.0f, 200.0f, 300.0f, 250.0f, "Zone");
        cz->content->add(new Box(0, 0, 100, 60), 0, 0);
        cz->resize_to(300.0f, 250.0f);
        const float L = cz->abs_x(), T = cz->abs_y(), R = L + cz->w, B2 = T + cz->h;
        auto shape_at = [&hud](float x, float y) { hud.cursor(x, y); return hud.cursor_shape(); };
        check(shape_at(R - 2.0f, T + 120.0f) == CursorShape::ResizeH, "right edge reports the horizontal resize cursor");
        check(shape_at(L + 2.0f, T + 120.0f) == CursorShape::ResizeH, "left edge reports the horizontal resize cursor");
        check(shape_at(L + 150.0f, B2 - 2.0f) == CursorShape::ResizeV, "bottom edge reports the vertical resize cursor");
        check(shape_at(L + 150.0f, T + 8.0f) == CursorShape::ResizeV, "the top edge zone is 9 px, easy to grab");
        check(shape_at(R - 2.0f, B2 - 2.0f) == CursorShape::ResizeNWSE, "bottom-right corner reports NWSE");
        check(shape_at(L + 2.0f, T + 2.0f) == CursorShape::ResizeNWSE, "top-left corner reports NWSE");
        check(shape_at(R - 2.0f, T + 2.0f) == CursorShape::ResizeNESW, "top-right corner reports NESW");
        check(shape_at(L + 2.0f, B2 - 2.0f) == CursorShape::ResizeNESW, "bottom-left corner reports NESW");
        check(shape_at(L + 100.0f, T + 20.0f) == CursorShape::Arrow, "the header interior is the plain arrow");
        check(shape_at(L + 40.0f, T + 100.0f) == CursorShape::Arrow, "the body interior is the plain arrow");
        check(shape_at(R + 200.0f, T + 120.0f) == CursorShape::Arrow, "leaving the panel restores the arrow");
        // a resize drag keeps its cursor even when the pointer leaves the zone
        hud.cursor(R - 2.0f, T + 120.0f);
        hud.mouse_button(R - 2.0f, T + 120.0f, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
        hud.cursor(R + 100.0f, T + 400.0f);
        check(hud.cursor_shape() == CursorShape::ResizeH, "an active edge drag keeps the resize cursor");
        hud.mouse_button(R + 100.0f, T + 400.0f, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
        check(shape_at(5.0f, 900.0f) == CursorShape::Arrow, "after the drag the cursor is the arrow again");
        cz->close();

        auto* bd = new DockPanel(0.0f, 0.0f, 400.0f, 230.0f, "Dock");
        bd->dock = DockPanel::Dock::Bottom;
        bd->autoSize = false;
        bd->resizeEdges = DockPanel::EDGE_TOP;
        bd->layout();
        check(shape_at(800.0f, bd->abs_y() + 4.0f) == CursorShape::ResizeV, "the drawer's top handle reports the vertical cursor");
        check(shape_at(800.0f, bd->abs_y() + 120.0f) == CursorShape::Arrow, "elsewhere in the drawer: arrow");
        check(shape_at(2.0f, bd->abs_y() + 120.0f) == CursorShape::Arrow, "the drawer has no side resize zones");
        bd->close();
    }

    // ---- horizontal scrolling in panel bodies ------------------------------------------------
    {
        DockPanel::set_work_area(0.0f, 960.0f);
        auto* hp = new DockPanel(1100.0f, 480.0f, 260.0f, 220.0f, "Wide");
        Box* a = new Box(0, 0, 150, 40);
        Box* b = new Box(0, 0, 150, 40);
        Box* c = new Box(0, 0, 150, 40);
        hp->content->add(a, 0, 0);
        hp->content->add(b, 1, 0);
        hp->content->add(c, 2, 0);
        hp->resize_to(260.0f, 220.0f);
        check(hp->scrollX.needed() && !hp->scrollY.needed(), "wide content shows only a horizontal bar");
        check(hp->scrollX.max() > 0.0f && hp->viewW == hp->w - 2.0f * DockPanel::BORDER, "horizontal range = content - view");
        check(hud.find_topmost_widget(cx(a), cy(a)) == a, "a visible wide-row widget is hit");
        check(hud.find_topmost_widget(cx(c), cy(c)) != c, "a widget beyond the right edge is clipped");
        hud.cursor(hp->body_x() + 60.0f, hp->body_y() + 20.0f);
        check(hud.scroll(0.0f, -1.0f, true) && hp->scrollX.offset == DockPanel::SCROLL_STEP, "shift + wheel down scrolls right");
        check(hud.scroll(1.0f, 0.0f) && hp->scrollX.offset == 2.0f * DockPanel::SCROLL_STEP, "a horizontal wheel scrolls sideways");
        check(hud.scroll(0.0f, 1.0f, true) && hp->scrollX.offset == DockPanel::SCROLL_STEP, "shift + wheel up scrolls back");
        hp->scroll_x_to(99999.0f);
        check(hp->scrollX.offset == hp->scrollX.max(), "horizontal scroll clamps to the end");
        hp->scroll_x_to(-50.0f);
        check(hp->scrollX.offset == 0.0f, "horizontal scroll clamps to the start");
        hp->scroll_x_to(hp->scrollX.max());
        check(hud.find_topmost_widget(cx(c), cy(c)) == c && hud.find_topmost_widget(cx(a), cy(a)) != a,
              "scrolled to the end: the last widget is hit, the first is clipped");
        hp->scroll_x_to(0.0f);
        // dragging the bar: its middle puts the view halfway
        const float barY = hp->abs_y() + hp->h - DockPanel::BORDER - DockPanel::SCROLLBAR_W + 4.0f;
        check(hud.find_topmost_widget(hp->body_x() + hp->viewW * 0.5f, barY) == hp, "the scrollbar belongs to the panel, not the rows");
        click(hp->body_x() + hp->viewW * 0.5f, barY);
        check(std::fabs(hp->scrollX.offset - hp->scrollX.max() * 0.5f) < 1.0f, "clicking the middle of the bar scrolls halfway");
        // vertical overflow too: both bars, the view shrinks on both axes
        for (int i = 1; i < 8; ++i) hp->content->add(new Box(0, 0, 150, 40), 0, i);
        hp->layout();
        check(hp->scrollX.needed() && hp->scrollY.needed(), "tall and wide content shows both bars");
        check(hp->viewW == hp->w - 2.0f * DockPanel::BORDER - DockPanel::SCROLLBAR_W, "the vertical bar takes width from the view");
        // enough width: the bar goes away and the wheel is not consumed
        hp->resize_to(700.0f, 220.0f);
        check(!hp->scrollX.needed() && hp->scrollX.offset == 0.0f, "no horizontal bar when everything fits");
        hud.cursor(hp->body_x() + 60.0f, hp->body_y() + 20.0f);
        check(!hud.scroll(1.0f, 0.0f), "horizontal wheel is not consumed without overflow");
        hp->close();

        // ScrollPanel inside a parent panel: all geometry is absolute (S10)
        auto* parent = new Panel(0.0f, 0.0f);
        parent->x = 1000.0f; parent->y = 300.0f;
        auto* sp = new ScrollPanel(200.0f, 100.0f, 100.0f);
        Box* s0 = new Box(0, 0, 150, 40);
        Box* s1 = new Box(0, 0, 150, 40);
        sp->add(s0, 0, 0);
        sp->add(s1, 1, 0);
        for (int i = 1; i < 6; ++i) sp->add(new Box(0, 0, 150, 40), 0, i);
        parent->add(sp, 0, 0);
        parent->layout();
        sp->layout();
        check(sp->scrollX.needed() && sp->scrollY.needed(), "ScrollPanel shows both bars for wide, tall content");
        check(sp->hit(sp->abs_x() + 10.0f, sp->abs_y() + 10.0f) && !sp->hit(sp->x + 10.0f, sp->y + 10.0f),
              "ScrollPanel hit-testing uses absolute coordinates inside a parent");
        check(hud.find_topmost_widget(cx(s0), cy(s0)) == s0, "a row inside the viewport is hit");
        check(hud.find_topmost_widget(cx(s1), cy(s1)) != s1, "the second column is clipped by the viewport");
        hud.cursor(sp->abs_x() + 40.0f, sp->abs_y() + 20.0f);
        check(hud.scroll(0.0f, -1.0f, true) && sp->scrollX.offset > 0.0f, "ScrollPanel: shift + wheel scrolls sideways");
        check(hud.scroll(0.0f, -1.0f) && sp->scrollY.offset > 0.0f, "ScrollPanel: plain wheel scrolls vertically");
        sp->scrollX.scroll_to(0.0f);
        sp->scrollY.scroll_to(0.0f);
        sp->layout();
        const float vbarX = sp->abs_x() + sp->viewW + 4.0f;
        click(vbarX, sp->abs_y() + sp->viewH - 2.0f);
        check(sp->scrollY.offset > 0.0f, "clicking the vertical bar scrolls");
        parent->hide();
    }

    // ---- Escape closes the topmost overlay popup --------------------------------------------
    {
        std::vector<std::string> opts = {"a", "b", "c"};
        int pick = 0;
        auto* edd = new Dropdown(1200.0f, 40.0f, 200.0f, 52.0f, "", opts, &pick);
        vmath::vec4 ecolor(0.3f, 0.5f, 0.7f, 1.0f);
        auto* eswatch = new ColorSwatch(64.0f, 52.0f, &ecolor);
        eswatch->x = 1450.0f; eswatch->y = 40.0f;
        check(!hud.key(GLFW_KEY_ESCAPE, GLFW_PRESS), "Escape with no popup open passes through");
        edd->open_popup();
        eswatch->open_picker();
        check(hud.key(GLFW_KEY_ESCAPE, GLFW_PRESS) && !eswatch->picker_open() && edd->open,
              "Escape closes the topmost popup (the color picker) first");
        check(hud.key(GLFW_KEY_ESCAPE, GLFW_PRESS) && !edd->open && !edd->popup->is_open(), "the next Escape closes the dropdown popup");
        check(!hud.key(GLFW_KEY_ESCAPE, GLFW_PRESS), "then Escape passes through again");
        menu->open_menu();
        check(hud.key(GLFW_KEY_ESCAPE, GLFW_PRESS) && !menu->is_open(), "Escape closes an open menu too");
        // a focused picker field does not keep the picker open
        eswatch->open_picker();
        TextField<float>* rf = eswatch->picker->fields[0];
        click(cx(rf), cy(rf));
        check(rf->is_focused(), "a picker field takes focus when clicked");
        check(hud.key(GLFW_KEY_ESCAPE, GLFW_PRESS) && !eswatch->picker_open() && !rf->is_focused(),
              "Escape closes the picker even while one of its fields is focused");
        check(!hud.key(GLFW_KEY_ESCAPE, GLFW_RELEASE), "key release is ignored");
        edd->set_enabled(false);
    }

    // ---- tool strip number field (camera speed) --------------------------------------------
    {
        float speed = 1.0f;
        auto* strip2 = new ToolStrip();
        strip2->x = 700.0f; strip2->y = 500.0f;
        TextField<float>* field = strip2->add_number_field("Spd", [&speed] { return speed; },
                                                           [&speed](float v) { speed = std::min(std::max(v, 0.1f), 50.0f); });
        check(field->get_text() == "1", "number field starts at the getter value");
        speed = 2.5f;                       // the wheel changed it elsewhere
        strip2->refresh();
        check(field->get_text() == "2.5", "number field follows outside changes");
        click(cx(field), cy(field));
        check(field->is_focused(), "clicking the field focuses it (the HUD then keeps hotkeys away)");
        field->set_text("99");
        speed = 7.0f;
        strip2->refresh();
        check(field->get_text() == "99", "an edited field is not overwritten while focused");
        field->on_key(GLFW_KEY_ENTER, GLFW_PRESS);
        check(speed == 50.0f, "typed input is clamped by the setter");
        strip2->refresh();
        check(field->get_text() == "50", "field shows the clamped value after commit");
        strip2->hide();
    }

    // ---- color picker ----------------------------------------------------------------------
    {
        bool roundTrip = true;
        const float samples[][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0.5f, 0.5f, 0.5f}, {0.2f, 0.7f, 0.4f},
                                    {0.9f, 0.1f, 0.6f}, {0, 0, 0}, {1, 1, 1}, {0.33f, 0.12f, 0.95f}};
        for (const auto& c : samples) {
            const Rgb back = hsv_to_rgb(rgb_to_hsv({c[0], c[1], c[2]}));
            if (std::fabs(back.r - c[0]) > 1e-4f || std::fabs(back.g - c[1]) > 1e-4f || std::fabs(back.b - c[2]) > 1e-4f)
                roundTrip = false;
        }
        check(roundTrip, "RGB -> HSV -> RGB round trip");
        const Hsv red = rgb_to_hsv({1, 0, 0}), blue = rgb_to_hsv({0, 0, 1});
        check(std::fabs(red.h) < 1e-5f && std::fabs(blue.h - 2.0f / 3.0f) < 1e-5f && red.s == 1.0f && red.v == 1.0f,
              "known hues: red 0, blue 2/3");
    }
    vmath::vec4 colorValue(0.2f, 0.4f, 0.6f, 1.0f);
    int colorChanges = 0;
    auto* swatch = new ColorSwatch(56.0f, 30.0f, &colorValue);
    swatch->x = 300.0f; swatch->y = 300.0f;
    swatch->on_change = [&colorChanges](const vmath::vec4&) { ++colorChanges; };
    click(cx(swatch), cy(swatch));
    ColorPicker* picker = swatch->picker;
    check(swatch->picker_open() && picker->overlay, "clicking a swatch opens the picker as an overlay");
    const vmath::vec4 shownColor = picker->color();
    check(std::fabs(shownColor[0] - 0.2f) < 1e-4f && std::fabs(shownColor[1] - 0.4f) < 1e-4f &&
          std::fabs(shownColor[2] - 0.6f) < 1e-4f, "picker starts at the property color");
    // top-right corner of the square = full saturation and value of the current hue
    const float sqX = picker->abs_x() + picker->square_x(), sqY = picker->abs_y() + picker->square_y();
    click(sqX + ColorPicker::SQUARE - 1.0f, sqY + 1.0f);
    const Hsv now = rgb_to_hsv({colorValue[0], colorValue[1], colorValue[2]});
    check(colorChanges == 1 && now.s > 0.98f && now.v > 0.98f && std::fabs(now.h - rgb_to_hsv({0.2f, 0.4f, 0.6f}).h) < 0.01f,
          "click in the square writes back the same vec4 with the hue kept");
    click(picker->abs_x() + picker->hue_x() + 5.0f, sqY + 1.0f);
    check(colorValue[0] > 0.98f && colorValue[1] < 0.05f && colorValue[2] < 0.05f, "top of the hue bar gives red");
    click(picker->abs_x() + picker->alpha_x() + 5.0f, sqY + ColorPicker::SQUARE * 0.5f);
    check(std::fabs(colorValue[3] - 0.5f) < 0.01f, "alpha bar sets alpha");
    picker->set_color(vmath::vec4(0, 0, 0, 1));
    picker->set_color(vmath::vec4(0.5f, 0.5f, 0.5f, 1));
    check(picker->hsv.h < 0.01f || picker->hsv.h > 0.99f, "hue survives passing through black and grey");
    click(1500.0f, 50.0f);
    check(!swatch->picker_open(), "an outside click closes the picker");

    // ---- round 3: tool strip field size, compact auto-width menus, ellipsized titles -------
    {
        auto* strip3 = new ToolStrip();
        strip3->x = 900.0f; strip3->y = 600.0f;
        Button* tool = strip3->add_tool("World", [] {});
        float spd = 1.0f;
        TextField<float>* spdField = strip3->add_number_field("Spd", [&spd] { return spd; }, [&spd](float v) { spd = v; });
        strip3->layout();
        check(spdField->w == tool->w && spdField->h == tool->h && spdField->fixedSize,
              "the speed field has exactly the tool buttons' size");
        check(spdField->textSize == tool->textSize, "the speed field uses the tool strip font size");
        strip3->hide();

        auto* view = new MenuDropdown(110.0f, 52.0f, "View");
        view->x = 1300.0f; view->y = 700.0f;
        auto yes = [] { return true; };
        view->set_items({{"Scene Graph", [] {}, yes}, {"Material Editor", [] {}, yes},
                         {"Content Drawer", [] {}, yes}, {"Tool Strip", [] {}, yes}});
        view->open_menu();
        PopupList* vp = view->popup;
        bool fits = true;
        for (Button* b : vp->items)
            fits = fits && (HUD_PAD_X + b->textInset + measure_text(b->label, vp->textSize) + HUD_PAD_X <= b->w);
        check(vp->is_open() && fits, "every View row is wide enough for its label plus the check box");
        check(vp->w >= measure_text("Material Editor", vp->textSize) + vp->items[0]->textInset, "menu width grows to the widest label");
        check(vp->row_height() < HUD_CONTROL_H && vp->row_height() >= MenuDropdown::MENU_TEXT + 8.0f,
              "menu rows are compact but keep padding around the text");
        view->close_menu();
        view->set_items({{"A", [] {}}});
        view->open_menu();
        check(view->popup->w == view->w, "a menu with short labels is as wide as its button");
        view->close_menu();
        view->hide();

        check(ellipsize("Scene Graph", 32.0f, 1000.0f) == "Scene Graph", "ellipsize leaves text that fits alone");
        const std::string cut = ellipsize("Scene Graph", 32.0f, 120.0f);
        check(cut.size() > 3 && cut.substr(cut.size() - 3) == "..." && measure_text(cut, 32.0f) <= 120.0f,
              "ellipsize cuts long text and ends it with ...");
        auto* tp = new DockPanel(600.0f, 600.0f, 400.0f, 200.0f, "Scene Graph");
        tp->content->add(new Box(0, 0, 50, 40), 0, 0);
        tp->resize_to(400.0f, 200.0f);
        check(tp->display_title() == "Scene Graph", "a wide panel shows its whole title");
        tp->resize_to(tp->min_width() + 20.0f, 200.0f);
        const std::string shown = tp->display_title();
        check(shown != "Scene Graph" && shown.size() > 3 && shown.substr(shown.size() - 3) == "...",
              "a narrow panel ellipsizes its title");
        check(30.0f + measure_text(shown, HUD_FONT) <= tp->w - tp->header_height(),
              "the ellipsized title ends before the X button");
        tp->resize_to(40.0f, 200.0f);
        check(tp->w == tp->min_width() && tp->w > 40.0f, "panels cannot get narrower than the title minimum");
        check(!tp->display_title().empty(), "at the minimum width a few letters of the title stay visible");
        tp->close();
    }

    // ---- round 3: context menu (table of items), right-click, dialog -------------------------
    {
        std::vector<std::string> ran;
        bool pasteReady = false;
        auto* cm = new ContextMenu();
        auto table = [&]() {
            return std::vector<ContextMenu::Item>{
                {"Rename", [&ran] { ran.push_back("Rename"); }, {}},
                {"Delete", [&ran] { ran.push_back("Delete"); }, {}},
                {"Paste",  [&ran] { ran.push_back("Paste"); }, [&pasteReady] { return pasteReady; }},
            };
        };
        // a widget that opens the menu on right-click
        Box* item = new Box(1200.0f, 300.0f, 100.0f, 100.0f);
        item->on_context_menu = [&](float mx, float my) { cm->open_at(mx, my, table()); };
        check(hud.mouse_button(1250.0f, 350.0f, GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS), "a right-click on a widget with a context menu is consumed");
        hud.mouse_button(1250.0f, 350.0f, GLFW_MOUSE_BUTTON_RIGHT, GLFW_RELEASE);
        check(cm->is_open() && cm->popup->overlay && cm->popup->item_count() == 3, "right-click opens the context menu as an overlay with one row per table entry");
        check(cm->popup->abs_x() == 1250.0f && cm->popup->abs_y() == 350.0f, "the menu opens at the cursor");
        check(cm->popup->items[0]->label == "Rename" && cm->popup->items[1]->label == "Delete", "rows follow the table order");
        check(!cm->item_enabled(2) && !cm->popup->items[2]->enabled, "a table entry whose enabled() is false is greyed out");
        click(cx(cm->popup->items[2]), cy(cm->popup->items[2]));
        check(ran.empty() && cm->is_open(), "clicking a disabled entry does nothing");
        click(cx(cm->popup->items[1]), cy(cm->popup->items[1]));
        check(ran.size() == 1 && ran[0] == "Delete" && !cm->is_open(), "picking an entry closes the menu and runs it");
        cm->open_at(1250.0f, 350.0f, table());
        check(hud.key(GLFW_KEY_ESCAPE, GLFW_PRESS) && !cm->is_open(), "Escape closes the context menu");
        cm->open_at(1250.0f, 350.0f, table());
        click(100.0f, 900.0f);
        check(!cm->is_open(), "an outside click closes the context menu");
        check(!hud.mouse_button(5.0f, 940.0f, GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS), "a right-click on nothing is left to the app (camera look)");
        hud.mouse_button(5.0f, 940.0f, GLFW_MOUSE_BUTTON_RIGHT, GLFW_RELEASE);
        item->hide();

        auto* dlg = new Dialog();
        std::string submitted;
        int cancels = 0;
        dlg->onCancel = [&cancels] { ++cancels; };
        dlg->ask_text("Save Scene As", "Scene name:", "default", [&submitted](const std::string& t) {
            if (t == "taken") return std::string("taken already exists");
            submitted = t;
            return std::string();
        });
        check(dlg->is_open() && dlg->overlay && dlg->get_text() == "default", "ask_text opens prefilled, as an overlay");
        check(dlg->input->is_focused() && dlg->input->allSelected, "the text field has focus with the suggestion selected");
        for (char c : std::string("taken")) hud.character(static_cast<unsigned>(c));
        check(dlg->get_text() == "taken", "typing replaces the selected suggestion");
        hud.key(GLFW_KEY_ENTER, GLFW_PRESS);
        check(dlg->is_open() && dlg->get_error() == "taken already exists" && dlg->input->is_focused(),
              "a rejected name keeps the dialog open with the error and focus");
        hud.key(GLFW_KEY_BACKSPACE, GLFW_PRESS);
        hud.character('x');
        hud.key(GLFW_KEY_ENTER, GLFW_PRESS);
        check(!dlg->is_open() && submitted == "takex", "Enter submits an accepted name and closes the dialog");
        check(cancels == 0, "submitting is not a cancel");

        dlg->onCancel = [&cancels] { ++cancels; };
        dlg->ask_text("Rename", "New name:", "abc", [](const std::string&) { return std::string(); });
        check(hud.key(GLFW_KEY_ESCAPE, GLFW_PRESS) && !dlg->is_open() && cancels == 1, "Escape cancels the dialog");
        dlg->ask_text("Rename", "New name:", "abc", [](const std::string&) { return std::string(); });
        click(cx(dlg->cancelButton), cy(dlg->cancelButton));
        check(!dlg->is_open(), "Cancel closes the dialog");
        check(!hud.key(GLFW_KEY_ESCAPE, GLFW_PRESS), "with the dialog closed Escape falls through again");

        bool confirmed = false;
        dlg->ask_confirm("Delete", "Delete brick.dfmat?", "Delete", [&confirmed] { confirmed = true; });
        check(hud.mouse_button(5.0f, 940.0f, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS) && dlg->is_open(), "the dialog is modal: a click elsewhere is swallowed");
        hud.mouse_button(5.0f, 940.0f, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
        check(hud.key(GLFW_KEY_DELETE, GLFW_PRESS), "editor hotkeys (Delete) are held back while the dialog is open");
        int shortcutRuns = 0;
        hud.add_shortcut(GLFW_KEY_F9, 0, [&shortcutRuns] { ++shortcutRuns; });
        check(!hud.run_shortcut(GLFW_KEY_F9, GLFW_PRESS, 0) && shortcutRuns == 0, "shortcuts wait while a dialog is open");
        check(dlg->is_open() && !dlg->input && dlg->okButton->label == "Delete", "ask_confirm shows the confirm button and no text field");
        check(hud.find_topmost_widget(cx(dlg->okButton), cy(dlg->okButton)) == dlg->okButton, "the dialog's buttons are hit above other widgets");
        click(cx(dlg->okButton), cy(dlg->okButton));
        check(confirmed && !dlg->is_open(), "confirming runs the action and closes");
        dlg->show_message("Rename", "Name already in use");
        check(dlg->is_open() && !dlg->cancelButton, "show_message has just OK");
        click(cx(dlg->okButton), cy(dlg->okButton));
        check(!dlg->is_open(), "OK closes the message");
        check(hud.run_shortcut(GLFW_KEY_F9, GLFW_PRESS, 0) && shortcutRuns == 1, "shortcuts work again after the dialog closes");
    }

    // ---- round 4: menu hotkey hints and plain-key panel shortcuts ----------------------------
    {
        auto* vm = new MenuDropdown(110.0f, 52.0f, "View");
        bool open = false;
        vm->set_items({{"Scene Graph", [&open] { open = !open; }, [&open] { return open; }}});
        vm->open_menu();
        const float plainW = vm->popup_width();
        vm->close_menu();
        vm->set_items({{"Scene Graph", [&open] { open = !open; }, [&open] { return open; }, "C"}});
        vm->open_menu();
        check(vm->popup->hints.size() == 1 && vm->popup->hints[0] == "C", "menu items pass their hotkey hint to the popup");
        check(vm->popup_width() >= plainW + PopupList::HINT_GAP, "the popup widens to fit the hint");
        vm->close_menu();
        hud.add_shortcut(GLFW_KEY_C, 0, [vm] { vm->items[0].action(); });
        check(hud.run_shortcut(GLFW_KEY_C, GLFW_PRESS, 0) && open && vm->popup->item_checked(0), "a plain-key shortcut toggles and the check follows");
        check(!hud.run_shortcut(GLFW_KEY_C, GLFW_PRESS, GLFW_MOD_SHIFT) && open, "Shift+C is not the plain C shortcut");
        float spd = 1.0f;
        auto* strip4 = new ToolStrip();
        strip4->x = 700.0f; strip4->y = 560.0f;
        TextField<float>* f4 = strip4->add_number_field("Spd", [&spd] { return spd; }, [&spd](float v) { spd = v; });
        click(cx(f4), cy(f4));
        check(f4->is_focused() && !hud.run_shortcut(GLFW_KEY_C, GLFW_PRESS, 0) && open, "C is ignored while a text field is focused");
        f4->on_key(GLFW_KEY_ENTER, GLFW_PRESS);
        strip4->hide();
        vm->hide();
    }

    // ---- round 3: file browser -------------------------------------------------------------
    {
        namespace stdfs = std::filesystem;
        const stdfs::path tmp = stdfs::temp_directory_path() / "desertfox_browser_test";
        stdfs::remove_all(tmp);
        stdfs::create_directories(tmp / "beta");
        stdfs::create_directories(tmp / "Alpha" / "inner");
        for (const char* n : {"x.png", "Y.PNG", "notes.txt", ".hidden.png"}) std::ofstream(tmp / n) << "x";
        std::ofstream(tmp / "Alpha" / "deep.png") << "x";

        auto* fb = new FileBrowser();
        fb->set_filter({"png"});
        std::string picked;
        fb->onFileSelected = [&picked](const std::string& p) { picked = p; };
        fb->open_browser(tmp.string());
        check(fb->is_browser_open() && fb->overlay, "the file browser opens as an overlay panel");
        std::vector<std::string> names;
        for (const auto& e : fb->entries) names.push_back(e.name);
        check(names == std::vector<std::string>({"..", "Alpha", "beta", "x.png", "Y.PNG"}),
              "folders first, then files passing the (case-insensitive) filter, sorted; dot files hidden");
        check(fb->filterLabel->label == "Filter: .png", "the active filter is shown");
        check(fb->x + fb->w <= 1640.0f && fb->y >= 0.0f, "it opens inside the window");
        // single click selects, a second click on the same row is a double-click
        Button* alpha = fb->entries[1].button;
        click(cx(alpha), cy(alpha));
        check(fb->selectedPath == (tmp / "Alpha").string() && fb->openButton->enabled && fb->is_browser_open(),
              "a click selects without navigating or closing");
        click(cx(alpha), cy(alpha));
        check(stdfs::path(fb->currentPath) == tmp / "Alpha" && fb->selectedPath.empty(), "double-clicking a folder opens it");
        check(fb->entries.size() == 3 && fb->entries[1].name == "inner" && fb->entries[2].name == "deep.png", "the subfolder is listed");
        // breadcrumb: the last-but-one crumb is the test folder
        Button* crumb = static_cast<Button*>(fb->crumbs->cells[fb->crumbs->cells.size() - 2].widget);
        check(crumb->label == "desertfox_browser_test", "the breadcrumb lists every folder of the path");
        click(cx(crumb), cy(crumb));
        check(stdfs::path(fb->currentPath) == tmp, "clicking a breadcrumb navigates there");
        check(fb->entries[0].parentLink && fb->entries[0].button->label == "..", "a subfolder lists .. first");
        Button* dotdot = fb->entries[0].button;
        click(cx(dotdot), cy(dotdot));
        check(fb->selectedPath == tmp.parent_path().string() && stdfs::path(fb->currentPath) == tmp, "a click on .. selects it like a folder");
        click(cx(dotdot), cy(dotdot));
        check(stdfs::path(fb->currentPath) == tmp.parent_path(), "double-clicking .. opens the parent folder");
        fb->navigate(tmp.string());
        // pick a file with Open
        Button* xpng = fb->entries[3].button;
        click(cx(xpng), cy(xpng));
        click(cx(fb->openButton), cy(fb->openButton));
        check(picked == (tmp / "x.png").string() && !fb->is_browser_open(), "Open picks the selected file and closes");
        picked.clear();
        fb->open_browser();
        check(stdfs::path(fb->currentPath) == tmp, "reopening continues in the last folder");
        Button* ypng = fb->entries[4].button;
        click(cx(ypng), cy(ypng));
        click(cx(ypng), cy(ypng));
        check(picked == (tmp / "Y.PNG").string() && !fb->is_browser_open(), "double-clicking a file picks it");
        // movable and resizable like the other panels, Escape closes
        fb->open_browser();
        const float hh = fb->header_height();
        const float gx = fb->abs_x() + fb->w - hh - 20.0f, gy = fb->abs_y() + hh * 0.5f;
        hud.cursor(gx, gy);
        hud.mouse_button(gx, gy, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
        hud.cursor(gx - 100.0f, gy + 50.0f);
        hud.mouse_button(gx - 100.0f, gy + 50.0f, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
        check(fb->userPlaced, "dragging the header moves the file browser");
        const float oldW = fb->w;
        const float ex = fb->abs_x() + fb->w - 2.0f, ey = fb->abs_y() + fb->h * 0.5f;
        hud.cursor(ex, ey);
        hud.mouse_button(ex, ey, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
        hud.cursor(ex - 120.0f, ey);
        hud.mouse_button(ex - 120.0f, ey, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
        check(fb->w == oldW - 120.0f, "dragging its edge resizes the file browser");
        check(hud.key(GLFW_KEY_ESCAPE, GLFW_PRESS) && !fb->is_browser_open(), "Escape closes the file browser");
        fb->open_browser();
        const float closeX = fb->abs_x() + fb->w - hh * 0.5f, closeY = fb->abs_y() + hh * 0.5f;
        picked.clear();
        click(closeX, closeY);
        check(!fb->is_browser_open() && picked.empty(), "X closes without picking");
        fb->set_filter({});
        fb->open_browser(tmp.string());
        check(fb->entries.size() == 6, "without a filter every visible file is listed (plus ..)");
        // rooted browser (asset browsing): stops at its root, no "..", folders stay selectable
        fb->rootPath = tmp.string();
        fb->open_browser((tmp / "Alpha" / "inner").string());
        for (int i = 0; i < 6; ++i) fb->go_up();
        check(fb->at_root() && stdfs::path(fb->currentPath) == tmp, "repeated Up stops at the root");
        check(!fb->entries.empty() && !fb->entries[0].parentLink, "the root has no .. entry");
        Button* alpha2 = fb->entries[0].button;
        click(cx(alpha2), cy(alpha2));
        check(fb->selectedPath == (tmp / "Alpha").string(), "folders stay selectable at the root");
        click(cx(alpha2), cy(alpha2));
        check(stdfs::path(fb->currentPath) == tmp / "Alpha" && fb->entries[0].parentLink, "and open normally");
        fb->navigate(tmp.parent_path().string());
        check(stdfs::path(fb->currentPath) == tmp / "Alpha", "navigating above the root is refused");
        check(fb->crumbs->drawBackground && fb->crumbs->cells.size() == 2, "the path bar has its own background and starts at the root");
        // unrooted (imports): the file system root is the limit
        fb->rootPath.clear();
        fb->navigate("/");
        for (int i = 0; i < 3; ++i) fb->go_up();
        check(fb->currentPath == "/" && fb->at_root() && (fb->entries.empty() || !fb->entries[0].parentLink), "imports stop at the file system root");
        bool selectable = false;
        for (const auto& e : fb->entries)
            if (e.folder && e.button) { click(cx(e.button), cy(e.button)); selectable = fb->selectedPath == e.path; break; }
        check(selectable, "folders at the file system root stay selectable");
        fb->navigate("/tmp/../tmp/");
        check(fb->currentPath == "/tmp", "paths are normalized");
        fb->close_browser();
        stdfs::remove_all(tmp);
    }

    // ---- round 3: content-sized panels fit their title -----------------------------------------
    {
        auto* pp = new DockPanel(400.0f, 600.0f, 320.0f, 300.0f, "Properties");
        pp->content->add(new Label(200.0f, 28.0f, "(no selection)"), 0, 0);
        pp->layout();
        check(pp->autoSize && pp->w >= pp->title_width() && pp->display_title() == "Properties",
              "a content-sized panel grows to fit its full title");
        pp->resize_to(120.0f, 300.0f);
        check(pp->w >= pp->min_width() && pp->display_title() != "Properties" && pp->display_title().substr(pp->display_title().size() - 3) == "...",
              "resized narrow by hand, the title is ellipsized instead");
        pp->close();
    }

    // ---- round 5: content drawer ".." tile ---------------------------------------------------
    {
        // the controller is only used for create/import/open of real assets, which this test never
        // triggers; its methods are stubbed below
        alignas(EditorController) static unsigned char storage[sizeof(EditorController)];
        EditorController& controller = *reinterpret_cast<EditorController*>(storage);
        SceneModel model;
        ContentDrawer d(model, controller);
        d.init();
        d.update();
        check(!d.get_parent_tile(), "drawer: no .. tile at the assets root");
        bool upButton = false;
        for (auto& c : d.get_panel()->header_extras()->cells)
            if (auto* b = dynamic_cast<Button*>(c.widget); b && b->label == "Up") upButton = true;
        check(!upButton, "drawer: the separate Up button is gone");
        d.navigate("materials");
        d.update();
        Tile* up = d.get_parent_tile();
        check(up && up->label == "..", "drawer: a .. tile shows in a subfolder");
        if (up) {
            const auto& cells = d.get_panel()->content->cells;
            check(!cells.empty() && cells[0].widget == up, "drawer: .. is the first tile");
            if (d.get_create_tile() && cells.size() > 1)
                check(cells[1].widget == d.get_create_tile(), "drawer: .. comes before the + tile");
            click(cx(up), cy(up));
            d.update();
            check(d.parent_selected() && d.get_current_folder() == "materials", "drawer: a click on .. selects it");
            hud.mouse_button(cx(up), cy(up), GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS);
            hud.mouse_button(cx(up), cy(up), GLFW_MOUSE_BUTTON_RIGHT, GLFW_RELEASE);
            check(!d.get_context_menu()->is_open(), "drawer: .. has no context menu");
            Button* open = nullptr;
            for (auto& c : d.get_panel()->header_extras()->cells)
                if (auto* b = dynamic_cast<Button*>(c.widget); b && b->label == "Open") open = b;
            check(open && open->enabled, "drawer: Open is enabled while .. is selected");
            if (open) click(cx(open), cy(open));
            d.update();
            check(d.get_current_folder().empty() && !d.get_parent_tile(), "drawer: Open on .. goes to the parent (root)");
            d.navigate("materials");
            d.update();
            Tile* up2 = d.get_parent_tile();
            if (up2) { click(cx(up2), cy(up2)); click(cx(up2), cy(up2)); }
            d.update();
            check(up2 && d.get_current_folder().empty(), "drawer: double-clicking .. goes to the parent");
            d.navigate("meshes");
            d.update();
            check(d.get_parent_tile() != nullptr, "drawer: .. again in another subfolder");
        }
        d.get_panel()->hide();
    }

    // ---- round 5: close (X) button hover / pressed feedback ----------------------------------
    {
        auto* cp = new DockPanel(300.0f, 200.0f, 360.0f, 240.0f, "Close Test");
        cp->layout();
        const float hh = cp->header_height();
        const float xx = cp->abs_x() + cp->w - hh * 0.5f, xy = cp->abs_y() + hh * 0.5f;
        hud.cursor(cp->abs_x() + 120.0f, xy);
        check(cp->close_state() == DockPanel::CloseState::Normal, "X is normal while the cursor is elsewhere in the header");
        hud.cursor(xx, xy);
        check(cp->over_close(xx, xy) && cp->close_state() == DockPanel::CloseState::Hover, "hovering the X shows the hover state");
        hud.mouse_button(xx, xy, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS);
        check(cp->is_open() && cp->close_state() == DockPanel::CloseState::Pressed, "pressing the X shows the pressed state (not closed yet)");
        hud.cursor(xx - 80.0f, xy + 60.0f);
        check(cp->close_state() == DockPanel::CloseState::Normal, "dragging off the pressed X drops the pressed state");
        hud.mouse_button(xx - 80.0f, xy + 60.0f, GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE);
        check(cp->is_open(), "releasing off the X does not close the panel");
        hud.cursor(xx, xy);
        click(xx, xy);
        check(!cp->is_open(), "pressing and releasing on the X closes the panel");
        cp->open();
        hud.cursor(1600.0f, 900.0f);
        check(cp->close_state() == DockPanel::CloseState::Normal, "leaving the panel clears the X hover");
        cp->hide();
    }

    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}

// Stubs for the content drawer test: EditorController needs a Renderer, and the drawer only calls
// these for creating, importing or opening real assets.
bool EditorController::can_create_asset(AssetType) const { return false; }
std::string EditorController::create_asset(AssetType) { return {}; }
void EditorController::rescan_assets() {}
bool EditorController::activate_asset(const AssetEntry&) { return false; }
