//
// Created by ethan on 11/23/2026.
//

#ifndef CS370_FA26_RENDERCONTEXT_H
#define CS370_FA26_RENDERCONTEXT_H

#include "../common/vmath.h"
#include <string>

#include "theme.h"


struct RenderContext {
    int screenWidth  = 0;
    int screenHeight = 0;

    vmath::mat4 projMatrix   = vmath::mat4::identity();
    vmath::mat4 cameraMatrix = vmath::mat4::identity();

    float screen_height() const { return static_cast<float>(screenHeight); }
    float screen_width()  const { return static_cast<float>(screenWidth);  }

    void draw_solid_quad(const vmath::vec4& color, const vmath::mat4& model) const;
    void draw_string(const std::string& text, float x, float y, float size,
                     const vmath::vec4& color = TEXT_COLOR) const;
    float text_width(const std::string& text, float size) const;
    // Height of capital letters above the baseline (from the baked font, 0.7*size if unknown).
    // draw_string(y) puts the baseline at y + size, so a label centered in a box of height h
    // at top boxY is drawn at y = boxY + (h + cap_height(size)) / 2 - size.
    float cap_height(float size) const;
};

vmath::mat4 make_hud_ortho(int width, int height);

// Text width without a draw context (layout code, headless tests). Uses the baked font once it
// is loaded, otherwise a fixed estimate (0.55 * size per character).
float measure_text(const std::string& text, float size);
// text cut to fit maxW with a trailing "..." ("Scene Gr..."); "" when not even "..." fits
std::string ellipsize(const std::string& text, float size, float maxW);

// Nested clipping (GL scissor) in top-left HUD coordinates; each push intersects the current clip.
void push_clip_rect(const RenderContext& ctx, float x, float y, float w, float h);
void pop_clip_rect();

#endif //CS370_FA26_RENDERCONTEXT_H
