// Tests der Layout-, Ausgabe- und Einstellungs-Bearbeitung im Player (Grundlage des Layout-Editors).
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <filesystem>

#include "fake_gpu_device.hpp"
#include "recording_sink.hpp"
#include "whitehole/nodes/builtin_library.hpp"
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
node g wh.generator.gradient
end
output g.out
)";

struct Rig {
    std::unique_ptr<nodes::BuiltinLibrary> library = nodes::BuiltinLibrary::create().value();
    FakeGpuDevice device;
    RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{&device, *library, gate};

    Rig() { REQUIRE(player.loadText(kProject).ok()); }

    [[nodiscard]] mapping::FixtureId panel() const { return player.project()->layout.fixtures().front().id; }
    [[nodiscard]] std::size_t fixtures() const { return player.project()->layout.fixtures().size(); }
    [[nodiscard]] std::uint32_t leds() const { return player.status().ledCount; }
};

output::FixturePatch patchOn(std::uint16_t universe, std::uint32_t destination = 0) {
    output::FixturePatch p;
    p.destination = destination;
    p.universe = universe;
    return p;
}

mapping::StripShape strip(std::uint32_t count) {
    mapping::StripShape s;
    s.count = count;
    s.end = Vec3{static_cast<float>(count), 0.0F, 0.0F};
    return s;
}

}  // namespace

TEST_CASE("Layout: Fixture mit Patch hinzufügen", "[player][layout]") {
    Rig rig;
    REQUIRE(rig.leds() == 8);
    const auto id = rig.player.addFixture("Decke", Vec3{0.0F, 5.0F, 0.0F}, strip(30), patchOn(2));
    REQUIRE(id.ok());
    CHECK(rig.fixtures() == 2);
    CHECK(rig.leds() == 38);
    CHECK(rig.player.project()->patches.size() == 2);
    CHECK(rig.player.project()->patches.back().fixture == id.value());
    CHECK(rig.player.modified());
    CHECK(rig.player.image({}).ok());
}

TEST_CASE("Layout: abgelehnte Änderungen lassen alles unverändert", "[player][layout]") {
    Rig rig;
    CHECK(rig.player.addFixture("Panel", Vec3{}, strip(3), patchOn(2)).error().code == ErrorCode::InvalidArgument);  // Name doppelt
    CHECK_FALSE(rig.player.addFixture("", Vec3{}, strip(3), patchOn(2)).ok());                                      // Name leer
    CHECK_FALSE(rig.player.addFixture("Null", Vec3{}, strip(0), patchOn(2)).ok());                                  // Form ungültig
    CHECK_FALSE(rig.player.addFixture("Ziel", Vec3{}, strip(3), patchOn(2, 7)).ok());                               // Ziel 7 gibt es nicht
    CHECK(rig.fixtures() == 1);
    CHECK(rig.leds() == 8);
    CHECK(rig.player.project()->patches.size() == 1);
    CHECK_FALSE(rig.player.canUndo());
    CHECK_FALSE(rig.player.modified());
}

TEST_CASE("Layout: Fixture entfernen löscht seinen Patch, auch das letzte", "[player][layout]") {
    Rig rig;
    const auto deck = rig.player.addFixture("Decke", Vec3{}, strip(30), patchOn(2));
    REQUIRE(deck.ok());
    REQUIRE(rig.player.removeFixture(deck.value()).ok());
    CHECK(rig.fixtures() == 1);
    CHECK(rig.player.project()->patches.size() == 1);

    REQUIRE(rig.player.removeFixture(rig.panel()).ok());  // das letzte: die Bühne ist dann leer
    CHECK(rig.fixtures() == 0);
    CHECK(rig.player.project()->patches.empty());
    CHECK(rig.player.removeFixture(mapping::FixtureId{99}).error().code == ErrorCode::NotFound);
}

TEST_CASE("Layout: umbenennen, verschieben, Form ändern", "[player][layout]") {
    Rig rig;
    const auto id = rig.panel();
    REQUIRE(rig.player.renameFixture(id, "Wand").ok());
    CHECK(rig.player.project()->layout.find(id)->name == "Wand");
    REQUIRE(rig.player.moveFixture(id, Vec3{1.0F, 2.0F, 3.0F}).ok());
    CHECK(rig.player.project()->layout.find(id)->origin == Vec3{1.0F, 2.0F, 3.0F});

    mapping::MatrixShape big;
    big.columns = 16;
    big.rows = 8;
    REQUIRE(rig.player.setFixtureShape(id, big).ok());
    CHECK(rig.leds() == 128);

    mapping::MatrixShape huge;  // 25 Mio. LEDs übersteigen die Obergrenze je Fixture
    huge.columns = 5000;
    huge.rows = 5000;
    CHECK_FALSE(rig.player.setFixtureShape(id, huge).ok());
    CHECK(rig.leds() == 128);

    CHECK_FALSE(rig.player.setFixtureShape(id, strip(0)).ok());
    CHECK(rig.player.renameFixture(id, "").error().code == ErrorCode::InvalidArgument);
    CHECK(rig.player.renameFixture(mapping::FixtureId{99}, "x").error().code == ErrorCode::NotFound);
    CHECK(rig.player.moveFixture(id, Vec3{std::nanf(""), 0.0F, 0.0F}).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("Layout: Patch setzen und entfernen", "[player][layout]") {
    Rig rig;
    const auto deck = rig.player.addFixture("Decke", Vec3{}, strip(30));  // ohne Patch
    REQUIRE(deck.ok());
    CHECK(rig.player.project()->patches.size() == 1);
    REQUIRE(rig.player.setPatch(deck.value(), patchOn(2)).ok());
    CHECK(rig.player.project()->patches.size() == 2);
    auto changed = patchOn(3);
    changed.color.order = output::ColorOrder::GRB;
    REQUIRE(rig.player.setPatch(deck.value(), changed).ok());
    CHECK(rig.player.project()->patches.size() == 2);
    CHECK(rig.player.project()->patches.back().universe == 3);
    CHECK(rig.player.project()->patches.back().color.order == output::ColorOrder::GRB);
    REQUIRE(rig.player.setPatch(deck.value(), std::nullopt).ok());
    CHECK(rig.player.project()->patches.size() == 1);
    CHECK(rig.player.setPatch(rig.panel(), std::nullopt).ok());  // auch der einzige Patch: das Fixture sendet dann nicht
    CHECK(rig.player.setPatch(mapping::FixtureId{99}, patchOn(5)).error().code == ErrorCode::NotFound);
}

TEST_CASE("Layout: Ziele ersetzen", "[player][layout]") {
    Rig rig;
    CHECK_FALSE(rig.player.setDestinations({{"keine-adresse", 0}}).ok());
    CHECK_FALSE(rig.player.setDestinations({}).ok());  // Patch zeigt auf Ziel 0
    CHECK(rig.player.project()->destinations.size() == 1);

    REQUIRE(rig.player.setDestinations({{"10.0.0.5", 0}, {"10.0.0.6", 6454}}).ok());
    CHECK(rig.player.project()->destinations.size() == 2);
    CHECK(rig.player.addFixture("Decke", Vec3{}, strip(30), patchOn(2, 1)).ok());
    CHECK_FALSE(rig.player.setDestinations({{"10.0.0.5", 0}}).ok());  // Ziel 1 wird noch gebraucht
}

TEST_CASE("Layout: suggestPatch wählt das erste freie Universe", "[player][layout]") {
    Rig rig;
    // Panel 4x2 = 8 LEDs auf Universe 1 -> belegt Universe 1, frei ab 2
    CHECK(rig.player.suggestPatch(30).universe == 2);
    const auto deck = rig.player.addFixture("Decke", Vec3{}, strip(400), rig.player.suggestPatch(400));
    REQUIRE(deck.ok());  // Universe 2, 400 LEDs = 3 Universes (2, 3, 4)
    CHECK(rig.player.suggestPatch(10).universe == 5);
    CHECK(rig.player.addFixture("Noch ein Strip", Vec3{}, strip(10), rig.player.suggestPatch(10)).ok());
}

TEST_CASE("Layout: fitPatch legt ein Fixture hinter ein anderes im selben Universe", "[player][layout]") {
    Rig rig;
    // Panel 4x2 = 8 LEDs = Kanal 1..24 auf Universe 1; der einzelne Pixel liegt zuerst auf Universe 2
    const auto pixel = rig.player.addFixture("Pixel", Vec3{}, strip(1), patchOn(2));
    REQUIRE(pixel.ok());
    // Wunsch: Universe 1, Kanal 1 - belegt, also direkt hinter dem Panel (Kanal 25)
    output::FixturePatch wanted = patchOn(1);
    // Ein Patch auf belegten Kanälen ist erlaubt (falscher Patch muss möglich sein), meldet sich aber als Überschneidung
    CHECK(rig.player.patchConflicts().empty());
    REQUIRE(rig.player.setPatch(pixel.value(), wanted).ok());
    REQUIRE(rig.player.patchConflicts().size() == 1);
    CHECK(rig.player.patchConflicts()[0].firstChannel == 1);
    CHECK(rig.player.patchConflicts()[0].lastChannel == 3);
    const output::FixturePatch fitted = rig.player.fitPatch(pixel.value(), wanted);
    CHECK(fitted.channel == 25);
    CHECK(rig.player.setPatch(pixel.value(), fitted).ok());
    CHECK(rig.player.patchConflicts().empty());
    // Ein freier Wunschkanal bleibt, wie er ist
    wanted.channel = 100;
    CHECK(rig.player.fitPatch(pixel.value(), wanted).channel == 100);
}

TEST_CASE("Layout: Einstellungen", "[player][layout]") {
    Rig rig;
    runtime::Player::Settings s;
    s.framesPerSecond = 25.0;
    s.normalize = mapping::NormalizeMode::KeepAspect;
    s.sacnPriority = 150;
    s.sourceName = "Bühne";
    REQUIRE(rig.player.setSettings(s).ok());
    CHECK(rig.player.framesPerSecond() == 25.0);
    CHECK(rig.player.project()->normalize == mapping::NormalizeMode::KeepAspect);
    CHECK(rig.player.project()->sacnPriority == 150);
    CHECK(rig.player.project()->sourceName == "Bühne");

    auto bad = s;
    bad.framesPerSecond = 0.0;
    CHECK_FALSE(rig.player.setSettings(bad).ok());
    bad = s;
    bad.framesPerSecond = 1001.0;
    CHECK_FALSE(rig.player.setSettings(bad).ok());
    bad = s;
    bad.sacnPriority = 201;
    CHECK_FALSE(rig.player.setSettings(bad).ok());
    bad = s;
    bad.sourceName.clear();
    CHECK_FALSE(rig.player.setSettings(bad).ok());
    CHECK(rig.player.framesPerSecond() == 25.0);
}

TEST_CASE("Layout: Rückgängig stellt Layout, Patches und Vorschau wieder her", "[player][layout][undo]") {
    Rig rig;
    REQUIRE(rig.player.addFixture("Decke", Vec3{}, strip(30), patchOn(2)).ok());
    REQUIRE(rig.leds() == 38);
    REQUIRE(rig.player.undo().ok());
    CHECK(rig.fixtures() == 1);
    CHECK(rig.leds() == 8);
    CHECK(rig.player.project()->patches.size() == 1);
    REQUIRE(rig.player.redo().ok());
    CHECK(rig.fixtures() == 2);
    CHECK(rig.leds() == 38);
}

TEST_CASE("Layout: Änderungen im Lauf bauen die Session neu auf", "[player][layout]") {
    Rig rig;
    REQUIRE(rig.player.start().ok());
    REQUIRE(rig.player.step().ok());
    const std::size_t pipelines = rig.device.pipelineDescs().size();
    REQUIRE(rig.player.addFixture("Decke", Vec3{}, strip(30), patchOn(2)).ok());
    REQUIRE(rig.player.step().ok());
    CHECK(rig.player.status().running);
    CHECK(rig.player.status().ledCount == 38);
    CHECK_FALSE(rig.player.status().lastError.has_value());
    CHECK(rig.device.pipelineDescs().size() > pipelines);

    const std::size_t afterAdd = rig.device.pipelineDescs().size();
    REQUIRE(rig.player.undo().ok());
    REQUIRE(rig.player.step().ok());
    CHECK(rig.player.status().running);
    CHECK(rig.device.pipelineDescs().size() > afterAdd);
}

TEST_CASE("Layout: Verschieben und Umbenennen fassen gleichartige Schritte zusammen", "[player][layout][undo]") {
    Rig rig;
    for (int i = 1; i <= 10; ++i) {
        REQUIRE(rig.player.moveFixture(rig.panel(), Vec3{static_cast<float>(i), 0.0F, 0.0F}).ok());
    }
    REQUIRE(rig.player.undo().ok());
    CHECK(rig.player.project()->layout.find(rig.panel())->origin == Vec3{});
    CHECK_FALSE(rig.player.canUndo());
}

TEST_CASE("Layout: Speichern und Laden bewahrt Fixtures, Ziele und Einstellungen", "[player][layout]") {
    Rig rig;
    REQUIRE(rig.player.addFixture("Decke", Vec3{0.0F, 5.0F, 0.0F}, strip(30), patchOn(2)).ok());
    REQUIRE(rig.player.setDestinations({{"10.0.0.5", 0}, {"10.0.0.9", 6454}}).ok());
    runtime::Player::Settings s;
    s.framesPerSecond = 30.0;
    s.sourceName = "Probe";
    REQUIRE(rig.player.setSettings(s).ok());

    const std::string path = (std::filesystem::temp_directory_path() / "whfx_player_layout_test.whfx").string();
    REQUIRE(rig.player.save(path).ok());
    runtime::Player other{&rig.device, *rig.library, rig.gate};
    REQUIRE(other.load(path).ok());
    std::filesystem::remove(path);
    CHECK(other.project()->layout.fixtures().size() == 2);
    CHECK(other.project()->destinations.size() == 2);
    CHECK(other.project()->destinations[1].port == 6454);
    CHECK(other.framesPerSecond() == 30.0);
    CHECK(other.project()->sourceName == "Probe");
    CHECK(other.status().ledCount == 38);
}

TEST_CASE("Layout: Bearbeiten ohne Projekt ist ein Fehler", "[player][layout]") {
    auto library = nodes::BuiltinLibrary::create().value();
    RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{nullptr, *library, gate};
    CHECK_FALSE(player.addFixture("x", Vec3{}, strip(3)).ok());
    CHECK_FALSE(player.removeFixture(mapping::FixtureId{1}).ok());
    CHECK_FALSE(player.renameFixture(mapping::FixtureId{1}, "y").ok());
    CHECK_FALSE(player.moveFixture(mapping::FixtureId{1}, Vec3{}).ok());
    CHECK_FALSE(player.setFixtureShape(mapping::FixtureId{1}, strip(3)).ok());
    CHECK_FALSE(player.setPatch(mapping::FixtureId{1}, std::nullopt).ok());
    CHECK_FALSE(player.setDestinations({}).ok());
    CHECK_FALSE(player.setSettings({}).ok());
}

TEST_CASE("Layout: jedes Fixture lässt sich entfernen, nicht nur das letzte", "[player][layout]") {
    Rig rig;
    const auto b = rig.player.addFixture("B", Vec3{10.0F, 0.0F, 0.0F}, strip(30), patchOn(2));
    const auto c = rig.player.addFixture("C", Vec3{50.0F, 0.0F, 0.0F}, strip(30), patchOn(3));
    REQUIRE(b.ok());
    REQUIRE(c.ok());
    REQUIRE(rig.fixtures() == 3);
    REQUIRE(rig.player.start().ok());
    REQUIRE(rig.player.step().ok());
    // Das erste und das mittlere, im Lauf und gestoppt.
    const auto removeFirst = rig.player.removeFixture(rig.panel());
    if (!removeFirst.ok()) {
        WARN(removeFirst.error().message);
    }
    CHECK(removeFirst.ok());
    CHECK(rig.player.removeFixture(b.value()).ok());
    CHECK(rig.fixtures() == 1);
    CHECK(rig.player.step().ok());
}

TEST_CASE("Layout: wie die Oberfläche - Vorlage, Matrix und Strips anlegen, in beliebiger Reihenfolge entfernen",
          "[player][layout]") {
    const char* const kTemplate = R"(whitehole-project 1
settings fps 40

destination 0 127.0.0.1

fixture Matrix
  matrix 16 8 pitch 1 1 start top-left first rows serpentine
  patch artnet destination 0 universe 0 channel 1 order RGB gamma 2.2 brightness 1
end

node verlauf wh.generator.gradient
end
output verlauf.out
)";
    for (int order = 0; order < 3; ++order) {
        auto library = nodes::BuiltinLibrary::create().value();
        FakeGpuDevice device;
        RecordingSink recording;
        runtime::GatedPacketSink gate{recording};
        runtime::Player player{&device, *library, gate};
        REQUIRE(player.loadText(kTemplate).ok());
        std::vector<mapping::FixtureId> ids{player.project()->layout.fixtures().front().id};
        for (int i = 0; i < 3; ++i) {
            const auto patch = player.suggestPatch(60);
            const auto id = player.addFixture("Strip " + std::to_string(i), Vec3{static_cast<float>(40 + 70 * i), 0.0F, 0.0F},
                                              strip(60), patch);
            REQUIRE(id.ok());
            ids.push_back(id.value());
        }
        // Reihenfolge: 0 = von vorn, 1 = von hinten, 2 = aus der Mitte.
        std::vector<mapping::FixtureId> order_ids = ids;
        if (order == 1) {
            std::reverse(order_ids.begin(), order_ids.end());
        } else if (order == 2) {
            order_ids = {ids[2], ids[0], ids[3], ids[1]};
        }
        for (std::size_t i = 0; i + 1 < order_ids.size(); ++i) {
            const auto removed = player.removeFixture(order_ids[i]);
            if (!removed.ok()) {
                WARN("Reihenfolge " << order << ", Schritt " << i << ": " << removed.error().message);
            }
            CHECK(removed.ok());
        }
    }
}

TEST_CASE("Layout: Haken Senden wieder setzen bei fortlaufend über Universen gepatchten Fixtures", "[player][layout]") {
    // 4 Matrizen 9x14 = 126 LEDs = 378 Kanäle, fortlaufend adressiert: jede läuft ins nächste Universe über
    // (eine LED teilt sich nie auf zwei Universes: höchstens 510 Kanäle je Universe).
    const char* const kText = R"(whitehole-project 1
destination 0 10.0.0.5
fixture A
  matrix 9 14
  patch artnet destination 0 universe 0 channel 1
end
fixture B
  matrix 9 14
  patch artnet destination 0 universe 0 channel 379
end
fixture C
  matrix 9 14
  patch artnet destination 0 universe 1 channel 247
end
fixture D
  matrix 9 14
  patch artnet destination 0 universe 2 channel 115
end
node g wh.generator.gradient
end
output g.out
)";
    auto library = nodes::BuiltinLibrary::create().value();
    FakeGpuDevice device;
    RecordingSink recording;
    runtime::GatedPacketSink gate{recording};
    runtime::Player player{&device, *library, gate};
    const auto loaded = player.loadText(kText);
    INFO(std::string{loaded.ok() ? "" : loaded.error().message});
    REQUIRE(loaded.ok());
    const mapping::FixtureId last = player.project()->layout.fixtures().back().id;
    const std::uint64_t leds = 126;
    // Haken aus und wieder an, wie in der Patch-Tabelle: der Vorschlag muss frei sein und sich setzen lassen
    REQUIRE(player.setPatch(last, std::nullopt).ok());
    const output::FixturePatch suggested = player.suggestPatch(leds);
    CHECK(player.setPatch(last, suggested).ok());
    // Auch für ein Fixture in der Mitte: freier Platz hinter allen anderen, nicht mitten in einem Überlauf
    const mapping::FixtureId second = player.project()->layout.fixtures()[1].id;
    REQUIRE(player.setPatch(second, std::nullopt).ok());
    CHECK(player.setPatch(second, player.suggestPatch(leds)).ok());
}

TEST_CASE("Layout: ohne Fixtures und ohne Controller geht (leere Bühne)", "[player][layout]") {
    Rig rig;
    const mapping::FixtureId panel = rig.panel();
    // Das einzige Fixture entfernen: früher abgelehnt ("Das Projekt enthält kein Fixture")
    REQUIRE(rig.player.removeFixture(panel).ok());
    CHECK(rig.fixtures() == 0);
    CHECK(rig.leds() == 0);
    CHECK(rig.player.project()->patches.empty());
    // Controller entfernen
    REQUIRE(rig.player.setDestinations({}).ok());
    CHECK(rig.player.project()->destinations.empty());
    // Die Vorschau meldet statt eines Bildes, was fehlt (die Oberfläche zeigt den Text an)
    const auto none = rig.player.image({});
    REQUIRE_FALSE(none.ok());
    CHECK(none.error().message.find("Fixtures") != std::string::npos);
    // Die Session läuft trotzdem weiter
    CHECK_FALSE(rig.player.status().lastError.has_value());
    // Speichern und Laden einer leeren Bühne
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "wh_leere_buehne.whfx";
    REQUIRE(rig.player.save(path.string()).ok());
    Rig other;
    REQUIRE(other.player.load(path.string()).ok());
    CHECK(other.fixtures() == 0);
    CHECK(other.player.project()->destinations.empty());
    std::filesystem::remove(path);
    // Danach lässt sich wieder ein Fixture mit Controller anlegen
    REQUIRE(rig.player.setDestinations({{"10.0.0.5", 0}}).ok());
    const auto id = rig.player.addFixture("Neu", Vec3{}, strip(10), rig.player.suggestPatch(10));
    REQUIRE(id.ok());
    CHECK(rig.leds() == 10);
}

TEST_CASE("Layout: Überschneidungen werden gemeldet und die Ausgabe läuft trotzdem", "[player][layout]") {
    Rig rig;
    // Panel 4x2 = 8 LEDs = Universe 1, Kanal 1..24. Zwei weitere mit derselben Adresse und eine mit Überlauf.
    const auto a = rig.player.addFixture("A", Vec3{}, strip(8), patchOn(1));  // exakt dieselbe Adresse wie das Panel
    REQUIRE(a.ok());
    CHECK(rig.player.patchConflicts().size() == 1);
    const auto conflict = rig.player.patchConflicts()[0];
    CHECK(conflict.universe == 1);
    CHECK(conflict.firstChannel == 1);
    CHECK(conflict.lastChannel == 24);
    CHECK(conflict.first == rig.panel());
    CHECK(conflict.second == a.value());
    // Teilweise Überschneidung: ab Kanal 13 (die zweite Hälfte der LEDs des Panels)
    output::FixturePatch shifted = patchOn(1);
    shifted.channel = 13;
    REQUIRE(rig.player.setPatch(a.value(), shifted).ok());
    REQUIRE(rig.player.patchConflicts().size() == 1);
    CHECK(rig.player.patchConflicts()[0].firstChannel == 13);
    CHECK(rig.player.patchConflicts()[0].lastChannel == 24);
    // Frei: keine Meldung mehr
    shifted.channel = 25;
    REQUIRE(rig.player.setPatch(a.value(), shifted).ok());
    CHECK(rig.player.patchConflicts().empty());
    // Anderes Universe oder anderer Controller überschneidet sich nie
    REQUIRE(rig.player.setPatch(a.value(), patchOn(2)).ok());
    CHECK(rig.player.patchConflicts().empty());
}
