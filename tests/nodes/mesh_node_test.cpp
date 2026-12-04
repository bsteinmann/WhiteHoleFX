// mesh_node_test.cpp: der Node Mesh kompiliert: Das Distanzfeld des Modells landet im Datenpuffer (CompiledField::assets,
// Aufbau siehe libs/wh_compiler/src/mesh_bindings.hpp), der Shader bekommt die Startadresse, gleiche Modelle teilen sich einen
// Block, ein neues Modell oder eine neue Auflösung ändern die Struktur, ein neuer Winkel nicht, und Fehler werden gemeldet.
#include <catch2/catch_test_macros.hpp>

#include <bit>
#include <cstdint>
#include <string>

#include "builtin_lab.hpp"

using namespace whitehole;
using whitehole::test::Lab;

namespace {

Result<compiler::CompiledField> compileAt(Lab& lab, NodeId node) {
    return compiler::compileField(lab.graph, lab.snippets, graph::PortRef{node, "out"});
}

// Wert des Distanzfelds an der Zelle, die dem Punkt am nächsten liegt (Modellraum: Mitte 0, längste Seite 1).
float cellValue(const std::vector<std::uint32_t>& a, std::uint32_t base, float x, float y, float z) {
    const int nx = static_cast<int>(a[base]);
    const int ny = static_cast<int>(a[base + 1]);
    const float ox = std::bit_cast<float>(a[base + 4]);
    const float oy = std::bit_cast<float>(a[base + 5]);
    const float oz = std::bit_cast<float>(a[base + 6]);
    const float cell = std::bit_cast<float>(a[base + 7]);
    const int i = static_cast<int>((x - ox) / cell);
    const int j = static_cast<int>((y - oy) / cell);
    const int k = static_cast<int>((z - oz) / cell);
    return std::bit_cast<float>(a[base + 8 + static_cast<std::uint32_t>((k * ny + j) * nx + i)]);
}

}  // namespace

TEST_CASE("Mesh: der eingebaute Würfel liegt als Distanzfeld im Datenpuffer", "[nodes][mesh]") {
    Lab lab;
    const NodeId mesh = lab.add("wh.generator.mesh");
    const auto compiled = compileAt(lab, mesh);
    REQUIRE(compiled.ok());
    const auto& a = compiled.value().assets;
    REQUIRE(a.size() > 8);
    CHECK(a[0] == a[1]);  // Würfel: gleich viele Zellen in alle Richtungen
    CHECK(a[0] == 32);  // Standardauflösung: 32 Zellen über die längste Seite, Rand eingerechnet
    CHECK(a[3] == 8 + a[0] * a[1] * a[2]);  // Gruppenteil hinter den Abständen
    CHECK(cellValue(a, 0, 0.0F, 0.0F, 0.0F) < -0.4F);  // Mitte: halbe Kantenlänge innen
    CHECK(cellValue(a, 0, 0.55F, 0.0F, 0.0F) > 0.0F);   // außen
    const std::string& wgsl = compiled.value().wgsl;
    CHECK(wgsl.find("var<storage, read> wh_assets: array<u32>;") != std::string::npos);
    CHECK(wgsl.find("let base = 0u;") != std::string::npos);
    CHECK(wgsl.find("@mesh") == std::string::npos);
}

TEST_CASE("Mesh: ohne Modell kein Puffer, unlesbares Modell ist ein Fehler", "[nodes][mesh]") {
    Lab lab;
    const NodeId mesh = lab.add("wh.generator.mesh");
    lab.set(mesh, "model", std::string{});
    const auto empty = compileAt(lab, mesh);
    REQUIRE(empty.ok());
    CHECK(empty.value().assets.empty());
    CHECK(empty.value().wgsl.find("let base = 4294967295u;") != std::string::npos);
    lab.set(mesh, "model", std::string{"das ist kein Modell"});
    const auto broken = compileAt(lab, mesh);
    REQUIRE_FALSE(broken.ok());
    CHECK(broken.error().message.find("OBJ") != std::string::npos);
}

TEST_CASE("Mesh: zwei Nodes mit demselben Modell teilen sich einen Block", "[nodes][mesh]") {
    Lab lab;
    const NodeId a = lab.add("wh.generator.mesh");
    const NodeId b = lab.add("wh.generator.mesh");
    lab.set(b, "rotY", 90.0);
    const NodeId add = lab.add("wh.blend.add");
    lab.connect(a, "out", add, "a");
    lab.connect(b, "out", add, "b");
    const auto both = compileAt(lab, add);
    REQUIRE(both.ok());
    const auto single = compileAt(lab, a);
    REQUIRE(single.ok());
    CHECK(both.value().assets.size() == single.value().assets.size());
}

TEST_CASE("Mesh: neues Modell oder neue Auflösung ändern die Struktur, ein Winkel nicht", "[nodes][mesh]") {
    Lab lab;
    const NodeId mesh = lab.add("wh.generator.mesh");
    const auto first = compileAt(lab, mesh);
    REQUIRE(first.ok());
    lab.set(mesh, "rotX", 45.0);
    lab.set(mesh, "mode", std::int64_t{1});
    const auto turned = compileAt(lab, mesh);
    REQUIRE(turned.ok());
    CHECK(turned.value().structureHash == first.value().structureHash);
    lab.set(mesh, "resolution", std::int64_t{16});
    const auto coarse = compileAt(lab, mesh);
    REQUIRE(coarse.ok());
    CHECK(coarse.value().structureHash != first.value().structureHash);
    CHECK(coarse.value().assets[0] == 16);
    // gleiche Struktur im Shadertext, nur andere Daten: trotzdem ein anderer Hash (die Daten gehören zur Struktur)
    lab.set(mesh, "resolution", std::int64_t{32});
    lab.set(mesh, "model", std::string{"v 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 0 1\nf 1 3 2\nf 1 2 4\nf 1 4 3\nf 2 3 4\n"});
    const auto tetra = compileAt(lab, mesh);
    REQUIRE(tetra.ok());
    CHECK(tetra.value().wgsl == first.value().wgsl);
    CHECK(tetra.value().structureHash != first.value().structureHash);
}

TEST_CASE("Mesh: ein Graph ohne Mesh hat einen leeren Datenpuffer", "[nodes][mesh]") {
    Lab lab;
    const NodeId solid = lab.add("wh.generator.solid");
    const auto compiled = compileAt(lab, solid);
    REQUIRE(compiled.ok());
    CHECK(compiled.value().assets.empty());
}
