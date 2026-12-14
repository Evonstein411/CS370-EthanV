#ifndef CS370_FA26_DOCKPANEL_H
#define CS370_FA26_DOCKPANEL_H

#include "widget.h"
#include "panel.h"
#include "rendercontext.h"
#include <functional>
#include <string>

// Shared chrome for the editor's major panels: a header with a collapse arrow, the title,
// optional header widgets and an X close button; a body (content, a grid Panel) that scrolls
// and is clipped when taller than the panel; move by dragging the header; resize by dragging
// edges or corners; everything clamped to the screen / work area. Closing (X) only hides the
// panel, so its position and size are kept for the session; open() shows it again.
// Dock::Bottom keeps the panel full width along the bottom edge (only its top edge resizes).
struct DockPanel : Widget {
    enum Edge : int { EDGE_NONE = 0, EDGE_LEFT = 1, EDGE_RIGHT = 2, EDGE_TOP = 4, EDGE_BOTTOM = 8, EDGE_ALL = 15 };
    enum class Dock { None, Bottom };

    static constexpr float BORDER = 6.0f;        // body inset; also where edge resizing starts
    static constexpr float GRIP = 7.0f;          // edge grab distance
    static constexpr float SCROLLBAR_W = 12.0f;
    static constexpr float SCROLL_STEP = 48.0f;  // pixels per wheel notch

    std::string title;
    Panel* content = nullptr;        // the body: add rows here
    Panel* headerExtras = nullptr;   // optional widgets in the header (header_extras() creates it)
    bool closable = true;
    bool movable = true;
    bool collapsible = true;
    bool collapsed = false;
    bool autoSize = true;            // follow the content size until the user resizes
    bool userPlaced = false;         // moved or resized by the user (owners stop auto-placing)
    int resizeEdges = EDGE_ALL;
    Dock dock = Dock::None;
    float minW = 160.0f, minH = 90.0f;
    float maxW = 0.0f, maxH = 0.0f;  // 0 = no limit besides the screen
    float panelH = 0.0f;             // expanded height (h is the header height while collapsed)
    float scrollOffset = 0.0f;
    float maxScroll = 0.0f;
    float titleW = 0.0f;             // measured when drawn
    vmath::vec4 color = HUD_PANEL;
    vmath::vec4 headerColor = HUD_SECTION;
    std::function<void()> on_close;  // after the panel hid itself (X or close())

    // Area non-docked panels stay inside (top bar below, drawer above). 0 bottom = screen.
    static inline float workTop = 0.0f;
    static inline float workBottom = 0.0f;
    static void set_work_area(float top, float bottom) { workTop = top; workBottom = bottom; }

    DockPanel(float x, float y, float w, float h, std::string title);

    Panel* header_extras();
    void open();
    void close();
    void toggle() { if (is_open()) close(); else open(); }
    bool is_open() const { return !hidden; }
    void set_collapsed(bool c);
    void clear_content();

    float header_height() const;
    void move_to(float nx, float ny);          // clamped on the next layout()
    void resize_to(float nw, float nh);        // turns autoSize off
    void scroll_to(float offset);
    void layout();                             // size, clamp, place the body (no GL needed)
    int edge_at(float mx, float my) const;     // resize edges under the cursor

    // body viewport in absolute coordinates (scrollbar excluded)
    float body_x() const { return abs_x() + BORDER; }
    float body_y() const { return abs_y() + header_height(); }
    float body_w() const { return w - BORDER * 2.0f - (maxScroll > 0.0f ? SCROLLBAR_W : 0.0f); }
    float body_h() const { return collapsed ? 0.0f : h - header_height() - BORDER; }

    bool hit(float mx, float my) const override;
    bool child_clipped(const Widget* child, float mx, float my) const override;
    void draw_self(const RenderContext& ctx) override;
    void draw_children(const RenderContext& ctx) override;
    void draw_after(const RenderContext& ctx) override;
    void on_click(float mx, float my) override;
    void on_drag(float mx, float my) override;
    void on_release() override;
    bool on_scroll(float dy) override;

private:
    enum class Drag { None, Move, Resize, Scroll };
    Drag drag = Drag::None;
    int dragEdges = EDGE_NONE;
    float pressX = 0.0f, pressY = 0.0f;
    float startX = 0.0f, startY = 0.0f, startW = 0.0f, startH = 0.0f;
    void scroll_from_mouse(float my);
    float screen_w() const;
    float screen_h() const;
};

#endif // CS370_FA26_DOCKPANEL_H
