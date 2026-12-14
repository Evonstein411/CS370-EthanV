#include "toolstrip.h"
#include "spacer.h"

ToolStrip::ToolStrip(bool vertical) : Panel(0.0f, 0.0f), vertical(vertical) {
    drawBackground = false;
    padX = 0.0f;
    padY = 0.0f;
    gapX = 2.0f;
    gapY = 2.0f;
}

Button* ToolStrip::add_tool(const std::string& label, std::function<void()> action,
                            std::function<bool()> isActive, std::function<std::string()> labelFn) {
    auto* b = new Button(toolW, toolH, label);
    b->autoFit = false;
    b->textSize = toolTextSize;
    b->color = idleColor;
    b->on_press = std::move(action);
    if (vertical) add(b, 0, nextSlot++);
    else add(b, nextSlot++, 0);
    tools.push_back({b, std::move(isActive), std::move(labelFn)});
    refresh();
    return b;
}

void ToolStrip::add_separator() {
    auto* s = vertical ? new Spacer(toolW, 6.0f) : new Spacer(6.0f, toolH);
    if (vertical) add(s, 0, nextSlot++);
    else add(s, nextSlot++, 0);
}

TextField<float>* ToolStrip::add_number_field(const std::string& label, std::function<float()> getter,
                                              std::function<void(float)> setter, int precision) {
    // same box, colors and font as the tool buttons; the value sits in a slightly darker inset
    auto* tf = new TextField<float>(toolW, toolH, label, 6, true);
    tf->textSize = toolTextSize;
    tf->fixedSize = true;
    tf->centerText = true;
    tf->prefW = toolW;
    tf->prefH = toolH;
    tf->color = idleColor;
    tf->fieldColor = fieldColor;
    tf->textColor = TEXT_COLOR;
    tf->onCommit = [setter](float v) { if (setter) setter(v); };
    if (vertical) add(tf, 0, nextSlot++);
    else add(tf, nextSlot++, 0);
    fields.push_back({tf, std::move(getter), precision});
    refresh();
    return tf;
}

void ToolStrip::refresh() {
    for (NumberField& nf : fields)
        if (nf.getter && !nf.field->is_focused())
            nf.field->set_text(format_float(nf.getter(), nf.precision));
    for (Tool& t : tools) {
        if (t.labelFn) {
            const std::string text = t.labelFn();
            if (t.button->label != text) t.button->set_label(text);
        }
        const bool active = t.isActive && t.isActive();
        t.button->color = active ? activeColor : idleColor;
        t.button->textColor = active ? vmath::vec4(1.0f, 1.0f, 1.0f, 1.0f) : TEXT_COLOR;
    }
}

bool ToolStrip::is_active(size_t index) const {
    return index < tools.size() && tools[index].button->color[0] == activeColor[0] &&
           tools[index].button->color[1] == activeColor[1] && tools[index].button->color[2] == activeColor[2];
}

void ToolStrip::draw_self(const RenderContext& ctx) {
    refresh();
    Panel::draw_self(ctx);
}
