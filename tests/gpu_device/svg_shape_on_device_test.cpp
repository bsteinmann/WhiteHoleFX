// Der Node SVG Shape auf einem echten Gerät: Fläche, Loch (gerade-ungerade-Regel), Kontur, Drehung und der Eingang "Fill".
// Leinwand 16 x 16, quadratisch (aspect automatisch 1), Pixelmitten bei (i + 0,5) / 16. Ein Rechteck wird auf die Kantenlänge
// 1 normiert, `size` 0,5 legt es also auf 0,25..0,75. softness 0 gibt harte Kanten. Ohne Adapter übersprungen; lokal nicht
// lauffähig (nur in der CI).
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>

#include "node_render_support.hpp"

using namespace whitehole;
using namespace whitehole::gputest::nodes;

namespace {

constexpr const char* kSquare = R"svg(<svg><rect x="0" y="0" width="4" height="4"/></svg>)svg";
constexpr const char* kFrame =
    R"svg(<svg><path d="M0 0 H4 V4 H0 Z M1 1 H3 V3 H1 Z"/></svg>)svg";

NodeId shapeNode(Lab& lab, const char* svg, double size) {
    const NodeId node = lab.add("wh.generator.svgshape");
    lab.set(node, "svg", std::string{svg});
    lab.set(node, "size", size);
    lab.set(node, "softness", 0.0);
    return node;
}

float alpha(const Pixels& image, std::uint32_t x, std::uint32_t y) { return image.at(x, y)[3]; }

}  // namespace

TEST_CASE("SVG Shape: Quadrat als Fläche, gedreht und als Kontur", "[gpu_device][nodes][svg]") {
    REQUIRE_DEVICE();
    Lab lab;
    const NodeId node = shapeNode(lab, kSquare, 0.5);
    const Pixels filled = render(*device, lab, node, 16, 16);
    CHECK(alpha(filled, 8, 8) > 0.99F);  // Mitte
    CHECK(alpha(filled, 4, 4) > 0.99F);  // nahe der Ecke, noch innen (Mitte 0,28)
    CHECK(alpha(filled, 1, 1) < 0.01F);  // außen
    CHECK(alpha(filled, 14, 8) < 0.01F);
    CHECK(closeTo(filled.at(8, 8)[0], 1.0F, 1e-3F));  // Standardfarbe weiß

    lab.set(node, "rotation", 45.0);  // auf der Spitze: die Ecke des Bildes ist jetzt außen
    const Pixels turned = render(*device, lab, node, 16, 16);
    CHECK(alpha(turned, 4, 4) < 0.01F);
    CHECK(alpha(turned, 8, 8) > 0.99F);

    lab.set(node, "rotation", 0.0);
    lab.set(node, "mode", std::int64_t{1});  // Kontur, Breite 0,1 um den Rand bei 0,25
    lab.set(node, "width", 0.1);
    const Pixels outline = render(*device, lab, node, 16, 16);
    CHECK(alpha(outline, 4, 8) > 0.99F);  // Mitte 0,28: 0,03 vom Rand
    CHECK(alpha(outline, 8, 8) < 0.01F);  // innen frei
    CHECK(alpha(outline, 0, 8) < 0.01F);  // außen frei
}

TEST_CASE("SVG Shape: ein innerer Umriss ist ein Loch", "[gpu_device][nodes][svg]") {
    REQUIRE_DEVICE();
    Lab lab;
    const NodeId node = shapeNode(lab, kFrame, 1.0);  // Rahmen über die ganze Leinwand, Loch 0,25..0,75
    const Pixels image = render(*device, lab, node, 16, 16);
    CHECK(alpha(image, 2, 2) > 0.99F);
    CHECK(alpha(image, 8, 8) < 0.01F);
}

TEST_CASE("SVG Shape: Füllung vom Eingang Fill", "[gpu_device][nodes][svg]") {
    REQUIRE_DEVICE();
    Lab lab;
    const NodeId node = shapeNode(lab, kSquare, 0.5);
    lab.set(node, "source", std::int64_t{1});
    const Pixels unconnected = render(*device, lab, node, 16, 16);
    CHECK(alpha(unconnected, 8, 8) < 0.01F);  // Eingang leer: durchsichtig
    const NodeId ramp = rampX(lab);
    lab.connect(ramp, "out", node, "fill");
    const Pixels ramped = render(*device, lab, node, 16, 16);
    CHECK(alpha(ramped, 8, 8) > 0.99F);
    CHECK(ramped.at(5, 8)[0] < ramped.at(10, 8)[0]);  // der Verlauf scheint durch
    CHECK(alpha(ramped, 1, 8) < 0.01F);
}
