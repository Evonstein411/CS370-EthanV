#ifndef CS370_FA26_LIGHTLIMITS_H
#define CS370_FA26_LIGHTLIMITS_H

#include <string>

// Single source of truth for the light/shadow/material array sizes. MaterialRenderer injects
// these into every lit shader as #defines (see shader_defines), so GLSL never hard-codes them.
inline constexpr int MAX_LIGHTS = 32;          // LightBuffer UBO: 32 * 112 bytes = 3584 bytes (GL min UBO size is 16 KB)
inline constexpr int MAX_SHADOW_LIGHTS = 4;    // shadow slots, shared by all light types with castShadows
inline constexpr int SHADOW_MAP_SIZE = 1024;
inline constexpr int SHADOW_TEXTURE_UNIT = 5;  // units 0-3 texture layers, 4 normal map, 5-8 2D shadow maps
// Point lights use a depth cubemap (6 passes, linear distance / far) in the same slot. Cubemaps
// get their own units (9-12) so a sampler2D and a samplerCube never share a unit.
inline constexpr int SHADOW_CUBE_TEXTURE_UNIT = SHADOW_TEXTURE_UNIT + MAX_SHADOW_LIGHTS;
inline constexpr int SHADOW_CUBE_SIZE = 512;   // per face: 6 * 512^2 texels, about 1.5x one 2D map
inline constexpr float POINT_SHADOW_NEAR = 0.1f;
inline constexpr float POINT_SHADOW_FAR = 60.0f;
static_assert(SHADOW_CUBE_TEXTURE_UNIT + MAX_SHADOW_LIGHTS <= 16, "texture units must fit the GL 3.3+ minimum of 16");

// Lines inserted after "#version" in each material shader.
std::string shader_defines();

#endif // CS370_FA26_LIGHTLIMITS_H
