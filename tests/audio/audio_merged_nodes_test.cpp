// Die zusammengefassten Audio-Nodes: Audio Analyzer (Pegel/Frequenzbereich/Trigger) und Audio Signal (Spektrum + Wellenform).
//
// Warum es diese Datei gibt: Die fünf früheren Audio-Nodes sind zu zwei geworden. Die Tests der einzelnen Kerne laufen
// weiter in audio_nodes_test, onset_node_test und audio_wave_test (über die neuen Typen); hier steht, was erst durch das
// Zusammenlegen entsteht: ein Node liefert beide Kurven, ein Node wechselt per `measure` zwischen Gesamtpegel und Bereich.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <variant>

#include "builtin_lab.hpp"
#include "whitehole/audio/audio_store.hpp"

using namespace whitehole;
using Catch::Approx;
using whitehole::test::Lab;

namespace {

audio::AudioFrame frame() {
    audio::AudioFrame f;
    f.rms = 0.5F;
    f.sampleRate = 48000.0;
    f.frameCount = 1;
    f.spectrum.bands[10] = 0.8F;
    f.recent.assign(audio::kRecentSamples, 0.25F);
    return f;
}

}  // namespace

TEST_CASE("Audio Signal: ein Node liefert Spektrum und Wellenform zugleich", "[audio][nodes][merged]") {
    Lab lab;
    const NodeId signal = lab.add("wh.value.audiospectrum");
    const NodeId bars = lab.add("wh.generator.spectrum");
    const NodeId scope = lab.add("wh.generator.scope");
    lab.connect(signal, "spectrum", bars, "spectrum");
    lab.connect(signal, "wave", scope, "wave");
    lab.set(signal, "attack", 0.0);
    lab.set(signal, "trigger", false);
    lab.audio->write(frame());
    lab.run(0.0, 0.016);

    const auto spectrum = lab.store.spectrum(signal, "spectrum");
    const auto wave = lab.store.spectrum(signal, "wave");
    REQUIRE(spectrum.has_value());
    REQUIRE(wave.has_value());
    CHECK(spectrum->bands[10] == Approx(0.8F));
    CHECK(wave->bands[5] == Approx(0.25F));
    const auto present = lab.store.value(signal, "present");
    REQUIRE(present.has_value());
    CHECK(std::get<bool>(*present));
}

TEST_CASE("Audio Analyzer: measure schaltet zwischen Gesamtpegel und Frequenzbereich", "[audio][nodes][merged]") {
    Lab lab;
    const NodeId analyzer = lab.add("wh.value.audiolevel");
    lab.feed(analyzer, "level");
    lab.set(analyzer, "attack", 0.0);
    lab.set(analyzer, "scale", std::int64_t{0});  // linear
    lab.audio->write(frame());

    CHECK(lab.sample(analyzer, 0.0, "level") == Approx(0.5).margin(0.001));  // ganzes Signal (RMS)

    const auto& edges = audio::bandEdgesHz();
    const double inBand = (edges[10] + edges[11]) / 2.0;
    lab.set(analyzer, "measure", std::int64_t{1});
    lab.set(analyzer, "from", inBand);
    lab.set(analyzer, "to", inBand);
    CHECK(lab.sample(analyzer, 0.1, "level") == Approx(0.8).margin(0.001));  // der laute Bereich

    lab.set(analyzer, "measure", std::int64_t{0});
    CHECK(lab.sample(analyzer, 0.2, "level") == Approx(0.5).margin(0.001));  // und zurück
}
