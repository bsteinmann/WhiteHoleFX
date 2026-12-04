// shape_field.cpp: 2D-Distanzfeld einer SVG-Form (Abstand zum Rand, negativ innen, Ebene des nächsten Umrisses).
//
// Warum es diese Datei gibt: Der Node SVG-Form liest später nur diese Textur: Fläche = Abstand < 0, Kontur = |Abstand| < Dicke, weicher
// Rand aus dem Abstand. Die Rechnung ist absichtlich einfach (Abstand zu jeder Strecke); für Formen mit einigen hundert Strecken
// und 128x128 Zellen sind das Millisekunden beim Laden.
#include <algorithm>
#include <cmath>
#include <limits>

#include "whitehole/geometry/svg_shape.hpp"

namespace whitehole::geometry {

Result<ShapeField> bakeShapeField(const SvgShape& shape, const ShapeBakeOptions& options) {
    if (shape.contours.empty()) { return Error{ErrorCode::InvalidArgument, "Distanzfeld: leere Form"}; }
    if (options.longestSide < 2 || options.longestSide > 1024 || options.padding < 0 || options.padding > 64) {
        return Error{ErrorCode::InvalidArgument, "Distanzfeld: ungültige Auflösung"};
    }
    const float w = shape.boundsMax.x - shape.boundsMin.x;
    const float h = shape.boundsMax.y - shape.boundsMin.y;
    const float longest = std::max(w, h);
    if (!(longest > 0.0F)) { return Error{ErrorCode::InvalidArgument, "Distanzfeld: die Form hat keine Ausdehnung"}; }
    ShapeField f;
    f.cellSize = longest / static_cast<float>(options.longestSide);
    f.nx = static_cast<int>(std::ceil(w / f.cellSize)) + 2 * options.padding;
    f.ny = static_cast<int>(std::ceil(h / f.cellSize)) + 2 * options.padding;
    f.origin = {shape.boundsMin.x - static_cast<float>(options.padding) * f.cellSize,
                shape.boundsMin.y - static_cast<float>(options.padding) * f.cellSize};
    f.groupNames = shape.groupNames;
    f.distance.assign(static_cast<std::size_t>(f.nx) * static_cast<std::size_t>(f.ny), 0.0F);
    f.group.assign(f.distance.size(), 0);
    for (int j = 0; j < f.ny; ++j) {
        for (int i = 0; i < f.nx; ++i) {
            const float px = f.origin.x + (static_cast<float>(i) + 0.5F) * f.cellSize;
            const float py = f.origin.y + (static_cast<float>(j) + 0.5F) * f.cellSize;
            float best = std::numeric_limits<float>::max();
            std::uint8_t bestGroup = 0;
            int crossings = 0;
            for (const Contour& c : shape.contours) {
                const std::size_t n = c.points.size();
                for (std::size_t k = 0; k < n; ++k) {
                    const Point2 a = c.points[k];
                    const Point2 b = c.points[(k + 1) % n];
                    const float ex = b.x - a.x;
                    const float ey = b.y - a.y;
                    const float len2 = ex * ex + ey * ey;
                    const float t = len2 > 0.0F ? std::clamp(((px - a.x) * ex + (py - a.y) * ey) / len2, 0.0F, 1.0F) : 0.0F;
                    const float dx = px - (a.x + ex * t);
                    const float dy = py - (a.y + ey * t);
                    const float d2 = dx * dx + dy * dy;
                    if (d2 < best) { best = d2; bestGroup = c.group; }
                    if ((a.y > py) != (b.y > py) && px < a.x + (py - a.y) / (b.y - a.y) * ex) { ++crossings; }
                }
            }
            const std::size_t idx = f.index(i, j);
            f.distance[idx] = (crossings % 2 != 0 ? -1.0F : 1.0F) * std::sqrt(best);
            f.group[idx] = bestGroup;
        }
    }
    return f;
}

}  // namespace whitehole::geometry
