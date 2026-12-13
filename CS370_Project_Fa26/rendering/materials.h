#ifndef MATERIALS_H
#define MATERIALS_H

#include "../common/GLFWutils.h"

// std140 layout of one entry in the shaders' MaterialBuffer uniform block.
// Material assets live in content/materiallibrary.h; MaterialRenderer gives each one a slot.
struct MaterialUniform {
	vmath::vec4 ambient;
	vmath::vec4 diffuse;
	vmath::vec4 specular;
	GLfloat shininess;
	GLfloat pad[3];
};

// Must match MaxMaterials in shaders/objectPhong.frag and objectPhongTex.frag.
// Slot 0 is reserved for the fallback used when every slot is taken.
inline constexpr int MAX_MATERIAL_SLOTS = 64;

#endif //MATERIALS_H
