#include "button.h"
#include "hud.h"          // for colors / constants if not already visible
#include "rendercontext.h"
#include <algorithm>

Button::Button(float w, float h, std::string label)
    : Widget(w, h), label(std::move(label)) {
    if (prefW <= 0.0f) prefW = this->w;
    if (prefH <= 0.0f) prefH = this->h;
}

void Button::set_label(const std::string& newLabel) {
    label = newLabel;
}

void Button::set_enabled(bool newEnabled) {
    enabled = newEnabled;
}

void Button::fit(const RenderContext& ctx) {
    if (autoFit && !label.empty()) {
        w = ctx.text_width(label, textSize) + HUD_PAD_X * 2.0f;
        if (w < 48.0f) w = 48.0f;
        h = textSize + HUD_PAD_Y * 2.0f + 4.0f;
        prefW = w;
        prefH = h;
    }
}

void Button::draw_self(const RenderContext& ctx) {
    fit(ctx);

    vmath::mat4 model = vmath::translate(abs_x(), abs_y(), 0.0f) * vmath::scale(w, h, 1.0f);
    vmath::vec4 drawColor = color;
    if (!enabled)
        drawColor = HUD_DISABLED;
    else if (dropHovered)
        drawColor = HUD_ACCENT;
    else if (hovered)
        drawColor = highlightedColor;

    ctx.draw_solid_quad(drawColor, model);
    // center on the cap height so labels sit in the middle whatever the button height
    const float textY = abs_y() + (h + ctx.cap_height(textSize)) * 0.5f - textSize;
    float textX = abs_x() + HUD_PAD_X + textInset;
    if (align == TextAlign::Center)
        textX = std::max(textX, abs_x() + (w - ctx.text_width(label, textSize)) * 0.5f);
    ctx.draw_string(label, textX, textY, textSize, textColor);
}

void Button::on_click(float /*mx*/, float /*my*/) {
    if (enabled && on_press)
        on_press();
}