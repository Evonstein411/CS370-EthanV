#include "dockpanel.h"
#include "hud.h"
#include <algorithm>

namespace {
    constexpr float ARROW_W = 30.0f;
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
    titleW = static_cast<float>(this->title.size()) * HUD_FONT * 0.5f;   // estimate until drawn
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

void DockPanel::scroll_to(float offset) {
    scrollOffset = std::clamp(offset, 0.0f, maxScroll);
    content->y = header_height() - scrollOffset;
}

void DockPanel::layout() {
    const float sw = screen_w();
    const float sh = screen_h();
    if (headerExtras) headerExtras->layout();
    const float headerH = header_height();
    if (headerExtras) {
        headerExtras->x = (collapsible ? ARROW_W : HUD_PAD_X) + titleW + 16.0f;
        headerExtras->y = (headerH - headerExtras->h) * 0.5f;
    }

    content->layout();   // natural size of the rows
    if (autoSize) {
        w = std::max(minW, content->w + BORDER * 2.0f + (maxScroll > 0.0f ? SCROLLBAR_W : 0.0f));
        panelH = headerH + content->h + BORDER;
    }
    if (maxW > 0.0f) w = std::min(w, maxW);
    w = std::min(std::max(w, minW), sw);
    panelH = std::max(panelH, std::min(minH, sh));
    if (maxH > 0.0f) panelH = std::min(panelH, maxH);

    // panelH is the height the panel wants (remembered); effH is what fits right now, so a
    // panel squeezed by a tall drawer grows back when the drawer shrinks or hides
    float effH = panelH;
    const float top = workTop;
    if (dock == Dock::Bottom) {
        x = 0.0f;
        w = sw;
        effH = std::min(effH, sh - top);
        y = sh - (collapsed ? headerH : effH);
    } else {
        const float bottom = workBottom > 0.0f ? std::min(workBottom, sh) : sh;
        const float avail = std::max(headerH, bottom - top);
        x = std::clamp(x, 0.0f, std::max(0.0f, sw - w));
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
    const float viewH = std::max(0.0f, h - headerH - BORDER);
    maxScroll = collapsed ? 0.0f : std::max(0.0f, content->h - viewH);
    scrollOffset = std::clamp(scrollOffset, 0.0f, maxScroll);
    content->x = BORDER;
    content->y = headerH - scrollOffset;
}

int DockPanel::edge_at(float mx, float my) const {
    if (resizeEdges == EDGE_NONE || hidden) return EDGE_NONE;
    const float lx = mx - abs_x();
    const float ly = my - abs_y();
    if (lx < 0.0f || ly < 0.0f || lx > w || ly > h) return EDGE_NONE;
    int edges = EDGE_NONE;
    if (dock == Dock::Bottom) {
        if (ly < GRIP && !collapsed) edges |= EDGE_TOP;
        return edges & resizeEdges;
    }
    if (lx < GRIP) edges |= EDGE_LEFT;
    else if (lx > w - GRIP) edges |= EDGE_RIGHT;
    if (ly < GRIP * 0.6f) edges |= EDGE_TOP;               // thinner: the header is right below
    else if (ly > h - GRIP && !collapsed) edges |= EDGE_BOTTOM;
    if (collapsed) edges &= (EDGE_LEFT | EDGE_RIGHT);
    return edges & resizeEdges;
}

bool DockPanel::hit(float mx, float my) const {
    if (hidden || is_effectively_hidden()) return false;
    return mx >= abs_x() && mx <= abs_x() + w && my >= abs_y() && my <= abs_y() + h;
}

bool DockPanel::child_clipped(const Widget* child, float mx, float my) const {
    if (child != content) return false;
    if (collapsed) return true;
    const float bx = abs_x() + BORDER;
    const float by = abs_y() + header_height();
    return !(mx >= bx && mx <= bx + body_w() && my >= by && my <= by + body_h());
}

void DockPanel::draw_self(const RenderContext& ctx) {
    titleW = ctx.text_width(title, HUD_FONT);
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
    ctx.draw_string(title, textX, textY, HUD_FONT);

    if (closable) {
        const float bx = ax + w - headerH;
        ctx.draw_solid_quad(HUD_BUTTON, vmath::translate(bx + 6.0f, ay + 6.0f, 0.0f) *
                                        vmath::scale(headerH - 12.0f, headerH - 12.0f, 1.0f));
        const float xw = ctx.text_width("X", HUD_FONT * 0.8f);
        ctx.draw_string("X", bx + (headerH - xw) * 0.5f,
                        ay + (headerH + ctx.cap_height(HUD_FONT * 0.8f)) * 0.5f - HUD_FONT * 0.8f, HUD_FONT * 0.8f);
    }
    if (dock == Dock::Bottom && (resizeEdges & EDGE_TOP) && !collapsed) {
        // drag handle on the top edge
        ctx.draw_solid_quad(vmath::vec4(0.85f, 0.75f, 0.55f, 0.9f),
                            vmath::translate(ax + w * 0.5f - 40.0f, ay + 1.0f, 0.0f) * vmath::scale(80.0f, 4.0f, 1.0f));
    }
}

void DockPanel::draw_children(const RenderContext& ctx) {
    if (headerExtras && !headerExtras->overlay) headerExtras->draw(ctx);
    if (collapsed || content->overlay) return;
    push_clip_rect(ctx, abs_x() + BORDER, abs_y() + header_height(), w - BORDER * 2.0f, body_h());
    content->draw(ctx);
    pop_clip_rect();
}

void DockPanel::draw_after(const RenderContext& ctx) {
    if (maxScroll <= 0.0f || collapsed) return;
    const float trackX = abs_x() + w - BORDER - SCROLLBAR_W;
    const float trackY = abs_y() + header_height();
    const float trackH = body_h();
    ctx.draw_solid_quad(vmath::vec4(0.12f, 0.12f, 0.12f, 0.9f),
                        vmath::translate(trackX, trackY, 0.0f) * vmath::scale(SCROLLBAR_W, trackH, 1.0f));
    const float total = trackH + maxScroll;
    const float thumbH = std::max(20.0f, trackH * trackH / total);
    const float thumbY = trackY + (trackH - thumbH) * (scrollOffset / maxScroll);
    ctx.draw_solid_quad(vmath::vec4(0.6f, 0.6f, 0.6f, 1.0f),
                        vmath::translate(trackX + 2.0f, thumbY, 0.0f) * vmath::scale(SCROLLBAR_W - 4.0f, thumbH, 1.0f));
}

void DockPanel::scroll_from_mouse(float my) {
    const float trackH = body_h();
    if (trackH <= 0.0f) return;
    scroll_to((my - abs_y() - header_height()) / trackH * maxScroll);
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
        if (closable && lx > w - headerH) { close(); return; }
        if (collapsible && lx < ARROW_W) { set_collapsed(!collapsed); return; }
        if (movable && dock == Dock::None) drag = Drag::Move;
        return;
    }
    if (maxScroll > 0.0f && lx > w - BORDER - SCROLLBAR_W) {
        drag = Drag::Scroll;
        scroll_from_mouse(my);
    }
}

void DockPanel::on_drag(float mx, float my) {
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
            const float top = workTop;
            float nx = startX, ny = startY, nw = startW, nh = startH;
            const float hiH = maxH > 0.0f ? maxH : 100000.0f;
            if (dock == Dock::Bottom) {
                nh = std::clamp(startH - dy, minH, std::min(hiH, screen_h() - top));
            } else {
                if (dragEdges & EDGE_LEFT) {
                    nx = std::max(0.0f, std::min(startX + dx, startX + startW - minW));
                    nw = startW + (startX - nx);
                }
                if (dragEdges & EDGE_RIGHT) nw = std::clamp(startW + dx, minW, std::max(minW, sw - startX));
                if (dragEdges & EDGE_TOP) {
                    ny = std::max(top, std::min(startY + dy, startY + startH - minH));
                    nh = std::min(hiH, startH + (startY - ny));
                }
                if (dragEdges & EDGE_BOTTOM) nh = std::clamp(startH + dy, minH, hiH);
            }
            x = nx; y = ny; w = nw; panelH = nh;
            layout();
            break;
        }
        case Drag::Scroll:
            scroll_from_mouse(my);
            break;
        default:
            break;
    }
    Widget::on_drag(mx, my);
}

void DockPanel::on_release() {
    drag = Drag::None;
    Widget::on_release();
}

bool DockPanel::on_scroll(float dy) {
    if (maxScroll <= 0.0f || collapsed) return false;
    scroll_to(scrollOffset - dy * SCROLL_STEP);
    return true;
}
