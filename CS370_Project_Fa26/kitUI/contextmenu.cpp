#include "contextmenu.h"
#include "menudropdown.h"
#include "hud.h"
#include <algorithm>

ContextMenu::ContextMenu() : Widget(0.0f, 0.0f) {
    popup = new PopupList();
    popup->maxVisible = 14;
    popup->textSize = MenuDropdown::MENU_TEXT;
    popup->rowPad = MenuDropdown::MENU_ROW_PAD;
    popup->on_dismiss = [this] { close(); };
    popup->on_outside_click = [this] { close(); };
    add_child(popup);
}

bool ContextMenu::item_enabled(int index) const {
    if (index < 0 || index >= static_cast<int>(items.size())) return false;
    const Item& it = items[static_cast<size_t>(index)];
    return !it.enabled || it.enabled();
}

void ContextMenu::open_at(float px, float py, std::vector<Item> newItems) {
    items = std::move(newItems);
    std::vector<std::string> labels;
    labels.reserve(items.size());
    for (const Item& it : items) labels.push_back(it.label);
    popup->set_items(labels, [this](int i) {
        if (!item_enabled(i)) return;
        std::function<void()> action = items[static_cast<size_t>(i)].action;   // copy: the action may reopen us
        close();
        if (action) action();
    });
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        Button* b = popup->items[static_cast<size_t>(i)];
        const bool on = item_enabled(i);
        b->set_enabled(on);
        if (!on) b->textColor = DISABLED_TEXT_COLOR;
    }
    x = px;
    y = py;
    popup->current = -1;
    popup->open_for(0.0f, 0.0f, popup->fit_width(minWidth));
}

void ContextMenu::close() {
    if (popup) popup->close();
}
