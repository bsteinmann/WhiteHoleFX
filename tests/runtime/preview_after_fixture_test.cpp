// preview_after_fixture_test.cpp: Die Vorschau stimmt nach dem Hinzufügen eines Fixtures wieder mit der LED-Karte überein.
//
// Warum es das gibt: Nach "Fixture hinzufügen" meldete die 2D-Vorschau dauerhaft "Die Zahl der Farben passt nicht zur
// LED-Karte" (Farben der laufenden Session und LED-Karte hatten verschiedene Längen), bis man ein neues Projekt öffnete.
#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

#include "fake_gpu_device.hpp"
#include "recording_sink.hpp"
#include "whitehole/nodes/builtin_library.hpp"
#include "whitehole/preview/preview.hpp"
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
