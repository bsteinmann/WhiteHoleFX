// mesh_io_test.cpp: Tests für das Einlesen von OBJ und STL (libs/wh_geometry).
//
// Warum es diese Datei gibt: Die Dateien kommen von außen und dürfen das Programm nie zum Absturz bringen; diese Tests prüfen die
// gültigen Fälle (Vierecke, negative Indizes, Gruppen, Binär und Text) und die Fehlerfälle.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <string>

#include "whitehole/geometry/mesh_io.hpp"

using namespace whitehole;

namespace {

// Würfel von 0 bis 1 aus sechs Vierecken; die obere Fläche (z = 1) in eigener Gruppe.
const char* kCubeObj = R"(# Würfel
v 0 0 0
v 1 0 0
v 1 1 0
v 0 1 0
v 0 0 1
v 1 0 1
v 1 1 1
v 0 1 1
g body
f 1 4 3 2
f 1 2 6 5
f 2 3 7 6
f 3 4 8 7
f 4 1 5 8
g top
f 5 6 7 8
)";

std::string binaryStl(std::uint32_t declared, std::size_t triangles) {
    std::string out(80, ' ');
    out.append(reinterpret_cast<const char*>(&declared), 4);
    for (std::size_t t = 0; t < triangles; ++t) {
        const float data[12] = {0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0};  // Normale, drei Ecken
        out.append(reinterpret_cast<const char*>(data), sizeof data);
        out.append(2, '\0');
    }
    return out;
}

}  // namespace

TEST_CASE("OBJ: Würfel aus Vierecken mit zwei Gruppen", "[geometry][obj]") {
    const auto mesh = geometry::parseObj(kCubeObj);
    REQUIRE(mesh.ok());
    CHECK(mesh.value().vertices.size() == 8);
    CHECK(mesh.value().triangles.size() == 12);  // sechs Vierecke, je zwei Dreiecke
    REQUIRE(mesh.value().groupNames.size() == 2);
    CHECK(mesh.value().groupNames[0] == "body");
    CHECK(mesh.value().groupNames[1] == "top");
    CHECK(mesh.value().triangleGroup.front() == 0);
    CHECK(mesh.value().triangleGroup.back() == 1);
}

TEST_CASE("OBJ: negative Indizes, Texturkoordinaten und Normalen, Fläche ohne Gruppe", "[geometry][obj]") {
    const auto mesh = geometry::parseObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvn 0 0 1\nf -3/1/1 -2/1/1 -1/1/1\n");
    REQUIRE(mesh.ok());
    REQUIRE(mesh.value().triangles.size() == 1);
    CHECK(mesh.value().triangles[0] == std::array<std::uint32_t, 3>{0, 1, 2});
    REQUIRE(mesh.value().groupNames.size() == 1);
    CHECK(mesh.value().groupNames[0] == "default");
}

TEST_CASE("OBJ: Fehlerfälle liefern einen Fehler statt abzustürzen", "[geometry][obj]") {
    CHECK_FALSE(geometry::parseObj("").ok());
    CHECK_FALSE(geometry::parseObj("v 0 0 0\nv 1 0 0\nf 1 2\n").ok());                  // nur zwei Ecken
    CHECK_FALSE(geometry::parseObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 9\n").ok());       // Verweis ins Leere
    CHECK_FALSE(geometry::parseObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 0\n").ok());       // Index 0 gibt es nicht
    CHECK_FALSE(geometry::parseObj("v 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n").ok());         // Eckpunkt mit zwei Zahlen
    CHECK_FALSE(geometry::parseObj("v 0 0 nan\nv 1 0 0\nv 0 1 0\nf 1 2 3\n").ok());     // keine endliche Zahl
    CHECK_FALSE(geometry::parseObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf a b c\n").ok());       // keine Zahlen
}

TEST_CASE("OBJ: mehr als 255 Gruppen werden abgelehnt", "[geometry][obj]") {
    std::string text = "v 0 0 0\nv 1 0 0\nv 0 1 0\n";
    for (int i = 0; i < 256; ++i) {
        text += "g gruppe" + std::to_string(i) + "\nf 1 2 3\n";
    }
    CHECK_FALSE(geometry::parseObj(text).ok());
    text.resize(text.rfind("g gruppe255"));  // nur 255 Gruppen
    CHECK(geometry::parseObj(text).ok());
}

TEST_CASE("STL: Binärformat", "[geometry][stl]") {
    const auto mesh = geometry::parseStl(binaryStl(2, 2));
    REQUIRE(mesh.ok());
    CHECK(mesh.value().triangles.size() == 2);
    CHECK(mesh.value().vertices.size() == 6);
    CHECK(mesh.value().groupNames.size() == 1);
}

TEST_CASE("STL: Textformat", "[geometry][stl]") {
    const auto mesh = geometry::parseStl(
        "solid test\n facet normal 0 0 1\n  outer loop\n   vertex 0 0 0\n   vertex 1 0 0\n   vertex 0 1 0\n  endloop\n endfacet\nendsolid test\n");
    REQUIRE(mesh.ok());
    CHECK(mesh.value().triangles.size() == 1);
    CHECK(mesh.value().vertices[1] == Vec3{1.0F, 0.0F, 0.0F});
}

TEST_CASE("STL: Binärdatei, die mit solid beginnt, wird trotzdem als Binär erkannt", "[geometry][stl]") {
    std::string data = binaryStl(1, 1);
    data.replace(0, 5, "solid");
    CHECK(geometry::parseStl(data).ok());
}

TEST_CASE("STL: Fehlerfälle", "[geometry][stl]") {
    CHECK_FALSE(geometry::parseStl("").ok());
    CHECK_FALSE(geometry::parseStl("irgendein Text").ok());
    CHECK_FALSE(geometry::parseStl(binaryStl(3, 2)).ok());  // angekündigt 3, vorhanden 2: abgeschnitten
    CHECK_FALSE(geometry::parseStl(binaryStl(0, 0)).ok());  // keine Dreiecke
    CHECK_FALSE(geometry::parseStl("solid x\nfacet normal 0 0 1\nvertex 0 0 0\nvertex 1 0 0\nendfacet\n").ok());  // nur zwei Ecken
}

TEST_CASE("OBJ: schreiben und wieder lesen behält Dreiecke und Gruppen, Normieren bringt die Hülle auf 1", "[geometry][obj]") {
    const auto read = geometry::parseObj("v 0 0 0\nv 4 0 0\nv 0 2 0\nv 0 0 1\ng a\nf 1 2 3\ng b\nf 1 2 4\nf 1 3 4\n");
    REQUIRE(read.ok());
    geometry::Mesh mesh = read.value();
    geometry::normalizeMesh(mesh);
    CHECK(mesh.vertices[1].x == Catch::Approx(0.5F));   // x: 0..4 -> -0,5..0,5
    CHECK(mesh.vertices[2].y == Catch::Approx(0.25F));  // y: 0..2 -> -0,25..0,25
    const auto again = geometry::parseObj(geometry::writeObj(mesh));
    REQUIRE(again.ok());
    CHECK(again.value().triangles == mesh.triangles);
    CHECK(again.value().triangleGroup == mesh.triangleGroup);
    CHECK(again.value().groupNames == mesh.groupNames);
    CHECK(again.value().vertices[1].x == Catch::Approx(0.5F));
}
