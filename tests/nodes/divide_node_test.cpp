// Divide und der Sequencer-Parameter `every`: nur jeder N-te Treffer löst aus bzw. schaltet weiter.
//
// Warum es diese Datei gibt: sequence_nodes_test.cpp ist schon lang; die neue Funktion "jeder N-te Hit" bekommt ihre
// eigene Datei. Gezählt wird in ganzen Frames; ein Treffer ist ein Aus-Ein-Wechsel an `trigger` bzw. `advance`.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <variant>
#include <vector>

#include "builtin_lab.hpp"

using namespace whitehole;
using whitehole::test::Lab;

namespace {

bool flag(const Lab& lab, NodeId node, const char* port) {
    const auto value = lab.store.value(node, port);
    REQUIRE(value.has_value());
    return std::get<bool>(*value);
}

std::int64_t whole(const Lab& lab, NodeId node, const char* port) {
    const auto value = lab.store.value(node, port);
    REQUIRE(value.has_value());
    return std::get<std::int64_t>(*value);
}

/// Ein Treffer: erst aus, dann an, ein Frame je Zustand; danach zeigt der Store den Frame "an".
void hit(Lab& lab, NodeId node, const char* key = "trigger") {
    lab.set(node, key, false);
    lab.run(0.0, 0.125);
    lab.set(node, key, true);
    lab.run(0.0, 0.125);
}

}  // namespace

TEST_CASE("Divide: jeder dritte Treffer löst aus, position zählt 1..N", "[divide]") {
    Lab lab;
    const NodeId divide = lab.add("wh.value.divide");
    lab.feed(divide, "position");
    lab.set(divide, "every", std::int64_t{3});

    const std::vector<bool> fired{false, false, true, false, false, true, false};
    const std::vector<std::int64_t> position{1, 2, 3, 1, 2, 3, 1};
    for (std::size_t i = 0; i < fired.size(); ++i) {
        hit(lab, divide);
        CHECK(flag(lab, divide, "out") == fired[i]);
        CHECK(whole(lab, divide, "position") == position[i]);
    }
    lab.set(divide, "trigger", true);
    lab.run(0.0, 0.125);  // Signal bleibt an: kein weiterer Treffer
    CHECK_FALSE(flag(lab, divide, "out"));
}

TEST_CASE("Divide: offset verschiebt, welcher Treffer im Zyklus auslöst", "[divide]") {
    Lab lab;
    const NodeId divide = lab.add("wh.value.divide");
    lab.feed(divide, "position");
    lab.set(divide, "every", std::int64_t{4});
    lab.set(divide, "offset", std::int64_t{1});

    std::vector<int> firedAt;
    for (int i = 1; i <= 8; ++i) {
        hit(lab, divide);
        if (flag(lab, divide, "out")) {
            firedAt.push_back(i);
            CHECK(whole(lab, divide, "position") == 4);
        }
    }
    CHECK(firedAt == std::vector<int>{3, 7});
}

TEST_CASE("Divide: reset beginnt das Zählen von vorn, every 1 gibt jeden Treffer weiter", "[divide]") {
    Lab lab;
    const NodeId divide = lab.add("wh.value.divide");
    lab.feed(divide, "position");
    lab.set(divide, "every", std::int64_t{3});
    hit(lab, divide);
    hit(lab, divide);
    CHECK(whole(lab, divide, "position") == 2);
    hit(lab, divide, "reset");
    CHECK(whole(lab, divide, "position") == 0);
    CHECK_FALSE(flag(lab, divide, "out"));
    lab.set(divide, "reset", false);
    hit(lab, divide);
    CHECK(whole(lab, divide, "position") == 1);

    lab.set(divide, "every", std::int64_t{1});
    for (int i = 0; i < 3; ++i) {
        hit(lab, divide);
        CHECK(flag(lab, divide, "out"));
    }
}

TEST_CASE("Divide: ein beim Start schon anliegender Trigger zählt als Treffer", "[divide]") {
    Lab lab;
    const NodeId divide = lab.add("wh.value.divide");
    lab.feed(divide, "position");
    lab.set(divide, "every", std::int64_t{1});
    lab.set(divide, "trigger", true);
    lab.run(0.0, 0.125);
    CHECK(flag(lab, divide, "out"));
}

TEST_CASE("Divide: wird every im Betrieb verkleinert, löst der nächste Treffer aus", "[divide]") {
    Lab lab;
    const NodeId divide = lab.add("wh.value.divide");
    lab.feed(divide, "position");
    lab.set(divide, "every", std::int64_t{8});
    hit(lab, divide);
    hit(lab, divide);
    hit(lab, divide);
    lab.set(divide, "every", std::int64_t{2});
    hit(lab, divide);  // 4. Treffer, vierter ist gerade
    CHECK(flag(lab, divide, "out"));
}

TEST_CASE("Sequencer: every schaltet nur bei jedem N-ten Treffer weiter, reset zählt neu", "[divide][sequencer]") {
    Lab lab;
    const NodeId seq = lab.add("wh.value.sequencer");
    lab.feed(seq, "step");
    lab.set(seq, "steps", std::int64_t{4});
    lab.set(seq, "every", std::int64_t{2});
    lab.run(0.0, 0.125);
    CHECK(whole(lab, seq, "step") == 0);

    hit(lab, seq, "advance");
    CHECK(whole(lab, seq, "step") == 0);
    CHECK_FALSE(flag(lab, seq, "trigger"));
    hit(lab, seq, "advance");
    CHECK(whole(lab, seq, "step") == 1);
    CHECK(flag(lab, seq, "trigger"));
    hit(lab, seq, "advance");
    CHECK(whole(lab, seq, "step") == 1);
    hit(lab, seq, "reset");  // zurück auf Schritt 1, halb gezählter Treffer verfällt
    CHECK(whole(lab, seq, "step") == 0);
    lab.set(seq, "reset", false);
    hit(lab, seq, "advance");
    CHECK(whole(lab, seq, "step") == 0);
    hit(lab, seq, "advance");
    CHECK(whole(lab, seq, "step") == 1);

    lab.set(seq, "every", std::int64_t{1});  // Vorgabe: jeder Treffer
    hit(lab, seq, "advance");
    CHECK(whole(lab, seq, "step") == 2);
}
