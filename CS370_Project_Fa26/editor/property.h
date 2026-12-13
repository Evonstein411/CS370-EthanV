#ifndef CS370_FA26_PROPERTY_H
#define CS370_FA26_PROPERTY_H

#include <string>
#include <vector>
#include <functional>
#include "../common/vmath.h"

enum class PropertyType {
    Bool,
    Float,
    Vec3,
    Color,      // vec4
    Enum,
    String
};

struct Property {
    std::string name;
    PropertyType type;

    std::function<void(void*)> getter;
    std::function<void(const void*)> setter;

    float min = 0.0f;
    float max = 1.0f;
    std::vector<std::string> enumNames;
    // Optional: the row is shown only while this returns true (e.g. spot-only fields).
    // The properties panel rebuilds after Enum/Bool edits, so the visible set follows the data.
    std::function<bool()> visibleIf;

    bool is_visible() const { return !visibleIf || visibleIf(); }
};

#endif