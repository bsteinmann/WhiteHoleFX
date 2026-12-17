// player_noop_edit_test.cpp: Warum es diese Datei gibt: Eine Änderung, die nichts ändert (gleicher Patch, "ungepatcht" auf
// "ungepatcht", Verschieben an dieselbe Stelle), legte bisher einen Rückgängig-Schritt an und setzte "geändert" - Rückgängig tat
// dann einmal nichts, und beim Schließen kam die Frage "Änderungen speichern?" ohne Grund.
#include <catch2/catch_test_macros.hpp>

#include "fake_gpu_device.hpp"
#include "recording_sink.hpp"
#include "whitehole/nodes/builtin_library.hpp"
#include "whitehole/runtime/gated_sink.hpp"
#include "whitehole/runtime/player.hpp"

using namespace whitehole;

namespace {

const char* const kProject = R"(whitehole-project 1
destination 0 10.0.0.5
fixture P
  matrix 4 2
  patch artnet destination 0 universe 1
end
fixture Q
  matrix 2 2
end
node g wh.generator.gradient
end
output g.out
)";

struct Rig {
    std::unique_ptr<nodes::BuiltinLibrary> library = nodes::BuiltinLibrary::create().value();
    test::FakeGpuDevice device;
    testing::RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{&device, *library, gate};

    Rig() {
        REQUIRE(player.loadText(kProject).ok());
        REQUIRE_FALSE(player.modified());
    }
};

}  // namespace

TEST_CASE("Gleicher Patch: kein Undo-Schritt, nicht geändert", "[player][undo]") {
    Rig rig;
    const auto id = rig.player.project()->layout.fixtures()[0].id;
    const output::FixturePatch same = rig.player.project()->patches.front();
    REQUIRE(rig.player.setPatch(id, same).ok());
    CHECK_FALSE(rig.player.canUndo());
    CHECK_FALSE(rig.player.modified());
}

TEST_CASE("Ungepatcht auf ungepatcht: kein Undo-Schritt", "[player][undo]") {
    Rig rig;
    const auto q = rig.player.project()->layout.fixtures()[1].id;
    REQUIRE(rig.player.setPatch(q, std::nullopt).ok());
    CHECK_FALSE(rig.player.canUndo());
    CHECK_FALSE(rig.player.modified());
}

TEST_CASE("Verschieben an dieselbe Stelle: kein Undo-Schritt", "[player][undo]") {
    Rig rig;
    const auto& fixture = rig.player.project()->layout.fixtures()[0];
    REQUIRE(rig.player.moveFixture(fixture.id, fixture.origin).ok());
    CHECK_FALSE(rig.player.canUndo());
    CHECK_FALSE(rig.player.modified());
}

TEST_CASE("Eine echte Änderung legt weiter genau einen Undo-Schritt an", "[player][undo]") {
    Rig rig;
    const auto q = rig.player.project()->layout.fixtures()[1].id;
    output::FixturePatch patch = rig.player.project()->patches.front();
    patch.channel = 200;
    REQUIRE(rig.player.setPatch(q, patch).ok());
    CHECK(rig.player.canUndo());
    CHECK(rig.player.modified());
    REQUIRE(rig.player.undo().ok());
    CHECK_FALSE(rig.player.canUndo());
}
