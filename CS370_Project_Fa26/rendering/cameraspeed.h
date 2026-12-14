#ifndef CS370_FA26_CAMERASPEED_H
#define CS370_FA26_CAMERASPEED_H

#include <algorithm>
#include <cmath>

// Camera speed: scales all keyboard camera movement (1 = the original speed). The wheel changes
// it multiplicatively, one notch = x1.15; every change clamps to [MIN, MAX]. Header-only so
// the model and the headless tests share it.
struct CameraSpeed {
    static constexpr float MIN = 0.1f;
    static constexpr float MAX = 50.0f;
    static constexpr float NOTCH = 1.15f;

    float value = 1.0f;

    static float clamp(float speed) {
        if (!(speed == speed)) return 1.0f;   // NaN
        return std::min(std::max(speed, MIN), MAX);
    }
    void set(float speed) { value = clamp(speed); }
    void adjust(float notches) { set(value * std::pow(NOTCH, notches)); }
    float scaled(float baseStep) const { return baseStep * value; }
};

#endif // CS370_FA26_CAMERASPEED_H
