// Vorschau des nächsten Cues und Standbilder der Cues (Cuelist-Schritt 5 und 6, docs/entwurf-cuelist.md): Der Player lädt
// auf Wunsch den Look des nächsten Cues ins verdeckte Deck (die geteilte Vorschau zeigt ihn), GO löst ohne neues Laden aus,
// und jeder Cue liefert das Standbild seines Looks für die Mini-Vorschau in der Liste.
#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

#include "fake_gpu_device.hpp"
#include "recording_sink.hpp"
#include "whitehole/nodes/builtin_library.hpp"
#include "whitehole/runtime/gated_sink.hpp"
#include "whitehole/runtime/player.hpp"

using namespace whitehole;
using project::Cue;
using project::CueTrigger;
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

look Eins fade 1
node a wh.generator.plasma
end
output a.out
endlook

look Zwei fade 1
node b wh.generator.noise
end
output b.out
endlook

look Drei fade 1
node c wh.generator.plasma
end
output c.out
endlook
)";

Cue cue(const std::string& look, double delay = 0.0, double fade = 1.0) {
    Cue c;
    c.name = look;
    c.look = look;
    c.trigger = CueTrigger::Go;
    c.delay = delay;
    c.fade = fade;
    return c;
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
    }
    void at(double seconds) {
        clock = seconds;
        REQUIRE(player.step().ok());
    }
};

}  // namespace

TEST_CASE("Cue-Vorschau: aus lädt der Player den nächsten Cue erst beim Auslösen", "[player][cues][preview]") {
    Rig rig;
    REQUIRE(rig.player.setCues({cue("Eins"), cue("Zwei"), cue("Drei")}).ok());
    CHECK_FALSE(rig.player.cuePreview());
    REQUIRE(rig.player.cuesStart().ok());
    rig.at(0.1);
    rig.at(0.2);
    CHECK(rig.player.liveStatus().armed == -1);
}

TEST_CASE("Cue-Vorschau: an lädt den nächsten Cue vor, GO löst ohne neues Laden aus", "[player][cues][preview]") {
    Rig rig;
    REQUIRE(rig.player.setCues({cue("Eins"), cue("Zwei"), cue("Drei")}).ok());
    rig.player.setCuePreview(true);
    REQUIRE(rig.player.cuesStart().ok());
    rig.at(0.1);
    rig.at(0.2);
    CHECK(rig.player.liveStatus().armed == 1);  // Cue 2 = Look "Zwei"

    rig.player.cueGo();
    rig.at(0.3);
    CHECK(rig.player.cueStatus().current == 1);
    CHECK(rig.player.liveStatus().fading);
    CHECK(rig.player.liveStatus().incoming == 1);

    rig.at(0.4);
    CHECK(rig.player.liveStatus().fading);      // während der Überblendung wird nichts Neues geladen:
    CHECK(rig.player.liveStatus().incoming == 1);  // sie läuft ungestört zu Cue 2
    rig.at(2.0);
    rig.at(2.1);
    CHECK_FALSE(rig.player.liveStatus().fading);
    CHECK(rig.player.liveStatus().current == 1);
    CHECK(rig.player.liveStatus().armed == 2);  // jetzt ist Cue 3 der nächste
    CHECK(rig.player.cueError() == std::nullopt);
}

TEST_CASE("Cue-Vorschau: ein vorgemerkter Cue wird vorgeladen, am Ende der Liste bleibt es stehen", "[player][cues][preview]") {
    Rig rig;
    REQUIRE(rig.player.setCues({cue("Eins"), cue("Zwei"), cue("Drei")}).ok());
    rig.player.setCuePreview(true);
    REQUIRE(rig.player.cuesStart().ok());
    rig.at(0.1);
    rig.at(0.2);
    REQUIRE(rig.player.cueSetNext(2).ok());
    rig.at(0.3);
    rig.at(0.4);
    CHECK(rig.player.liveStatus().armed == 2);  // der vorgemerkte Cue 3

    rig.player.cueGo();
    rig.at(0.5);
    rig.at(2.0);
    rig.at(2.1);
    CHECK(rig.player.cueStatus().current == 2);
    CHECK(rig.player.cueStatus().next == -1);   // Ende der Liste
    CHECK_FALSE(rig.player.liveStatus().fading);
}

TEST_CASE("Cue-Vorschau: ein Delay oder die Fader-Überblendung werden nicht unterbrochen", "[player][cues][preview]") {
    Rig rig;
    REQUIRE(rig.player.setCues({cue("Eins"), cue("Zwei", 1.0), cue("Drei")}).ok());
    rig.player.setCuePreview(true);
    REQUIRE(rig.player.cuesStart().ok());
    rig.at(0.1);
    rig.at(0.2);
    CHECK(rig.player.liveStatus().armed == 1);
    rig.player.cueGo();
    rig.at(0.3);
    CHECK(rig.player.cueStatus().pending == 1);  // Delay läuft: das Deck bleibt bei Cue 2
    rig.at(0.6);
    CHECK(rig.player.liveStatus().armed == 1);
    rig.at(1.5);
    rig.at(1.6);
    CHECK(rig.player.liveStatus().fading);
    CHECK(rig.player.liveStatus().incoming == 1);

    // Der Fader blendet von Hand zum nächsten Cue: danach bleibt dessen Look vorgeladen, ohne ihn neu zu laden
    rig.at(4.0);
    rig.at(4.1);
    REQUIRE(rig.player.cueFader(0.5).ok());
    rig.at(4.2);
    CHECK(rig.player.cueStatus().manual == 2);
    CHECK(rig.player.liveStatus().manual);
    REQUIRE(rig.player.cueFader(0.0).ok());
    rig.at(4.3);
    rig.at(4.4);
    CHECK(rig.player.cueStatus().current == 1);
    CHECK(rig.player.liveStatus().armed == 2);
    CHECK_FALSE(rig.player.liveStatus().fading);
}

TEST_CASE("Cue-Vorschau: Bearbeiten der Liste lädt den neuen nächsten Cue", "[player][cues][preview]") {
    Rig rig;
    REQUIRE(rig.player.setCues({cue("Eins"), cue("Zwei"), cue("Drei")}).ok());
    rig.player.setCuePreview(true);
    REQUIRE(rig.player.cuesStart().ok());
    rig.at(0.1);
    rig.at(0.2);
    CHECK(rig.player.liveStatus().armed == 1);
    REQUIRE(rig.player.setCues({cue("Eins"), cue("Drei"), cue("Zwei")}, {0, 2, 1}).ok());
    rig.at(0.3);
    rig.at(0.4);
    CHECK(rig.player.liveStatus().armed == 2);  // der nächste Cue (Position 2) zeigt jetzt "Drei"
}

TEST_CASE("Cue-Vorschau: Standbild des Looks je Cue", "[player][cues][preview][thumbnail]") {
    Rig rig;
    REQUIRE(rig.player.step().ok());
    REQUIRE(rig.player.saveLook("Mit Bild", 1.0).ok());  // nimmt das Standbild des laufenden Bildes auf
    REQUIRE(rig.player.setCues({cue("Eins"), cue("Mit Bild"), Cue{}}).ok());
    CHECK(rig.player.cueThumbnail(0) == nullptr);   // "Eins" hat kein Standbild (nicht gespeichert)
    REQUIRE(rig.player.cueThumbnail(1) != nullptr);
    CHECK(rig.player.cueThumbnail(1)->width > 0);
    CHECK(rig.player.cueThumbnail(2) == nullptr);   // Schwarz
    CHECK(rig.player.cueThumbnail(-1) == nullptr);
    CHECK(rig.player.cueThumbnail(3) == nullptr);
}
