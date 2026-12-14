#ifndef CS370_FA26_COLORPICKER_H
#define CS370_FA26_COLORPICKER_H

#include "widget.h"
#include "colormath.h"
#include "hud.h"         // textfield.h uses HUD
#include "textfield.h"
#include <functional>

// Overlay popup: saturation/value square, hue bar, alpha bar and R/G/B/A fields for exact
// values. Keeps HSV internally so the hue survives greys. Reports every change via on_change.
struct ColorPicker : Widget {
    static constexpr float PAD = 8.0f;
    static constexpr float SQUARE = 200.0f;
    static constexpr float BAR_W = 24.0f;
    static constexpr int SQUARE_CELLS = 16;   // the square is drawn as a grid of solid cells
    static constexpr int BAR_CELLS = 30;

    Hsv hsv;
    float alpha = 1.0f;
    std::function<void(const vmath::vec4&)> on_change;
    TextField<float>* fields[4] = {nullptr, nullptr, nullptr, nullptr};

    ColorPicker();

    void set_color(const vmath::vec4& c);   // no callback
    vmath::vec4 color() const;
    void refresh_fields();

    // regions, local to the picker
    float square_x() const { return PAD; }
    float square_y() const { return PAD; }
    float hue_x() const { return PAD * 2.0f + SQUARE; }
    float alpha_x() const { return PAD * 3.0f + SQUARE + BAR_W; }

    void draw_self(const RenderContext& ctx) override;
    void on_click(float mx, float my) override;
    void on_drag(float mx, float my) override;
    void on_release() override;

private:
    enum class Area { None, Square, Hue, Alpha };
    Area dragArea = Area::None;
    Area area_at(float lx, float ly) const;
    void apply_at(float mx, float my);
    void changed();
};

// A small color swatch; click opens a ColorPicker under it (flips/clamps to stay on screen,
// closes on an outside click). Reads value (vec4*) or getter; writes value then on_change.
struct ColorSwatch : Widget {
    vmath::vec4* value = nullptr;
    std::function<vmath::vec4()> getter;
    std::function<void(const vmath::vec4&)> on_change;
    ColorPicker* picker = nullptr;

    ColorSwatch(float w, float h, vmath::vec4* value = nullptr);

    vmath::vec4 current() const;
    void open_picker();
    void close_picker();
    bool picker_open() const { return picker && picker->overlay && !picker->hidden; }

    void draw_self(const RenderContext& ctx) override;
    void on_click(float mx, float my) override;
};

#endif // CS370_FA26_COLORPICKER_H
