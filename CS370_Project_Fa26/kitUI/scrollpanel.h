#ifndef CS370_FA26_SCROLLPANEL_H
#define CS370_FA26_SCROLLPANEL_H

#include "panel.h"
#include "rendercontext.h"
#include "scrollbar.h"

// A grid Panel with a fixed-size viewport that scrolls vertically and horizontally. A bar shows
// only on an axis whose content overflows. The wheel scrolls vertically, shift + wheel or a
// horizontal wheel scrolls sideways, bars can be clicked and dragged. All geometry is in
// absolute coordinates (abs_x/abs_y), so it works inside parent panels.
struct ScrollPanel : Panel {
    static constexpr float WHEEL_STEP = 48.0f;   // pixels per wheel notch

    float viewportHeight = 200.0f;
    ScrollAxis scrollX;
    ScrollAxis scrollY;
    float viewW = 0.0f;   // visible content area (bars excluded), set by layout()
    float viewH = 0.0f;

    ScrollPanel(float w, float h, float viewH = 200.0f);
    ScrollPanel(float x, float y, float w, float h, float viewH = 200.0f);
    ~ScrollPanel() override;

    void layout() override;
    void scroll_by(float dy) { scrollY.scroll_by(-dy); }   // positive = toward the start (wheel up)

    bool hit(float mx, float my) const override;
    bool child_clipped(const Widget* child, float mx, float my) const override;
    void on_click(float mx, float my) override;
    void on_drag(float mx, float my) override;
    void on_release() override;
    bool on_scroll(float dx, float dy) override;

    void draw_self(const RenderContext& ctx) override;
    void draw_after(const RenderContext& ctx) override;

private:
    enum class Drag { None, ScrollX, ScrollY };
    Drag drag = Drag::None;
    void scroll_from_mouse(bool vertical, float mx, float my);
};

#endif
