#ifndef CS370_FA26_SCROLLBAR_H
#define CS370_FA26_SCROLLBAR_H

#include "rendercontext.h"
#include <algorithm>

// One scroll axis: how much content, how much of it is visible, and where the view is.
// Shared by DockPanel and ScrollPanel (one per axis) so range, clamping and thumb math live
// in one place. Pure data, no GL, so headless tests can drive it.
struct ScrollAxis {
    static constexpr float THICKNESS = 12.0f;   // scrollbar width (vertical) / height (horizontal)
    static constexpr float MIN_THUMB = 20.0f;

    float offset = 0.0f;    // how far the content is scrolled (0 = start)
    float content = 0.0f;   // total content length along the axis
    float view = 0.0f;      // visible length

    float max() const { return std::max(0.0f, content - view); }
    bool needed() const { return content > view + 0.5f; }   // a bar is shown only when it overflows
    void set_range(float contentLength, float viewLength) {
        content = contentLength;
        view = viewLength;
        offset = std::clamp(offset, 0.0f, max());
    }
    void scroll_to(float o) { offset = std::clamp(o, 0.0f, max()); }
    void scroll_by(float d) { scroll_to(offset + d); }

    // thumb inside a track of the given length
    float thumb_length(float track) const {
        if (!needed() || content <= 0.0f) return track;
        return std::min(track, std::max(MIN_THUMB, track * view / content));
    }
    float thumb_position(float track) const {
        const float travel = track - thumb_length(track);
        return max() > 0.0f ? travel * (offset / max()) : 0.0f;
    }
    // drag: put the thumb's center at trackPos (distance from the track start)
    void drag_thumb_to(float trackPos, float track) {
        const float travel = track - thumb_length(track);
        if (travel <= 0.0f) return;
        scroll_to((trackPos - thumb_length(track) * 0.5f) / travel * max());
    }
};

// Wheel over a scrollable body: dy scrolls vertically (positive = up = toward the start), dx
// horizontally (positive = right). Only axes that overflow take part; true if any scrolled.
inline bool scroll_wheel(ScrollAxis& x, ScrollAxis& y, float dx, float dy, float step) {
    bool used = false;
    if (dy != 0.0f && y.needed()) { y.scroll_by(-dy * step); used = true; }
    if (dx != 0.0f && x.needed()) { x.scroll_by(dx * step); used = true; }
    return used;
}

// Draws a track and thumb with its top-left at (x, y), length along the axis.
void draw_scrollbar(const RenderContext& ctx, float x, float y, float length, bool vertical, const ScrollAxis& axis);

#endif // CS370_FA26_SCROLLBAR_H
