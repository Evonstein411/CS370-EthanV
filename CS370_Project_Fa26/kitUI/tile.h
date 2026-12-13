#ifndef CS370_FA26_TILE_H
#define CS370_FA26_TILE_H

#include <functional>
#include <string>
#include "widget.h"
#include "rendercontext.h"

// Icon + caption tile for grid browsers. Click selects, double-click activates.
// Set draggable to let HUD drag it (drag_label is the caption).
struct Tile : Widget {
    std::string label;
    std::string tag;                 // short text drawn on the icon
    vmath::vec4 iconColor = HUD_BUTTON;
    bool selected = false;

    std::function<void()> on_select;
    std::function<void()> on_activate;

    static constexpr double DOUBLE_CLICK_SECONDS = 0.35;

    Tile(float w, float h, std::string label, std::string tag, const vmath::vec4& iconColor);

    void draw_self(const RenderContext& ctx) override;
    void on_click(float mx, float my) override;
    std::string drag_label() const override { return label; }

private:
    double lastClickTime = -1.0;
};

#endif // CS370_FA26_TILE_H
