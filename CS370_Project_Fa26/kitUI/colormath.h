#ifndef CS370_FA26_COLORMATH_H
#define CS370_FA26_COLORMATH_H

#include <algorithm>
#include <cmath>

// HSV <-> RGB, all channels in [0, 1]; hue wraps (0 and 1 are red).
struct Hsv {
    float h = 0.0f;
    float s = 0.0f;
    float v = 0.0f;
};

struct Rgb {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};

inline Hsv rgb_to_hsv(const Rgb& c) {
    const float maxC = std::max({c.r, c.g, c.b});
    const float minC = std::min({c.r, c.g, c.b});
    const float delta = maxC - minC;
    Hsv out;
    out.v = maxC;
    out.s = maxC > 0.0f ? delta / maxC : 0.0f;
    if (delta <= 0.0f) return out;   // grey: hue undefined, 0
    float h;
    if (maxC == c.r)      h = (c.g - c.b) / delta;
    else if (maxC == c.g) h = 2.0f + (c.b - c.r) / delta;
    else                  h = 4.0f + (c.r - c.g) / delta;
    h /= 6.0f;
    if (h < 0.0f) h += 1.0f;
    out.h = h;
    return out;
}

inline Rgb hsv_to_rgb(const Hsv& c) {
    const float h = (c.h - std::floor(c.h)) * 6.0f;
    const float s = std::clamp(c.s, 0.0f, 1.0f);
    const float v = std::clamp(c.v, 0.0f, 1.0f);
    const int sector = static_cast<int>(h) % 6;
    const float f = h - std::floor(h);
    const float p = v * (1.0f - s);
    const float q = v * (1.0f - s * f);
    const float t = v * (1.0f - s * (1.0f - f));
    switch (sector) {
        case 0:  return {v, t, p};
        case 1:  return {q, v, p};
        case 2:  return {p, v, t};
        case 3:  return {p, q, v};
        case 4:  return {t, p, v};
        default: return {v, p, q};
    }
}

#endif // CS370_FA26_COLORMATH_H
