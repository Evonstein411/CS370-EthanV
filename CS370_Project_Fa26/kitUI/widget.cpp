#include "widget.h"
#include <algorithm>
#include <cstdio>

#include "hud.h"


Widget::Widget(float w, float h): w(w), h(h){
    HUD::instance().register_widget(this);
}

Widget::~Widget() {
    if (parent) {
        Widget* p = parent;
        parent = nullptr;
        auto it = std::find(p->children.begin(), p->children.end(), this);
        if (it != p->children.end())
            p->children.erase(it);
    }
    for (Widget* c : children)
        if (c) c->parent = nullptr;
    children.clear();   // detach only
}

float Widget::abs_x() const {
    float ax = x;
    for (Widget* p = parent; p; p = p->parent)
        ax += p->x;
    return ax;
}

float Widget::abs_y() const {
    float ay = y;
    for (Widget* p = parent; p; p = p->parent)
        ay += p->y;
    return ay;
}


bool Widget::hit(float mx, float my) const {
    if (hidden || is_effectively_hidden()) return false;
    return mx >= abs_x() && mx <= abs_x() + w &&
       my >= abs_y() && my <= abs_y() + h;
}

void Widget::draw_children(const RenderContext& ctx) {
    for (Widget* c : children) {
        if (!c || c->overlay) continue;   // overlays are drawn by HUD after everything else
        c->draw(ctx);
    }
}

void Widget::draw(const RenderContext& ctx) {
    if (hidden || is_effectively_hidden()) return;
    draw_self(ctx);
    draw_children(ctx);
    draw_after(ctx);
}

void Widget::mark_for_delete() {
    pendingDelete = true;
    hidden = true;
}

void Widget::on_drag(float mx, float my) {
    if (on_drag_callback)
        on_drag_callback(mx, my);
}

void Widget::on_release() {
    grabbed = false;
    if (on_release_callback)
        on_release_callback();
}

void Widget::grab() {
    grabbed = true;
}

void Widget::add_child(Widget* child) {
    if (!child || child == this) return;

    if (child->parent)
        child->parent->remove_child(child);

    child->parent = this;
    children.push_back(child);
}

void Widget::remove_child(Widget* child) {
    if (!child) return;
    auto it = std::find(children.begin(), children.end(), child);
    if (it == children.end()) return;
    children.erase(it);
    child->parent = nullptr;
}

void Widget::set_parent(Widget* new_parent) {
    if (parent == new_parent) return;
    if (parent)
        parent->remove_child(this);
    if (new_parent)
        new_parent->add_child(this);
}

bool Widget::is_effectively_hidden() const {
    if (hidden ) return true;
    for (const Widget* p = parent; p; p = p->parent)
        if (p->hidden) return true;
    return false;
}
