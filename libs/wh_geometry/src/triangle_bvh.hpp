// triangle_bvh.hpp: Suchbaum über Dreiecken für "nächster Punkt auf dem Netz" (intern).
//
// Warum es diese Datei gibt: Das Distanzfeld fragt für jeden Gitterpunkt nach dem nächsten Dreieck. Ohne Suchbaum wäre das
// Dreiecke mal Gitterpunkte (bei 64^3 Punkten und 10 000 Dreiecken knapp drei Milliarden Prüfungen); mit dem Baum sind es einige
// Dutzend je Punkt.
#pragma once

#include <cstdint>
#include <vector>

#include "whitehole/geometry/mesh.hpp"

namespace whitehole::geometry {

struct ClosestHit {
    float distanceSquared{0.0F};
    std::uint32_t triangle{0};
};

class TriangleBvh {
public:
    explicit TriangleBvh(const Mesh& mesh);

    /// Nächster Punkt des Netzes zu `p` (Abstand zum Quadrat und Dreieck). Das Netz muss mindestens ein Dreieck haben.
    [[nodiscard]] ClosestHit closest(const Vec3& p) const;

private:
    struct Node {
        Vec3 lo;
        Vec3 hi;
        std::uint32_t left{0};   // innerer Knoten: Index des linken Kindes; Blatt: erstes Dreieck (in `order_`)
        std::uint32_t right{0};  // innerer Knoten: Index des rechten Kindes
        std::uint32_t count{0};  // 0 = innerer Knoten, sonst Zahl der Dreiecke im Blatt
    };

    std::uint32_t build(std::uint32_t first, std::uint32_t last);
    void visit(std::uint32_t node, const Vec3& p, ClosestHit& best) const;

    const Mesh& mesh_;
    std::vector<std::uint32_t> order_;  // Dreiecksnummern, nach Blättern sortiert
    std::vector<Node> nodes_;
};

/// Abstand zum Quadrat zwischen `p` und dem nächsten Punkt des Dreiecks (a, b, c).
[[nodiscard]] float pointTriangleDistanceSquared(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c);

}  // namespace whitehole::geometry
