#include "checkbox.h"
#include "hud.h"
#include <algorithm>
#include <cmath>

namespace {
    // a stroke of small squares from (x0, y0) to (x1, y1)
    void draw_stroke(const RenderContext& ctx, const vmath::vec4& color,
                     float x0, float y0, float x1, float y1, float thickness) {
        const float len = std::hypot(x1 - x0, y1 - y0);
        const int steps = std::max(1, static_cast<int>(len));
        for (int i = 0; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            const float px = x0 + (x1 - x0) * t - thickness * 0.5f;
            const float py = y0 + (y1 - y0) * t - thickness * 0.5f;
            ctx.draw_solid_quad(color, vmath::translate(px, py, 0.0f) * vmath::scale(thickness, thickness, 1.0f));
        }
    }
}

void draw_check_box(const RenderContext& ctx, float x, float y, float size, bool checked, bool enabled) {
    const vmath::vec4 border = enabled ? vmath::vec4(0.85f, 0.75f, 0.55f, 1.0f) : HUD_DISABLED;
    ctx.draw_solid_quad(border, vmath::translate(x, y, 0.0f) * vmath::scale(size, size, 1.0f));
    const float inset = 2.0f;
    const vmath::vec4 fill = checked ? (enabled ? HUD_ACCENT : HUD_DISABLED) : HUD_FIELD;
    ctx.draw_solid_quad(fill, vmath::translate(x + inset, y + inset, 0.0f) *
                              vmath::scale(size - inset * 2.0f, size - inset * 2.0f, 1.0f));
    if (!checked) return;
    const vmath::vec4 mark(1.0f, 1.0f, 1.0f, 1.0f);
    const float t = std::max(2.0f, size * 0.13f);
    draw_stroke(ctx, mark, x + size * 0.22f, y + size * 0.52f, x + size * 0.42f, y + size * 0.72f, t);
    draw_stroke(ctx, mark, x + size * 0.42f, y + size * 0.72f, x + size * 0.78f, y + size * 0.28f, t);
}

Checkbox::Checkbox(float size, bool* value, std::string label)
    : Widget(size, size), value(value), label(std::move(label)) {
    boxSize = std::max(12.0f, std::min(HUD_FONT, size - 6.0f));
    w = boxSize + 8.0f;          // a little slack around the box, not a whole square cell
    prefW = w;
    prefH = h;
}

bool Checkbox::is_checked() const {
    if (getter) return getter();
    if (value) return *value;
    return localState;
}

void Checkbox::set_checked(bool checked) {
    if (value) *value = checked;
    localState = checked;
}

void Checkbox::toggle() {
    const bool next = !is_checked();
    set_checked(next);
    if (on_change) on_change(next);
}

void Checkbox::draw_self(const RenderContext& ctx) {
    if (!label.empty()) {
        w = boxSize + 8.0f + HUD_PAD_X + ctx.text_width(label, textSize);
        prefW = w;
    }
    const float bx = abs_x() + 4.0f;
    const float by = abs_y() + (h - boxSize) * 0.5f;
    if (hovered && enabled)
        ctx.draw_solid_quad(HUD_HIGHLIGHTED, vmath::translate(abs_x(), by - 2.0f, 0.0f) * vmath::scale(boxSize + 8.0f, boxSize + 4.0f, 1.0f));
    draw_check_box(ctx, bx, by, boxSize, is_checked(), enabled);
    if (!label.empty()) {
        const float textY = abs_y() + (h + ctx.cap_height(textSize)) * 0.5f - textSize;
        ctx.draw_string(label, abs_x() + boxSize + 8.0f + HUD_PAD_X, textY, textSize, enabled ? TEXT_COLOR : DISABLED_TEXT_COLOR);
    }
}

void Checkbox::on_click(float, float) {
    if (enabled) toggle();
}
