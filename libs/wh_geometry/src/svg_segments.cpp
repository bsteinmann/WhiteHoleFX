// svg_segments.cpp: die Umrisse einer SVG-Form als normierte Strecken für den Shader.
//
// Warum es diese Datei gibt: Der Node SVG Shape rechnet den Abstand zum Rand im Shader selbst (genau und ohne Textur, bei
// LED-Auflösungen billig). Dafür schreibt der Feldcompiler die Strecken als Konstante in den Shader; damit der nicht
// beliebig groß wird, dünnt diese Funktion zu feine Formen aus.
#include <algorithm>

#include "whitehole/geometry/svg_shape.hpp"

namespace whitehole::geometry {

std::vector<std::array<float, 4>> shapeSegments(const SvgShape& shape, std::size_t maxSegments) {
    std::vector<std::array<float, 4>> out;
    if (shape.contours.empty() || maxSegments < 3) {
        return out;
    }
    const float cx = (shape.boundsMin.x + shape.boundsMax.x) * 0.5F;
    const float cy = (shape.boundsMin.y + shape.boundsMax.y) * 0.5F;
    const float longest = std::max(shape.boundsMax.x - shape.boundsMin.x, shape.boundsMax.y - shape.boundsMin.y);
    const float scale = longest > 0.0F ? 1.0F / longest : 1.0F;
    for (std::size_t step = 1;; ++step) {
        out.clear();
        for (const Contour& c : shape.contours) {
            std::vector<Point2> kept;
            const std::size_t n = c.points.size();
            const std::size_t k = std::min(step, std::max<std::size_t>(n / 3, 1));  // mindestens drei Punkte je Umriss
            for (std::size_t i = 0; i < n; i += k) {
                kept.push_back({(c.points[i].x - cx) * scale, (c.points[i].y - cy) * scale});
            }
            for (std::size_t i = 0; i < kept.size(); ++i) {
                const Point2 a = kept[i];
                const Point2 b = kept[(i + 1) % kept.size()];
                out.push_back({a.x, a.y, b.x, b.y});
            }
        }
        if (out.size() <= maxSegments || step > 4096) {
            break;
        }
    }
    if (out.size() > maxSegments) {
        out.resize(maxSegments);  // nur bei sehr vielen winzigen Umrissen: lieber abschneiden als den Shader sprengen
    }
    return out;
}

}  // namespace whitehole::geometry
