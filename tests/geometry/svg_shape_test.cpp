// svg_shape_test.cpp: Tests für SVG-Leser und 2D-Distanzfeld (libs/wh_geometry).
//
// Warum es diese Datei gibt: Innen/außen, Löcher, Transformationen, Ebenen und kaputte Dateien müssen stimmen, bevor der Node
// SVG-Form darauf aufbaut. Das Zahnrad-Beispiel ist ein Quadrat mit rundem Loch (gerade-ungerade-Regel) plus benannter Ebene.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cmath>

#include "whitehole/geometry/svg_shape.hpp"

using namespace whitehole;
using Catch::Approx;

namespace {
constexpr const char* kPlate = R"(<?xml version="1.0"?>
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 20 20">
  <!-- Platte mit Loch -->
  <g id="plate"><path d="M0 0 H20 V20 H0 Z M10 6 a4 4 0 1 0 0.001 0 Z"/></g>
  <circle id="dot" cx="3" cy="3" r="1"/>
</svg>)";

float distAt(const geometry::ShapeField& f, float x, float yUp) {
    const int i = static_cast<int>(std::floor((x - f.origin.x) / f.cellSize));
    const int j = static_cast<int>(std::floor((yUp - f.origin.y) / f.cellSize));
    REQUIRE((i >= 0 && i < f.nx && j >= 0 && j < f.ny));
    return f.distance[f.index(i, j)];
}
}  // namespace

TEST_CASE("SVG: Pfaddaten mit relativen Befehlen, Kurven und Bögen", "[geometry][svg]") {
    const auto r = geometry::parseSvgPathData("m0 0 l4 0 q2 2 0 4 c0 1 -2 1 -4 0 z");
    REQUIRE(r.ok());
    REQUIRE(r.value().size() == 1);
    CHECK(r.value()[0].size() > 20);
    CHECK_FALSE(geometry::parseSvgPathData("M0 0 X5").ok());
    CHECK_FALSE(geometry::parseSvgPathData("M0 0 L5").ok());
    CHECK_FALSE(geometry::parseSvgPathData("5 5").ok());
}

TEST_CASE("SVG: Platte mit Loch und Ebenen", "[geometry][svg]") {
    const auto shape = geometry::parseSvg(kPlate);
    REQUIRE(shape.ok());
    CHECK(shape.value().contours.size() == 3);
    REQUIRE(shape.value().groupNames.size() == 3);
    CHECK(shape.value().groupNames[1] == "plate");
    CHECK(shape.value().groupNames[2] == "dot");
    CHECK(shape.value().boundsMax.x == Approx(20.0F));
    CHECK(shape.value().boundsMin.y == Approx(-20.0F));  // y wird gespiegelt
}

TEST_CASE("SVG: Distanzfeld innen, im Loch und außen", "[geometry][svg]") {
    const auto shape = geometry::parseSvg(kPlate);
    REQUIRE(shape.ok());
    const auto f = geometry::bakeShapeField(shape.value(), {.longestSide = 128, .padding = 8});
    REQUIRE(f.ok());
    const float cell = f.value().cellSize;
    CHECK(distAt(f.value(), 16.0F, -16.0F) < 0.0F);                       // Platte
    CHECK(distAt(f.value(), 10.0F, -10.0F) > 0.0F);                       // im Loch (Mitte des Kreises bei y = 10)
    CHECK(distAt(f.value(), 10.0F, -10.0F) == Approx(4.0F).margin(0.5F)); // Abstand zum Lochrand
    CHECK(distAt(f.value(), 21.0F, -10.0F) == Approx(1.0F).margin(cell * 2));
}

TEST_CASE("SVG: Transformation und Grundformen", "[geometry][svg]") {
    const auto shape = geometry::parseSvg(R"svg(<svg><g transform="translate(10 0) scale(2)"><rect x="0" y="0" width="3" height="1"/></g></svg>)svg");
    REQUIRE(shape.ok());
    CHECK(shape.value().boundsMin.x == Approx(10.0F));
    CHECK(shape.value().boundsMax.x == Approx(16.0F));
    CHECK(shape.value().boundsMin.y == Approx(-2.0F));
}

TEST_CASE("SVG: kaputte Dateien melden Fehler statt abzustürzen", "[geometry][svg]") {
    CHECK_FALSE(geometry::parseSvg("").ok());
    CHECK_FALSE(geometry::parseSvg("<svg><path d=\"M0 0 L1").ok());
    CHECK_FALSE(geometry::parseSvg("<svg></svg>").ok());
    CHECK_FALSE(geometry::parseSvg("<html></html>").ok());
    CHECK_FALSE(geometry::bakeShapeField({}).ok());
}

TEST_CASE("SVG: Strecken für den Shader sind normiert und ausgedünnt", "[geometry][svg]") {
    const auto shape = geometry::parseSvg(kPlate);
    REQUIRE(shape.ok());
    const auto all = geometry::shapeSegments(shape.value(), 10000);
    std::size_t points = 0;
    for (const auto& c : shape.value().contours) {
        points += c.points.size();
    }
    CHECK(all.size() == points);  // geschlossene Umrisse: so viele Strecken wie Punkte
    float lo = 1.0F;
    float hi = -1.0F;
    for (const auto& s : all) {
        lo = std::min({lo, s[0], s[1]});
        hi = std::max({hi, s[0], s[1]});
    }
    CHECK(lo == Approx(-0.5F));
    CHECK(hi == Approx(0.5F));
    const auto few = geometry::shapeSegments(shape.value(), 40);
    CHECK(few.size() <= 40);
    CHECK(few.size() >= 9);  // jeder der drei Umrisse behält mindestens drei Strecken
    CHECK(geometry::shapeSegments({}, 100).empty());
}
