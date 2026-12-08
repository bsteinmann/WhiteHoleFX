// Tests des Cuelist-Ablaufs (Issue #21): Auslöser, Delay und Fade, Flanken, Tasten, GO.
#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <vector>

#include "whitehole/runtime/cue_runner.hpp"

using namespace whitehole;
using project::Cue;
using project::CueTrigger;
using runtime::CueEvents;
using runtime::CueRunner;

namespace {

Cue cue(CueTrigger trigger, double delay = 0.0, double fade = 1.0) {
    Cue c;
    c.look = "L";
    c.trigger = trigger;
    c.delay = delay;
    c.fade = fade;
    return c;
}

CueEvents none() { return {}; }

CueEvents go() {
    CueEvents e;
    e.go = true;
    return e;
}

}  // namespace

TEST_CASE("Cuelist: GO schaltet Cue für Cue weiter, am Ende ist Schluss", "[cue_runner]") {
    CueRunner runner;
    runner.load({cue(CueTrigger::Go), cue(CueTrigger::Go), cue(CueTrigger::Go)});
    CHECK_FALSE(runner.running());
    CHECK_FALSE(runner.update(0.0, go()).has_value());  // angehalten: nichts

    REQUIRE(runner.start(0.0));
    CHECK(runner.status(0.0).current == 0);
    CHECK(runner.status(0.0).next == 1);
    CHECK_FALSE(runner.update(0.1, none()).has_value());  // GO-Cue wartet

    CHECK(runner.update(1.0, go()) == 1);
    CHECK(runner.status(1.0).current == 1);
    CHECK(runner.update(2.0, go()) == 2);
    CHECK(runner.status(2.0).next == -1);
    CHECK_FALSE(runner.update(3.0, go()).has_value());  // nach dem letzten Cue kommt nichts mehr
}

TEST_CASE("Cuelist: Delay verzögert den Beginn der Überblendung", "[cue_runner]") {
    CueRunner runner;
    runner.load({cue(CueTrigger::Go), cue(CueTrigger::Go, 2.0, 3.0)});
    runner.start(0.0);
    CHECK_FALSE(runner.update(10.0, go()).has_value());  // ausgelöst, Delay läuft
    CHECK(runner.status(10.0).pending == 1);
    CHECK(runner.status(10.5).pendingSeconds == 1.5);
    CHECK_FALSE(runner.update(11.9, none()).has_value());
    CHECK(runner.update(12.0, none()) == 1);              // jetzt beginnt die Überblendung
    CHECK(runner.status(12.0).pending == -1);
    CHECK(runner.status(13.5).fading);
    CHECK(runner.status(13.5).fadeProgress == 0.5);
    CHECK_FALSE(runner.status(15.5).fading);
}

TEST_CASE("Cuelist: Time folgt nach dem Ende der vorigen Überblendung", "[cue_runner]") {
    Cue timed = cue(CueTrigger::Time, 0.0, 1.0);
    timed.time = 4.0;
    CueRunner runner;
    Cue first = cue(CueTrigger::Go, 0.0, 0.0);
    runner.load({first, cue(CueTrigger::Go, 0.0, 2.0), timed});
    runner.start(0.0);
    CHECK(runner.update(5.0, go()) == 1);                 // Überblendung 5..7
    CHECK_FALSE(runner.update(10.9, none()).has_value());  // 7 + 4 = 11
    CHECK(runner.update(11.0, none()) == 2);
}

TEST_CASE("Cuelist: Time mit 0 Sekunden läuft hintereinander durch", "[cue_runner]") {
    CueRunner runner;
    Cue a = cue(CueTrigger::Time, 0.0, 0.0);
    a.time = 0.0;
    runner.load({cue(CueTrigger::Go), a, a, a});
    runner.start(0.0);
    CHECK(runner.update(0.0, none()) == 1);  // ein Cue je Aufruf
    CHECK(runner.update(0.1, none()) == 2);
    CHECK(runner.update(0.2, none()) == 3);
    CHECK_FALSE(runner.update(0.3, none()).has_value());
}

TEST_CASE("Cuelist: Tasten springen zu ihrem Cue, auch rückwärts, Groß/Klein egal", "[cue_runner]") {
    Cue k1 = cue(CueTrigger::Key);
    k1.key = "F5";
    Cue k2 = cue(CueTrigger::Key);
    k2.key = "a";
    CueRunner runner;
    runner.load({cue(CueTrigger::Go), k1, cue(CueTrigger::Go), k2});
    runner.start(0.0);
    CueEvents e;
    e.keys = {"A"};
    CHECK(runner.update(1.0, e) == 3);  // vor und über Cue 1 und 2 hinweg
    CHECK(runner.status(1.0).next == -1);
    e.keys = {"f5"};
    CHECK(runner.update(2.0, e) == 1);  // zurück
    CHECK(runner.status(2.0).next == 2);
    e.keys = {"X"};  // unbekannte Taste
    CHECK_FALSE(runner.update(3.0, e).has_value());
}

TEST_CASE("Cuelist: DMX löst bei einem Anstieg über die Schwelle aus, nicht bei schon hohem Wert", "[cue_runner]") {
    Cue d = cue(CueTrigger::Dmx);
    d.dmxThreshold = 100;
    CueRunner runner;
    runner.load({cue(CueTrigger::Go), d});
    runner.start(0.0);
    int value = 200;  // der Regler steht schon oben, als der Cue an die Reihe kommt
    CueEvents e;
    e.dmx = [&](const Cue&) -> std::optional<int> { return value; };
    CHECK_FALSE(runner.update(0.1, e).has_value());
    CHECK_FALSE(runner.update(0.2, e).has_value());
    value = 0;
    CHECK_FALSE(runner.update(0.3, e).has_value());
    value = 99;
    CHECK_FALSE(runner.update(0.4, e).has_value());
    value = 100;
    CHECK(runner.update(0.5, e) == 1);
}

TEST_CASE("Cuelist: DMX ohne Signal löst nicht aus", "[cue_runner]") {
    CueRunner runner;
    runner.load({cue(CueTrigger::Go), cue(CueTrigger::Dmx)});
    runner.start(0.0);
    CueEvents e;
    e.dmx = [](const Cue&) -> std::optional<int> { return std::nullopt; };
    CHECK_FALSE(runner.update(0.1, e).has_value());
    CHECK_FALSE(runner.update(0.2, e).has_value());
    CHECK(runner.update(0.3, go()) == 1);  // GO geht immer
}

TEST_CASE("Cuelist: Audio löst beim Beat aus", "[cue_runner]") {
    CueRunner runner;
    runner.load({cue(CueTrigger::Go), cue(CueTrigger::Audio), cue(CueTrigger::Audio)});
    runner.start(0.0);
    CHECK_FALSE(runner.update(0.1, none()).has_value());
    CueEvents beat;
    beat.beat = true;
    CHECK(runner.update(0.2, beat) == 1);
    CHECK(runner.update(0.3, beat) == 2);
}

TEST_CASE("Cuelist: fire springt zu einem Cue, ein neuer Auslöser ersetzt den wartenden", "[cue_runner]") {
    CueRunner runner;
    runner.load({cue(CueTrigger::Go), cue(CueTrigger::Go, 5.0), cue(CueTrigger::Go, 0.0), cue(CueTrigger::Go)});
    CHECK_FALSE(runner.fire(1, 0.0));  // angehalten
    runner.start(0.0);
    CHECK_FALSE(runner.fire(4, 0.0));
    CHECK_FALSE(runner.fire(-1, 0.0));
    CHECK(runner.fire(1, 1.0));  // wartet 5 s
    CHECK(runner.fire(2, 2.0));  // ersetzt ihn, ohne Delay
    CHECK(runner.update(2.0, none()) == 2);
    CHECK_FALSE(runner.update(7.0, none()).has_value());  // Cue 1 wurde ersetzt und kommt nicht mehr
    CHECK(runner.status(7.0).next == 3);
}

TEST_CASE("Cuelist: start ohne Cues und stop", "[cue_runner]") {
    CueRunner runner;
    CHECK_FALSE(runner.start(0.0));
    runner.load({cue(CueTrigger::Go), cue(CueTrigger::Go)});
    REQUIRE(runner.start(0.0));
    runner.stop();
    CHECK_FALSE(runner.running());
    CHECK(runner.status(0.0).current == -1);
    CHECK_FALSE(runner.update(1.0, go()).has_value());
}

namespace {

Cue named(const char* name, CueTrigger trigger = CueTrigger::Go, double delay = 0.0, double fade = 1.0) {
    Cue c = cue(trigger, delay, fade);
    c.name = name;
    return c;
}

CueRunner started(std::vector<Cue> cues) {
    CueRunner runner;
    runner.load(std::move(cues));
    REQUIRE(runner.start(0.0));
    return runner;
}

}  // namespace

TEST_CASE("Cuelist im Lauf umsortieren: aktueller und nächster Cue folgen ihrem Cue", "[cue_runner][edit]") {
    CueRunner runner = started({named("A"), named("B"), named("C"), named("D")});
    REQUIRE(runner.update(1.0, go()) == 1);  // B läuft
    // Neue Reihenfolge: D, C, B, A (origin = alte Indizes)
    runner.replace({named("D"), named("C"), named("B"), named("A")}, {3, 2, 1, 0});
    auto s = runner.status(1.0);
    CHECK(s.current == 2);  // B steht jetzt an Position 2
    CHECK(s.next == 3);     // und sein Nachfolger ist A
    CHECK(runner.cues()[static_cast<std::size_t>(s.next)].name == "A");
}

TEST_CASE("Cuelist im Lauf: Cue davor einfügen und entfernen verschiebt den Zeiger mit", "[cue_runner][edit]") {
    CueRunner runner = started({named("A"), named("B"), named("C")});
    REQUIRE(runner.update(1.0, go()) == 1);  // B läuft
    runner.replace({named("X"), named("A"), named("B"), named("C")}, {-1, 0, 1, 2});  // X neu am Anfang
    CHECK(runner.status(1.0).current == 2);
    CHECK(runner.status(1.0).next == 3);
    runner.replace({named("B"), named("C")}, {2, 3});  // X und A entfernt
    CHECK(runner.status(1.0).current == 0);
    CHECK(runner.status(1.0).next == 1);
}

TEST_CASE("Cuelist im Lauf: wird der aktuelle Cue entfernt, rückt der Nachfolger als nächster nach", "[cue_runner][edit]") {
    CueRunner runner = started({named("A"), named("B"), named("C")});
    REQUIRE(runner.update(1.0, go()) == 1);  // B läuft
    runner.replace({named("A"), named("C")}, {0, 2});
    CHECK(runner.status(1.0).current == 0);  // der davor erhaltene Cue
    CHECK(runner.status(1.0).next == 1);     // C
    CHECK(runner.update(2.0, go()) == 1);
}

TEST_CASE("Cuelist im Lauf: ein wartender Cue folgt seiner Position, ein entfernter fällt weg", "[cue_runner][edit]") {
    CueRunner runner = started({named("A"), named("B", CueTrigger::Go, 2.0)});
    CHECK_FALSE(runner.update(1.0, go()).has_value());  // B wartet im Delay
    runner.replace({named("X"), named("A"), named("B", CueTrigger::Go, 2.0)}, {-1, 0, 1});
    CHECK(runner.status(1.0).pending == 2);
    CHECK(runner.update(3.5, none()) == 2);  // die Wartezeit lief unverändert weiter
    CueRunner removed = started({named("A"), named("B", CueTrigger::Go, 2.0)});
    CHECK_FALSE(removed.update(1.0, go()).has_value());
    removed.replace({named("A")}, {0});
    CHECK(removed.status(1.0).pending == -1);
    CHECK_FALSE(removed.update(9.0, none()).has_value());
}

TEST_CASE("Cuelist: als Nächsten setzen, GO löst ihn aus, der aktuelle läuft weiter", "[cue_runner][next]") {
    CueRunner runner = started({named("A"), named("B"), named("C"), named("D")});
    CHECK_FALSE(runner.setNext(9));
    CHECK(runner.setNext(3));
    CHECK(runner.status(0.5).next == 3);
    CHECK(runner.status(0.5).current == 0);  // A läuft unberührt
    CHECK(runner.update(1.0, go()) == 3);
    CHECK(runner.status(1.0).current == 3);
    CHECK(runner.status(1.0).next == -1);  // D war der letzte
}

TEST_CASE("Cuelist: die Vormerkung gilt nur bis zum nächsten Auslösen", "[cue_runner][next]") {
    CueRunner runner = started({named("A"), named("B"), named("C"), named("D")});
    REQUIRE(runner.setNext(2));
    REQUIRE(runner.fire(1, 1.0));  // Doppelklick auf B verbraucht die Vormerkung
    CHECK(runner.status(1.0).next == 2);  // regulärer Nachfolger von B (zufällig derselbe) ...
    REQUIRE(runner.setNext(0));
    REQUIRE(runner.update(2.0, go()) == 0);
    CHECK(runner.status(2.0).next == 1);  // ... und nach dem Auslösen wieder der Nachfolger
}

TEST_CASE("Cuelist: Vormerkung folgt dem Cue beim Umsortieren", "[cue_runner][next][edit]") {
    CueRunner runner = started({named("A"), named("B"), named("C")});
    REQUIRE(runner.setNext(2));  // C
    runner.replace({named("C"), named("A"), named("B")}, {2, 0, 1});
    CHECK(runner.status(0.0).next == 0);
    runner.replace({named("A"), named("B")}, {1, 2});  // C entfernt: die Vormerkung fällt weg, B ist wieder dran
    CHECK(runner.status(0.0).next == 1);
}

TEST_CASE("Cuelist: Go- löst den Cue davor mit dessen eigener Fadezeit aus", "[cue_runner][back]") {
    CueRunner runner = started({named("A", CueTrigger::Go, 0.0, 4.0), named("B", CueTrigger::Go, 0.0, 1.0)});
    CHECK_FALSE(runner.goBack(0.0));  // erster Cue: nichts davor
    REQUIRE(runner.update(1.0, go()) == 1);
    REQUIRE(runner.goBack(5.0));
    CHECK(runner.update(5.0, none()) == 0);
    const auto s = runner.status(7.0);  // A blendet mit seiner Zeit von 4 s: nach 2 s halb
    CHECK(s.fading);
    CHECK(s.fadeProgress == 0.5);
    CHECK(s.current == 0);
    CHECK(s.next == 1);  // ein weiteres GO geht wieder vorwärts
}

TEST_CASE("Cuelist: Fader von Hand bis zum Ende macht den nächsten Cue aktuell", "[cue_runner][fader]") {
    CueRunner runner = started({named("A"), named("B", CueTrigger::Time), named("C")});
    REQUIRE(runner.beginManual() == 1);
    CHECK(runner.beginManual() == 1);         // derselbe Cue, solange die Überblendung läuft
    CHECK(runner.status(0.0).manual == 1);
    CHECK_FALSE(runner.update(50.0, none()).has_value());  // der Zeit-Auslöser von B wartet, solange von Hand geblendet wird
    runner.completeManual(60.0);
    const auto s = runner.status(60.0);
    CHECK(s.current == 1);
    CHECK(s.next == 2);
    CHECK(s.manual == -1);
    CHECK(s.pending == -1);
}

TEST_CASE("Cuelist: Fader zurück auf 0 lässt den aktuellen Cue stehen", "[cue_runner][fader]") {
    CueRunner runner = started({named("A"), named("B")});
    REQUIRE(runner.beginManual() == 1);
    runner.cancelManual();
    CHECK(runner.status(1.0).current == 0);
    CHECK(runner.status(1.0).next == 1);
    CHECK(runner.status(1.0).manual == -1);
}

TEST_CASE("Cuelist: Fader nicht am Ende der Liste und nicht während eines Delays", "[cue_runner][fader]") {
    CueRunner runner = started({named("A"), named("B", CueTrigger::Go, 2.0)});
    CHECK_FALSE(runner.update(0.5, go()).has_value());  // B wartet im Delay
    CHECK_FALSE(runner.beginManual().has_value());
    REQUIRE(runner.update(3.0, none()) == 1);
    CHECK_FALSE(runner.beginManual().has_value());  // B ist der letzte
    CueRunner stopped;
    stopped.load({named("A"), named("B")});
    CHECK_FALSE(stopped.beginManual().has_value());
}

TEST_CASE("Cuelist: GO übergibt die Überblendung von Hand an die Uhr", "[cue_runner][fader]") {
    CueRunner runner = started({named("A"), named("B", CueTrigger::Go, 5.0, 4.0), named("C")});
    REQUIRE(runner.beginManual() == 1);
    runner.takeOverManual(10.0, 4.0, 0.25);  // ein Viertel war von Hand geschafft: Rest 3 s, kein Delay
    auto s = runner.status(11.0);
    CHECK(s.current == 1);
    CHECK(s.pending == -1);
    CHECK(s.fading);
    CHECK(s.fadeProgress == 0.5);
    CHECK(s.manual == -1);
    CHECK_FALSE(runner.status(13.0).fading);
}

TEST_CASE("Cuelist: andere Auslöser und Löschen beenden die Überblendung von Hand", "[cue_runner][fader]") {
    CueRunner runner = started({named("A"), named("B"), named("C")});
    REQUIRE(runner.beginManual() == 1);
    REQUIRE(runner.fire(2, 1.0));
    CHECK(runner.status(1.0).manual == -1);
    CueRunner edited = started({named("A"), named("B"), named("C")});
    REQUIRE(edited.beginManual() == 1);
    edited.replace({named("B0"), named("A"), named("B"), named("C")}, {-1, 0, 1, 2});
    CHECK(edited.status(0.0).manual == 2);  // folgt seinem Cue
    edited.replace({named("A"), named("C")}, {1, 3});
    CHECK(edited.status(0.0).manual == -1);  // Ziel gelöscht
}
