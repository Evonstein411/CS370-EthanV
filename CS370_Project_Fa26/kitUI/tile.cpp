#include "tile.h"
#include "../common/GLFWutils.h"
#include <algorithm>

Tile::Tile(float w, float h, std::string label, std::string tag, const vmath::vec4& iconColor)
    : Widget(w, h), label(std::move(label)), tag(std::move(tag)), iconColor(iconColor) {
    prefW = w;
    prefH = h;
}

static std::string fit_text(const RenderContext& ctx, std::string text, float size, float maxW) {
    if (ctx.text_width(text, size) <= maxW) return text;
    while (text.size() > 1 && ctx.text_width(text + "..", size) > maxW)
        text.pop_back();
    return text + "..";
}

void Tile::draw_self(const RenderContext& ctx) {
    const float ax = abs_x(), ay = abs_y();
    const vmath::vec4 bg = selected ? HUD_ACCENT : (hovered ? HUD_HIGHLIGHTED : HUD_FIELD);
    ctx.draw_solid_quad(bg, vmath::translate(ax, ay, 0.0f) * vmath::scale(w, h, 1.0f));

    // icon square
    constexpr float CAPTION_SIZE = 20.0f;
    constexpr float TAG_SIZE = 24.0f;
    const float captionH = CAPTION_SIZE + HUD_PAD_Y;
    const float icon = std::min(w - HUD_PAD_X * 2.0f, h - captionH - HUD_PAD_Y * 2.0f);
    const float ix = ax + (w - icon) * 0.5f;
    const float iy = ay + HUD_PAD_Y;
    ctx.draw_solid_quad(iconColor, vmath::translate(ix, iy, 0.0f) * vmath::scale(icon, icon, 1.0f));
    const float tagW = ctx.text_width(tag, TAG_SIZE);
    ctx.draw_string(tag, ix + (icon - tagW) * 0.5f, iy + (icon - TAG_SIZE) * 0.5f, TAG_SIZE);

    // caption
    const std::string caption = fit_text(ctx, label, CAPTION_SIZE, w - HUD_PAD_X);
    const float capW = ctx.text_width(caption, CAPTION_SIZE);
    ctx.draw_string(caption, ax + (w - capW) * 0.5f, ay + h - captionH, CAPTION_SIZE);
}

void Tile::on_click(float /*mx*/, float /*my*/) {
    const double now = glfwGetTime();
    if (lastClickTime >= 0.0 && now - lastClickTime <= DOUBLE_CLICK_SECONDS) {
        lastClickTime = -1.0;
        if (on_activate) on_activate();   // may rebuild the grid; HUD defers deleting this tile
        return;
    }
    lastClickTime = now;
    if (on_select) on_select();
}
