// Die beiden Audio-Eingangs-Nodes: Audio Analyzer (Pegel, Frequenzbereich, Trigger) und Audio Signal (Spektrum, Wellenform).
//
// Warum es diese Datei gibt: Früher gab es fünf Audio-Nodes (Level, Band, Trigger, Spectrum, Waveform), von denen jeder
// einen eigenen Eintrag in der Palette brauchte, obwohl alle am selben Audio-Eingang hängen. Jetzt gibt es zwei:
//  - Audio Analyzer liefert Zahlen für Modulation: Pegel (ganzes Signal oder ein Frequenzbereich) und Trigger/Takt.
//  - Audio Signal liefert die Kurven für die Anzeige-Nodes (Audio Bars, Audio Scope): Spektrum und Wellenform.
// Beide setzen sich aus den vorhandenen Kerneln zusammen (builtin_audio.cpp, builtin_audio_trigger.cpp,
// builtin_audio_wave.cpp); hier stehen nur die Auswahl, was gerechnet wird, und die Beschreibung der Nodes. Sie liegen in
// der Palette-Kategorie "Input", denn sie sind Eingänge wie DMX und MIDI.
//
// Die Typ-IDs wh.value.audiolevel und wh.value.audiospectrum blieben, damit Projekte, die nur Level oder Spektrum
// kannten, weiter laden (Parameter und Ausgänge gelten unverändert). wh.value.audioband, wh.value.audiowave und
// wh.value.onset gibt es nicht mehr.
#include <memory>
#include <optional>

#include "builtin_audio_kernels.hpp"
#include "builtin_internal.hpp"

namespace whitehole::nodes::detail {

namespace {

using values::KernelContext;
using values::KernelOutputs;

const std::vector<std::string> kMeasure{"Whole signal (RMS)", "Frequency range (From / To)"};
const std::vector<std::string> kLevelScale{"Linear", "dB"};
const std::vector<std::string> kTriggerSources{"Kick", "Snare", "Hi-Hat", "Custom range (From / To)", "Beat (rhythm)"};

/// Gibt einen Wert des Teil-Kernels unverändert weiter (falls er ihn gesetzt hat).
void forward(const KernelOutputs& from, std::string_view key, KernelOutputs& to, std::string_view toKey) {
    if (const auto it = from.values().find(key); it != from.values().end()) {
        to.set(toKey, it->second);
    }
}

bool isTrue(const KernelOutputs& outputs, std::string_view key) {
    const auto it = outputs.values().find(key);
    return it != outputs.values().end() && std::holds_alternative<bool>(it->second) && std::get<bool>(it->second);
}

/// Audio Analyzer: je nach `measure` rechnet der Pegel-Kernel (ganzes Signal) oder der Band-Kernel (Frequenzbereich), dazu
/// immer der Trigger-Kernel. Jeder Teil schreibt in eigene Ausgaben; hier werden sie zu den Ausgängen des Nodes.
class AudioAnalyzerKernel final : public values::ICpuKernel {
public:
    AudioAnalyzerKernel(std::shared_ptr<audio::AudioStore> store, std::shared_ptr<values::TempoClock> tempo)
        : level_{makeAudioLevelKernel(store)}, band_{makeAudioBandKernel(store)}, trigger_{makeAudioTriggerKernel(store, std::move(tempo))} {}

    void evaluate(const KernelContext& context, KernelOutputs& outputs) override {
        const bool range = context.inputs.integer("measure", 0) == 1;
        KernelOutputs measured;
        KernelOutputs triggered;
        (range ? band_ : level_)->evaluate(context, measured);
        trigger_->evaluate(context, triggered);

        if (range) {
            forward(measured, "value", outputs, "level");
            forward(measured, "value", outputs, "peak");
        } else {
            forward(measured, "level", outputs, "level");
            forward(measured, "peak", outputs, "peak");
        }
        for (const char* key : {"beat", "pulse", "strength", "age", "phase", "bpm"}) {
            forward(triggered, key, outputs, key);
        }
        outputs.set("present", isTrue(measured, "present") || isTrue(triggered, "present"));

        // Anzeigestreifen: bei Frequenzbereich der gemessene Bereich; sonst der des Triggers, wenn er einen hat.
        const auto& measuredView = measured.monitor();
        const auto& triggerView = triggered.monitor();
        const bool triggerHasRange = triggerView && triggerView->rangeFirst >= 0;
        if (!range && triggerHasRange) {
            outputs.setMonitor(*triggerView);
        } else if (measuredView) {
            outputs.setMonitor(*measuredView);
        }
    }

private:
    std::unique_ptr<values::ICpuKernel> level_;
    std::unique_ptr<values::ICpuKernel> band_;
    std::unique_ptr<values::ICpuKernel> trigger_;
};

/// Audio Signal: Spektrum und Wellenform, jeweils als eigener Ausgang; beide Teile rechnen immer.
class AudioSignalKernel final : public values::ICpuKernel {
public:
    explicit AudioSignalKernel(std::shared_ptr<audio::AudioStore> store)
        : spectrum_{makeAudioSpectrumKernel(store)}, wave_{makeAudioWaveKernel(store)} {}

    void evaluate(const KernelContext& context, KernelOutputs& outputs) override {
        KernelOutputs spectrum;
        KernelOutputs wave;
        spectrum_->evaluate(context, spectrum);
        wave_->evaluate(context, wave);
        for (const auto& [key, value] : spectrum.spectra()) {
            outputs.setSpectrum(key, value);
        }
        for (const auto& [key, value] : wave.spectra()) {
            outputs.setSpectrum(key, value);
        }
        outputs.set("present", isTrue(spectrum, "present") || isTrue(wave, "present"));
        if (spectrum.monitor()) {
            outputs.setMonitor(*spectrum.monitor());
        }
    }

private:
    std::unique_ptr<values::ICpuKernel> spectrum_;
    std::unique_ptr<values::ICpuKernel> wave_;
};

}  // namespace

std::vector<values::CpuNodeDefinition> audioNodes(std::shared_ptr<audio::AudioStore> store, std::shared_ptr<values::TempoClock> tempo) {
    using graph::PortType;
    if (!store) {
        store = std::make_shared<audio::AudioStore>();  // ohne Quelle: dauerhaft "kein Signal"
    }
    std::vector<values::CpuNodeDefinition> nodes;

    nodes.push_back(cpuNode(
        "wh.value.audiolevel", "Audio Analyzer", "Input",
        {valueOutput("level", "Level", PortType::Scalar), valueOutput("peak", "Peak", PortType::Scalar),
         valueOutput("beat", "Hit", PortType::Trigger), valueOutput("pulse", "Pulse", PortType::Scalar),
         valueOutput("strength", "Strength", PortType::Scalar), valueOutput("age", "Age (s)", PortType::Scalar),
         valueOutput("phase", "Phase", PortType::Scalar), valueOutput("bpm", "BPM", PortType::Scalar),
         valueOutput("present", "Signal", PortType::Boolean)},
        {choice("measure", "Level of", kMeasure, 0), number("gain", "Gain", 1.0, 0.0, 50.0),
         number("attack", "Attack (s)", 0.01, 0.0, 5.0), number("release", "Release (s)", 0.25, 0.0, 10.0),
         choice("scale", "Scale (whole signal)", kLevelScale, 1), toggle("auto", "Auto gain (whole signal)", false),
         number("from", "From (Hz)", 60.0, 40.0, 16000.0), number("to", "To (Hz)", 250.0, 40.0, 16000.0),
         number("floor", "Noise floor (range)", 0.0, 0.0, 0.95), choice("band", "Trigger on", kTriggerSources, 0),
         number("threshold", "Trigger: min. strength", 1.0, 1.0, 6.0), number("decay", "Trigger: pulse decay (s)", 0.2, 0.0, 5.0),
         number("manualBpm", "Fixed tempo (BPM, 0 = detect)", 0.0, 0.0, 300.0),
         toggle("globalTempo", "Global tempo (shared tempo clock)", false)},
        [store, tempo] { return std::make_unique<AudioAnalyzerKernel>(store, tempo); }));
    nodes.back().descriptor.liveView = graph::LiveView::Spectrum;

    nodes.push_back(cpuNode(
        "wh.value.audiospectrum", "Audio Signal", "Input",
        {valueOutput("spectrum", "Spectrum", PortType::AudioSpectrum), valueOutput("wave", "Wave", PortType::AudioWave),
         valueOutput("present", "Signal", PortType::Boolean)},
        {number("gain", "Spectrum gain", 1.0, 0.0, 50.0), number("attack", "Spectrum attack (s)", 0.01, 0.0, 5.0),
         number("release", "Spectrum release (s)", 0.2, 0.0, 10.0), number("floor", "Spectrum noise floor", 0.0, 0.0, 0.95),
         number("waveGain", "Wave gain", 1.0, 0.0, 50.0), number("span", "Wave window (ms)", 30.0, 2.0, 100.0),
         toggle("trigger", "Wave: trigger on rising edge", true), number("level", "Wave: trigger level", 0.0, -1.0, 1.0),
         number("smooth", "Wave smoothing", 0.0, 0.0, 0.95)},
        [store] { return std::make_unique<AudioSignalKernel>(store); }));
    nodes.back().descriptor.liveView = graph::LiveView::Spectrum;
    return nodes;
}

}  // namespace whitehole::nodes::detail
