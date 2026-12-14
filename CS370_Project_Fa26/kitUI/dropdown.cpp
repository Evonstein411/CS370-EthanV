#include "dropdown.h"
#include "hud.h"
#include <algorithm>

Dropdown::Dropdown(float w, float h, std::string label,
                   const std::vector<std::string>& options, int* selected)
    : Widget(w, h), label(std::move(label)), options(options), selected(selected) {}

Dropdown::Dropdown(float x, float y, float w, float h, std::string label,
                   const std::vector<std::string>& options, int* selected)
    : Widget(w, h), label(std::move(label)), options(options), selected(selected) {
    this->x = x;
    this->y = y;
}

Dropdown::~Dropdown() {
    popup = nullptr;
}

void Dropdown::set_enabled(bool on) {
    enabled = on;
    if (!enabled) close_popup();
}

void Dropdown::set_options(const std::vector<std::string>& newOptions) {
    options = newOptions;
    popupDirty = true;   // items are rebuilt (through HUD::destroy_widget) on the next open
    if (open) open_popup();
}

bool Dropdown::contains(float mx, float my) const {
    if (hit(mx, my)) return true;
    if (popup && !popup->hidden && popup->hit(mx, my)) return true;
    return false;
}

void Dropdown::resize(const RenderContext& ctx) {
    if (label.empty()) {
        labelW = HUD_PAD_X;
    } else {
        labelW = ctx.text_width(label, textSize) + HUD_PAD_X * 2.0f;
        if (labelW < 48.0f) labelW = 48.0f;
    }

    float maxOpt = 0.0f;
    for (const auto& o : options)
        maxOpt = std::max(maxOpt, ctx.text_width(o, textSize));

    float boxW = maxOpt + HUD_PAD_X * 2.0f + 24.0f;
    if (boxW < 100.0f) boxW = 100.0f;

    w = labelW + boxW + HUD_PAD_X;
    h = textSize + HUD_PAD_Y * 2.0f + 4.0f;
    prefW = w;
    prefH = h;
}

std::string Dropdown::currentText() const {
    if (!selected || *selected < 0 || *selected >= static_cast<int>(options.size()))
        return "(none)";
    return options[*selected];
}

void Dropdown::build_options() {
    if (!popup) {
        popup = new PopupList();
        add_child(popup);
    }
    popup->textSize = textSize;
    popup->maxVisible = maxVisible;
    popup->on_dismiss = [this] { close_popup(); };
    popup->set_items(options, [this](int i) {
        close_popup();
        set_selected(i);
    });
    popup->set_footer(onAdd ? addLabel : std::string(), [this] {
        std::function<void()> add = onAdd;   // the flow may rebuild (and destroy) this dropdown
        close_popup();
        if (add) add();
    });
    popupDirty = false;
}

void Dropdown::draw_self(const RenderContext& ctx) {
    resize(ctx);   // always keep size correct

    const float ax = abs_x();
    const float ay = abs_y();

    if (pendingOpen && !open) {
        open_popup();
        pendingOpen = false;
    }

    // background
    vmath::mat4 model = vmath::translate(ax, ay, 0.0f) * vmath::scale(w, h, 1.0f);
    ctx.draw_solid_quad(color, model);
    ctx.draw_string(label, ax + HUD_PAD_X, ay + HUD_PAD_Y, textSize);

    // value box
    float boxX = ax + labelW;
    float boxW = w - labelW - HUD_PAD_X;
    vmath::mat4 boxModel = vmath::translate(boxX, ay + 4.0f, 0.0f) * vmath::scale(boxW, h - 8.0f, 1.0f);
    ctx.draw_solid_quad(enabled ? selectedColor : disabledColor, boxModel);

    vmath::vec4 textColor = enabled ? ALT_TEXT_COLOR : DISABLED_TEXT_COLOR;
    ctx.draw_string(currentText(), boxX + 6.0f, ay + 6.0f, textSize, textColor);
    ctx.draw_string(open ? "^" : "v", boxX + boxW - 22.0f, ay + 6.0f, textSize, textColor);
}

void Dropdown::open_popup() {
    if (!popup || popupDirty || (onAdd ? !popup->footer : popup->footer != nullptr))
        build_options();
    popup->current = selected ? *selected : -1;
    popup->open_for(h, labelW, std::max(100.0f, w - labelW - HUD_PAD_X));
    open = true;
}

void Dropdown::close_popup() {
    open = false;
    if (popup) popup->close();
}

void Dropdown::on_click(float /*mx*/, float /*my*/) {
    if (!enabled) return;
    if (!open) open_popup();
    else close_popup();
}

void Dropdown::set_selected(int index) {
    // rows pull their value into the dropdown every frame, so an unchanged value must not close it
    if (!selected) return;
    if (index < 0 || index >= static_cast<int>(options.size())) return;
    if (*selected == index) return;   // no-op if unchanged

    *selected = index;
    if (open) close_popup();
    if (onChange) onChange(index);
}

void Dropdown::set_focused(bool f) {
    if (!f && open)
        close_popup();
}
