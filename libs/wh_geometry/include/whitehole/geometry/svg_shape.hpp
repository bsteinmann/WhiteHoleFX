// svg_shape.hpp: eine einfache SVG-Form als geschlossene Linienzüge und ihr 2D-Distanzfeld.
//
// Warum es diese Datei gibt: Der geplante Node SVG-Form (docs/entwurf-3d-und-vektor.md, Stufe 1) braucht aus einer SVG-Datei nur die
// Umrisse; die Füllung kommt vom Generator. Statt einer Fremdbibliothek liest ein kleiner eigener Leser Pfade und Grundformen ein
// (Qt-frei, vollständig testbar). Nicht unterstützt: Verläufe, Filter, Text, Masken, Beschneidung, Stile (Farben werden ignoriert).
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "whitehole/core/result.hpp"

namespace whitehole::geometry {

struct Point2 {
    float x{0.0F};
    float y{0.0F};
};

/// Ein Linienzug, als geschlossen behandelt (offene Pfade werden zum Füllen gedanklich geschlossen). Gruppe = Index in `groupNames`.
struct Contour {
    std::vector<Point2> points;
    std::uint8_t group{0};
};

struct SvgShape {
    std::vector<Contour> contours;
    /// Ebenen: ID der nächsten umgebenden Gruppe (`<g id=...>`) bzw. des Elements; Eintrag 0 ist die Ebene ohne ID.
    std::vector<std::string> groupNames;
    Point2 boundsMin;
    Point2 boundsMax;
};

/// Liest path, rect, circle, ellipse, polygon, polyline und g (mit transform) aus einem SVG-Text. Kurven werden in Linien zerlegt.
/// Die y-Achse wird umgedreht (SVG: unten, hier: oben).
[[nodiscard]] Result<SvgShape> parseSvg(std::string_view text);

/// Pfaddaten (das Attribut `d`) in Linienzüge; Teil des SVG-Lesers, einzeln testbar. Fehler: unbekannter Befehl, fehlende Zahlen.
[[nodiscard]] Result<std::vector<std::vector<Point2>>> parseSvgPathData(std::string_view d);

/// Strecken (ax, ay, bx, by) aller Umrisse für den Shader: um die Mitte der Form zentriert, die längere Seite hat die
/// Länge 1 (Werte also in -0,5..0,5). Mehr als `maxSegments` Strecken werden ausgedünnt (jeder k-te Punkt bleibt, jeder
/// Umriss behält mindestens drei). Leere Form = leere Liste.
[[nodiscard]] std::vector<std::array<float, 4>> shapeSegments(const SvgShape& shape, std::size_t maxSegments);

struct ShapeField {
    int nx{0};
    int ny{0};
    Point2 origin;
    float cellSize{0.0F};
    std::vector<float> distance;      // negativ innen (gerade-ungerade-Regel, Löcher bleiben Löcher)
    std::vector<std::uint8_t> group;  // Ebene des nächsten Umrisses
    std::vector<std::string> groupNames;
    [[nodiscard]] std::size_t index(int i, int j) const {
        return static_cast<std::size_t>(j) * static_cast<std::size_t>(nx) + static_cast<std::size_t>(i);
    }
};

struct ShapeBakeOptions {
    int longestSide{128};
    int padding{4};
};

[[nodiscard]] Result<ShapeField> bakeShapeField(const SvgShape& shape, const ShapeBakeOptions& options = {});

}  // namespace whitehole::geometry
