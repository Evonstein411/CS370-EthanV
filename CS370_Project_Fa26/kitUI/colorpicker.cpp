#include "colorpicker.h"
#include "hud.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
    const vmath::vec4 BACKDROP(0.3f, 0.3f, 0.3f, 1.0f);   // what transparent colors are shown over

    vmath::vec4 to_vec4(const Rgb& c, float a = 1.0f) { return vmath::vec4(c.r, c.g, c.b, a); }

    // alpha shown by mixing with the backdrop (the HUD pass draws opaque quads)
    vmath::vec4 shown(const vmath::vec4& c) {
        const float a = std::clamp(c[3], 0.0f, 1.0f);
        return vmath::vec4(c[0] * a + BACKDROP[0] * (1.0f - a), c[1] * a + BACKDROP[1] * (1.0f - a),
                           c[2] * a + BACKDROP[2] * (1.0f - a), 1.0f);
    }

    void quad(const RenderContext& ctx, const vmath::vec4& c, float x, float y, float w, float h) {
        ctx.draw_solid_quad(c, vmath::translate(x, y, 0.0f) * vmath::scale(w, h, 1.0f));
    }

    void frame(const RenderContext& ctx, const vmath::vec4& c, float x, float y, float w, float h, float t = 2.0f) {
        quad(ctx, c, x, y, w, t);
        quad(ctx, c, x, y + h - t, w, t);
        quad(ctx, c, x, y, t, h);
        quad(ctx, c, x + w - t, y, t, h);
    }

    constexpr float FIELD_TEXT = 22.0f;
    constexpr float FIELD_H = 36.0f;
}

ColorPicker::ColorPicker()
    : Widget(PAD * 4.0f + SQUARE + BAR_W * 2.0f, PAD * 3.0f + SQUARE + FIELD_H) {
    hidden = true;
    const char* labels[] = {"R", "G", "B", "A"};
    const float fieldW = (w - PAD * 2.0f - 3.0f * 4.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        auto* tf = new TextField<float>(fieldW, FIELD_H, labels[i], 6, true);
        tf->textSize = FIELD_TEXT;
        tf->x = PAD + static_cast<float>(i) * (fieldW + 4.0f);
        tf->y = PAD * 2.0f + SQUARE;
        tf->onCommit = [this, i](float v) {
            vmath::vec4 c = color();
            c[i] = std::clamp(v, 0.0f, 1.0f);
            set_color(c);
            changed();
        };
        add_child(tf);
        fields[i] = tf;
    }
}

void ColorPicker::set_color(const vmath::vec4& c) {
    const Hsv next = rgb_to_hsv({c[0], c[1], c[2]});
    // keep the hue (and saturation) when the color is grey or black, so dragging back restores it
    if (next.v > 0.0f) {
        if (next.s > 0.0f) hsv.h = next.h;
        hsv.s = next.s;
    }
    hsv.v = next.v;
    alpha = std::clamp(c[3], 0.0f, 1.0f);
    refresh_fields();
}

vmath::vec4 ColorPicker::color() const {
    return to_vec4(hsv_to_rgb(hsv), alpha);
}

void ColorPicker::refresh_fields() {
    const vmath::vec4 c = color();
    for (int i = 0; i < 4; ++i) {
        if (!fields[i] || fields[i]->is_focused()) continue;
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%.2f", c[i]);
        fields[i]->set_text(buf);
    }
}

ColorPicker::Area ColorPicker::area_at(float lx, float ly) const {
    if (ly < square_y() || ly > square_y() + SQUARE) return Area::None;
    if (lx >= square_x() && lx <= square_x() + SQUARE) return Area::Square;
    if (lx >= hue_x() && lx <= hue_x() + BAR_W) return Area::Hue;
    if (lx >= alpha_x() && lx <= alpha_x() + BAR_W) return Area::Alpha;
    return Area::None;
}

void ColorPicker::apply_at(float mx, float my) {
    const float u = std::clamp((mx - abs_x() - square_x()) / SQUARE, 0.0f, 1.0f);
    const float t = std::clamp((my - abs_y() - square_y()) / SQUARE, 0.0f, 1.0f);
    switch (dragArea) {
        case Area::Square: hsv.s = u; hsv.v = 1.0f - t; break;
        case Area::Hue:    hsv.h = std::min(t, 0.9999f); break;
        case Area::Alpha:  alpha = 1.0f - t; break;
        default: return;
    }
    refresh_fields();
    changed();
}

void ColorPicker::changed() {
    if (on_change) on_change(color());
}

void ColorPicker::on_click(float mx, float my) {
    dragArea = area_at(mx - abs_x(), my - abs_y());
    apply_at(mx, my);
}

void ColorPicker::on_drag(float mx, float my) {
    if (dragArea != Area::None) apply_at(mx, my);
    Widget::on_drag(mx, my);
}

void ColorPicker::on_release() {
    dragArea = Area::None;
    Widget::on_release();
}

void ColorPicker::draw_self(const RenderContext& ctx) {
    // fields size themselves to their text; lay them out in a row and grow to fit them
    float fx = PAD, fieldH = FIELD_H;
    for (TextField<float>* tf : fields) {
        tf->resize(ctx);
        tf->x = fx;
        tf->y = PAD * 2.0f + SQUARE;
        fx += tf->w + 4.0f;
        fieldH = std::max(fieldH, tf->h);
    }
    w = std::max(PAD * 4.0f + SQUARE + BAR_W * 2.0f, fx - 4.0f + PAD);
    h = PAD * 3.0f + SQUARE + fieldH;
    const float ax = abs_x(), ay = abs_y();
    quad(ctx, HUD_PANEL, ax, ay, w, h);
    frame(ctx, vmath::vec4(0.85f, 0.75f, 0.55f, 1.0f), ax, ay, w, h);

    // saturation (x) / value (y) square for the current hue
    const float cell = SQUARE / SQUARE_CELLS;
    for (int j = 0; j < SQUARE_CELLS; ++j)
        for (int i = 0; i < SQUARE_CELLS; ++i) {
            const Hsv c{hsv.h, (i + 0.5f) / SQUARE_CELLS, 1.0f - (j + 0.5f) / SQUARE_CELLS};
            quad(ctx, to_vec4(hsv_to_rgb(c)), ax + square_x() + i * cell, ay + square_y() + j * cell, cell + 0.5f, cell + 0.5f);
        }
    // hue bar (top red, through the spectrum) and alpha bar (opaque at the top)
    const float seg = SQUARE / BAR_CELLS;
    const Rgb rgb = hsv_to_rgb(hsv);
    for (int k = 0; k < BAR_CELLS; ++k) {
        const float t = (k + 0.5f) / BAR_CELLS;
        quad(ctx, to_vec4(hsv_to_rgb({t, 1.0f, 1.0f})), ax + hue_x(), ay + square_y() + k * seg, BAR_W, seg + 0.5f);
        quad(ctx, shown(to_vec4(rgb, 1.0f - t)), ax + alpha_x(), ay + square_y() + k * seg, BAR_W, seg + 0.5f);
    }
    // markers
    const vmath::vec4 white(1.0f, 1.0f, 1.0f, 1.0f), black(0.0f, 0.0f, 0.0f, 1.0f);
    const float mx = ax + square_x() + hsv.s * SQUARE, my = ay + square_y() + (1.0f - hsv.v) * SQUARE;
    frame(ctx, black, mx - 6.0f, my - 6.0f, 12.0f, 12.0f);
    frame(ctx, white, mx - 4.0f, my - 4.0f, 8.0f, 8.0f);
    const float hy = ay + square_y() + hsv.h * SQUARE;
    frame(ctx, white, ax + hue_x() - 2.0f, hy - 3.0f, BAR_W + 4.0f, 6.0f);
    const float alphaY = ay + square_y() + (1.0f - alpha) * SQUARE;
    frame(ctx, white, ax + alpha_x() - 2.0f, alphaY - 3.0f, BAR_W + 4.0f, 6.0f);
}

// ---------------------------------------------------------------------------

ColorSwatch::ColorSwatch(float w, float h, vmath::vec4* value) : Widget(w, h), value(value) {
    prefW = w;
    prefH = h;
    picker = new ColorPicker();
    add_child(picker);
    picker->on_change = [this](const vmath::vec4& c) {
        if (this->value) *this->value = c;
        if (on_change) on_change(c);
    };
}

vmath::vec4 ColorSwatch::current() const {
    if (getter) return getter();
    if (value) return *value;
    return vmath::vec4(1.0f, 1.0f, 1.0f, 1.0f);
}

void ColorSwatch::open_picker() {
    picker->set_color(current());
    const float sw = static_cast<float>(HUD::instance().get_screen_width());
    const float sh = static_cast<float>(HUD::instance().get_screen_height());
    const float ax = abs_x(), ay = abs_y();
    picker->x = 0.0f;
    picker->y = h + 2.0f;
    if (sh > 0.0f && ay + h + 2.0f + picker->h > sh && ay - picker->h - 2.0f >= 0.0f)
        picker->y = -picker->h - 2.0f;                       // flip above near the bottom
    if (sw > 0.0f && ax + picker->w > sw) picker->x = sw - picker->w - ax;
    if (ax + picker->x < 0.0f) picker->x = -ax;
    picker->show();
    picker->overlay = true;
    picker->set_priority(110);
    picker->on_outside_click = [this] { close_picker(); };
    picker->on_dismiss = [this] { close_picker(); };
}

void ColorSwatch::close_picker() {
    picker->hide();
    picker->overlay = false;
    picker->on_outside_click = nullptr;
    picker->on_dismiss = nullptr;
}

void ColorSwatch::draw_self(const RenderContext& ctx) {
    const float ax = abs_x(), ay = abs_y();
    quad(ctx, hovered ? HUD_HIGHLIGHTED : vmath::vec4(0.85f, 0.75f, 0.55f, 1.0f), ax, ay, w, h);
    const vmath::vec4 c = current();
    quad(ctx, shown(c), ax + 3.0f, ay + 3.0f, w - 6.0f, h - 6.0f);
    if (c[3] < 0.999f)   // opaque strip on the right so translucent colors stay readable
        quad(ctx, vmath::vec4(c[0], c[1], c[2], 1.0f), ax + w - 12.0f, ay + 3.0f, 9.0f, h - 6.0f);
    if (picker_open() && !picker->is_effectively_hidden()) picker->refresh_fields();
}

void ColorSwatch::on_click(float, float) {
    if (picker_open()) close_picker();
    else open_picker();
}
