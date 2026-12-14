#include "scrollpanel.h"
#include "hud.h"
#include <algorithm>

ScrollPanel::ScrollPanel(float w, float h, float viewH)
    : Panel(w, h), viewportHeight(viewH) {
    this->h = viewportHeight;
    viewW = w;
    viewH = viewportHeight;
}

ScrollPanel::ScrollPanel(float x, float y, float w, float h, float viewH)
    : ScrollPanel(w, h, viewH) {
    this->x = x;
    this->y = y;
}

ScrollPanel::~ScrollPanel() {
}

void ScrollPanel::layout() {
    const float assignedW = w;
    Panel::layout();                      // natural size of the rows (cells placed from 0,0)
    const float contentW = w;
    const float contentH = h;
    w = assignedW;
    h = viewportHeight;

    // a bar takes space from the other axis, so settle which bars are needed in two passes
    bool needV = false, needH = false;
    for (int pass = 0; pass < 2; ++pass) {
        needV = contentH > h - (needH ? ScrollAxis::THICKNESS : 0.0f) + 0.5f;
        needH = contentW > w - (needV ? ScrollAxis::THICKNESS : 0.0f) + 0.5f;
    }
    viewW = std::max(0.0f, w - (needV ? ScrollAxis::THICKNESS : 0.0f));
    viewH = std::max(0.0f, h - (needH ? ScrollAxis::THICKNESS : 0.0f));
    scrollX.set_range(contentW, viewW);
    scrollY.set_range(contentH, viewH);

    for (auto& cell : cells)
        if (cell.widget) {
            cell.widget->x -= scrollX.offset;
            cell.widget->y -= scrollY.offset;
        }
}

bool ScrollPanel::hit(float mx, float my) const {
    if (hidden || is_effectively_hidden()) return false;
    return mx >= abs_x() && mx <= abs_x() + w && my >= abs_y() && my <= abs_y() + h;
}

bool ScrollPanel::child_clipped(const Widget*, float mx, float my) const {
    return !(mx >= abs_x() && mx <= abs_x() + viewW && my >= abs_y() && my <= abs_y() + viewH);
}

void ScrollPanel::scroll_from_mouse(bool vertical, float mx, float my) {
    if (vertical) scrollY.drag_thumb_to(my - abs_y(), viewH);
    else scrollX.drag_thumb_to(mx - abs_x(), viewW);
}

void ScrollPanel::on_click(float mx, float my) {
    const float lx = mx - abs_x();
    const float ly = my - abs_y();
    drag = Drag::None;
    if (scrollY.needed() && lx > viewW && ly < viewH) {
        drag = Drag::ScrollY;
        scroll_from_mouse(true, mx, my);
    } else if (scrollX.needed() && ly > viewH && lx < viewW) {
        drag = Drag::ScrollX;
        scroll_from_mouse(false, mx, my);
    }
}

void ScrollPanel::on_drag(float mx, float my) {
    if (drag != Drag::None) scroll_from_mouse(drag == Drag::ScrollY, mx, my);
    Panel::on_drag(mx, my);
}

void ScrollPanel::on_release() {
    drag = Drag::None;
    Panel::on_release();
}

bool ScrollPanel::on_scroll(float dx, float dy) {
    return scroll_wheel(scrollX, scrollY, dx, dy, WHEEL_STEP);
}

void ScrollPanel::draw_self(const RenderContext& ctx) {
    layout();
    vmath::mat4 model = vmath::translate(abs_x(), abs_y(), 0.0f) * vmath::scale(w, h, 1.0f);
    ctx.draw_solid_quad(color, model);
    push_clip_rect(ctx, abs_x(), abs_y(), viewW, viewH);   // children are drawn inside it
}

void ScrollPanel::draw_after(const RenderContext& ctx) {
    pop_clip_rect();
    if (scrollY.needed()) draw_scrollbar(ctx, abs_x() + viewW, abs_y(), viewH, true, scrollY);
    if (scrollX.needed()) draw_scrollbar(ctx, abs_x(), abs_y() + viewH, viewW, false, scrollX);
}
