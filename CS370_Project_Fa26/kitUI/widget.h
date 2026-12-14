#ifndef CS370_FA26_WIDGET_H
#define CS370_FA26_WIDGET_H

#include <vector>
#include <functional>
#include <string>

#include "rendercontext.h"

enum class Alignment {
    START,
    CENTER,
    END,
    STRETCH
};


struct Widget {
    float x = 0, y = 0, w = 0, h = 0;
    float prefW = 0, prefH = 0;
    bool hidden = false;
    bool hovered = false;
    bool grabbed = false;
    bool stretched = false;
    bool pendingDelete = false;
    int priority = 0;
    bool overlay = false;
    bool raiseOnClick = false;   // top-level widgets with this come to the front when clicked
    std::function<void()> on_outside_click;   // open overlays: a press outside it and its parent   // drawn on top of the whole HUD in the overlay pass, still a child for layout/hits

    std::function<void(float, float)> on_drag_callback;
    std::function<void()> on_release_callback;

    // Drag and drop (driven by HUD). A draggable widget starts a drag once the mouse moves past
    // HUD's threshold while pressed; on release HUD offers it to the widget under the cursor,
    // walking up the parents until one accepts. on_drop_callback returns true when it took the drop.
    bool draggable = false;
    bool dropHovered = false;   // set by HUD while a drag hovers an accepting target
    std::function<bool(Widget* source)> on_drop_callback;

    std::vector<Widget*> children;
    Widget* parent = nullptr;

    explicit Widget(float w, float h);
    virtual ~Widget();

    float abs_x() const;
    float abs_y() const;

    void draw(const RenderContext& ctx);
    virtual void draw_self(const RenderContext& ctx) = 0;
    virtual void draw_children(const RenderContext& ctx);
    virtual void draw_after(const RenderContext& ctx) {}

    virtual void set_focused(bool /*focused*/) {}
    virtual bool is_focused() const { return false; }

    virtual void on_char(unsigned int) {}
    virtual void on_key(int key, int action) {}
    virtual void on_click(float mx, float my) {}
    virtual void on_hover(float mx, float my) {}
    virtual bool on_scroll(float /*dy*/) { return false; }   // mouse wheel; true = consumed
    // true when this child must not be hit at (mx, my), e.g. it is scrolled out of a clipped body
    virtual bool child_clipped(const Widget* /*child*/, float /*mx*/, float /*my*/) const { return false; }

    virtual bool hit(float mx, float my) const;

    virtual bool accepts_drop(Widget* source) const { return static_cast<bool>(on_drop_callback); }
    virtual bool on_drop(Widget* source) { return on_drop_callback && on_drop_callback(source); }
    virtual std::string drag_label() const { return ""; }

    void mark_for_delete();
    virtual void on_drag(float mx, float my);
    virtual void on_release();
    void grab();

    Widget* get_parent() const { return parent; }
    void add_child(Widget* child);
    void remove_child(Widget* child);
    void set_parent(Widget* new_parent);
    bool is_child() const { return parent != nullptr; }

    void set_priority(int p) { priority = p; }
    bool is_hidden() const { return hidden; }
    bool is_effectively_hidden() const;
    void hide() { hidden = true; }
    void show() { hidden = false; }
    void set_hidden(bool newHidden) { hidden = newHidden; }
};

#endif //CS370_FA26_WIDGET_H
