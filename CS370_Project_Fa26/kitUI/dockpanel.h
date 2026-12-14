#ifndef CS370_FA26_DOCKPANEL_H
#define CS370_FA26_DOCKPANEL_H

#include "widget.h"
#include "panel.h"
#include "rendercontext.h"
#include "scrollbar.h"
#include <functional>
#include <string>

// Shared chrome for the editor's major panels: a header with a collapse arrow, the title,
// optional header widgets and an X close button; a body (content, a grid Panel) that scrolls
// both ways and is clipped when larger than the panel; move by dragging the header; resize by
// dragging edges or corners (highlighted, with a resize cursor); everything clamped to the screen
// and a work area. Closing (X) only hides the panel, so its position and size are kept for the
// session; open() shows it again.
// Dock::Bottom keeps the panel full width along the bottom edge (only its top edge resizes).
struct DockPanel : Widget {
    enum Edge : int { EDGE_NONE = 0, EDGE_LEFT = 1, EDGE_RIGHT = 2, EDGE_TOP = 4, EDGE_BOTTOM = 8, EDGE_ALL = 15 };
    enum class Dock { None, Bottom };

    static constexpr float BORDER = 6.0f;        // body inset; also the side/bottom edge grab distance
    static constexpr float TOP_GRIP = 9.0f;      // the top edge is easier to grab (the header sits right under it)
    static constexpr float SCROLLBAR_W = ScrollAxis::THICKNESS;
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
    ScrollAxis scrollX;              // horizontal / vertical body scrolling; a bar shows only when
    ScrollAxis scrollY;              // the content overflows that way
    float viewW = 0.0f;              // visible body size (bars excluded), set by layout()
    float viewH = 0.0f;
    float titleW = 0.0f;             // measured when drawn
    vmath::vec4 color = HUD_PANEL;
    vmath::vec4 headerColor = HUD_SECTION;
    std::function<void()> on_close;  // after the panel hid itself (X or close())

    // Where floating panels may go. workTop/workBottom bound the usable height (0 bottom =
    // screen). Panels may reach y = workTop even over the top bar, except horizontally over the
    // reserved rect (x < reservedRight): there the top is reservedBottom, so the top bar's menus
    // stay visible and clickable.
    static inline float workTop = 0.0f;
    static inline float workBottom = 0.0f;
    static inline float reservedRight = 0.0f;
    static inline float reservedBottom = 0.0f;
    static void set_work_area(float top, float bottom) { workTop = top; workBottom = bottom; }
    static void set_reserved(float right, float bottom) { reservedRight = right; reservedBottom = bottom; }
    static float top_limit_for(float x) { return x < reservedRight ? std::max(workTop, reservedBottom) : workTop; }

    DockPanel(float x, float y, float w, float h, std::string title);

    Panel* header_extras();
    void open();
    void close();
    void toggle() { if (is_open()) close(); else open(); }
    bool is_open() const { return !hidden; }
    void set_collapsed(bool c);
    void clear_content();

    float header_height() const;
    // The title as drawn: cut with "..." when the panel is too narrow for it.
    std::string display_title() const;
    // minW, raised so the arrow, a few letters of the title and the X always fit
    float min_width() const;
    // width needed to show the whole title, the header widgets and the X
    float title_width() const;
    void move_to(float nx, float ny);          // clamped on the next layout()
    void resize_to(float nw, float nh);        // turns autoSize off
    void scroll_to(float offset) { scrollY.scroll_to(offset); place_content(); }
    void scroll_x_to(float offset) { scrollX.scroll_to(offset); place_content(); }
    void layout();                             // size, clamp, scroll ranges, place the body (no GL needed)
    int edge_at(float mx, float my) const;     // resize edges under the cursor
    static CursorShape cursor_for_edges(int edges);

    // Close (X) button feedback, shared by every panel with this chrome (docks, file browser,
    // dialogs): hover = reddish background and a bright X, pressed = darker red.
    enum class CloseState { Normal, Hover, Pressed };
    CloseState close_state() const;
    bool over_close(float mx, float my) const;   // the X area of the header
    static inline const vmath::vec4 CLOSE_HOVER_COLOR{0.78f, 0.24f, 0.18f, 1.0f};
    static inline const vmath::vec4 CLOSE_PRESSED_COLOR{0.55f, 0.14f, 0.10f, 1.0f};
    static inline const vmath::vec4 CLOSE_HOT_TEXT{1.0f, 0.97f, 0.94f, 1.0f};

    // body viewport in absolute coordinates (scrollbars excluded)
    float body_x() const { return abs_x() + BORDER; }
    float body_y() const { return abs_y() + header_height(); }
    float body_w() const { return viewW; }
    float body_h() const { return collapsed ? 0.0f : viewH; }

    bool hit(float mx, float my) const override;
    bool child_clipped(const Widget* child, float mx, float my) const override;
    CursorShape cursor_at(float mx, float my) const override;
    void draw_self(const RenderContext& ctx) override;
    void draw_children(const RenderContext& ctx) override;
    void draw_after(const RenderContext& ctx) override;
    void on_click(float mx, float my) override;
    void on_hover(float mx, float my) override;
    void on_drag(float mx, float my) override;
    void on_release() override;
    bool on_scroll(float dx, float dy) override;

private:
    enum class Drag { None, Move, Resize, ScrollX, ScrollY };
    Drag drag = Drag::None;
    int dragEdges = EDGE_NONE;
    float hoverX = 0.0f, hoverY = 0.0f;
    bool closeArmed = false;   // pressed on the X; it closes when released on the X (pressX/pressY follow the drag)
    float pressX = 0.0f, pressY = 0.0f;
    float startX = 0.0f, startY = 0.0f, startW = 0.0f, startH = 0.0f;
    void place_content();
    float title_x() const;    // title start, after the collapse arrow
    float close_w() const;    // width of the X button area
    void scroll_from_mouse(bool vertical, float mx, float my);
    float screen_w() const;
    float screen_h() const;
};

#endif // CS370_FA26_DOCKPANEL_H
