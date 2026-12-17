// session_empty_stage_dmx_test.cpp: Warum es diese Datei gibt: Auf einer leeren Bühne (0 Fixtures) wurden die CPU-Nodes nicht
// mehr ausgewertet, weil die Abtast-Stage bei 0 LEDs vor dem Werte-Graphen abbrach; DMX-Ausgangs-Nodes sendeten dann nichts,
// obwohl sie mit einem Fixture sofort gesendet hätten. Der Test hält fest, dass der Kanal-Pool auch ohne Fixture ausgegeben wird.
#include <catch2/catch_test_macros.hpp>

#include <string>

#include "fake_gpu_device.hpp"
#include "recording_sink.hpp"
#include "whitehole/engine/frame_clocks.hpp"
#include "whitehole/nodes/builtin_library.hpp"
#include "whitehole/project/project.hpp"
#include "whitehole/runtime/session.hpp"

using namespace whitehole;

namespace {

// Zahl der Art-Net-Pakete für Universe 3 (Byte 14 des ArtDMX-Pakets) nach ein paar Frames.
int packetsForUniverse3(const std::string& fixtureBlock) {
    auto library = nodes::BuiltinLibrary::create().value();
    test::FakeGpuDevice device;
    testing::RecordingSink sink;
    engine::ManualFrameClock clock{Seconds{1.0 / 40.0}};
    const std::string text = "whitehole-project 1\ndestination 0 10.0.0.5\n"
                             "dmxpatch 1 1 artnet destination 0 universe 3 channel 1\n" +
                             fixtureBlock +
                             "node s wh.generator.solid\nend\n"
                             "node o wh.output.dmx\n  set channel 1\n  set count 1\n  set ch1 0.5\nend\noutput s.out\n";
    auto parsed = project::parseProject(text, library->registry);
    REQUIRE(parsed.ok());
    auto session = runtime::Session::create(
        parsed.value(), runtime::SessionDeps{device, library->snippets, library->kernels, sink, clock});
    REQUIRE(session.ok());
    for (int i = 0; i < 6; ++i) {
        REQUIRE(session.value()->renderFrame().ok());
    }
    REQUIRE(session.value()->flush(std::chrono::seconds{5}));
    int count = 0;
    for (const auto& packet : sink.packets()) {
        if (packet.bytes.size() > 15 && packet.bytes[14] == 3) {
            ++count;
        }
    }
    return count;
}

}  // namespace

TEST_CASE("Leere Bühne: DMX-Ausgangs-Node sendet über den Kanal-Pool", "[session][dmx]") {
    CHECK(packetsForUniverse3("") > 0);
}

TEST_CASE("Mit Fixture: DMX-Ausgangs-Node sendet weiterhin", "[session][dmx]") {
    CHECK(packetsForUniverse3("fixture A\n  strip 4 from 0 0 0 to 1 0 0\n  patch artnet destination 0 universe 0\nend\n") > 0);
}
