// distance_field.cpp: Umsetzung zu distance_field.hpp.
//
// Warum es diese Datei gibt: siehe Header. Der Betrag des Abstands kommt aus dem Suchbaum (nächster Punkt auf dem Netz). Das
// Vorzeichen kommt aus einer Zeilenabtastung: Jedes Dreieck wird in die y/z-Ebene projiziert; für jede Gitterzeile entlang x ergibt
// das die x-Werte, an denen die Zeile das Netz schneidet. Davor liegt ein Punkt innen, wenn eine ungerade Zahl von Schnitten hinter ihm
// zurückliegt. Das ist schnell (ein Durchgang über die Dreiecke) und braucht keine Nachbarschaftsdaten, setzt aber ein geschlossenes
// Netz voraus; sonst setzt der Bau `closed = false`.
#include "whitehole/geometry/distance_field.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "triangle_bvh.hpp"

namespace whitehole::geometry {

namespace {

/// Schnitte aller Zeilen entlang x; Zeile (j, k) liegt bei Index k * ny + j.
std::vector<std::vector<float>> collectCrossings(const Mesh& mesh, const DistanceField& field) {
    std::vector<std::vector<float>> columns(static_cast<std::size_t>(field.ny) * static_cast<std::size_t>(field.nz));
    // Die Zeilen werden minimal verschoben abgetastet, damit sie keine Kante oder Ecke genau treffen (sonst zählte ein Schnitt
    // doppelt oder gar nicht). Die Verschiebung ist winzig gegen die Zellgröße und für y und z verschieden.
    const double dy = static_cast<double>(field.voxelSize) * 1.37e-3;
    const double dz = static_cast<double>(field.voxelSize) * 2.91e-3;
    for (const auto& tri : mesh.triangles) {
        const Vec3 &a = mesh.vertices[tri[0]], &b = mesh.vertices[tri[1]], &c = mesh.vertices[tri[2]];
        const double area = (static_cast<double>(b.y) - a.y) * (static_cast<double>(c.z) - a.z) -
                            (static_cast<double>(b.z) - a.z) * (static_cast<double>(c.y) - a.y);
        if (std::abs(area) < 1e-18) {
            continue;  // parallel zu x: schneidet keine Zeile
        }
        const double minY = std::min({a.y, b.y, c.y}), maxY = std::max({a.y, b.y, c.y});
        const double minZ = std::min({a.z, b.z, c.z}), maxZ = std::max({a.z, b.z, c.z});
        const int j0 = std::max(0, static_cast<int>(std::floor((minY - field.origin.y - dy) / field.voxelSize - 0.5)));
        const int j1 = std::min(field.ny - 1, static_cast<int>(std::ceil((maxY - field.origin.y - dy) / field.voxelSize - 0.5)));
        const int k0 = std::max(0, static_cast<int>(std::floor((minZ - field.origin.z - dz) / field.voxelSize - 0.5)));
        const int k1 = std::min(field.nz - 1, static_cast<int>(std::ceil((maxZ - field.origin.z - dz) / field.voxelSize - 0.5)));
        for (int k = k0; k <= k1; ++k) {
            const double pz = field.origin.z + (k + 0.5) * field.voxelSize + dz;
            for (int j = j0; j <= j1; ++j) {
                const double py = field.origin.y + (j + 0.5) * field.voxelSize + dy;
                // Schwerpunktkoordinaten des Punktes (py, pz) im projizierten Dreieck
                const double w1 = ((py - a.y) * (static_cast<double>(c.z) - a.z) - (pz - a.z) * (static_cast<double>(c.y) - a.y)) / area;
                const double w2 = ((static_cast<double>(b.y) - a.y) * (pz - a.z) - (static_cast<double>(b.z) - a.z) * (py - a.y)) / area;
                const double w0 = 1.0 - w1 - w2;
                if (w0 < 0.0 || w1 < 0.0 || w2 < 0.0) {
                    continue;
                }
                const double x = w0 * a.x + w1 * b.x + w2 * c.x;
                columns[static_cast<std::size_t>(k) * static_cast<std::size_t>(field.ny) + static_cast<std::size_t>(j)].push_back(
                    static_cast<float>(x));
            }
        }
    }
    return columns;
}

}  // namespace

Result<DistanceField> bakeDistanceField(const Mesh& mesh, const BakeOptions& options) {
    if (mesh.triangles.empty() || mesh.triangleGroup.size() != mesh.triangles.size()) {
        return Error{ErrorCode::InvalidArgument, "Distanzfeld: das Netz hat keine Dreiecke oder keine Gruppen je Dreieck"};
    }
    if (options.longestSide < 8 || options.longestSide > 256 || options.padding < 1 || options.padding > 16 ||
        options.longestSide <= 2 * options.padding + 2) {
        return Error{ErrorCode::InvalidArgument, "Distanzfeld: Auflösung (8 bis 256) oder Rand (1 bis 16) außerhalb des erlaubten Bereichs"};
    }
    constexpr float inf = std::numeric_limits<float>::infinity();
    Vec3 lo{inf, inf, inf};
    Vec3 hi{-inf, -inf, -inf};
    for (const Vec3& v : mesh.vertices) {
        lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
        hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
    }
    const float extent = std::max({hi.x - lo.x, hi.y - lo.y, hi.z - lo.z});
    if (!(extent > 0.0F)) {
        return Error{ErrorCode::InvalidArgument, "Distanzfeld: das Netz hat keine Ausdehnung"};
    }

    DistanceField field;
    field.voxelSize = extent / static_cast<float>(options.longestSide - 2 * options.padding);
    const auto cells = [&](float size) { return static_cast<int>(std::ceil(size / field.voxelSize)) + 2 * options.padding; };
    field.nx = cells(hi.x - lo.x);
    field.ny = cells(hi.y - lo.y);
    field.nz = cells(hi.z - lo.z);
    field.origin = {lo.x - static_cast<float>(options.padding) * field.voxelSize, lo.y - static_cast<float>(options.padding) * field.voxelSize,
                    lo.z - static_cast<float>(options.padding) * field.voxelSize};
    field.groupNames = mesh.groupNames;
    const std::size_t total = static_cast<std::size_t>(field.nx) * static_cast<std::size_t>(field.ny) * static_cast<std::size_t>(field.nz);
    field.distance.resize(total);
    field.group.resize(total);

    std::vector<std::vector<float>> columns = collectCrossings(mesh, field);
    for (auto& column : columns) {
        std::sort(column.begin(), column.end());
        if (column.size() % 2 != 0) {
            field.closed = false;
        }
    }

    const TriangleBvh bvh{mesh};
    for (int k = 0; k < field.nz; ++k) {
        for (int j = 0; j < field.ny; ++j) {
            const std::vector<float>& crossings = columns[static_cast<std::size_t>(k) * static_cast<std::size_t>(field.ny) + static_cast<std::size_t>(j)];
            std::size_t passed = 0;
            for (int i = 0; i < field.nx; ++i) {
                const Vec3 p = field.center(i, j, k);
                while (passed < crossings.size() && crossings[passed] < p.x) {
                    ++passed;
                }
                const ClosestHit hit = bvh.closest(p);
                const float d = std::sqrt(hit.distanceSquared);
                const std::size_t at = field.index(i, j, k);
                field.distance[at] = (passed % 2 == 1) ? -d : d;
                field.group[at] = mesh.triangleGroup[hit.triangle];
            }
        }
    }
    return field;
}

}  // namespace whitehole::geometry
