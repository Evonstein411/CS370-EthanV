#ifndef CS370_FA26_DROPDOWN_H
#define CS370_FA26_DROPDOWN_H

#include "widget.h"
#include "rendercontext.h"
#include "popuplist.h"
#include <string>
#include <vector>
#include <functional>

// A value box that opens a PopupList of options (overlay pass, scrolls past maxVisible rows,
// flips upward near the bottom of the window). Setting onAdd adds a distinct footer row
// (addLabel) that closes the popup and starts the owner's "create a new one" flow.
struct Dropdown : Widget {
    std::string label;
    std::vector<std::string> options;
    int* selected = nullptr;
    bool open = false;
    bool pendingOpen = false;     // kept for callers that open on the next draw
    bool enabled = true;
    int maxVisible = 10;
    float textSize = HUD_FONT;
    float labelW = 0.0f;
    vmath::vec4 color = HUD_DROPFIELD;
    vmath::vec4 highlightedColor = HUD_HIGHLIGHTED;
    vmath::vec4 selectedColor = HUD_FIELD;
    vmath::vec4 disabledColor = HUD_DISABLED;

    std::function<void(int)> onChange;
    std::function<void()> onAdd;          // optional footer action
    std::string addLabel = "+ Add...";
    PopupList* popup = nullptr;

    Dropdown(float w, float h, std::string label,
             const std::vector<std::string>& options, int* selected);
    Dropdown(float x, float y, float w, float h, std::string label,
             const std::vector<std::string>& options, int* selected);

    template<typename E>
    Dropdown(float x, float y, float w, float h,
             const std::string& label,
             const std::vector<std::string>& options,
             E& selectedEnum)
        : Dropdown(x, y, w, h, label, options, reinterpret_cast<int*>(&selectedEnum)) {}

    ~Dropdown() override;

    void set_enabled(bool on);
    void set_options(const std::vector<std::string>& newOptions);
    void set_selected(int index);
    void set_focused(bool f) override;

    bool contains(float mx, float my) const;
    void resize(const RenderContext& ctx);
    std::string currentText() const;

    void draw_self(const RenderContext& ctx) override;
    void on_click(float mx, float my) override;

    void open_popup();
    void open_popup(const RenderContext&) { open_popup(); }
    void close_popup();

private:
    bool popupDirty = true;
    void build_options();
};

#endif
