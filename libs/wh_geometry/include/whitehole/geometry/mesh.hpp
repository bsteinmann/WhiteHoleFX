// mesh.hpp: ein Dreiecksnetz mit benannten Flächengruppen.
//
// Warum es diese Datei gibt: OBJ und STL sollen als Effektquelle dienen (docs/entwurf-3d-und-vektor.md). Beide Formate
// werden in dieses eine, einfache Netz eingelesen, damit alles Weitere (Distanzfeld, später der Node Mesh) nur noch
// diesen Typ kennt. Die Gruppen tragen die Flächen, die der Nutzer später mit eigenen Generatoren belegen will.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "whitehole/core/types.hpp"

namespace whitehole::geometry {

/// Höchstzahl der Gruppen: die Gruppennummer je Dreieck passt in ein Byte (und später in eine 8-Bit-Textur).
inline constexpr std::size_t kMaxMeshGroups = 255;

struct Mesh {
    std::vector<Vec3> vertices;
    std::vector<std::array<std::uint32_t, 3>> triangles;
    /// Gruppennummer je Dreieck (Index in `groupNames`); gleich lang wie `triangles`.
    std::vector<std::uint8_t> triangleGroup;
    /// Namen der Gruppen in der Reihenfolge ihres ersten Auftretens; mindestens ein Eintrag, wenn Dreiecke da sind.
    std::vector<std::string> groupNames;
};

}  // namespace whitehole::geometry
