// Lernbare Bedienelemente der Cuelist (Cuelist-Schritt 4, docs/entwurf-cuelist.md): GO− als eigene Funktion der
// Live-Belegung, und der Überblend-Regler wirkt bei laufender Cuelist als Cue-Fader (Player::cueFader). Warum eigene Datei:
// midi_live_test.cpp und live_bindings_test.cpp sind schon voll; hier steht nur, was die Cuelist an der Belegung ändert.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../midi/fake_midi.hpp"
#include "fake_gpu_device.hpp"
#include "recording_sink.hpp"
#include "whitehole/nodes/builtin_library.hpp"
#include "whitehole/runtime/gated_sink.hpp"
#include "whitehole/runtime/live_bindings.hpp"
#include "whitehole/runtime/midi_live.hpp"
#include "whitehole/runtime/player.hpp"

using namespace whitehole;
using Catch::Approx;
using input::DmxProtocol;
using runtime::LiveFunction;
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

look Zwei fade 0.5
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

constexpr int kBackNote = 84;  // eine Seitentaste des APC mini, die das Profil nicht belegt (84 = Seitentaste 3)

std::vector<project::Cue> threeCues(double fade = 1.0) {
    std::vector<project::Cue> cues;
    for (const char* look : {"Eins", "Zwei", "Drei"}) {
        project::Cue cue;
        cue.name = look;
        cue.look = look;
        cue.fade = fade;
        cues.push_back(cue);
    }
    return cues;
}

struct Rig {
    std::unique_ptr<nodes::BuiltinLibrary> library = nodes::BuiltinLibrary::create().value();
    FakeGpuDevice device;
    RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{&device, *library, gate};
    midi::testing::FakeMidiOutput output;
    runtime::MidiLiveController controller{player, library->midi};
    double clock{0.0};

    explicit Rig(double fade = 1.0) {
        REQUIRE(player.loadText(kProject).ok());
        player.setLiveClock([this] { return clock; });
        REQUIRE(player.start().ok());
        REQUIRE(output.open("Fake Ausgang 20:1").ok());
        controller.setOutput(&output);
        controller.setDmxStore(library->dmx);
        runtime::LiveBindings bindings;
        bindings.midiOf(LiveFunction::Back) = runtime::MidiBinding{0, kBackNote};
        controller.setBindings(bindings);
        REQUIRE(player.setCues(threeCues(fade)).ok());
    }
    void startCues() {
        REQUIRE(player.startLive(0).ok());
        REQUIRE(player.cuesStart().ok());
        REQUIRE(player.step().ok());
    }
    runtime::MidiLiveResult frame(double at) {
        clock = at;
        const runtime::MidiLiveResult result = controller.step({});
        REQUIRE(player.step().ok());
        return result;
    }
    void key(int note) { library->midi->apply(midi::noteOn(0, static_cast<std::uint8_t>(note), 127)); }
    void fader(int value) { library->midi->apply(midi::controlChange(0, 49, static_cast<std::uint8_t>(value))); }
    std::map<int, int> leds() const {
        std::map<int, int> state;
        for (const midi::MidiMessage& m : output.sent) {
            state[m.data1] = m.data2;
        }
        return state;
    }
};

}  // namespace

TEST_CASE("Belegung: GO− ist eine Taste ohne Profil-Belegung, Textzeilen hin und zurück", "[live][bindings][cues]") {
    const midi::LiveProfile profile = midi::builtinLiveProfiles().front();
    CHECK(runtime::isButton(LiveFunction::Back));
    CHECK(runtime::hasDmxBinding(LiveFunction::Back));
    CHECK(runtime::profileBinding(profile, LiveFunction::Back).number == -1);

    runtime::LiveBindings bindings;
    bindings.midiOf(LiveFunction::Back) = runtime::MidiBinding{2, 61};
    bindings.dmxOf(LiveFunction::Back) = input::DmxAddress{DmxProtocol::Sacn, 4, 9};
    const std::vector<std::string> lines = runtime::serializeBindings(bindings);
    CHECK(lines == std::vector<std::string>{"back midi 2 61", "back dmx sacn 4 9"});
    CHECK(runtime::parseBindings(lines) == bindings);
    CHECK(runtime::effectiveMidi(bindings, profile, LiveFunction::Back) == runtime::MidiBinding{2, 61});
}

TEST_CASE("Cuelist-Bedienung: GO− per MIDI geht einen Cue zurück, nur bei laufender Cuelist", "[midi][midi_live][cues]") {
    Rig rig{0.0};
    REQUIRE(rig.player.startLive(0).ok());
    REQUIRE(rig.player.step().ok());
    rig.key(kBackNote);  // ohne laufende Cuelist: nichts, auch kein Fehler
    const runtime::MidiLiveResult idle = rig.frame(0.1);
    CHECK_FALSE(idle.error.has_value());

    REQUIRE(rig.player.cuesStart().ok());
    rig.frame(0.2);
    rig.key(82);  // GO -> Cue 2
    rig.frame(0.3);
    CHECK(rig.player.cueStatus().current == 1);
    rig.key(kBackNote);
    rig.frame(0.4);
    CHECK(rig.player.cueStatus().current == 0);
    rig.key(kBackNote);  // vor dem ersten Cue: gemeldet, sonst nichts
    CHECK(rig.frame(0.5).error.has_value());
    CHECK(rig.player.cueStatus().current == 0);
}

TEST_CASE("Cuelist-Bedienung: GO− per DMX löst bei steigender Flanke aus", "[dmx][midi_live][cues]") {
    Rig rig{0.0};
    runtime::LiveBindings bindings = rig.controller.bindings();
    bindings.dmxOf(LiveFunction::Back) = input::DmxAddress{DmxProtocol::ArtNet, 2, 1};
    rig.controller.setBindings(bindings);
    rig.startCues();
    rig.key(82);
    rig.frame(0.1);
    CHECK(rig.player.cueStatus().current == 1);
    rig.library->dmx->write(DmxProtocol::ArtNet, 2, std::vector<std::uint8_t>{255});  // erster Wert: löst nichts aus
    rig.frame(0.2);
    CHECK(rig.player.cueStatus().current == 1);
    rig.library->dmx->write(DmxProtocol::ArtNet, 2, std::vector<std::uint8_t>{0});
    rig.frame(0.3);
    rig.library->dmx->write(DmxProtocol::ArtNet, 2, std::vector<std::uint8_t>{200});
    rig.frame(0.4);
    CHECK(rig.player.cueStatus().current == 0);
}

TEST_CASE("Cuelist-Bedienung: die GO−-Taste leuchtet, solange es einen Cue davor gibt", "[midi][midi_live][cues]") {
    Rig rig{0.0};
    rig.startCues();
    rig.frame(0.1);
    CHECK(rig.leds()[kBackNote] == 0);  // Cue 1: davor ist nichts
    rig.key(82);
    rig.frame(0.2);
    rig.frame(0.3);
    CHECK(rig.leds()[kBackNote] == 1);
    rig.key(kBackNote);
    rig.frame(0.4);
    rig.frame(0.5);
    CHECK(rig.leds()[kBackNote] == 0);
}

TEST_CASE("Cuelist-Bedienung: der Überblend-Regler ist bei laufender Cuelist der Cue-Fader", "[midi][midi_live][cues][fader]") {
    Rig rig{2.0};
    rig.startCues();
    rig.fader(0);
    rig.frame(0.1);
    CHECK_FALSE(rig.player.cueFaderLatched());
    CHECK(rig.player.cueFaderPosition() == Approx(0.0));

    rig.fader(64);  // halb: Cue 2 wird von Hand eingeblendet
    rig.frame(0.2);
    CHECK(rig.player.cueStatus().manual == 1);
    CHECK(rig.player.liveStatus().manual);
    CHECK(rig.player.liveStatus().progress == Approx(64.0 / 127.0));
    CHECK(rig.player.cueStatus().current == 0);

    rig.fader(127);  // oben: Cue 2 ist aktuell, der Fader muss erst zurück
    rig.frame(0.3);
    CHECK(rig.player.cueStatus().current == 1);
    CHECK(rig.player.cueFaderLatched());
    rig.fader(40);
    rig.frame(0.4);
    CHECK(rig.player.cueStatus().manual == -1);  // gesperrt: kein Sprung zu Cue 3
    rig.fader(0);
    rig.frame(0.5);
    CHECK_FALSE(rig.player.cueFaderLatched());
    rig.fader(50);
    rig.frame(0.6);
    CHECK(rig.player.cueStatus().manual == 2);  // jetzt zu Cue 3
}

TEST_CASE("Cuelist-Bedienung: ein Regler, der beim Start schon oben steht, muss erst zurück", "[midi][midi_live][cues][fader]") {
    Rig rig{2.0};
    rig.fader(90);  // Cuelist läuft noch nicht (auch kein Live-Modus): die Stellung wird nur gemerkt
    rig.frame(0.0);
    CHECK(rig.player.cueFaderPosition() == Approx(90.0 / 127.0));
    rig.startCues();
    rig.frame(0.1);
    CHECK(rig.player.cueFaderLatched());
    rig.fader(100);
    rig.frame(0.2);
    CHECK(rig.player.cueStatus().manual == -1);  // nichts springt
    rig.fader(1);                                // unter der Schwelle gilt als unten
    rig.frame(0.3);
    CHECK_FALSE(rig.player.cueFaderLatched());
}

TEST_CASE("Cuelist-Bedienung: ohne Cuelist bleibt der Überblend-Regler die manuelle Überblendung der Looks",
          "[midi][midi_live][cues][fader]") {
    Rig rig;
    REQUIRE(rig.player.startLive(0).ok());
    REQUIRE(rig.player.step().ok());
    REQUIRE(rig.player.liveArm(1).ok());
    rig.fader(1);  // unten: Mitnahme
    rig.frame(0.1);
    rig.fader(64);
    rig.frame(0.2);
    CHECK(rig.player.liveStatus().manual);
    CHECK(rig.player.cueStatus().manual == -1);
}
