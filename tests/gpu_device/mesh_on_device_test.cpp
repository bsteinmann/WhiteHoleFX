// mesh_on_device_test.cpp: der Node Mesh auf einem echten Gerät, flach (Ansicht von vorn) und an einem LED-Würfel.
//
// Warum eine eigene Datei: Der Node liest sein Distanzfeld aus dem Speicherpuffer wh_assets; ob Puffer, Bindung und Lesen auf der
// GPU stimmen, zeigt nur ein echtes Gerät. Flach: Leinwand 16 x 16 mit dem eingebauten Würfel (Größe 0,7, ohne Drehung liegt er
// auf 0,15..0,85, die Vorderseite zeigt zum Betrachter). Raum: ein Gitter 5 x 5 x 5. Ohne Adapter übersprungen; nur in der CI.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

#include "builtin_lab.hpp"
#include "node_render_support.hpp"
#include "whitehole/executor/sampling_render_stage.hpp"
#include "whitehole/gpu_webgpu/webgpu_device.hpp"
#include "whitehole/mapping/layout.hpp"

using namespace whitehole;
using namespace whitehole::gpu;
using namespace whitehole::gputest;
using namespace whitehole::gputest::nodes;

namespace {

NodeId frontCube(test::Lab& lab) {
    const NodeId node = lab.add("wh.generator.mesh");
    lab.set(node, "rotX", 0.0);
    lab.set(node, "rotY", 0.0);
    lab.set(node, "softness", 0.0);
    return node;
}

struct CubeRig {
    test::Lab lab;
    mapping::LedMap map;
    std::unique_ptr<executor::SamplingRenderStage> stage;
};

std::unique_ptr<CubeRig> cubeRig() {
    auto rig = std::make_unique<CubeRig>();
    mapping::GridShape grid;
    grid.nx = 5;
    grid.ny = 5;
    grid.nz = 5;
    mapping::Layout layout;
    REQUIRE(layout.add("Cube", Vec3{}, grid).ok());
    rig->map = layout.bake().value();
    return rig;
}

std::vector<ColorRgba> sample(WebGpuDevice& device, CubeRig& rig, NodeId target) {
    executor::SamplingStageConfig config;
    config.target = graph::PortRef{target, "out"};
    config.ledCapacity = 256;
    auto created = executor::SamplingRenderStage::create(device, rig.lab.snippets, rig.lab.kernels, config);
    REQUIRE(created.ok());
    rig.stage = std::move(created.value());
    REQUIRE(rig.stage->setMap(rig.map).ok());
    REQUIRE(rig.stage->setGraph(rig.lab.graph).ok());
    const BufferHandle readback = readbackBuffer(device, rig.stage->outputSizeBytes());
    REQUIRE(device.submit([&](ICommandRecorder& r) {
                      rig.stage->record(frameAt(0, 0.0), r);
                      r.copyBufferToBuffer(rig.stage->output(), readback, rig.stage->outputSizeBytes());
                  }).ok());
    const std::vector<std::byte> bytes = readBack(device, readback);
    device.destroy(readback);
    std::vector<ColorRgba> colors(rig.map.size());
    REQUIRE(bytes.size() >= colors.size() * sizeof(ColorRgba));
    std::memcpy(colors.data(), bytes.data(), colors.size() * sizeof(ColorRgba));
    CHECK(device.takeErrors().empty());
    return colors;
}

/// Die LED, die dem Punkt (Einheitskoordinaten) am nächsten liegt.
std::size_t nearestLed(const mapping::LedMap& map, Vec3 p) {
    std::size_t best = 0;
    float bestD = 1e9F;
    for (std::size_t i = 0; i < map.size(); ++i) {
        const Vec3 u = map.unit[i];
        const float d = std::hypot(u.x - p.x, u.y - p.y, u.z - p.z);
        if (d < bestD) {
            bestD = d;
            best = i;
        }
    }
    return best;
}

}  // namespace

TEST_CASE("Mesh flach: der Würfel von vorn, schattiert und mit weichem Rand", "[gpu_device][nodes][mesh]") {
    REQUIRE_DEVICE();
    test::Lab lab;
    const NodeId node = frontCube(lab);
    lab.set(node, "shading", 0.0);
    const Pixels plain = render(*device, lab, node, 16, 16);
    CHECK(plain.at(8, 8)[3] > 0.99F);
    CHECK(plain.at(4, 8)[3] > 0.99F);   // Mitte 0,28: noch auf dem Würfel
    CHECK(plain.at(0, 8)[3] < 0.01F);   // außen
    CHECK(plain.at(0, 0)[3] < 0.01F);
    CHECK(closeTo(plain.at(8, 8)[0], 1.0F, 0.02F));  // ohne Schattierung die volle Farbe

    lab.set(node, "shading", 1.0);  // Vorderseite: Licht trifft schräg, also dunkler, aber nicht schwarz
    const Pixels shaded = render(*device, lab, node, 16, 16);
    CHECK(shaded.at(8, 8)[0] < 0.9F);
    CHECK(shaded.at(8, 8)[0] > 0.4F);
}

TEST_CASE("Mesh flach: ohne Modell durchsichtig, Füllung vom Eingang", "[gpu_device][nodes][mesh]") {
    REQUIRE_DEVICE();
    test::Lab lab;
    const NodeId node = frontCube(lab);
    lab.set(node, "shading", 0.0);
    lab.set(node, "source", std::int64_t{1});
    const NodeId ramp = rampX(lab);
    lab.connect(ramp, "out", node, "fill");
    const Pixels ramped = render(*device, lab, node, 16, 16);
    CHECK(ramped.at(8, 8)[3] > 0.99F);
    CHECK(ramped.at(4, 8)[0] < ramped.at(11, 8)[0]);  // der Verlauf scheint durch

    lab.set(node, "model", std::string{});
    const Pixels empty = render(*device, lab, node, 16, 16);
    CHECK(empty.at(8, 8)[3] < 0.01F);
}

TEST_CASE("Mesh im Raum: Volumen füllt die Mitte, die Hülle lässt sie frei", "[gpu_device][nodes][mesh]") {
    REQUIRE_DEVICE();
    auto rig = cubeRig();
    const NodeId node = frontCube(rig->lab);
    rig->lab.set(node, "size", 0.6);
    rig->lab.set(node, "mode", std::int64_t{1});  // Volume
    const std::size_t center = nearestLed(rig->map, Vec3{0.5F, 0.5F, 0.5F});
    const std::size_t corner = nearestLed(rig->map, Vec3{0.0F, 0.0F, 0.0F});
    const std::vector<ColorRgba> volume = sample(*device, *rig, node);
    CHECK(volume[center].a > 0.99F);
    CHECK(volume[corner].a < 0.01F);

    rig->lab.set(node, "mode", std::int64_t{0});  // Surface, Hülle 0,05 dick: die Mitte (0,3 von der Wand) bleibt dunkel
    const std::vector<ColorRgba> shell = sample(*device, *rig, node);
    CHECK(shell[center].a < 0.01F);
    CHECK(shell[corner].a < 0.01F);
}
