#ifndef CS370_FA26_POPUPLIST_H
#define CS370_FA26_POPUPLIST_H

#include "panel.h"
#include "button.h"
#include <functional>
#include <string>
#include <vector>

// Reusable popup list for dropdowns and menus. Drawn through the HUD overlay pass while open.
// Shows at most maxVisible rows (fewer if the screen has no room) with a scrollbar and mouse
// wheel scrolling, an optional footer row (e.g. "+ Add...") that never scrolls, and opens
// below its owner or flips upward when there is more room above.
struct PopupList : Panel {
    int maxVisible = 10;
    int first = 0;            // index of the first visible item
    int current = -1;         // highlighted item (the dropdown's selection), -1 for none
    int visibleRows = 0;      // rows that fit, set by open_for
    bool flippedUp = false;
    float textSize = HUD_FONT;
    float scrollbarW = 14.0f;
    float pad = 2.0f;
    float rowPad = HUD_PAD_Y;  // vertical padding above and below a row's text
    float gap = 2.0f;
    vmath::vec4 itemColor = HUD_BUTTON;
    vmath::vec4 currentColor = HUD_ACCENT;
    vmath::vec4 footerColor = vmath::vec4(0.16f, 0.42f, 0.24f, 1.0f);

    std::vector<Button*> items;
    Button* footer = nullptr;

    PopupList();

    void set_items(const std::vector<std::string>& labels, const std::function<void(int)>& onPick);
    void set_footer(const std::string& label, const std::function<void()>& onPress);   // empty label removes it
    void clear_items();
    // optional per-item check state (menus): a check box is drawn left of those items
    void set_checks(const std::vector<std::function<bool()>>& newChecks);
    bool item_checked(int index) const;
    std::vector<std::function<bool()>> checks;
    // optional per-item hint drawn right-aligned and dimmed (menus: the item's hotkey)
    void set_hints(const std::vector<std::string>& newHints);
    std::vector<std::string> hints;
    static constexpr float HINT_GAP = 24.0f;   // space between a label and its hint
    static inline const vmath::vec4 HINT_COLOR{0.70f, 0.66f, 0.58f, 1.0f};

    // Opens below an owner (this popup's parent) of height ownerH, localX from its left edge.
    void open_for(float ownerH, float localX, float width);
    void close();
    bool is_open() const { return overlay && !hidden; }

    float row_height() const { return textSize + rowPad * 2.0f + 4.0f; }
    // Width that shows every label (and the footer) unclipped, including the check box inset
    // and a scrollbar when one is needed; at least minWidth.
    float fit_width(float minWidth = 0.0f) const;
    int item_count() const { return static_cast<int>(items.size()); }
    bool scrollable() const { return item_count() > visibleRows; }
    void scroll_to(int index);           // clamps; keeps rows laid out
    void ensure_visible(int index);

    void layout() override;
    void draw_self(const RenderContext& ctx) override;
    void draw_after(const RenderContext& ctx) override;
    void on_click(float mx, float my) override;
    void on_drag(float mx, float my) override;
    void on_release() override;
    bool on_scroll(float dx, float dy) override;

private:
    bool draggingThumb = false;
    float footer_height() const { return footer ? row_height() + gap + 4.0f : 0.0f; }
    int rows_that_fit(float space) const;
    bool on_scrollbar(float mx) const;
    void scroll_from_mouse(float my);
};

#endif // CS370_FA26_POPUPLIST_H
