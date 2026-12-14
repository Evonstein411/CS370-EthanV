#include "menudropdown.h"
#include "hud.h"
#include <algorithm>

MenuDropdown::MenuDropdown(float w, float h, std::string label) : Button(w, h, std::move(label)) {
    popup = new PopupList();
    popup->maxVisible = 14;
    popup->on_dismiss = [this] { close_menu(); };
    add_child(popup);
}

void MenuDropdown::add_item(const std::string& itemLabel, std::function<void()> action) {
    items.push_back({itemLabel, std::move(action)});
    dirty = true;
}

void MenuDropdown::set_items(std::vector<Item> newItems) {
    items = std::move(newItems);
    dirty = true;
}

void MenuDropdown::rebuild_popup() {
    std::vector<std::string> labels;
    labels.reserve(items.size());
    for (const Item& it : items) labels.push_back(it.label);
    std::vector<std::function<bool()>> checks;
    for (const Item& it : items) checks.push_back(it.checked);
    popup->set_items(labels, [this](int i) {
        // copy first: the action may rebuild menus
        std::function<void()> action = items[static_cast<size_t>(i)].action;
        close_menu();
        if (action) action();
    });
    popup->set_checks(checks);
    dirty = false;
}

void MenuDropdown::open_menu() {
    if (dirty) rebuild_popup();
    popup->open_for(h, 0.0f, std::max(itemWidth, w));
}

void MenuDropdown::close_menu() {
    if (popup) popup->close();
}

void MenuDropdown::draw_self(const RenderContext& ctx) {
    // widest label decides the popup width
    float widest = 0.0f;
    for (const Item& it : items) widest = std::max(widest, ctx.text_width(it.label, popup->textSize));
    itemWidth = std::max(itemWidth, widest + HUD_PAD_X * 2.0f + 8.0f);

    const std::string base = label;
    label = base + (is_open() ? " ^" : " v");
    Button::draw_self(ctx);
    label = base;
    if (is_open()) {
        // keep the button lit while its menu is open
        ctx.draw_solid_quad(HUD_ACCENT, vmath::translate(abs_x(), abs_y() + h - 3.0f, 0.0f) * vmath::scale(w, 3.0f, 1.0f));
    }
}

void MenuDropdown::on_click(float /*mx*/, float /*my*/) {
    if (!enabled) return;
    if (is_open()) close_menu();
    else open_menu();
}

void MenuDropdown::set_focused(bool focused) {
    if (!focused) close_menu();
}
