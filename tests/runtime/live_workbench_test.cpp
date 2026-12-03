// Werkbank im Live-Graphen (Live-Fenster, Stufe 3, docs/entwurf-live-fenster.md): Eine Kopie des Editor-Graphen liegt mit
// im Live-Graphen, hängt aber nie am Mischer. Geprüft werden die Decks (Aufbau, kein Kabel zur Ausgabe, kein DMX-Ausgang,
// Werte ohne neuen Aufbau, Laden eines Looks lässt die Werkbank stehen) und der Player (Einschalten ohne Neuaufbau der
// Session, Regler sofort, Aufbau erst nach einer Ruhepause und nicht während einer Überblendung, Signale unter den Nummern
// des Editors). Ohne GPU: ob die Session neu aufgebaut wurde, zeigt der Bildzähler.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

#include "builtin_lab.hpp"
#include "fake_gpu_device.hpp"
#include "recording_sink.hpp"
#include "whitehole/nodes/builtin_library.hpp"
#include "whitehole/project/project.hpp"
#include "whitehole/runtime/gated_sink.hpp"
#include "whitehole/runtime/live_decks.hpp"
#include "whitehole/runtime/player.hpp"

using namespace whitehole;
using Catch::Approx;
using whitehole::test::FakeGpuDevice;
using whitehole::test::Lab;
using whitehole::testing::RecordingSink;

namespace {

const char* const kProject = R"(whitehole-project 1
destination 0 10.0.0.5
fixture Panel
  matrix 4 2
  patch artnet destination 0 universe 1
end
node lfo wh.value.lfo
  set frequency 1
end
node plasma wh.generator.plasma
end
node dmx wh.output.dmx
end
connect lfo.out -> plasma.speed
connect lfo.out -> dmx.ch1
output plasma.out

look Eins fade 3
node a wh.generator.plasma
end
output a.out
endlook

look Zwei fade 2
node b wh.generator.noise
end
output b.out
endlook

livegrid 4 2
cell 1 1 look Eins
cell 1 2 look Zwei
)";

NodeId nodeOfType(const graph::Graph& graph, std::string_view type) {
    for (const graph::NodeInstance& node : graph.nodes()) {
        if (node.typeId == type) {
            return node.id;
        }
    }
    return NodeId{};
}

bool feedsMixer(const runtime::LiveDecks& decks, NodeId node) {
    for (const graph::Connection& c : decks.graph().connections()) {
        if (c.from.node == node && c.to.node == decks.target().node) {
            return true;
        }
    }
    return false;
}

struct Rig {
    std::unique_ptr<nodes::BuiltinLibrary> library = nodes::BuiltinLibrary::create().value();
    FakeGpuDevice device;
    RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{&device, *library, gate};
    double clock{0.0};

    Rig() {
        REQUIRE(player.loadText(kProject).ok());
        player.setLiveClock([this] { return clock; });
        REQUIRE(player.start().ok());
        REQUIRE(player.startLive(0).ok());
        run(0.05);
        run(0.05);
    }
    void run(double seconds) {
        clock += seconds;
        REQUIRE(player.step().ok());
    }
    [[nodiscard]] std::uint64_t frames() const { return player.status().frames; }
    [[nodiscard]] NodeId editor(std::string_view type) const { return nodeOfType(player.project()->graph, type); }
};

}  // namespace

TEST_CASE("Werkbank: Kopie des Editors im Live-Graphen, ohne Kabel zur Ausgabe und ohne DMX-Ausgang", "[live][workbench]") {
    Lab lab;
    auto parsed = project::parseProject(kProject, lab.registry);
    REQUIRE(parsed.ok());
    const project::Project& project = parsed.value();
    runtime::LiveDecks decks{lab.registry};
    REQUIRE(decks.start(project.looks[0], 0).ok());
    (void)decks.takeStructureChanged();
    const std::size_t before = decks.graph().nodes().size();

    REQUIRE(decks.setWorkbench(project.graph, project.target).ok());
    CHECK(decks.takeStructureChanged());
    REQUIRE(decks.workbenchOutput().has_value());
    CHECK(decks.graph().nodes().size() == before + 2);  // LFO und Plasma, der DMX-Ausgang bleibt draußen
    CHECK(nodeOfType(decks.graph(), "wh.output.dmx") == NodeId{});
    CHECK_FALSE(feedsMixer(decks, decks.workbenchOutput()->node));
    const NodeId plasma = nodeOfType(project.graph, "wh.generator.plasma");
    CHECK(decks.editorNodeOf(decks.workbenchOutput()->node) == plasma);
    CHECK_FALSE(decks.editorNodeOf(decks.target().node).has_value());  // der Mischer gehört nicht dazu

    // Werte ohne neuen Aufbau
    project::Project edited = project;
    REQUIRE(edited.graph.setParameter(plasma, "scale", 7.0).ok());
    decks.syncWorkbenchParameters(edited.graph);
    CHECK_FALSE(decks.takeStructureChanged());
    CHECK(std::get<double>(decks.graph().findNode(decks.workbenchOutput()->node)->parameters.at("scale")) == Approx(7.0));

    // Ein Look im verdeckten Deck und die Überblendung lassen die Werkbank stehen
    REQUIRE(decks.arm(project.looks[1], 1).ok());
    REQUIRE(decks.go(0.0).ok());
    CHECK(decks.graph().findNode(decks.workbenchOutput()->node) != nullptr);
    CHECK(decks.status().current == 1);

    // Ohne Ausgang nichts; Leeren entfernt alles
    REQUIRE(decks.setWorkbench(project.graph, std::nullopt).ok());
    CHECK_FALSE(decks.workbenchOutput().has_value());
    REQUIRE(decks.setWorkbench(project.graph, project.target).ok());
    decks.clearWorkbench();
    CHECK_FALSE(decks.workbenchOutput().has_value());
    CHECK(nodeOfType(decks.graph(), "wh.value.lfo") == NodeId{});

    // start() beginnt einen neuen Graphen ohne Werkbank
    REQUIRE(decks.setWorkbench(project.graph, project.target).ok());
    REQUIRE(decks.start(project.looks[0], 0).ok());
    CHECK_FALSE(decks.workbenchOutput().has_value());
}

TEST_CASE("Werkbank: mehrere Output-Nodes laufen wie im Editor zusammen", "[live][workbench]") {
    Lab lab;
    auto parsed = project::parseProject(R"(whitehole-project 1
fixture Panel
  matrix 4 2
end
node p wh.generator.plasma
end
node n wh.generator.noise
end
node o1 wh.output.canvas
end
node o2 wh.output.canvas
end
connect p.out -> o1.source
connect n.out -> o2.source
output o1.out

look Eins fade 1
node a wh.generator.plasma
end
output a.out
endlook
)",
                                        lab.registry);
    REQUIRE(parsed.ok());
    runtime::LiveDecks decks{lab.registry};
    REQUIRE(decks.start(parsed.value().looks[0], 0).ok());
    REQUIRE(decks.setWorkbench(parsed.value().graph, parsed.value().target).ok());
    REQUIRE(decks.workbenchOutput().has_value());
    // Der Ausgang der Werkbank ist der unsichtbare Adder, nicht einer der beiden Outputs
    CHECK(decks.graph().findNode(decks.workbenchOutput()->node)->typeId != "wh.output.canvas");
    CHECK_FALSE(decks.editorNodeOf(decks.workbenchOutput()->node).has_value());
}

TEST_CASE("Werkbank: Einschalten baut die Session nicht neu auf, Regler wirken sofort", "[live][workbench]") {
    Rig rig;
    const std::uint64_t before = rig.frames();
    rig.player.setLiveWorkbench(true);
    CHECK(rig.player.liveWorkbench());
    rig.run(0.05);
    rig.run(0.05);
    CHECK(rig.frames() > before);  // dieselbe Session

    REQUIRE(rig.player.setParameter(rig.editor("wh.generator.plasma"), "scale", 3.0).ok());
    CHECK_FALSE(rig.player.editorPending());  // ein Wert ist sofort in der Werkbank

    rig.player.setLiveWorkbench(false);
    rig.run(0.05);
    CHECK(rig.frames() > before);
    REQUIRE(rig.player.setParameter(rig.editor("wh.generator.plasma"), "scale", 4.0).ok());
    CHECK(rig.player.editorPending());  // ohne Werkbank erst nach dem Live-Betrieb
}

TEST_CASE("Werkbank: Aufbau erst nach einer Ruhepause und nicht während einer Überblendung", "[live][workbench]") {
    Rig rig;
    rig.player.setLiveWorkbench(true);
    rig.run(0.05);
    const std::uint64_t before = rig.frames();

    REQUIRE(rig.player.addNode("wh.generator.noise", Vec2{}).ok());
    CHECK(rig.player.editorPending());
    rig.run(0.1);
    CHECK(rig.player.editorPending());  // noch keine Ruhepause
    rig.run(runtime::Player::kWorkbenchSettleSeconds);
    CHECK_FALSE(rig.player.editorPending());

    // Während einer Überblendung wartet die Werkbank
    REQUIRE(rig.player.liveTrigger(1).ok());  // Look Zwei: 2 s
    rig.run(0.05);
    REQUIRE(rig.player.liveStatus().fading);
    REQUIRE(rig.player.addNode("wh.generator.noise", Vec2{}).ok());
    rig.run(0.6);
    REQUIRE(rig.player.liveStatus().fading);
    CHECK(rig.player.editorPending());
    for (int i = 0; i < 6; ++i) {
        rig.run(0.5);
    }
    CHECK_FALSE(rig.player.liveStatus().fading);
    CHECK_FALSE(rig.player.editorPending());
    CHECK(rig.frames() > before);  // die ganze Zeit dieselbe Session
}

TEST_CASE("Werkbank: Signale erscheinen unter den Nummern des Editors", "[live][workbench]") {
    Rig rig;
    CHECK(rig.player.liveSignals().empty());  // ohne Werkbank gehört nichts davon zum Editor
    rig.player.setLiveWorkbench(true);
    const NodeId lfo = rig.editor("wh.value.lfo");
    bool found = false;
    for (int i = 0; i < 8 && !found; ++i) {
        rig.run(0.05);
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
        for (const runtime::LiveSignal& signal : rig.player.liveSignals()) {
            CHECK(rig.player.project()->graph.findNode(signal.node) != nullptr);  // nur Editor-Nodes
            found = found || signal.node == lfo;
        }
    }
    CHECK(found);
}

TEST_CASE("Werkbank: bleibt über einen neuen Live-Start erhalten", "[live][workbench]") {
    Rig rig;
    rig.player.setLiveWorkbench(true);
    rig.player.stopLive();
    rig.run(0.05);
    REQUIRE(rig.player.startLive(1).ok());
    rig.run(0.05);
    rig.run(0.05);
    CHECK(rig.player.liveWorkbench());
    CHECK_FALSE(rig.player.workbenchImage(preview::PreviewOptions{}).error().code == ErrorCode::InvalidArgument);
}
