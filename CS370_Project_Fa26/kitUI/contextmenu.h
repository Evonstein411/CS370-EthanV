#ifndef CS370_FA26_CONTEXTMENU_H
#define CS370_FA26_CONTEXTMENU_H

#include "widget.h"
#include "popuplist.h"
#include <functional>
#include <string>
#include <vector>

// A right-click menu: a PopupList opened at the cursor through the overlay pass. Items are data
// ({label, action, enabled}), so owners fill it from a table and new commands (Copy, Paste...)
// are one more row. Picking an item closes the menu first, then runs the action. Escape, an
// outside click or another right-click closes it.
struct ContextMenu : Widget {
    struct Item {
        std::string label;
        std::function<void()> action;
        std::function<bool()> enabled;   // optional: greyed out and ignored while false
    };

    PopupList* popup = nullptr;
    std::vector<Item> items;
    float minWidth = 160.0f;

    ContextMenu();

    void open_at(float x, float y, std::vector<Item> newItems);
    void close();
    bool is_open() const { return popup && popup->is_open(); }
    bool item_enabled(int index) const;

    bool hit(float, float) const override { return false; }   // only its popup takes clicks
    void draw_self(const RenderContext&) override {}
};

#endif // CS370_FA26_CONTEXTMENU_H
