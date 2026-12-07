// Tests der Gruppen-Operationen im Player: Anlegen, Ändern, Auflösen, Zuklappen und Verschieben, jeweils mit Rückgängig.
#include <catch2/catch_test_macros.hpp>

#include "fake_gpu_device.hpp"
#include "recording_sink.hpp"
#include "whitehole/nodes/builtin_library.hpp"
#include "whitehole/runtime/gated_sink.hpp"
#include "whitehole/runtime/group_infos.hpp"
#include "whitehole/runtime/node_clipboard.hpp"
#include "whitehole/runtime/node_preset.hpp"
#include "whitehole/runtime/player.hpp"

using namespace whitehole;
using whitehole::test::FakeGpuDevice;
using whitehole::testing::RecordingSink;

namespace {

const char* const kProject = R"(whitehole-project 1
destination 0 10.0.0.5
fixture Panel
  matrix 4 2
  patch artnet destination 0 universe 1
end
node plasma wh.generator.plasma
end
node spiegel wh.transform.mirror
end
connect plasma.out -> spiegel.source
output spiegel.out
)";

struct Rig {
    std::unique_ptr<nodes::BuiltinLibrary> library = nodes::BuiltinLibrary::create().value();
    FakeGpuDevice device;
    RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{&device, *library, gate};

    Rig() { REQUIRE(player.loadText(kProject).ok()); }

    [[nodiscard]] graph::NodeGroup group(const std::string& name) const {
        graph::NodeGroup g;
        g.name = name;
        for (const auto& node : player.project()->graph.nodes()) {
            g.members.push_back(node.id);
        }
        return g;
    }
    [[nodiscard]] const graph::Graph& graph() const { return player.project()->graph; }
};

}  // namespace

TEST_CASE("Player: Gruppe anlegen und mit Rückgängig entfernen", "[player][groups]") {
    Rig rig;
    REQUIRE(rig.player.addNodeGroup(rig.group("Plasma")).ok());
    CHECK(rig.graph().groups().size() == 1);
    CHECK(rig.player.modified());
    REQUIRE(rig.player.undo().ok());
    CHECK(rig.graph().groups().empty());
    REQUIRE(rig.player.redo().ok());
    CHECK(rig.graph().findGroup("Plasma") != nullptr);
}

TEST_CASE("Player: doppelter Name und leere Gruppe scheitern ohne Änderung", "[player][groups]") {
    Rig rig;
    REQUIRE(rig.player.addNodeGroup(rig.group("A")).ok());
    CHECK_FALSE(rig.player.addNodeGroup(rig.group("A")).ok());
    graph::NodeGroup empty;
    empty.name = "Leer";
    CHECK_FALSE(rig.player.addNodeGroup(empty).ok());
    CHECK(rig.graph().groups().size() == 1);
}

TEST_CASE("Player: Gruppe ändern, zuklappen, auflösen", "[player][groups]") {
    Rig rig;
    REQUIRE(rig.player.addNodeGroup(rig.group("A")).ok());
    graph::NodeGroup changed = *rig.graph().findGroup("A");
    changed.name = "B";
    REQUIRE(rig.player.replaceNodeGroup("A", changed).ok());
    CHECK(rig.graph().findGroup("A") == nullptr);
    REQUIRE(rig.graph().findGroup("B") != nullptr);

    REQUIRE(rig.player.setNodeGroupCollapsed("B", false).ok());
    CHECK_FALSE(rig.graph().findGroup("B")->collapsed);

    REQUIRE(rig.player.removeNodeGroup("B").ok());
    CHECK(rig.graph().groups().empty());
    CHECK(rig.graph().nodes().size() == 2);  // die Nodes bleiben
    CHECK_FALSE(rig.player.removeNodeGroup("B").ok());
    REQUIRE(rig.player.undo().ok());
    CHECK(rig.graph().findGroup("B") != nullptr);
}

TEST_CASE("Player: Zuklappen merkt die Ecke, Aufklappen holt die Nodes zur Kachel", "[player][groups]") {
    Rig rig;
    const NodeId first = rig.graph().nodes().front().id;
    const NodeId second = rig.graph().nodes().back().id;
    REQUIRE(rig.player.moveNode(first, Vec2{100.0F, 50.0F}).ok());
    REQUIRE(rig.player.moveNode(second, Vec2{300.0F, 80.0F}).ok());
    REQUIRE(rig.player.addNodeGroup(rig.group("A")).ok());

    REQUIRE(rig.player.setNodeGroupCollapsed("A", true).ok());
    CHECK(rig.graph().findGroup("A")->position.x == 100.0F);
    CHECK(rig.graph().findGroup("A")->position.y == 50.0F);

    REQUIRE(rig.player.moveNodeGroup("A", Vec2{500.0F, 500.0F}).ok());
    REQUIRE(rig.player.setNodeGroupCollapsed("A", false).ok());
    CHECK(rig.graph().findNode(first)->position.x == 500.0F);
    CHECK(rig.graph().findNode(first)->position.y == 500.0F);
    CHECK(rig.graph().findNode(second)->position.x == 700.0F);  // Abstand bleibt
    CHECK(rig.graph().findNode(second)->position.y == 530.0F);

    REQUIRE(rig.player.undo().ok());  // ein Schritt macht das Aufklappen samt Verschieben rückgängig
    CHECK(rig.graph().findGroup("A")->collapsed);
    CHECK(rig.graph().findNode(first)->position.x == 100.0F);
}

TEST_CASE("Player: Ziehen der Kachel ist ein Schritt Rückgängig", "[player][groups]") {
    Rig rig;
    REQUIRE(rig.player.addNodeGroup(rig.group("A")).ok());
    for (float x = 1.0F; x <= 5.0F; x += 1.0F) {
        REQUIRE(rig.player.moveNodeGroup("A", Vec2{x * 10.0F, 0.0F}).ok());
    }
    CHECK(rig.graph().findGroup("A")->position.x == 50.0F);
    REQUIRE(rig.player.undo().ok());
    CHECK(rig.graph().findGroup("A")->position.x == 0.0F);
    CHECK(rig.graph().findGroup("A") != nullptr);
    CHECK_FALSE(rig.player.moveNodeGroup("fehlt", Vec2{}).ok());
}

TEST_CASE("Zwischenablage und Preset tragen vollständige Gruppen mit", "[player][groups][preset]") {
    Rig rig;
    graph::NodeGroup group = rig.group("A");
    group.ports = {graph::GroupPort{rig.graph().nodes().back().id, "out", "Ausgang"}};
    REQUIRE(rig.player.addNodeGroup(group).ok());

    std::vector<NodeId> all;
    for (const auto& node : rig.graph().nodes()) {
        all.push_back(node.id);
    }
    const runtime::NodeClipboard clip = runtime::copyNodes(rig.graph(), all);
    REQUIRE(clip.groups.size() == 1);
    CHECK(clip.groups.front().ports.size() == 1);

    const std::vector<NodeId> one{all.front()};
    CHECK(runtime::copyNodes(rig.graph(), one).groups.empty());  // nur ein Mitglied: die Gruppe bleibt zurück

    const auto text = runtime::presetToText(clip, rig.player.registry());
    REQUIRE(text.ok());
    const auto back = runtime::presetFromText(text.value(), rig.player.registry());
    REQUIRE(back.ok());
    REQUIRE(back.value().groups.size() == 1);
    CHECK(back.value().groups.front().name == "A");
    CHECK(back.value().groups.front().ports.front().label == "Ausgang");

    // Einfügen legt eine zweite Gruppe an, der Name wird frei gemacht; ein Schritt Rückgängig nimmt alles zurück
    REQUIRE(rig.player.pasteNodes(back.value(), Vec2{0.0F, 200.0F}).ok());
    REQUIRE(rig.graph().groups().size() == 2);
    CHECK(rig.graph().findGroup("A 2") != nullptr);
    CHECK(rig.graph().findGroup("A 2")->members.size() == 2);
    REQUIRE(rig.player.undo().ok());
    CHECK(rig.graph().groups().size() == 1);
}

TEST_CASE("Parameteranzeige: zugeklappte Gruppe zeigt nur die nach außen geführten Regler", "[player][groups][parameters]") {
    Rig rig;
    const NodeId plasma = rig.graph().nodes().front().id;
    graph::NodeGroup group = rig.group("Look");
    group.parameters = {graph::GroupParameter{plasma, "scale", "Größe"}};
    REQUIRE(rig.player.addNodeGroup(group).ok());

    const auto all = rig.player.nodes();
    REQUIRE(all.size() == 2);
    const auto shown = runtime::applyGroups(rig.graph(), all);
    REQUIRE(shown.size() == 1);
    CHECK(shown.front().id == plasma);
    CHECK(shown.front().title == "Look");
    REQUIRE(shown.front().parameters.size() == 1);
    CHECK(shown.front().parameters.front().displayName == "Größe");
    const auto decoded = runtime::parseGroupParameterKey(shown.front().parameters.front().key);
    REQUIRE(decoded.has_value());
    CHECK(decoded->first == plasma);
    CHECK(decoded->second == "scale");
    CHECK(rig.player.setParameter(decoded->first, decoded->second, 7.0).ok());  // der Schlüssel findet den echten Parameter

    // aufgeklappt: die Nodes erscheinen einzeln wie sonst
    REQUIRE(rig.player.setNodeGroupCollapsed("Look", false).ok());
    CHECK(runtime::applyGroups(rig.graph(), rig.player.nodes()).size() == 2);

    CHECK_FALSE(runtime::parseGroupParameterKey("scale").has_value());
    CHECK_FALSE(runtime::parseGroupParameterKey("@x/scale").has_value());
    CHECK_FALSE(runtime::parseGroupParameterKey("@12/").has_value());
}

TEST_CASE("Parameteranzeige: Gruppe ohne gewählte Regler zeigt die nach außen geführten Eingänge", "[player][groups][parameters]") {
    Rig rig;
    const NodeId plasma = rig.graph().nodes().front().id;
    graph::NodeGroup group = rig.group("Look");
    group.ports.push_back(graph::GroupPort{plasma, "speed", "Tempo"});  // Eingang mit Parameter "speed"
    group.ports.push_back(graph::GroupPort{plasma, "out", "Bild"});     // Ausgang: kein Parameter
    REQUIRE(group.parameters.empty());
    REQUIRE(rig.player.addNodeGroup(group).ok());

    const auto shown = runtime::applyGroups(rig.graph(), rig.player.nodes());
    REQUIRE(shown.size() == 1);
    REQUIRE(shown.front().parameters.size() == 1);  // nur der Eingang, nicht alle Parameter der Nodes
    const auto decoded = runtime::parseGroupParameterKey(shown.front().parameters.front().key);
    REQUIRE(decoded.has_value());
    CHECK(decoded->first == plasma);
    CHECK(decoded->second == "speed");
    CHECK(shown.front().parameters.front().displayName == "Tempo");
    CHECK(rig.player.setParameter(decoded->first, decoded->second, shown.front().parameters.front().value).ok());
}

TEST_CASE("Parameteranzeige: ausdrücklich gewählte Regler gehen vor den Eingängen", "[player][groups][parameters]") {
    Rig rig;
    const NodeId plasma = rig.graph().nodes().front().id;
    graph::NodeGroup group = rig.group("Look");
    group.ports.push_back(graph::GroupPort{plasma, "speed", "Tempo"});
    group.parameters.push_back(graph::GroupParameter{plasma, "scale", "Größe"});
    REQUIRE(rig.player.addNodeGroup(group).ok());

    const auto shown = runtime::applyGroups(rig.graph(), rig.player.nodes());
    REQUIRE(shown.size() == 1);
    REQUIRE(shown.front().parameters.size() == 1);
    CHECK(shown.front().parameters.front().displayName == "Größe");
}
