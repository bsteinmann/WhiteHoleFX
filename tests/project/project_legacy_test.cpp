// project_legacy_test.cpp: alte Dateien mit entfernten Audio-Nodes lassen sich laden (umgewandelt oder weggelassen).
//
// Warum es diese Datei gibt: Das Zusammenlegen der Audio-Nodes (audioband, audiowave, onset) machte alte Shows unlesbar
// ("Unbekannter Node-Typ"). Der Parser wandelt sie jetzt um und meldet, was er getan hat.
#include <catch2/catch_test_macros.hpp>

#include "whitehole/nodes/builtin_library.hpp"
#include "whitehole/project/project.hpp"

using namespace whitehole;

namespace {

constexpr const char* kHead = R"(whitehole-project 1
destination 0 127.0.0.1
fixture Wand
  matrix 4 2
  patch artnet destination 0 universe 0
end
)";

project::Project load(const std::string& body) {
    static auto library = nodes::BuiltinLibrary::create().value();
    auto parsed = project::parseProject(std::string{kHead} + body, library->registry);
    INFO(std::string(parsed.ok() ? "" : parsed.error().message));
    REQUIRE(parsed.ok());
    return std::move(parsed).value();
}

}  // namespace

TEST_CASE("Audio Band wird zum Audio Analyzer mit Frequenzbereich", "[project][legacy]") {
    const auto p = load(R"(node bass wh.value.audioband
  set from 40
  set to 120
end
node weiss wh.generator.solid
end
node blitz wh.generator.hitflash
end
connect bass.level -> blitz.level
output weiss.out
)");
    const graph::NodeInstance* bass = nullptr;
    for (const auto& n : p.graph.nodes()) {
        if (n.typeId == "wh.value.audiolevel") {
            bass = &n;
        }
    }
    REQUIRE(bass != nullptr);
    CHECK(std::get<std::int64_t>(bass->parameters.at("measure")) == 1);
    CHECK(std::get<double>(bass->parameters.at("from")) == 40.0);
    CHECK(p.graph.connections().size() == 1);  // value -> level: das Kabel bleibt
    REQUIRE(p.loadNotes.size() == 1);
    CHECK(p.loadNotes[0].find("Audio Analyzer") != std::string::npos);
}

TEST_CASE("Audio Trigger und Waveform werden umgewandelt, gain wird zu waveGain", "[project][legacy]") {
    const auto p = load(R"(node kick wh.value.onset
  set band 1
end
node welle wh.value.audiowave
  set gain 2
end
node weiss wh.generator.solid
end
output weiss.out
)");
    bool signal = false;
    for (const auto& n : p.graph.nodes()) {
        if (n.typeId == "wh.value.audiospectrum") {
            signal = true;
            CHECK(std::get<double>(n.parameters.at("waveGain")) == 2.0);
        }
    }
    CHECK(signal);
    CHECK(p.loadNotes.size() == 2);
}

TEST_CASE("Unbekannter Node ohne Nachfolger wird samt Kabeln weggelassen", "[project][legacy]") {
    const auto p = load(R"(node alt wh.value.gibtesnicht
  set x 1
end
node weiss wh.generator.solid
end
node blitz wh.generator.hitflash
end
connect alt.out -> blitz.level
output weiss.out
)");
    CHECK(p.graph.nodes().size() == 2);
    CHECK(p.graph.connections().empty());  // das Kabel zum entfernten Node entfällt
    REQUIRE(p.loadNotes.size() == 2);
    CHECK(p.loadNotes[0].find("gibtesnicht") != std::string::npos);
}

TEST_CASE("Eine aktuelle Datei bleibt ohne Meldungen", "[project][legacy]") {
    const auto p = load("node weiss wh.generator.solid\nend\noutput weiss.out\n");
    CHECK(p.loadNotes.empty());
}

TEST_CASE("Entfernte Nodes in einem Look werden dort umgewandelt, die Meldung nennt den Look", "[project][legacy]") {
    const auto p = load(R"(node weiss wh.generator.solid
end
output weiss.out
look "Takt"
node kick wh.value.onset
end
node blitz wh.generator.hitflash
end
connect kick.pulse -> blitz.level
output blitz.out
endlook
)");
    REQUIRE(p.looks.size() == 1);
    CHECK(p.looks[0].graph.connections().size() == 1);
    REQUIRE(p.loadNotes.size() == 1);
    CHECK(p.loadNotes[0].find("Takt") != std::string::npos);
}
