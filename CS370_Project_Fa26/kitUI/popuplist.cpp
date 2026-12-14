#include "popuplist.h"
#include "hud.h"
#include "checkbox.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr float SCREEN_MARGIN = 8.0f;
}

PopupList::PopupList() : Panel(0.0f, 0.0f) {
    color = HUD_PANEL;
    hidden = true;
}

void PopupList::clear_items() {
    for (Button* b : items) {
        remove_child(b);
        HUD::instance().destroy_widget(b);
    }
    items.clear();
    first = 0;
}

void PopupList::set_items(const std::vector<std::string>& labels, const std::function<void(int)>& onPick) {
    clear_items();
    for (int i = 0; i < static_cast<int>(labels.size()); ++i) {
        auto* b = new Button(0.0f, row_height(), labels[static_cast<size_t>(i)]);
        b->autoFit = false;
        b->align = Button::TextAlign::Left;
        b->textSize = textSize;
        b->on_press = [onPick, i] { if (onPick) onPick(i); };
        add_child(b);
        items.push_back(b);
    }
    layout();
}

float PopupList::fit_width(float minWidth) const {
    float widest = 0.0f;
    for (size_t i = 0; i < items.size(); ++i) {
        const Button* b = items[i];
        float rowW = measure_text(b->label, textSize) + b->textInset;
        if (i < hints.size() && !hints[i].empty()) rowW += HINT_GAP + measure_text(hints[i], textSize);
        widest = std::max(widest, rowW);
    }
    if (footer) widest = std::max(widest, measure_text(footer->label, textSize));
    float width = widest + HUD_PAD_X * 2.0f + pad * 2.0f + 8.0f;
    if (item_count() > maxVisible) width += scrollbarW + 2.0f;
    return std::max(minWidth, width);
}

void PopupList::set_hints(const std::vector<std::string>& newHints) {
    hints = newHints;
}

void PopupList::set_checks(const std::vector<std::function<bool()>>& newChecks) {
    checks = newChecks;
    bool any = false;
    for (const auto& c : checks) any = any || static_cast<bool>(c);
    for (Button* b : items) b->textInset = any ? row_height() * 0.6f : 0.0f;
}

bool PopupList::item_checked(int index) const {
    return index >= 0 && index < static_cast<int>(checks.size()) && checks[static_cast<size_t>(index)] &&
           checks[static_cast<size_t>(index)]();
}

void PopupList::set_footer(const std::string& label, const std::function<void()>& onPress) {
    if (footer) {
        remove_child(footer);
        HUD::instance().destroy_widget(footer);
        footer = nullptr;
    }
    if (label.empty()) return;
    footer = new Button(0.0f, row_height(), label);
    footer->autoFit = false;
    footer->textSize = textSize;
    footer->color = footerColor;
    footer->highlightedColor = footerColor * 1.4f;
    footer->on_press = onPress;
    add_child(footer);
    layout();
}

int PopupList::rows_that_fit(float space) const {
    const float avail = space - pad * 2.0f - footer_height() + gap;
    return std::max(0, static_cast<int>(std::floor(avail / (row_height() + gap))));
}

void PopupList::open_for(float ownerH, float localX, float width) {
    const float screenH = static_cast<float>(HUD::instance().get_screen_height());
    const float screenW = static_cast<float>(HUD::instance().get_screen_width());
    const float ownerY = parent ? parent->abs_y() : 0.0f;
    const float ownerX = parent ? parent->abs_x() : 0.0f;

    const int wanted = std::min(item_count(), std::max(1, maxVisible));
    int below = wanted, above = 0;
    if (screenH > 0.0f) {
        below = rows_that_fit(screenH - SCREEN_MARGIN - (ownerY + ownerH));
        above = rows_that_fit(ownerY - SCREEN_MARGIN);
    }
    flippedUp = below < wanted && above > below;
    visibleRows = std::min(wanted, std::max(flippedUp ? above : below, item_count() > 0 ? 1 : 0));

    w = width;
    h = pad * 2.0f + (visibleRows > 0 ? visibleRows * (row_height() + gap) - gap : 0.0f) + footer_height();
    x = localX;
    y = flippedUp ? -h : ownerH;
    // keep it inside the window horizontally
    if (screenW > 0.0f && ownerX + x + w > screenW - SCREEN_MARGIN)
        x = std::max(-ownerX, screenW - SCREEN_MARGIN - w - ownerX);

    ensure_visible(current);
    show();
    overlay = true;          // drawn above the whole HUD, so later rows can't cover it
    set_priority(100);
    layout();
}

void PopupList::close() {
    hide();
    overlay = false;
    draggingThumb = false;
}

void PopupList::scroll_to(int index) {
    const int maxFirst = std::max(0, item_count() - visibleRows);
    first = std::clamp(index, 0, maxFirst);
    layout();
}

void PopupList::ensure_visible(int index) {
    if (index < 0) { scroll_to(first); return; }
    if (index < first) scroll_to(index);
    else if (index >= first + visibleRows) scroll_to(index - visibleRows + 1);
    else scroll_to(first);
}

void PopupList::layout() {
    const float rowH = row_height();
    const float itemW = w - pad * 2.0f - (scrollable() ? scrollbarW + 2.0f : 0.0f);
    for (int i = 0; i < item_count(); ++i) {
        Button* b = items[static_cast<size_t>(i)];
        const int slot = i - first;
        if (slot < 0 || slot >= visibleRows) { b->hide(); continue; }
        b->show();
        b->x = pad;
        b->y = pad + static_cast<float>(slot) * (rowH + gap);
        b->w = itemW;
        b->h = rowH;
        b->color = (i == current) ? currentColor : itemColor;
    }
    if (footer) {
        footer->x = pad;
        footer->y = h - pad - rowH;
        footer->w = w - pad * 2.0f;
        footer->h = rowH;
    }
}

void PopupList::draw_self(const RenderContext& ctx) {
    layout();
    vmath::mat4 model = vmath::translate(abs_x(), abs_y(), 0.0f) * vmath::scale(w, h, 1.0f);
    ctx.draw_solid_quad(color, model);
}

void PopupList::draw_after(const RenderContext& ctx) {
    for (int i = 0; i < item_count() && i < static_cast<int>(checks.size()); ++i) {
        const Button* b = items[static_cast<size_t>(i)];
        if (!checks[static_cast<size_t>(i)] || b->hidden) continue;
        const float size = row_height() * 0.45f;
        draw_check_box(ctx, b->abs_x() + HUD_PAD_X, b->abs_y() + (b->h - size) * 0.5f, size, item_checked(i));
    }
    const float hintRight = abs_x() + w - pad - HUD_PAD_X - (scrollable() ? scrollbarW + 2.0f : 0.0f);
    for (int i = 0; i < item_count() && i < static_cast<int>(hints.size()); ++i) {
        const Button* b = items[static_cast<size_t>(i)];
        const std::string& hint = hints[static_cast<size_t>(i)];
        if (hint.empty() || b->hidden) continue;
        const float hy = b->abs_y() + (b->h + ctx.cap_height(textSize)) * 0.5f - textSize;
        ctx.draw_string(hint, hintRight - ctx.text_width(hint, textSize), hy, textSize, HINT_COLOR);
    }
    if (!scrollable() || visibleRows <= 0) return;
    const float trackX = abs_x() + w - pad - scrollbarW;
    const float trackY = abs_y() + pad;
    const float trackH = static_cast<float>(visibleRows) * (row_height() + gap) - gap;
    ctx.draw_solid_quad(vmath::vec4(0.12f, 0.12f, 0.12f, 0.95f),
                        vmath::translate(trackX, trackY, 0.0f) * vmath::scale(scrollbarW, trackH, 1.0f));
    const float ratio = static_cast<float>(visibleRows) / static_cast<float>(item_count());
    const float thumbH = std::max(16.0f, trackH * ratio);
    const int maxFirst = std::max(1, item_count() - visibleRows);
    const float thumbY = trackY + (trackH - thumbH) * (static_cast<float>(first) / static_cast<float>(maxFirst));
    ctx.draw_solid_quad(vmath::vec4(0.6f, 0.6f, 0.6f, 1.0f),
                        vmath::translate(trackX + 2.0f, thumbY, 0.0f) * vmath::scale(scrollbarW - 4.0f, thumbH, 1.0f));
}

bool PopupList::on_scrollbar(float mx) const {
    return scrollable() && mx >= abs_x() + w - pad - scrollbarW - 2.0f;
}

void PopupList::scroll_from_mouse(float my) {
    const float trackH = static_cast<float>(visibleRows) * (row_height() + gap);
    if (trackH <= 0.0f) return;
    const float rel = std::clamp((my - abs_y() - pad) / trackH, 0.0f, 1.0f);
    scroll_to(static_cast<int>(std::lround(rel * static_cast<float>(item_count() - visibleRows))));
}

void PopupList::on_click(float mx, float my) {
    if (on_scrollbar(mx)) {
        draggingThumb = true;
        scroll_from_mouse(my);
    }
}

void PopupList::on_drag(float mx, float my) {
    if (draggingThumb) scroll_from_mouse(my);
    Panel::on_drag(mx, my);
}

void PopupList::on_release() {
    draggingThumb = false;
    Panel::on_release();
}

bool PopupList::on_scroll(float /*dx*/, float dy) {
    if (!scrollable() || dy == 0.0f) return false;
    // wheel up (dy > 0) shows earlier items; one row per notch
    scroll_to(first - static_cast<int>(dy > 0.0f ? std::ceil(dy) : std::floor(dy)));
    return true;
}
