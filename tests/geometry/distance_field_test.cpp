// distance_field_test.cpp: Tests für das Distanzfeld (libs/wh_geometry).
//
// Warum es diese Datei gibt: Vorzeichen (innen/außen), Betrag des Abstands, die Gruppe des nächsten Dreiecks und der Umgang mit
// offenen Netzen müssen stimmen, bevor ein Node darauf aufbaut.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>

#include "whitehole/geometry/distance_field.hpp"
#include "whitehole/geometry/mesh_io.hpp"

using namespace whitehole;
using Catch::Approx;

namespace {

// Würfel von -1 bis 1 (Kantenlänge 2) aus zwölf Dreiecken; die Fläche z = +1 ist Gruppe "top", der Rest "body".
geometry::Mesh cube(bool withTop = true, bool withSideX = true) {
    const std::string obj = std::string{R"(v -1 -1 -1
v 1 -1 -1
v 1 1 -1
v -1 1 -1
v -1 -1 1
v 1 -1 1
v 1 1 1
v -1 1 1
g body
f 1 4 3 2
f 1 2 6 5
)"} + (withSideX ? "f 2 3 7 6\n" : "") + std::string{R"(f 3 4 8 7
f 4 1 5 8
)"} + (withTop ? "g top\nf 5 6 7 8\n" : "");
    return geometry::parseObj(obj).value();
}

// Gitterzelle zu einem Punkt; bricht den Test ab, statt außerhalb des Gitters zu lesen.
std::size_t cellAt(const geometry::DistanceField& f, float x, float y, float z) {
    const int i = static_cast<int>(std::floor((x - f.origin.x) / f.voxelSize));
    const int j = static_cast<int>(std::floor((y - f.origin.y) / f.voxelSize));
    const int k = static_cast<int>(std::floor((z - f.origin.z) / f.voxelSize));
    REQUIRE((i >= 0 && i < f.nx && j >= 0 && j < f.ny && k >= 0 && k < f.nz));
    return f.index(i, j, k);
}

float at(const geometry::DistanceField& f, float x, float y, float z) { return f.distance[cellAt(f, x, y, z)]; }

// Der Würfel (Kantenlänge 2) mit genug Rand, dass auch Punkte bis 1,9 Einheiten neben der Mitte im Gitter liegen.
constexpr geometry::BakeOptions kBake{.longestSide = 64, .padding = 16};

}  // namespace

TEST_CASE("Distanzfeld: Würfel hat innen negative und außen positive Abstände", "[geometry][sdf]") {
    const auto baked = geometry::bakeDistanceField(cube(), kBake);
    REQUIRE(baked.ok());
    const geometry::DistanceField& f = baked.value();
    CHECK(f.closed);
    const float cell = f.voxelSize;
    // Mitte: Abstand zur nächsten Fläche ist 1 (halbe Kantenlänge), negativ
    CHECK(at(f, 0.0F, 0.0F, 0.0F) == Approx(-1.0F).margin(cell));
    // Außen, 0,5 neben der Fläche x = 1
    CHECK(at(f, 1.5F, 0.0F, 0.0F) == Approx(0.5F).margin(cell));
    // Außen an der Ecke: Abstand zur Würfelecke (1,1,1) von (1,5; 1,5; 1,5) ist sqrt(3) * 0,5
    CHECK(at(f, 1.5F, 1.5F, 1.5F) == Approx(std::sqrt(3.0F) * 0.5F).margin(cell));
    // Knapp innen
    CHECK(at(f, 0.9F, 0.0F, 0.0F) < 0.0F);
    CHECK(at(f, 1.1F, 0.0F, 0.0F) > 0.0F);
    // Das Gitter ist größer als das Netz (Rand)
    CHECK(f.origin.x < -1.0F);
}

TEST_CASE("Distanzfeld: Gruppe des nächsten Dreiecks", "[geometry][sdf]") {
    const auto baked = geometry::bakeDistanceField(cube(), kBake);
    REQUIRE(baked.ok());
    const geometry::DistanceField& f = baked.value();
    REQUIRE(f.groupNames.size() == 2);
    const auto groupAt = [&](float x, float y, float z) { return f.groupNames[f.group[cellAt(f, x, y, z)]]; };
    CHECK(groupAt(0.0F, 0.0F, 0.8F) == "top");    // knapp unter der oberen Fläche
    CHECK(groupAt(0.0F, 0.0F, 1.4F) == "top");    // knapp darüber
    CHECK(groupAt(0.0F, 0.0F, -0.8F) == "body");  // unten
    CHECK(groupAt(1.4F, 0.0F, 0.0F) == "body");   // seitlich
}

TEST_CASE("Distanzfeld: offenes Netz wird gemeldet, der Abstand bleibt richtig", "[geometry][sdf]") {
    const auto baked = geometry::bakeDistanceField(cube(false), kBake);
    REQUIRE(baked.ok());
    // Der Abstand bleibt auch ohne Deckel richtig (ob die Lücke erkannt wird, prüft der nächste Test).
    CHECK(std::abs(at(baked.value(), 1.8F, 0.0F, 0.0F)) == Approx(0.8F).margin(baked.value().voxelSize));
}

TEST_CASE("Distanzfeld: fehlende Seitenfläche in x-Richtung wird als offen gemeldet", "[geometry][sdf]") {
    const auto baked = geometry::bakeDistanceField(cube(true, false), kBake);
    REQUIRE(baked.ok());
    CHECK_FALSE(baked.value().closed);
}

TEST_CASE("Distanzfeld: ungültige Eingaben", "[geometry][sdf]") {
    geometry::Mesh empty;
    CHECK_FALSE(geometry::bakeDistanceField(empty).ok());
    CHECK_FALSE(geometry::bakeDistanceField(cube(), {.longestSide = 4, .padding = 2}).ok());
    CHECK_FALSE(geometry::bakeDistanceField(cube(), {.longestSide = 300, .padding = 2}).ok());
    CHECK_FALSE(geometry::bakeDistanceField(cube(), {.longestSide = 64, .padding = 0}).ok());
    CHECK_FALSE(geometry::bakeDistanceField(cube(), {.longestSide = 10, .padding = 6}).ok());  // Rand frisst die Auflösung

    geometry::Mesh point;  // ein entartetes Dreieck: keine Ausdehnung
    point.vertices = {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}};
    point.triangles = {{0, 1, 2}};
    point.triangleGroup = {0};
    point.groupNames = {"default"};
    CHECK_FALSE(geometry::bakeDistanceField(point).ok());
}
