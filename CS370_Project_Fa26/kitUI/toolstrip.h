#ifndef CS370_FA26_TOOLSTRIP_H
#define CS370_FA26_TOOLSTRIP_H

#include "hud.h"
#include "panel.h"
#include "textfield.h"
#include "button.h"
#include <functional>
#include <string>
#include <vector>

// A small strip of tool buttons (no background by default). Each tool has an action and an
// optional isActive getter; refresh() (also run every draw) colors active tools, so state that
// changes elsewhere (hotkeys) shows up without the owner pushing it. A labelFn makes a toggle
// button whose text follows state (e.g. World/Local).
struct ToolStrip : Panel {
    struct Tool {
        Button* button = nullptr;
        std::function<bool()> isActive;
        std::function<std::string()> labelFn;
    };

    bool vertical = true;
    float toolW = 96.0f;
    float toolH = 30.0f;
    float toolTextSize = 22.0f;
    vmath::vec4 idleColor = vmath::vec4(0.16f, 0.16f, 0.18f, 0.70f);
    vmath::vec4 activeColor = HUD_ACCENT;
    vmath::vec4 fieldColor = vmath::vec4(0.08f, 0.08f, 0.09f, 0.80f);   // number field value inset
    std::vector<Tool> tools;
    struct NumberField {
        TextField<float>* field = nullptr;
        std::function<float()> getter;
        int precision = 2;
    };
    std::vector<NumberField> fields;

    explicit ToolStrip(bool vertical = true);

    Button* add_tool(const std::string& label, std::function<void()> action,
                     std::function<bool()> isActive = {}, std::function<std::string()> labelFn = {});
    void add_separator();
    // A small numeric field (label + value). It shows getter() unless being edited; a committed
    // value goes to setter, which may clamp (the field then shows the clamped value).
    TextField<float>* add_number_field(const std::string& label, std::function<float()> getter,
                                       std::function<void(float)> setter, int precision = 2);
    void refresh();
    bool is_active(size_t index) const;   // the drawn state of a tool after refresh()

    void draw_self(const RenderContext& ctx) override;

private:
    int nextSlot = 0;
};

#endif // CS370_FA26_TOOLSTRIP_H
