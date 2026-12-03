// Den Editor-Graphen während des Live-Betriebs ändern (Live-Fenster, Stufe 2, docs/entwurf-live-fenster.md): Die Session
// rechnet im Live-Betrieb den Graphen der Decks. Editier-Aufrufe dürfen sie dann weder neu aufbauen (die Ausgabe risse ab)
// noch den Live-Graphen neu übersetzen lassen; sie merken sich die Änderung nur (editorPending), und das Beenden des
// Live-Betriebs übernimmt sie. Rückgängig wirkt nur auf den Editor, nie auf Raster oder Looks. Ohne GPU: ob die Session
// neu aufgebaut wurde, zeigt der Bildzähler (er beginnt mit jeder Session bei null).
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <string>

#include "fake_gpu_device.hpp"
#include "recording_sink.hpp"
#include "whitehole/nodes/builtin_library.hpp"
#include "whitehole/project/project.hpp"
#include "whitehole/runtime/gated_sink.hpp"
#include "whitehole/runtime/player.hpp"

using namespace whitehole;
using Catch::Approx;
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
    }
    void run(double seconds) {
        clock += seconds;
        REQUIRE(player.step().ok());
    }
    [[nodiscard]] std::uint64_t frames() const { return player.status().frames; }
    [[nodiscard]] NodeId editorNode() const { return player.project()->graph.nodes().front().id; }
    [[nodiscard]] double speed() const {
        return std::get<double>(player.project()->graph.findNode(editorNode())->parameters.at("speed"));
    }
    /// Live starten und so weit laufen lassen, dass die Session den Graphen der Decks rechnet.
    void goLive() {
        REQUIRE(player.startLive(0).ok());
        for (int i = 0; i < 3; ++i) {
            run(0.05);
        }
        REQUIRE(player.liveActive());
    }
};

}  // namespace

TEST_CASE("Live-Bearbeiten: Änderungen am Editor bauen die Session nicht neu auf", "[live][edit]") {
    Rig rig;
    rig.goLive();
    CHECK_FALSE(rig.player.editorPending());
    const std::uint64_t before = rig.frames();
    REQUIRE(before > 0);

    // Wert, Struktur und neuer Ausgang (Ziel ändert sich: bisher ein Neuaufbau)
    REQUIRE(rig.player.setParameter(rig.editorNode(), "speed", 2.5).ok());
    const auto added = rig.player.addNode("wh.generator.noise", Vec2{});
    REQUIRE(added.ok());
    REQUIRE(rig.player.addNode("wh.output.canvas", Vec2{}).ok());
    REQUIRE(rig.player.setTarget(graph::PortRef{added.value(), "out"}).ok());
    CHECK(rig.player.editorPending());

    rig.run(0.05);
    rig.run(0.05);
    CHECK(rig.frames() > before);  // dieselbe Session läuft weiter
    CHECK(rig.player.liveActive());
    CHECK(rig.player.liveStatus().current == 0);
    CHECK(rig.speed() == Approx(2.5));  // die Änderung steht im Editor-Graphen

    // Eine Überblendung läuft trotz Änderungen weiter
    REQUIRE(rig.player.liveTrigger(1).ok());
    rig.run(0.5);
    rig.run(0.5);
    const double progress = rig.player.liveStatus().progress;
    REQUIRE(rig.player.liveStatus().fading);
    REQUIRE(rig.player.setParameter(rig.editorNode(), "speed", 3.0).ok());
    rig.run(0.5);
    CHECK(rig.player.liveStatus().progress == Approx(progress + 0.25).margin(0.01));  // Look Zwei: 2 s

    // Beenden übernimmt den Editor-Graphen: neue Session, nichts mehr offen
    rig.player.stopLive();
    CHECK_FALSE(rig.player.editorPending());
    rig.run(0.05);
    CHECK_FALSE(rig.player.liveActive());
    CHECK(rig.frames() < before);  // neue Session, der Zähler beginnt von vorn
    CHECK(rig.player.project()->target->node == added.value());
}

TEST_CASE("Live-Bearbeiten: Look in den Editor laden und neu speichern", "[live][edit]") {
    Rig rig;
    rig.goLive();
    const std::uint64_t before = rig.frames();
    REQUIRE(rig.player.loadLookIntoEditor(1).ok());  // bisher im Live-Betrieb gesperrt
    CHECK(rig.player.editorPending());
    rig.run(0.05);
    CHECK(rig.frames() > before);
    CHECK(rig.player.liveStatus().current == 0);  // auf der Bühne läuft weiter Look 1

    // Als neuen Look speichern: landet im ersten freien Feld, die Ausgabe bleibt, wie sie ist
    const auto saved = rig.player.saveLook("Drei", 1.0);
    REQUIRE(saved.ok());
    CHECK(saved.value() == 2);
    CHECK(rig.player.liveGrid().cells[2].look == "Drei");
    CHECK_FALSE(rig.player.looks()[2].thumbnail.has_value());  // im Live-Betrieb kein Standbild des Live-Looks
    rig.run(0.05);
    CHECK(rig.frames() > before);

    // ... und lässt sich sofort abrufen
    REQUIRE(rig.player.liveTrigger(2, 0.0).ok());
    rig.run(0.05);
    CHECK(rig.player.liveStatus().current == 2);
}

TEST_CASE("Live-Bearbeiten: Rückgängig wirkt nur auf den Editor", "[live][edit][undo]") {
    Rig rig;
    // Eine Änderung an der Bühne vor dem Live-Betrieb (braucht beim Rückgängigmachen eine neue Session)
    const mapping::FixtureId fixture = rig.player.project()->layout.fixtures().at(0).id;
    REQUIRE(rig.player.moveFixtures({fixture}, Vec3{1.0F, 0.0F, 0.0F}).ok());
    rig.run(0.05);
    rig.goLive();
    CHECK_FALSE(rig.player.canUndo());  // Stage Config ist im Live-Betrieb gesperrt, auch über Rückgängig
    CHECK_FALSE(rig.player.undo().ok());

    REQUIRE(rig.player.setParameter(rig.editorNode(), "speed", 4.0).ok());
    rig.player.closeEditGroup();
    project::LiveCell cell;
    cell.look = "Zwei";
    REQUIRE(rig.player.setLiveCell(5, cell).ok());  // das Raster ändert sich nach der Änderung im Editor
    REQUIRE(rig.player.canUndo());
    const std::uint64_t before = rig.frames();
    REQUIRE(rig.player.undo().ok());
    CHECK(rig.speed() != Approx(4.0));
    CHECK(rig.player.liveGrid().cells[5].look == "Zwei");  // Rückgängig lässt das Raster in Ruhe
    REQUIRE(rig.player.redo().ok());
    CHECK(rig.speed() == Approx(4.0));
    rig.run(0.05);
    CHECK(rig.frames() > before);  // kein Neuaufbau
    REQUIRE(rig.player.undo().ok());
    CHECK_FALSE(rig.player.canUndo());  // darunter liegt wieder die Änderung an der Bühne

    rig.player.stopLive();
    CHECK(rig.player.canUndo());  // nach dem Live-Betrieb ist auch die Bühne wieder zurückzunehmen
}

TEST_CASE("Live-Bearbeiten: Rückgängig lässt das Raster auch außerhalb des Live-Betriebs stehen", "[live][edit][undo]") {
    Rig rig;
    REQUIRE(rig.player.setParameter(rig.editorNode(), "speed", 4.0).ok());
    project::LiveCell cell;
    cell.look = "Eins";
    REQUIRE(rig.player.setLiveCell(6, cell).ok());
    REQUIRE(rig.player.undo().ok());
    CHECK(rig.player.liveGrid().cells[6].look == "Eins");
}

TEST_CASE("Live-Bearbeiten: keine Signale des Live-Graphen am Editor", "[live][edit]") {
    Rig rig;
    rig.goLive();
    CHECK(rig.player.liveSignals().empty());
}
