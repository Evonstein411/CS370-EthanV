#include "scrollbar.h"

void draw_scrollbar(const RenderContext& ctx, float x, float y, float length, bool vertical, const ScrollAxis& axis) {
    const float t = ScrollAxis::THICKNESS;
    const float w = vertical ? t : length;
    const float h = vertical ? length : t;
    ctx.draw_solid_quad(vmath::vec4(0.12f, 0.12f, 0.12f, 0.9f), vmath::translate(x, y, 0.0f) * vmath::scale(w, h, 1.0f));
    const float len = axis.thumb_length(length);
    const float pos = axis.thumb_position(length);
    const vmath::vec4 thumb(0.6f, 0.6f, 0.6f, 1.0f);
    if (vertical)
        ctx.draw_solid_quad(thumb, vmath::translate(x + 2.0f, y + pos, 0.0f) * vmath::scale(t - 4.0f, len, 1.0f));
    else
        ctx.draw_solid_quad(thumb, vmath::translate(x + pos, y + 2.0f, 0.0f) * vmath::scale(len, t - 4.0f, 1.0f));
}
