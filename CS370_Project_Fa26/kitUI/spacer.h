#ifndef CS370_FA26_SPACER_H
#define CS370_FA26_SPACER_H

#include "widget.h"

// Invisible fixed-size widget, used for indentation and alignment in grid rows.
struct Spacer : Widget {
    Spacer(float w, float h);
    void draw_self(const RenderContext& ctx) override {}
};

#endif // CS370_FA26_SPACER_H
