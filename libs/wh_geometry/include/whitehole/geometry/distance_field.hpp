// distance_field.hpp: Distanzfeld (SDF) eines Dreiecksnetzes auf einem regelmäßigen Gitter.
//
// Warum es diese Datei gibt: Gemeinsame Grundlage für Hülle und Volumen eines 3D-Modells (docs/entwurf-3d-und-vektor.md,
// Abschnitt 2): Fläche/Körper ist Abstand < 0, Kontur/Hülle ist |Abstand| < Dicke, der weiche Rand folgt aus dem Abstand. Zusätzlich
// trägt jeder Gitterpunkt die Gruppe des nächsten Dreiecks, damit später verschiedene Flächen verschiedene Generatoren bekommen.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "whitehole/core/result.hpp"
#include "whitehole/geometry/mesh.hpp"

namespace whitehole::geometry {

struct DistanceField {
    int nx{0};
    int ny{0};
    int nz{0};
    Vec3 origin;          // Ecke des Gitters (Mittelpunkt des Punktes 0/0/0 liegt eine halbe Zelle dahinter)
    float voxelSize{0.0F};
    std::vector<float> distance;       // vorzeichenbehaftet: negativ innen; Einheiten wie das Netz
    std::vector<std::uint8_t> group;   // Gruppe des nächsten Dreiecks
    std::vector<std::string> groupNames;
    /// false, wenn das Netz nicht geschlossen ist (ungerade Zahl von Schnitten entlang eines Strahls): "innen" ist dann nur
    /// ungefähr bestimmt, Streifen sind möglich. Der Abstand selbst bleibt richtig.
    bool closed{true};

    [[nodiscard]] std::size_t index(int i, int j, int k) const {
        return (static_cast<std::size_t>(k) * static_cast<std::size_t>(ny) + static_cast<std::size_t>(j)) * static_cast<std::size_t>(nx) +
               static_cast<std::size_t>(i);
    }
    [[nodiscard]] Vec3 center(int i, int j, int k) const {
        return {origin.x + (static_cast<float>(i) + 0.5F) * voxelSize, origin.y + (static_cast<float>(j) + 0.5F) * voxelSize,
                origin.z + (static_cast<float>(k) + 0.5F) * voxelSize};
    }
};

struct BakeOptions {
    int longestSide{64};  // Zahl der Gitterpunkte entlang der längsten Achse des Netzes samt Rand (8 bis 256)
    int padding{2};       // Rand in Zellen um das Netz herum, damit auch außerhalb noch Abstände vorliegen (1 bis 16)
};

[[nodiscard]] Result<DistanceField> bakeDistanceField(const Mesh& mesh, const BakeOptions& options = {});

}  // namespace whitehole::geometry
