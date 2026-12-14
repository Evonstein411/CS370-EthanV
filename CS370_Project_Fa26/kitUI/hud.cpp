#include "hud.h"

#include <vector>
#include <algorithm>
#include "../common/GLFWutils.h"

HUD& HUD::instance() {
    static HUD hud;
    return hud;
}

void HUD::set_screen_size(int w, int h) {
    screenW  = w;
    screenH = h;
}

int HUD::get_screen_height() {
    return screenH;
}

int HUD::get_screen_width() {
    return screenW;
}

void HUD::register_widget(Widget* w) {
    if (w) widgets.push_back(w);
}

void HUD::destroy_widget(Widget* w) {
    if (!w || w->pendingDelete) return;
    w->pendingDelete = true;
    w->hide();

    if (focused == w)  focused = nullptr;
    if (hovered == w)  hovered = nullptr;
    if (captured == w) captured = nullptr;
    if (dropTarget == w) dropTarget = nullptr;
    if (dragSource == w) { dragSource = nullptr; dragging = false; }

    std::vector<Widget*> kids = w->children;   // snapshot
    for (Widget* c : kids)
        destroy_widget(c);

    widgets.erase(std::remove(widgets.begin(), widgets.end(), w), widgets.end());

    if (handlingEvent)
        trash.push_back(w);
    else
        delete w;
}

void HUD::flush_destroyed() {
    for (Widget* w : trash)
        delete w;
    trash.clear();
}

void HUD::draw() {
    //build render context for Widgets
    RenderContext ctx;
    ctx.screenWidth  = screenW;
    ctx.screenHeight = screenH;
    ctx.projMatrix   = make_hud_ortho(screenW, screenH);
    ctx.cameraMatrix = vmath::mat4::identity();

    //update GL state
    begin_hud_pass();

    //sort widgets by priority
    std::vector<Widget*> topLevel;
    for (Widget* w : widgets) {
        if (w && !w->parent && !w->is_effectively_hidden())
            topLevel.push_back(w);
    }
    std::stable_sort(topLevel.begin(), topLevel.end(),
        [](Widget* a, Widget* b) { return a->priority < b->priority; });

    //draw (top-level overlays wait for the overlay pass)
    for (Widget* w : topLevel)
        if (!w->overlay)
            w->draw(ctx);

    // overlay pass: popups etc. on top of the entire HUD, lowest priority first
    for (Widget* w : collect_overlays())
        w->draw(ctx);

    if (dragging && dragSource)
        draw_drag_ghost(ctx);

    //restore GL state
    end_hud_pass();
}


void HUD::begin_hud_pass() const {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    // NOTE: IF YOU WANT TRANSPARENCY OF HUD ELEMENTS MAKE SURE ALPHA BLENDING IS ON
}

void HUD::end_hud_pass() const {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}


std::vector<Widget*> HUD::collect_overlays() const {
    std::vector<Widget*> overlays;
    for (Widget* w : widgets)
        if (w && w->overlay && !w->pendingDelete && !w->is_effectively_hidden())
            overlays.push_back(w);
    std::stable_sort(overlays.begin(), overlays.end(),
        [](Widget* a, Widget* b) { return a->priority < b->priority; });
    return overlays;
}

Widget* HUD::find_topmost(Widget* w, float mx, float my) {
    if (!w || w->is_effectively_hidden() || w->pendingDelete)
        return nullptr;

    for (auto it = w->children.rbegin(); it != w->children.rend(); ++it) {
        if (*it && (*it)->overlay) continue;   // overlays are hit-tested first, see find_topmost_widget
        if (*it && w->child_clipped(*it, mx, my)) continue;   // scrolled out of a clipped body
        if (Widget* hit = find_topmost(*it, mx, my))
            return hit;
    }
    return w->hit(mx, my) ? w : nullptr;
}

Widget* HUD::find_topmost_widget(float mx, float my) {
    // overlays sit on top of everything, so test them first, last drawn first
    const std::vector<Widget*> overlays = collect_overlays();
    for (auto it = overlays.rbegin(); it != overlays.rend(); ++it)
        if (Widget* hit = find_topmost(*it, mx, my))
            return hit;

    Widget* best = nullptr;
    int bestPriority = -1;

    for (Widget* w : widgets) {
        if (!w || w->parent || w->overlay) continue;
        if (Widget* hit = find_topmost(w, mx, my)) {
            if (!best || hit->priority >= bestPriority) {
                best = hit;
                bestPriority = hit->priority;
            }
        }
    }
    return best;
}

void HUD::begin_event() {
    eventDepth++;
    handlingEvent = true;
}

void HUD::end_event() {
    if (--eventDepth == 0) {
        handlingEvent = false;
        flush_destroyed();
    }
}

bool HUD::mouse_button(float mx, float my, int button, int action) {
    if (action == GLFW_PRESS) {
        if (Widget* m = modal_overlay()) {
            bool inside = false;
            for (Widget* p = find_topmost_widget(mx, my); p && !inside; p = p->parent) inside = (p == m);
            if (!inside) return true;   // modal: clicks elsewhere do nothing
        }
    }
    begin_event();
    bool consumed = false;

    if (action == GLFW_PRESS && button == GLFW_MOUSE_BUTTON_RIGHT) {
        // right-click: close outside popups (an open context menu), then offer it to the widget
        // under the cursor and its parents; unhandled right-clicks reach the app (camera look)
        Widget* hit = find_topmost_widget(mx, my);
        close_outside_overlays(hit);
        for (Widget* w = hit; w && !consumed; w = w->parent)
            if (!w->pendingDelete) consumed = w->on_context_click(mx, my);
    }
    else if (action == GLFW_PRESS && button == GLFW_MOUSE_BUTTON_LEFT) {
        Widget* hit = find_topmost_widget(mx, my);

        // open overlays that close on an outside press (e.g. the color picker)
        close_outside_overlays(hit);
        // clicked panels come to the front
        Widget* root = hit;
        while (root && root->parent) root = root->parent;
        if (root && root->raiseOnClick) raise(root);

        if (focused && focused != hit)
            focused->set_focused(false);
        focused = hit;
        if (hit)
            hit->set_focused(true);

        if (hit) {
            hit->on_click(mx, my);
            // on_click may have destroyed the widget (e.g. a rebuild)
            if (!hit->pendingDelete) {
                hit->grab();
                captured = hit;
                if (hit->draggable) {
                    dragSource = hit;
                    pressX = mx;
                    pressY = my;
                }
            }
            consumed = true;
        }
    }
    else if (action == GLFW_RELEASE && button == GLFW_MOUSE_BUTTON_LEFT) {
        if (dragging && dragSource) {
            Widget* source = dragSource;
            Widget* target = find_drop_target(mx, my);
            set_drop_target(nullptr);
            if (target)
                target->on_drop(source);   // may destroy widgets; destroy_widget clears our pointers
            else if (on_drop_outside && !find_topmost_widget(mx, my))
                on_drop_outside(source, mx, my);
            consumed = true;
        }
        end_drag();
        if (captured) {
            captured->on_release();
            captured = nullptr;
            consumed = true;
        }
    }

    end_event();
    return consumed;
}

void HUD::close_outside_overlays(Widget* hit) {
    for (Widget* o : collect_overlays()) {
        if (!o->on_outside_click) continue;
        bool inside = false;
        for (Widget* p = hit; p && !inside; p = p->parent)
            inside = (p == o || p == o->parent);
        if (!inside) o->on_outside_click();
    }
}

void HUD::raise(Widget* w) {
    auto it = std::find(widgets.begin(), widgets.end(), w);
    if (it == widgets.end() || it + 1 == widgets.end()) return;
    widgets.erase(it);
    widgets.push_back(w);
}

void HUD::add_shortcut(int key, int mods, std::function<void()> action) {
    shortcuts.push_back({key, mods, std::move(action)});
}

bool HUD::run_shortcut(int key, int action, int mods) {
    if (action != GLFW_PRESS) return false;
    if (focused && focused->is_focused()) return false;   // typing into a text field
    if (modal_overlay()) return false;
    constexpr int MOD_MASK = GLFW_MOD_SHIFT | GLFW_MOD_CONTROL | GLFW_MOD_ALT | GLFW_MOD_SUPER;
    for (const Shortcut& s : shortcuts)
        if (s.key == key && s.mods == (mods & MOD_MASK)) {
            begin_event();
            s.action();
            end_event();
            return true;
        }
    return false;
}

bool HUD::scroll(float dx, float dy, bool shift) {
    if (shift && dx == 0.0f) { dx = -dy; dy = 0.0f; }   // shift + wheel down = scroll right
    begin_event();
    bool consumed = false;
    for (Widget* w = find_topmost_widget(mouseX, mouseY); w && !consumed; w = w->parent)
        consumed = w->on_scroll(dx, dy);
    end_event();
    return consumed;
}

bool HUD::cursor(float mx, float my) {
    mouseX = mx;
    mouseY = my;
    Widget* hit = find_topmost_widget(mx, my);

    if (dragSource && !dragging) {
        const float dx = mx - pressX, dy = my - pressY;
        if (dx * dx + dy * dy >= DRAG_THRESHOLD * DRAG_THRESHOLD)
            dragging = true;
    }
    if (dragging && dragSource)
        set_drop_target(find_drop_target(mx, my));

    if (hovered && hovered != hit)
        hovered->hovered = false;
    hovered = hit;
    if (hit) {
        hit->hovered = true;
        hit->on_hover(mx, my);
    }

    if (captured)
        captured->on_drag(mx, my);
    const Widget* source = captured ? captured : hit;   // a drag keeps the cursor it started with
    cursorShape = source ? source->cursor_at(mx, my) : CursorShape::Arrow;
    return captured != nullptr;
}

bool HUD::character(unsigned int codepoint) {
    if (focused && focused->is_focused()) {
        focused->on_char(codepoint);
        return true;
    }
    return false;
}

Widget* HUD::modal_overlay() const {
    const std::vector<Widget*> overlays = collect_overlays();
    for (auto it = overlays.rbegin(); it != overlays.rend(); ++it)
        if ((*it)->modal) return *it;
    return nullptr;
}

bool HUD::dismiss_topmost_overlay() {
    const std::vector<Widget*> overlays = collect_overlays();
    for (auto it = overlays.rbegin(); it != overlays.rend(); ++it) {
        Widget* o = *it;
        if (!o->on_dismiss) continue;
        o->on_dismiss();
        // typing focus inside the closed popup (e.g. a picker field) ends with it
        for (Widget* p = focused; p; p = p->parent)
            if (p == o) { clear_focus(); break; }
        return true;
    }
    return false;
}

bool HUD::key(int key, int action) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        begin_event();
        const bool dismissed = dismiss_topmost_overlay();
        end_event();
        if (dismissed) return true;   // otherwise Escape falls through (text field, then the editor)
    }
    begin_event();
    bool consumed = false;
    // only widgets that take typing (text fields) swallow keys; a clicked button must not
    // eat editor hotkeys such as E/R/T, Delete or the camera keys
    if (focused && focused->is_focused()) {
        focused->on_key(key, action);
        consumed = true;
    }
    if (!consumed && modal_overlay()) consumed = true;   // no editor hotkeys behind a dialog
    end_event();
    return consumed;
}

void HUD::focus(Widget* w) {
    if (focused && focused != w) focused->set_focused(false);
    focused = w;
    if (w) w->set_focused(true);
}

void HUD::clear_focus() {
    if (focused)
        focused->set_focused(false);
    focused = nullptr;
}


Widget* HUD::find_drop_target(float mx, float my) {
    if (!dragSource) return nullptr;
    for (Widget* w = find_topmost_widget(mx, my); w; w = w->parent) {
        if (w == dragSource) return nullptr;   // dropped back on itself: cancel
        if (!w->pendingDelete && w->accepts_drop(dragSource)) return w;
    }
    return nullptr;
}

void HUD::set_drop_target(Widget* target) {
    if (dropTarget == target) return;
    if (dropTarget) dropTarget->dropHovered = false;
    dropTarget = target;
    if (dropTarget) dropTarget->dropHovered = true;
}

void HUD::end_drag() {
    set_drop_target(nullptr);
    dragSource = nullptr;
    dragging = false;
}

void HUD::draw_drag_ghost(const RenderContext& ctx) const {
    const std::string text = dragSource->drag_label();
    if (text.empty()) return;
    const float size = HUD_FONT * 0.75f;
    const float gw = ctx.text_width(text, size) + HUD_PAD_X * 2.0f;
    const float gh = size + HUD_PAD_Y * 2.0f;
    const float gx = mouseX + 14.0f, gy = mouseY + 10.0f;
    const vmath::vec4 ghostColor(HUD_ACCENT[0], HUD_ACCENT[1], HUD_ACCENT[2], 0.75f);
    ctx.draw_solid_quad(ghostColor, vmath::translate(gx, gy, 0.0f) * vmath::scale(gw, gh, 1.0f));
    ctx.draw_string(text, gx + HUD_PAD_X, gy + HUD_PAD_Y, size);
}
