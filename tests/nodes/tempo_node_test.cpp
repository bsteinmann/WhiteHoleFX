// Node "Tempo" (wh.value.tempo): liest die gemeinsame Tempo-Uhr; zwei Nodes (z. B. in zwei Looks) sehen denselben Stand,
// und ein neu angelegter Node kennt das Tempo sofort, statt von vorn zu zählen.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include "builtin_lab.hpp"

using namespace whitehole;
using Catch::Approx;
using whitehole::test::Lab;

TEST_CASE("Tempo-Node: BPM, Beat, Phase und Zähler aus der gemeinsamen Uhr", "[nodes][tempo]") {
    Lab lab;
    lab.tempo->setFixedBpm(60.0);
    lab.tempo->setSource(values::TempoClock::Source::Fixed);
    const NodeId first = lab.add("wh.value.tempo");
    lab.feed(first, "phase");
    lab.tempo->update(5.0);
    lab.run(0.0);
    CHECK(lab.number(first, "bpm") == Approx(60.0));
    CHECK(std::get<bool>(*lab.store.value(first, "beat")));

    lab.tempo->update(5.5);
    lab.run(0.5);
    CHECK(lab.number(first, "phase") == Approx(0.5));
    CHECK_FALSE(std::get<bool>(*lab.store.value(first, "beat")));
    CHECK(lab.number(first, "pulse") == Approx(std::exp(-0.5 / 0.25)));

    // Ein später angelegter Node (ein neuer Look) zählt nicht von vorn: derselbe Stand wie der erste
    const NodeId second = lab.add("wh.value.tempo");
    lab.feed(second, "count");
    lab.tempo->update(7.25);
    lab.run(2.25);
    CHECK(std::get<std::int64_t>(*lab.store.value(second, "count")) == 2);
    CHECK(lab.number(second, "phase") == Approx(lab.number(first, "phase")));
    CHECK(lab.number(second, "phase") == Approx(0.25));
}

TEST_CASE("Globales Tempo: Clock folgt Phase und Zähler der gemeinsamen Uhr", "[nodes][tempo]") {
    Lab lab;
    lab.tempo->setFixedBpm(60.0);
    lab.tempo->setSource(values::TempoClock::Source::Fixed);
    const NodeId clock = lab.add("wh.value.clock");
    lab.set(clock, "globalTempo", true);
    lab.set(clock, "ratio", std::int64_t{4});  // 2x: zwei Ticks je Beat
    lab.set(clock, "bpm", 300.0);              // zählt mit globalem Tempo nicht
    lab.feed(clock, "phase");
    lab.tempo->update(0.0);
    lab.run(0.0);
    CHECK_FALSE(std::get<bool>(*lab.store.value(clock, "tick")));  // der erste Blick ist kein Tick
    lab.tempo->update(0.25);
    lab.run(0.25);
    CHECK(lab.number(clock, "phase") == Approx(0.5));
    lab.tempo->update(0.5);
    lab.run(0.5);
    CHECK(std::get<bool>(*lab.store.value(clock, "tick")));
    CHECK(std::get<std::int64_t>(*lab.store.value(clock, "count")) == 1);

    // Ein zweiter Clock (z. B. in einem später geladenen Look) steht sofort an derselben Stelle
    const NodeId other = lab.add("wh.value.clock");
    lab.set(other, "globalTempo", true);
    lab.set(other, "ratio", std::int64_t{4});
    lab.feed(other, "phase");
    lab.tempo->update(1.6);
    lab.run(1.6);
    CHECK(lab.number(other, "phase") == Approx(lab.number(clock, "phase")));
    CHECK(std::get<std::int64_t>(*lab.store.value(other, "count")) == 3);

    // Running aus hält an
    lab.set(clock, "running", false);
    lab.tempo->update(2.6);
    lab.run(2.6);
    CHECK(std::get<std::int64_t>(*lab.store.value(clock, "count")) == 3);
    CHECK_FALSE(std::get<bool>(*lab.store.value(clock, "tick")));
}

TEST_CASE("Globales Tempo: Beat liefert die gemeinsame Uhr, Shot nimmt ihre Schlaglänge", "[nodes][tempo]") {
    Lab lab;
    lab.tempo->setFixedBpm(120.0);
    lab.tempo->setSource(values::TempoClock::Source::Fixed);
    const NodeId beat = lab.add("wh.value.audiolevel");
    lab.set(beat, "band", std::int64_t{4});  // Quelle "Beat"
    lab.set(beat, "globalTempo", true);
    lab.feed(beat, "phase");
    const NodeId shot = lab.add("wh.value.shot");
    lab.set(shot, "globalTempo", true);
    lab.set(shot, "bpm", 30.0);  // zählt mit globalem Tempo nicht
    lab.feed(shot, "progress");
    lab.tempo->update(0.0);
    lab.run(0.0);
    lab.tempo->update(0.125);
    lab.run(0.125, 0.125);
    CHECK(lab.number(beat, "bpm") == Approx(120.0));
    CHECK(lab.number(beat, "phase") == Approx(0.25));
    CHECK(std::get<bool>(*lab.store.value(beat, "present")));

    lab.set(shot, "trigger", true);  // ein Durchlauf = 1 Beat = 0,5 s bei 120 BPM
    lab.tempo->update(0.25);
    lab.run(0.25, 0.125);
    lab.tempo->update(0.5);
    lab.run(0.5, 0.25);
    CHECK(lab.number(shot, "progress") == Approx(0.5));

    // Ohne die Option bleibt alles wie bisher: der Shot nimmt `bpm`
    lab.set(shot, "globalTempo", false);
    lab.set(shot, "trigger", false);
    lab.run(0.6, 0.1);
    lab.set(shot, "trigger", true);
    lab.run(0.7, 0.1);
    lab.run(1.2, 0.5);
    CHECK(lab.number(shot, "progress") == Approx(0.25));  // 0,5 s von 2 s (30 BPM)
}

TEST_CASE("Tempo-Node: Quelle \"Eigenes Tempo\" tippt unabhängig von der gemeinsamen Uhr", "[nodes][tempo]") {
    Lab lab;
    lab.tempo->setFixedBpm(60.0);  // die gemeinsame Uhr läuft mit 60 BPM, der eigene Takt soll davon nichts merken
    lab.tempo->setSource(values::TempoClock::Source::Fixed);
    const NodeId node = lab.add("wh.value.tempo");
    lab.feed(node, "count");
    lab.set(node, "source", std::int64_t{1});
    const auto tap = [&](double at) {
        lab.set(node, "tap", true);
        lab.tempo->update(at);
        lab.run(at, 0.01);
        lab.set(node, "tap", false);
        lab.tempo->update(at + 0.05);
        lab.run(at + 0.05, 0.05);
    };
    lab.run(0.0, 0.01);
    CHECK(lab.number(node, "bpm") == 0.0);  // noch kein Tipp: kein Tempo
    tap(1.0);
    tap(1.5);
    tap(2.0);
    tap(2.5);
    CHECK(lab.number(node, "bpm") == Approx(120.0).margin(0.5));
    CHECK(std::get<std::int64_t>(*lab.store.value(node, "count")) >= 4);  // jeder Tipp ist ein Schlag

    lab.set(node, "manualBpm", 90.0);  // fester Wert hat Vorrang vor dem Getippten
    lab.run(2.7, 0.1);
    CHECK(lab.number(node, "bpm") == 90.0);

    lab.set(node, "source", std::int64_t{0});  // zurück auf die gemeinsame Uhr
    lab.tempo->update(3.0);
    lab.run(3.0, 0.1);
    CHECK(lab.number(node, "bpm") == Approx(60.0));
}

TEST_CASE("Die Nodes Tap Tempo und Beat gibt es nicht mehr, der Tempo-Node und der Audio Analyzer schon", "[nodes][tempo]") {
    Lab lab;
    CHECK(lab.registry->find("wh.value.tap") == nullptr);
    CHECK(lab.registry->find("wh.value.beat") == nullptr);
    const graph::NodeDescriptor* tempo = lab.registry->find("wh.value.tempo");
    REQUIRE(tempo != nullptr);
    CHECK_FALSE(tempo->hiddenInPalette);
    CHECK(lab.registry->find("wh.value.audiolevel") != nullptr);  // Audio Analyzer (früher Audio Trigger)
    CHECK(lab.registry->find("wh.value.onset") == nullptr);
}

TEST_CASE("Tempo-Node: Count until zählt die Beats 1 bis N und beginnt dann von vorn", "[nodes][tempo]") {
    Lab lab;
    lab.tempo->setFixedBpm(60.0);
    lab.tempo->setSource(values::TempoClock::Source::Fixed);
    const NodeId node = lab.add("wh.value.tempo");
    lab.feed(node, "count");
    lab.set(node, "countUntil", std::int64_t{4});
    lab.tempo->update(0.0);
    std::vector<std::int64_t> counts;
    for (int beat = 1; beat <= 6; ++beat) {
        lab.tempo->update(static_cast<double>(beat) + 0.1);
        lab.run(static_cast<double>(beat) + 0.1);
        counts.push_back(std::get<std::int64_t>(*lab.store.value(node, "count")));
    }
    CHECK(counts == std::vector<std::int64_t>{2, 3, 4, 1, 2, 3});  // beim sechsten Beat-Wechsel: der wievielte von 4
}
