#ifndef CS370_FA26_LIGHTLIMITS_H
#define CS370_FA26_LIGHTLIMITS_H

#include <string>

// Single source of truth for the light/shadow/material array sizes. MaterialRenderer injects
// these into every lit shader as #defines (see shader_defines), so GLSL never hard-codes them.
inline constexpr int MAX_LIGHTS = 32;          // LightBuffer UBO: 32 * 112 bytes = 3584 bytes (GL min UBO size is 16 KB)
inline constexpr int MAX_SHADOW_LIGHTS = 4;    // shadow maps for directional/spot lights with castShadows
inline constexpr int SHADOW_MAP_SIZE = 1024;
inline constexpr int SHADOW_TEXTURE_UNIT = 5;  // units 0-3 texture layers, 4 normal map, 5.. shadow maps

// Lines inserted after "#version" in each material shader.
std::string shader_defines();

#endif // CS370_FA26_LIGHTLIMITS_H
