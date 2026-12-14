#ifndef KITUI_HUD_H
#define KITUI_HUD_H

#include "widget.h"
#include <vector>
#include <functional>



class HUD {
public:
    static HUD& instance();

    void register_widget(Widget* w);
    void destroy_widget(Widget* w);
    void flush_destroyed();

    void draw();
    Widget* find_topmost_widget(float mx, float my);   // widget a click at (mx, my) would reach

    bool mouse_button(float mx, float my, int button, int action);
    bool cursor(float mx, float my);
    bool character(unsigned int codepoint);
    bool key(int key, int action);   // Escape first dismisses the topmost open overlay popup
    bool dismiss_topmost_overlay();  // true if an overlay with on_dismiss was closed
    Widget* modal_overlay() const;   // the open modal overlay (a dialog), if any
    // Wheel at the last cursor position; bubbles up the parents until one consumes it. With shift
    // held a vertical wheel scrolls horizontally.
    bool scroll(float dx, float dy, bool shift = false);
    bool scroll(float dy) { return scroll(0.0f, dy, false); }
    CursorShape cursor_shape() const { return cursorShape; }   // what the app should show
    void raise(Widget* w);   // a top-level widget to the front of its priority band
    // Keyboard shortcuts (e.g. Ctrl+Space). Run by the app after HUD::key, never while a text
    // field has focus. mods are GLFW_MOD_* bits.
    void add_shortcut(int key, int mods, std::function<void()> action);
    bool run_shortcut(int key, int action, int mods);   // wheel at the last cursor position; bubbles up parents until consumed

    void clear_focus();
    void focus(Widget* w);   // give keyboard focus (e.g. a dialog's text field)
    bool is_dragging() const { return dragging; }
    // Called when a drag is released over no widget at all (e.g. the 3D viewport).
    std::function<bool(Widget* source, float mx, float my)> on_drop_outside;
    Widget* get_drag_source() const { return dragging ? dragSource : nullptr; }
    void set_screen_size(int w, int h);
    int get_screen_width();
    int get_screen_height();



private:
    HUD() = default;

    struct Shortcut { int key; int mods; std::function<void()> action; };
    std::vector<Shortcut> shortcuts;
    CursorShape cursorShape = CursorShape::Arrow;
    int screenW = 0;
    int screenH = 0;

    std::vector<Widget*> widgets;
    std::vector<Widget*> trash;
    Widget* captured = nullptr;
    Widget* hovered = nullptr;
    Widget* focused = nullptr;
    bool handlingEvent = false;
    int eventDepth = 0;

    // drag and drop
    static constexpr float DRAG_THRESHOLD = 6.0f;
    Widget* dragSource = nullptr;
    Widget* dropTarget = nullptr;
    bool dragging = false;
    float pressX = 0.0f, pressY = 0.0f;
    float mouseX = 0.0f, mouseY = 0.0f;

    Widget* find_drop_target(float mx, float my);
    void set_drop_target(Widget* target);
    void end_drag();
    void close_outside_overlays(Widget* hit);   // overlays with on_outside_click not containing hit
    void draw_drag_ghost(const RenderContext& ctx) const;

    std::vector<Widget*> collect_overlays() const;   // visible overlay widgets, stable-sorted by priority
    Widget* find_topmost(Widget* w, float mx, float my);

    void begin_event();
    void end_event();

    void begin_hud_pass() const;
    void end_hud_pass() const;

};



#endif //KITUI_HUD_H
