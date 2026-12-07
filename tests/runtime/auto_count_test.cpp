// auto_count_test.cpp: "count" folgt den angeschlossenen Eingängen (Color Ramp, Color Map, DMX Out).
//
// Geprüft wird die reine Graph-Logik (syncAutoCount) und der Weg über Player::connect/disconnect.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <vector>
#include <variant>

#include "../../libs/wh_runtime/src/auto_count.hpp"
#include "fake_gpu_device.hpp"
#include "recording_sink.hpp"
#include "whitehole/graph/graph_model.hpp"
#include "whitehole/runtime/gated_sink.hpp"
#include "whitehole/runtime/player.hpp"
#include "whitehole/nodes/builtin_library.hpp"

using namespace whitehole;

namespace {

struct Rig {
    std::unique_ptr<nodes::BuiltinLibrary> library = nodes::BuiltinLibrary::create().value();
    graph::Graph g{library->registry};

    std::int64_t count(NodeId n) const {
        return std::get<std::int64_t>(g.findNode(n)->parameters.at("count"));
    }
};

}  // namespace

TEST_CASE("Auto-Count: Color Ramp folgt der höchsten angeschlossenen Farbe", "[autocount][runtime]") {
    Rig r;
    const NodeId ramp = r.g.addNode("wh.value.colorramp", Vec2{}).value();
    const NodeId a = r.g.addNode("wh.value.colorramp", Vec2{}).value();
    CHECK_FALSE(runtime::syncAutoCount(r.g, ramp));  // kein Kabel: Handwert bleibt
    REQUIRE(r.g.connect(graph::PortRef{a, "out"}, graph::PortRef{ramp, "color3"}).ok());
    CHECK(runtime::syncAutoCount(r.g, ramp));
    CHECK(r.count(ramp) == 3);
    CHECK_FALSE(runtime::syncAutoCount(r.g, ramp));  // unverändert
    REQUIRE(r.g.connect(graph::PortRef{a, "out"}, graph::PortRef{ramp, "color1"}).ok());
    CHECK_FALSE(runtime::syncAutoCount(r.g, ramp));  // color1 liegt unter dem Höchsten
    CHECK(r.count(ramp) == 3);
}

TEST_CASE("Auto-Count: Nodes ohne Regel bleiben unberührt", "[autocount][runtime]") {
    Rig r;
    const NodeId lfo = r.g.addNode("wh.value.lfo", Vec2{}).value();
    CHECK_FALSE(runtime::syncAutoCount(r.g, lfo));
    CHECK_FALSE(runtime::syncAutoCount(r.g, NodeId{999999}));
}

TEST_CASE("Auto-Count: Player::connect und disconnect führen count nach, Rückgängig stellt es zurück", "[autocount][player]") {
    auto library = nodes::BuiltinLibrary::create().value();
    whitehole::test::FakeGpuDevice device;
    whitehole::testing::RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{&device, *library, gate};
    REQUIRE(player.loadText(R"(whitehole-project 1
destination 0 10.0.0.5
fixture Panel
  matrix 4 2
  patch artnet destination 0 universe 1
end
node plasma wh.generator.plasma
end
node rampe wh.value.colorramp
end
node quelle wh.value.colorramp
end
output plasma.out
)").ok());
    std::vector<NodeId> ramps;
    for (const auto& node : player.project()->graph.nodes()) {
        if (node.typeId == "wh.value.colorramp") {
            ramps.push_back(node.id);
        }
    }
    REQUIRE(ramps.size() == 2);
    const NodeId ramp = ramps[0];
    const NodeId source = ramps[1];
    const auto count = [&](NodeId n) { return std::get<std::int64_t>(player.project()->graph.findNode(n)->parameters.at("count")); };
    const auto linked = player.connect(graph::PortRef{source, "out"}, graph::PortRef{ramp, "color4"});
    REQUIRE(linked.ok());
    CHECK(count(ramp) == 4);
    REQUIRE(player.disconnect(linked.value()).ok());
    CHECK(count(ramp) == 4);  // ohne Kabel bleibt der Wert stehen
}

TEST_CASE("Auto-Count: Löschen des speisenden Nodes führt count wie das Trennen nach", "[autocount][player]") {
    auto library = nodes::BuiltinLibrary::create().value();
    whitehole::test::FakeGpuDevice device;
    whitehole::testing::RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{&device, *library, gate};
    REQUIRE(player.loadText(R"(whitehole-project 1
destination 0 10.0.0.5
fixture Panel
  matrix 4 2
  patch artnet destination 0 universe 1
end
node plasma wh.generator.plasma
end
node rampe wh.value.colorramp
end
node a wh.value.colorramp
end
node b wh.value.colorramp
end
output plasma.out
)").ok());
    std::vector<NodeId> ramps;
    for (const auto& node : player.project()->graph.nodes()) {
        if (node.typeId == "wh.value.colorramp") {
            ramps.push_back(node.id);
        }
    }
    REQUIRE(ramps.size() == 3);
    const auto count = [&](NodeId n) { return std::get<std::int64_t>(player.project()->graph.findNode(n)->parameters.at("count")); };
    REQUIRE(player.connect(graph::PortRef{ramps[1], "out"}, graph::PortRef{ramps[0], "color2"}).ok());
    REQUIRE(player.connect(graph::PortRef{ramps[2], "out"}, graph::PortRef{ramps[0], "color4"}).ok());
    REQUIRE(count(ramps[0]) == 4);
    REQUIRE(player.removeNode(ramps[2]).ok());
    CHECK(count(ramps[0]) == 2);
    REQUIRE(player.undo().ok());
    CHECK(count(ramps[0]) == 4);
}
