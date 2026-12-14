#ifndef CS370_FA26_PROPERTY_H
#define CS370_FA26_PROPERTY_H

#include <string>
#include <vector>
#include <functional>
#include <filesystem>
#include "../content/assettype.h"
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

    // Optional, for asset pickers: the value (asset path) behind each enumNames entry, which
    // then holds short display names. addAsset other than Unknown gives the dropdown a
    // "+ Add..." row that creates an asset of that type and selects it.
    std::vector<std::string> enumValues;
    AssetType addAsset = AssetType::Unknown;

    bool is_visible() const { return !visibleIf || visibleIf(); }

    // Index of a value (asset path, or its short name) among the choices, -1 if absent.
    int choice_for(const std::string& value) const {
        for (size_t i = 0; i < enumValues.size(); ++i)
            if (enumValues[i] == value) return static_cast<int>(i);
        const std::string base = std::filesystem::path(value).stem().string();
        for (size_t i = 0; i < enumNames.size(); ++i)
            if (enumNames[i] == value || enumNames[i] == base) return static_cast<int>(i);
        return -1;
    }
};

#endif