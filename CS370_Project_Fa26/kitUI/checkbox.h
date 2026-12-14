#ifndef CS370_FA26_CHECKBOX_H
#define CS370_FA26_CHECKBOX_H

#include "widget.h"
#include "rendercontext.h"
#include <functional>
#include <string>

// A small check box (box + checkmark) with an optional label to its right.
// State comes from value (bool*) or getter, so it always shows the real state; clicking flips
// it, writes value (if set) and calls on_change with the new state.
struct Checkbox : Widget {
    bool* value = nullptr;
    std::function<bool()> getter;
    std::function<void(bool)> on_change;
    std::string label;
    bool enabled = true;
    float boxSize = HUD_FONT;   // the drawn box matches the text height
    float textSize = HUD_FONT;
    bool localState = false;     // used when neither value nor getter is set

    // size = the row height the box is centered in (default: one control row)
    explicit Checkbox(float size = HUD_CONTROL_H, bool* value = nullptr, std::string label = "");

    bool is_checked() const;
    void set_checked(bool checked);   // no callback
    void toggle();                    // flips and calls on_change

    void draw_self(const RenderContext& ctx) override;
    void on_click(float mx, float my) override;
};

// Shared look: draws a check box with its top-left at (x, y). Menus reuse it for check items.
void draw_check_box(const RenderContext& ctx, float x, float y, float size, bool checked, bool enabled = true);

#endif // CS370_FA26_CHECKBOX_H
