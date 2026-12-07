// preview_after_fixture_test.cpp: Die Vorschau stimmt nach dem Hinzufügen eines Fixtures wieder mit der LED-Karte überein.
//
// Warum es das gibt: Nach "Fixture hinzufügen" meldete die 2D-Vorschau dauerhaft "Die Zahl der Farben passt nicht zur
// LED-Karte" (Farben der laufenden Session und LED-Karte hatten verschiedene Längen), bis man ein neues Projekt öffnete.
// Dazu: Rückgängig/Wiederholen behalten die Cues (sie verweisen per Name auf die Looks, die ebenfalls nicht zum Verlauf gehören).
#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

#include "fake_gpu_device.hpp"
#include "recording_sink.hpp"
#include "whitehole/nodes/builtin_library.hpp"
#include "whitehole/preview/preview.hpp"
#include "whitehole/project/project.hpp"
#include "whitehole/runtime/gated_sink.hpp"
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
output plasma.out

look Eins fade 3
node a wh.generator.plasma
end
output a.out
endlook
)";

struct Rig {
    std::unique_ptr<nodes::BuiltinLibrary> library = nodes::BuiltinLibrary::create().value();
    FakeGpuDevice device;
    RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{&device, *library, gate};

    Rig() {
        REQUIRE(player.loadText(kProject).ok());
        REQUIRE(player.start().ok());
        for (int i = 0; i < 3; ++i) {
            REQUIRE(player.step().ok());
        }
    }
};

}  // namespace

TEST_CASE("Vorschau: nach einem neuen Fixture passen Farben und LED-Karte zusammen", "[player][preview]") {
    Rig rig;
    preview::PreviewOptions options;
    options.width = 64;
    options.height = 64;
    REQUIRE(rig.player.image(options).ok());
    mapping::MatrixShape shape;
    shape.columns = 3;
    shape.rows = 3;
    REQUIRE(rig.player.addFixtureType("Kachel", shape).ok());
    REQUIRE(rig.player.addFixtureOfType("Neu", "Kachel", Vec3{10.0F, 0.0F, 0.0F}, Vec3{}).ok());
    for (int i = 0; i < 4; ++i) {
        REQUIRE(rig.player.step().ok());
    }
    const auto image = rig.player.image(options);
    INFO(std::string(image.ok() ? "" : image.error().message));
    CHECK(image.ok());
}

TEST_CASE("Vorschau: auch im Live-Betrieb passen Farben und LED-Karte nach einem neuen Fixture zusammen", "[player][preview][live]") {
    Rig rig;
    rig.player.setLiveClock([] { return 0.0; });
    REQUIRE(rig.player.startLive(0).ok());
    REQUIRE(rig.player.step().ok());
    preview::PreviewOptions options;
    options.width = 64;
    options.height = 64;
    mapping::MatrixShape shape;
    shape.columns = 3;
    shape.rows = 3;
    REQUIRE(rig.player.addFixtureType("Kachel", shape).ok());
    REQUIRE(rig.player.addFixtureOfType("Neu", "Kachel", Vec3{10.0F, 0.0F, 0.0F}, Vec3{}).ok());
    for (int i = 0; i < 4; ++i) {
        REQUIRE(rig.player.step().ok());
    }
    const auto image = rig.player.image(options);
    INFO(std::string(image.ok() ? "" : image.error().message));
    CHECK(image.ok());
    CHECK(rig.player.liveActive());  // der Live-Betrieb läuft nach dem Neuaufbau weiter
}

TEST_CASE("Vorschau: direkt nach einem neuen Fixture, vor dem nächsten step(), keine Fehlermeldung", "[player][preview]") {
    Rig rig;
    preview::PreviewOptions options;
    options.width = 64;
    options.height = 64;
    mapping::MatrixShape shape;
    shape.columns = 3;
    shape.rows = 3;
    REQUIRE(rig.player.addFixtureType("Kachel", shape).ok());
    REQUIRE(rig.player.addFixtureOfType("Neu", "Kachel", Vec3{10.0F, 0.0F, 0.0F}, Vec3{}).ok());
    const auto image = rig.player.image(options);  // wie MainWindow::onLayoutEdited -> refreshImage
    INFO(std::string(image.ok() ? "" : image.error().message));
    CHECK(image.ok());
}

TEST_CASE("Vorschau: direkt nach Rückgängig eines neuen Fixtures, keine Fehlermeldung", "[player][preview]") {
    Rig rig;
    preview::PreviewOptions options;
    options.width = 64;
    options.height = 64;
    mapping::MatrixShape shape;
    shape.columns = 3;
    shape.rows = 3;
    REQUIRE(rig.player.addFixtureType("Kachel", shape).ok());
    REQUIRE(rig.player.addFixtureOfType("Neu", "Kachel", Vec3{10.0F, 0.0F, 0.0F}, Vec3{}).ok());
    for (int i = 0; i < 3; ++i) {
        REQUIRE(rig.player.step().ok());
    }
    REQUIRE(rig.player.undo().ok());
    const auto image = rig.player.image(options);  // MainWindow::afterRestore ruft ebenfalls refreshImage
    INFO(std::string(image.ok() ? "" : image.error().message));
    CHECK(image.ok());
}

TEST_CASE("Rückgängig einer Node-Änderung behält später angelegte Cues", "[player][undo]") {
    std::unique_ptr<nodes::BuiltinLibrary> library = nodes::BuiltinLibrary::create().value();
    RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{nullptr, *library, gate};
    REQUIRE(player.loadText(kProject).ok());
    REQUIRE(player.saveLook("Alt").ok());
    REQUIRE(player.addNode("wh.generator.noise", Vec2{}).ok());  // ein Undo-Schritt
    project::Cue cue;
    cue.look = "Alt";
    REQUIRE(player.setCues({cue}).ok());
    REQUIRE(player.undo().ok());
    CHECK(player.project()->cues.size() == 1);
}

TEST_CASE("Look umbenennen, dann Rückgängig: Cue und Datei bleiben stimmig", "[player][undo]") {
    std::unique_ptr<nodes::BuiltinLibrary> library = nodes::BuiltinLibrary::create().value();
    RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{nullptr, *library, gate};
    REQUIRE(player.loadText(kProject).ok());
    REQUIRE(player.saveLook("Alt").ok());
    project::Cue cue;
    cue.look = "Alt";
    REQUIRE(player.setCues({cue}).ok());
    REQUIRE(player.addNode("wh.generator.noise", Vec2{}).ok());  // Undo-Schritt nach dem Cue
    int index = -1;
    for (std::size_t i = 0; i < player.project()->looks.size(); ++i) {
        if (player.project()->looks[i].name == "Alt") {
            index = static_cast<int>(i);
        }
    }
    REQUIRE(index >= 0);
    REQUIRE(player.renameLook(index, "Neu").ok());
    REQUIRE(player.undo().ok());
    REQUIRE(player.project()->cues.size() == 1);
    INFO("Cue zeigt auf: " + player.project()->cues[0].look);
    const auto text = project::writeProject(*player.project());
    REQUIRE(text.ok());
    const auto reloaded = player.loadText(text.value());
    INFO(std::string(reloaded.ok() ? "" : reloaded.error().message));
    CHECK(reloaded.ok());
}


TEST_CASE("Projekt mit UTF-8-BOM und CRLF lässt sich laden", "[player][project]") {
    std::unique_ptr<nodes::BuiltinLibrary> library = nodes::BuiltinLibrary::create().value();
    RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{nullptr, *library, gate};
    std::string text = "\xEF\xBB\xBF";
    for (const char c : std::string{kProject}) {
        if (c == '\n') {
            text += "\r\n";
        } else {
            text += c;
        }
    }
    const auto r = player.loadText(text);
    INFO(std::string(r.ok() ? "" : r.error().message));
    CHECK(r.ok());
}
