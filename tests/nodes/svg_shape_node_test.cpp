// svg_shape_node_test.cpp: der Node SVG Shape kompiliert: Die Umrisse stehen als Strecken im Shader (@shape, @shapelen), eine
// neue Datei ändert die Struktur, ein neuer Winkel nicht, ein leerer Parameter zeichnet nichts und eine kaputte Datei wird
// gemeldet, statt den Graphen still schwarz zu lassen.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>

#include "builtin_lab.hpp"

using namespace whitehole;
using whitehole::test::Lab;

namespace {

Result<compiler::CompiledField> compileShape(Lab& lab, NodeId node) {
    return compiler::compileField(lab.graph, lab.snippets, graph::PortRef{node, "out"});
}

}  // namespace

TEST_CASE("SVG Shape: das eingebaute Zahnrad steht als Strecken im Shader", "[nodes][svg]") {
    Lab lab;
    const NodeId shape = lab.add("wh.generator.svgshape");
    const auto compiled = compileShape(lab, shape);
    REQUIRE(compiled.ok());
    const std::string& wgsl = compiled.value().wgsl;
    CHECK(wgsl.find("array<vec4<f32>, ") != std::string::npos);
    CHECK(wgsl.find("@shape") == std::string::npos);  // Platzhalter vollständig ersetzt
}

TEST_CASE("SVG Shape: ein Quadrat ergibt vier Strecken", "[nodes][svg]") {
    Lab lab;
    const NodeId shape = lab.add("wh.generator.svgshape");
    lab.set(shape, "svg", std::string{R"svg(<svg><rect x="0" y="0" width="2" height="2"/></svg>)svg"});
    const auto compiled = compileShape(lab, shape);
    REQUIRE(compiled.ok());
    CHECK(compiled.value().wgsl.find("array<vec4<f32>, 4>(") != std::string::npos);
    CHECK(compiled.value().wgsl.find("i32(4u)") != std::string::npos);
}

TEST_CASE("SVG Shape: leerer Parameter zeichnet nichts, kaputte Datei ist ein Fehler", "[nodes][svg]") {
    Lab lab;
    const NodeId shape = lab.add("wh.generator.svgshape");
    lab.set(shape, "svg", std::string{});
    const auto empty = compileShape(lab, shape);
    REQUIRE(empty.ok());
    CHECK(empty.value().wgsl.find("i32(0u)") != std::string::npos);
    lab.set(shape, "svg", std::string{"<html>kein svg</html>"});
    const auto broken = compileShape(lab, shape);
    REQUIRE_FALSE(broken.ok());
    CHECK(broken.error().message.find("SVG") != std::string::npos);
}

TEST_CASE("SVG Shape: neue Datei ändert die Struktur, neuer Winkel nur den Puffer", "[nodes][svg]") {
    Lab lab;
    const NodeId shape = lab.add("wh.generator.svgshape");
    const auto first = compileShape(lab, shape);
    REQUIRE(first.ok());
    lab.set(shape, "rotation", 45.0);
    lab.set(shape, "mode", std::int64_t{1});
    const auto turned = compileShape(lab, shape);
    REQUIRE(turned.ok());
    CHECK(turned.value().structureHash == first.value().structureHash);
    lab.set(shape, "svg", std::string{R"svg(<svg><circle cx="0" cy="0" r="1"/></svg>)svg"});
    const auto circle = compileShape(lab, shape);
    REQUIRE(circle.ok());
    CHECK(circle.value().structureHash != first.value().structureHash);
}

TEST_CASE("SVG Shape: der Parameter svg wird als Datei geladen", "[nodes][svg]") {
    Lab lab;
    const graph::NodeDescriptor* descriptor = lab.registry->find("wh.generator.svgshape");
    REQUIRE(descriptor != nullptr);
    const graph::ParameterDescriptor* svg = descriptor->findParameter("svg");
    REQUIRE(svg != nullptr);
    CHECK(svg->fileFilter == "SVG (*.svg)");
}
