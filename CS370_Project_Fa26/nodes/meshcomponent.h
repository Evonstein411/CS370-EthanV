#ifndef CS370_FA26_MESHCOMPONENT_H
#define CS370_FA26_MESHCOMPONENT_H

#include <memory>
#include "component.h"
#include "../common/GLFWutils.h"
#include "../content/materiallibrary.h"

inline constexpr GLuint NO_MESH = static_cast<GLuint>(-1);

// A mesh plus a shared Material asset. Scenes save the mesh name and the material's
// path relative to the assets folder; the material itself lives in its .dfmat file.
struct MeshComponent : Component {
    GLuint mesh = NO_MESH;
    std::shared_ptr<Material> material;   // never null after on_loaded (falls back to the default)

    const char* get_type_name() const override { return "Mesh"; }
    void collect_properties(std::vector<Property>& out) override;

    void write(std::ostream& out) const override;
    bool read_field(const std::string& key, std::istream& iss) override;
    void on_loaded() override;

    void set_material(std::shared_ptr<Material> newMaterial);
};

#endif
