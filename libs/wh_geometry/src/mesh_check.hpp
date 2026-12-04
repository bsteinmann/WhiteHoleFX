// mesh_check.hpp: gemeinsame Prüfung eines frisch eingelesenen Netzes (intern).
//
// Warum es diese Datei gibt: OBJ- und STL-Leser brauchen dieselbe Abschlussprüfung (nicht leer, alle Zahlen endlich,
// alle Indizes gültig); so steht sie einmal da statt doppelt.
#pragma once

#include <cmath>
#include <string>

#include "whitehole/core/result.hpp"
#include "whitehole/geometry/mesh.hpp"

namespace whitehole::geometry {

[[nodiscard]] inline Result<void> checkMesh(const Mesh& mesh, const char* format) {
    const std::string name{format};
    if (mesh.triangles.empty()) {
        return Error{ErrorCode::InvalidArgument, name + ": keine Dreiecke gefunden"};
    }
    for (const Vec3& v : mesh.vertices) {
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) {
            return Error{ErrorCode::InvalidArgument, name + ": ungültige Koordinate (keine endliche Zahl)"};
        }
    }
    for (const auto& tri : mesh.triangles) {
        for (const std::uint32_t index : tri) {
            if (index >= mesh.vertices.size()) {
                return Error{ErrorCode::InvalidArgument, name + ": ein Dreieck verweist auf einen fehlenden Eckpunkt"};
            }
        }
    }
    return {};
}

}  // namespace whitehole::geometry
