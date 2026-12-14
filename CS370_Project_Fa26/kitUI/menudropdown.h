#ifndef CS370_FA26_MENUDROPDOWN_H
#define CS370_FA26_MENUDROPDOWN_H

#include "button.h"
#include "popuplist.h"
#include <functional>
#include <string>
#include <vector>

// A compact menu button ("Add v") that opens a PopupList of actions through the overlay pass.
// Picking an item closes the menu, then runs the item's action. Items are data, so a menu is
// filled from a table of {label, action}.
struct MenuDropdown : Button {
    struct Item {
        std::string label;
        std::function<void()> action;
        std::function<bool()> checked;   // optional: a check item showing this state
        std::string hint;                // optional: shown right-aligned, e.g. the hotkey "C"
    };

    std::vector<Item> items;
    PopupList* popup = nullptr;
    float itemWidth = 0.0f;       // minimum popup width; it always grows to the widest label
    static constexpr float MENU_TEXT = 26.0f;    // menu rows: smaller text, tight padding
    static constexpr float MENU_ROW_PAD = 4.0f;
    float popup_width() const;    // width the open popup gets

    MenuDropdown(float w, float h, std::string label);

    void add_item(const std::string& itemLabel, std::function<void()> action);
    void set_items(std::vector<Item> newItems);

    void open_menu();
    void close_menu();
    bool is_open() const { return popup && popup->is_open(); }

    void draw_self(const RenderContext& ctx) override;
    void on_click(float mx, float my) override;
    void set_focused(bool focused) override;

private:
    bool dirty = true;
    void rebuild_popup();
};

#endif // CS370_FA26_MENUDROPDOWN_H
