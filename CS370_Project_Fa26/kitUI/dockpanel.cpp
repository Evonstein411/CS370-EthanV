#include "dockpanel.h"
#include "hud.h"
#include <algorithm>

namespace {
    constexpr float ARROW_W = 30.0f;
    constexpr float EDGE_LINE = 3.0f;    // highlight thickness
    constexpr float CORNER_SIZE = 14.0f;
}

DockPanel::DockPanel(float x, float y, float w, float h, std::string title)
    : Widget(w, h), title(std::move(title)) {
    this->x = x;
    this->y = y;
    panelH = h;
    content = new Panel(0.0f, 0.0f);
    content->drawBackground = false;
    add_child(content);
    raiseOnClick = true;
    titleW = measure_text(this->title, HUD_FONT);
}

float DockPanel::screen_w() const {
    const int sw = HUD::instance().get_screen_width();
    return sw > 0 ? static_cast<float>(sw) : 100000.0f;
}

float DockPanel::screen_h() const {
    const int sh = HUD::instance().get_screen_height();
    return sh > 0 ? static_cast<float>(sh) : 100000.0f;
}

Panel* DockPanel::header_extras() {
    if (!headerExtras) {
        headerExtras = new Panel(0.0f, 0.0f);
        headerExtras->drawBackground = false;
        headerExtras->padX = 0.0f;
        headerExtras->padY = 0.0f;
        add_child(headerExtras);
    }
    return headerExtras;
}

void DockPanel::open() {
    show();
}

void DockPanel::close() {
    hide();
    drag = Drag::None;
    if (on_close) on_close();
}

void DockPanel::set_collapsed(bool c) {
    collapsed = c;
    layout();
}

void DockPanel::clear_content() {
    for (auto& cell : content->cells)
        HUD::instance().destroy_widget(cell.widget);
    content->cells.clear();
    content->children.clear();
}

float DockPanel::title_x() const {
    return collapsible ? ARROW_W : HUD_PAD_X;
}

float DockPanel::close_w() const {
    return closable ? header_height() : 0.0f;
}

std::string DockPanel::display_title() const {
    float avail = w - title_x() - close_w() - HUD_PAD_X;
    if (headerExtras && !headerExtras->cells.empty()) avail -= headerExtras->w + 16.0f;
    return ellipsize(title, HUD_FONT, avail);
}

float DockPanel::min_width() const {
    // room for the arrow, a few title letters plus "..." and the close button
    const std::string shortest = title.size() <= 4 ? title : title.substr(0, 3) + "...";
    const float header = title_x() + measure_text(shortest, HUD_FONT) + close_w() + HUD_PAD_X;
    return std::max(minW, header);
}

float DockPanel::title_width() const {
    float header = title_x() + measure_text(title, HUD_FONT) + close_w() + HUD_PAD_X;
    if (headerExtras && !headerExtras->cells.empty()) header += headerExtras->w + 16.0f;
    return header;
}

float DockPanel::header_height() const {
    float hh = HUD_FONT + HUD_PAD_Y * 2.0f;
    if (headerExtras && !headerExtras->cells.empty()) hh = std::max(hh, headerExtras->h + 4.0f);
    return hh;
}

void DockPanel::move_to(float nx, float ny) {
    x = nx;
    y = ny;
    layout();
}

void DockPanel::resize_to(float nw, float nh) {
    autoSize = false;
    w = nw;
    panelH = nh;
    layout();
}

void DockPanel::place_content() {
    content->x = BORDER - scrollX.offset;
    content->y = header_height() - scrollY.offset;
}

void DockPanel::layout() {
    const float sw = screen_w();
    const float sh = screen_h();
    if (headerExtras) headerExtras->layout();
    const float headerH = header_height();
    titleW = measure_text(display_title(), HUD_FONT);
    if (headerExtras) {
        headerExtras->x = (collapsible ? ARROW_W : HUD_PAD_X) + titleW + 16.0f;
        headerExtras->y = (headerH - headerExtras->h) * 0.5f;
    }

    content->layout();   // natural size of the rows
    if (autoSize) {
        // content-sized: at least wide enough for the whole title and the header buttons
        w = std::max(std::max(min_width(), title_width()), content->w + BORDER * 2.0f + (scrollY.needed() ? SCROLLBAR_W : 0.0f));
        panelH = headerH + content->h + BORDER + (scrollX.needed() ? SCROLLBAR_W : 0.0f);
    }
    if (maxW > 0.0f) w = std::min(w, maxW);
    w = std::min(std::max(w, min_width()), sw);
    panelH = std::max(panelH, std::min(minH, sh));
    if (maxH > 0.0f) panelH = std::min(panelH, maxH);

    // panelH is the height the panel wants (remembered); effH is what fits right now, so a
    // panel squeezed by a tall drawer grows back when the drawer shrinks or hides
    float effH = panelH;
    if (dock == Dock::Bottom) {
        x = 0.0f;
        w = sw;
        effH = std::min(effH, sh - workTop);
        y = sh - (collapsed ? headerH : effH);
    } else {
        const float bottom = workBottom > 0.0f ? std::min(workBottom, sh) : sh;
        x = std::clamp(x, 0.0f, std::max(0.0f, sw - w));
        const float top = top_limit_for(x);
        const float avail = std::max(headerH, bottom - top);
        y = std::max(y, top);
        if (effH > avail) effH = avail;                           // taller than the space: scroll
        if (y + effH > bottom) {
            // shrink toward the bottom of the work area first, then slide up if too small
            const float minEff = std::min(minH, avail);
            effH = std::max(bottom - y, minEff);
            if (y + effH > bottom) y = std::max(top, bottom - effH);
        }
        if (collapsed && y + headerH > bottom) y = std::max(top, bottom - headerH);
    }
    h = collapsed ? headerH : effH;

    content->set_hidden(collapsed);
    // which bars are needed: a bar takes space from the other axis, so settle in two passes
    const float availW = std::max(0.0f, w - BORDER * 2.0f);
    const float availH = collapsed ? 0.0f : std::max(0.0f, h - headerH - BORDER);
    bool needV = false, needH = false;
    for (int pass = 0; pass < 2; ++pass) {
        needV = !collapsed && content->h > availH - (needH ? SCROLLBAR_W : 0.0f) + 0.5f;
        needH = !collapsed && content->w > availW - (needV ? SCROLLBAR_W : 0.0f) + 0.5f;
    }
    viewW = std::max(0.0f, availW - (needV ? SCROLLBAR_W : 0.0f));
    viewH = std::max(0.0f, availH - (needH ? SCROLLBAR_W : 0.0f));
    scrollX.set_range(collapsed ? 0.0f : content->w, viewW);
    scrollY.set_range(collapsed ? 0.0f : content->h, viewH);
    place_content();
}

int DockPanel::edge_at(float mx, float my) const {
    if (resizeEdges == EDGE_NONE || hidden) return EDGE_NONE;
    const float lx = mx - abs_x();
    const float ly = my - abs_y();
    if (lx < 0.0f || ly < 0.0f || lx > w || ly > h) return EDGE_NONE;
    int edges = EDGE_NONE;
    if (dock == Dock::Bottom) {
        if (ly < TOP_GRIP && !collapsed) edges |= EDGE_TOP;
        return edges & resizeEdges;
    }
    if (lx < BORDER) edges |= EDGE_LEFT;
    else if (lx > w - BORDER) edges |= EDGE_RIGHT;
    if (ly < TOP_GRIP) edges |= EDGE_TOP;
    else if (ly > h - BORDER && !collapsed) edges |= EDGE_BOTTOM;
    if (collapsed) edges &= (EDGE_LEFT | EDGE_RIGHT | EDGE_TOP);
    return edges & resizeEdges;
}

CursorShape DockPanel::cursor_for_edges(int edges) {
    const bool l = edges & EDGE_LEFT, r = edges & EDGE_RIGHT, t = edges & EDGE_TOP, b = edges & EDGE_BOTTOM;
    if ((l || r) && (t || b)) return (l == t) ? CursorShape::ResizeNWSE : CursorShape::ResizeNESW;
    if (l || r) return CursorShape::ResizeH;
    if (t || b) return CursorShape::ResizeV;
    return CursorShape::Arrow;
}

CursorShape DockPanel::cursor_at(float mx, float my) const {
    return cursor_for_edges(drag == Drag::Resize ? dragEdges : edge_at(mx, my));
}

bool DockPanel::hit(float mx, float my) const {
    if (hidden || is_effectively_hidden()) return false;
    return mx >= abs_x() && mx <= abs_x() + w && my >= abs_y() && my <= abs_y() + h;
}

bool DockPanel::child_clipped(const Widget* child, float mx, float my) const {
    if (edge_at(mx, my) != EDGE_NONE) return true;   // resize zones belong to the panel, not its children
    if (child != content) return false;
    if (collapsed) return true;
    const float bx = abs_x() + BORDER;
    const float by = abs_y() + header_height();
    return !(mx >= bx && mx <= bx + body_w() && my >= by && my <= by + body_h());
}

bool DockPanel::over_close(float mx, float my) const {
    if (!closable) return false;
    const float lx = mx - abs_x(), ly = my - abs_y();
    return lx > w - header_height() && lx <= w && ly >= 0.0f && ly < header_height();
}

DockPanel::CloseState DockPanel::close_state() const {
    const bool over = over_close(hoverX, hoverY);
    if (closeArmed) return over ? CloseState::Pressed : CloseState::Normal;
    return hovered && over ? CloseState::Hover : CloseState::Normal;
}

void DockPanel::on_hover(float mx, float my) {
    hoverX = mx;
    hoverY = my;
}

void DockPanel::draw_self(const RenderContext& ctx) {
    layout();
    const float ax = abs_x(), ay = abs_y();
    const float headerH = header_height();

    ctx.draw_solid_quad(color, vmath::translate(ax, ay, 0.0f) * vmath::scale(w, h, 1.0f));
    ctx.draw_solid_quad(headerColor, vmath::translate(ax, ay, 0.0f) * vmath::scale(w, headerH, 1.0f));

    const float textY = ay + (headerH + ctx.cap_height(HUD_FONT)) * 0.5f - HUD_FONT;
    float textX = ax + HUD_PAD_X;
    if (collapsible) {
        ctx.draw_string(collapsed ? ">" : "v", textX, textY, HUD_FONT);
        textX = ax + ARROW_W;
    }
    ctx.draw_string(display_title(), textX, textY, HUD_FONT);

    if (closable) {
        const float bx = ax + w - headerH;
        const CloseState state = close_state();
        const vmath::vec4 bg = state == CloseState::Pressed ? CLOSE_PRESSED_COLOR
                             : state == CloseState::Hover ? CLOSE_HOVER_COLOR : HUD_BUTTON;
        ctx.draw_solid_quad(bg, vmath::translate(bx + 6.0f, ay + 6.0f, 0.0f) *
                                vmath::scale(headerH - 12.0f, headerH - 12.0f, 1.0f));
        const float xw = ctx.text_width("X", HUD_FONT * 0.8f);
        const float xy = ay + (headerH + ctx.cap_height(HUD_FONT * 0.8f)) * 0.5f - HUD_FONT * 0.8f;
        if (state == CloseState::Normal)
            ctx.draw_string("X", bx + (headerH - xw) * 0.5f, xy, HUD_FONT * 0.8f);
        else   // brighter X: drawn twice, slightly offset, to look bolder
            for (float dx : {0.0f, 0.8f})
                ctx.draw_string("X", bx + (headerH - xw) * 0.5f + dx, xy, HUD_FONT * 0.8f, CLOSE_HOT_TEXT);
    }

    // resize affordance: the edge or corner under the cursor (or being dragged) lights up
    const int hot = drag == Drag::Resize ? dragEdges : (hovered ? edge_at(hoverX, hoverY) : EDGE_NONE);
    const vmath::vec4 lit(HUD_ACCENT[0], HUD_ACCENT[1], HUD_ACCENT[2], 1.0f);
    auto bar = [&](float qx, float qy, float qw, float qh) {
        ctx.draw_solid_quad(lit, vmath::translate(qx, qy, 0.0f) * vmath::scale(qw, qh, 1.0f));
    };
    if (dock == Dock::Bottom && (resizeEdges & EDGE_TOP) && !collapsed) {
        // drag handle on the top edge: a small grip, a full-width line when hot
        if (hot & EDGE_TOP) bar(ax, ay, w, EDGE_LINE + 1.0f);
        else ctx.draw_solid_quad(vmath::vec4(0.85f, 0.75f, 0.55f, 0.9f),
                                 vmath::translate(ax + w * 0.5f - 40.0f, ay + 1.0f, 0.0f) * vmath::scale(80.0f, 4.0f, 1.0f));
    } else {
        if (hot & EDGE_LEFT)   bar(ax, ay, EDGE_LINE, h);
        if (hot & EDGE_RIGHT)  bar(ax + w - EDGE_LINE, ay, EDGE_LINE, h);
        if (hot & EDGE_TOP)    bar(ax, ay, w, EDGE_LINE);
        if (hot & EDGE_BOTTOM) bar(ax, ay + h - EDGE_LINE, w, EDGE_LINE);
        const bool l = hot & EDGE_LEFT, r = hot & EDGE_RIGHT, t = hot & EDGE_TOP, b = hot & EDGE_BOTTOM;
        if ((l || r) && (t || b))
            bar(l ? ax : ax + w - CORNER_SIZE, t ? ay : ay + h - CORNER_SIZE, CORNER_SIZE, CORNER_SIZE);
    }
}

void DockPanel::draw_children(const RenderContext& ctx) {
    if (headerExtras && !headerExtras->overlay) headerExtras->draw(ctx);
    if (collapsed || content->overlay) return;
    push_clip_rect(ctx, abs_x() + BORDER, abs_y() + header_height(), viewW, viewH);
    content->draw(ctx);
    pop_clip_rect();
}

void DockPanel::draw_after(const RenderContext& ctx) {
    if (collapsed) return;
    if (scrollY.needed())
        draw_scrollbar(ctx, abs_x() + w - BORDER - SCROLLBAR_W, body_y(), viewH, true, scrollY);
    if (scrollX.needed())
        draw_scrollbar(ctx, body_x(), abs_y() + h - BORDER - SCROLLBAR_W, viewW, false, scrollX);
}

void DockPanel::scroll_from_mouse(bool vertical, float mx, float my) {
    if (vertical) {
        scrollY.drag_thumb_to(my - body_y(), viewH);
    } else {
        scrollX.drag_thumb_to(mx - body_x(), viewW);
    }
    place_content();
}

void DockPanel::on_click(float mx, float my) {
    const float lx = mx - abs_x();
    const float ly = my - abs_y();
    pressX = mx; pressY = my;
    startX = x; startY = y; startW = w; startH = collapsed ? panelH : h;   // resize from what is shown
    drag = Drag::None;

    if (const int edges = edge_at(mx, my)) {
        drag = Drag::Resize;
        dragEdges = edges;
        return;
    }
    const float headerH = header_height();
    if (ly < headerH) {
        if (closable && lx > w - headerH) { closeArmed = true; return; }   // closes on release
        if (collapsible && lx < ARROW_W) { set_collapsed(!collapsed); return; }
        if (movable && dock == Dock::None) drag = Drag::Move;
        return;
    }
    if (collapsed) return;
    if (scrollY.needed() && lx > w - BORDER - SCROLLBAR_W && ly < headerH + viewH) {
        drag = Drag::ScrollY;
        scroll_from_mouse(true, mx, my);
    } else if (scrollX.needed() && ly > h - BORDER - SCROLLBAR_W && lx < BORDER + viewW) {
        drag = Drag::ScrollX;
        scroll_from_mouse(false, mx, my);
    }
}

void DockPanel::on_drag(float mx, float my) {
    if (closeArmed) { pressX = mx; pressY = my; return; }   // track the pointer for release on the X
    const float dx = mx - pressX;
    const float dy = my - pressY;
    switch (drag) {
        case Drag::Move:
            userPlaced = true;
            move_to(startX + dx, startY + dy);
            break;
        case Drag::Resize: {
            userPlaced = true;
            autoSize = false;
            const float sw = screen_w();
            float nx = startX, ny = startY, nw = startW, nh = startH;
            const float hiH = maxH > 0.0f ? maxH : 100000.0f;
            if (dock == Dock::Bottom) {
                nh = std::clamp(startH - dy, minH, std::min(hiH, screen_h() - workTop));
            } else {
                if (dragEdges & EDGE_LEFT) {
                    nx = std::max(0.0f, std::min(startX + dx, startX + startW - min_width()));
                    nw = startW + (startX - nx);
                }
                if (dragEdges & EDGE_RIGHT) nw = std::clamp(startW + dx, min_width(), std::max(min_width(), sw - startX));
                if (dragEdges & EDGE_TOP) {
                    const float top = top_limit_for(nx);
                    ny = std::max(top, std::min(startY + dy, startY + startH - minH));
                    nh = std::min(hiH, startH + (startY - ny));
                }
                if (dragEdges & EDGE_BOTTOM) nh = std::clamp(startH + dy, minH, hiH);
            }
            x = nx; y = ny; w = nw; panelH = nh;
            layout();
            break;
        }
        case Drag::ScrollY:
            scroll_from_mouse(true, mx, my);
            break;
        case Drag::ScrollX:
            scroll_from_mouse(false, mx, my);
            break;
        default:
            break;
    }
    Widget::on_drag(mx, my);
}

void DockPanel::on_release() {
    if (closeArmed) {
        closeArmed = false;
        if (over_close(pressX, pressY)) { close(); return; }   // dragged off the X: no close
    }
    drag = Drag::None;
    Widget::on_release();
}

bool DockPanel::on_scroll(float dx, float dy) {
    if (collapsed) return false;
    const bool used = scroll_wheel(scrollX, scrollY, dx, dy, SCROLL_STEP);
    if (used) place_content();
    return used;
}
