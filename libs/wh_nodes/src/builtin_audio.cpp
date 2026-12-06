// Audio-Eingang als Nodes: Pegel, Frequenzband und Spektrum (der Audio Trigger steht in builtin_audio_trigger.cpp).
//
// Warum es diese Datei gibt: Die Analyse (wh_audio) kennt keine Nodes. Hier hängen die Kernel am
// gemeinsamen AudioStore, holen sich pro Frame den aktuellen Zustand und machen daraus Werte, die
// sich zum Modulieren eignen: geglättet (Attack/Release), mit Verstärkung und Schwelle.
//
// Wie bei DMX sind diese Nodes nicht rein: Der Wert hängt vom Eingangssignal ab, nicht von der Zeit
// allein; Offline-Rendern mit Audio-Nodes ist daher nicht reproduzierbar. Ohne Signal (nichts
// geschrieben oder älter als eine halbe Sekunde) laufen alle Werte über ihr Release gegen 0.
#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

#include "builtin_internal.hpp"
#include "whitehole/audio/audio_store.hpp"

namespace whitehole::nodes::detail {

namespace {

using audio::AudioStore;
using values::KernelContext;
using values::KernelInputs;
using values::KernelOutputs;

/// Der aktuelle Frame, wenn Signal da ist (älter als eine halbe Sekunde zählt als "kein Signal").
std::optional<audio::AudioFrame> freshFrame(const AudioStore& store) { return freshAudioFrame(store); }

/// Tiefpass mit getrennter Zeit für Anstieg (attack) und Abfall (release), in Sekunden.
/// Zeit 0 heißt: sofort.
struct Follower {
    double value{0.0};
    double step(double target, double attack, double release, double dt) {
        const double tau = target > value ? attack : release;
        if (tau <= 1e-6 || dt <= 0.0) {
            value = target;
        } else {
            value += (target - value) * (1.0 - std::exp(-dt / tau));
        }
        return value;
    }
};

/// Bringt einen Wert nach Verstärkung und Schwelle ("floor") in 0..1.
double shape(double value, double gain, double floor) {
    const double gated = (value - floor) / std::max(1.0 - floor, 0.05);
    return std::clamp(gated * gain, 0.0, 1.0);
}

/// dBFS-Skala: -60 dB = 0, 0 dB = 1 (wie das Spektrum).
double linearToDbScale(double linear) {
    if (linear <= 1e-6) {
        return 0.0;
    }
    return std::clamp((20.0 * std::log10(linear) - audio::kFloorDb) / -audio::kFloorDb, 0.0, 1.0);
}

// --- Pegel ----------------------------------------------------------------------------------

class AudioLevelKernel final : public values::ICpuKernel {
public:
    explicit AudioLevelKernel(std::shared_ptr<AudioStore> store) : store_{std::move(store)} {}

    void evaluate(const KernelContext& context, KernelOutputs& outputs) override {
        const auto& in = context.inputs;
        const double dt = context.time.delta.count();
        const auto frame = freshFrame(*store_);

        double level = 0.0;
        double peak = 0.0;
        if (frame) {
            const bool db = in.integer("scale", 1) == 1;
            level = db ? linearToDbScale(frame->rms) : frame->rms;
            peak = db ? linearToDbScale(frame->peak) : frame->peak;
        }
        if (in.boolean("auto", false)) {
            // Automatische Anpassung: der Referenzwert folgt dem Maximum und sinkt langsam (10 s).
            reference_ = std::max({level, reference_ * std::exp(-dt / 10.0), 0.05});
            level /= reference_;
            peak /= reference_;
        }
        const double gain = in.number("gain", 1.0);
        const double attack = in.number("attack", 0.01);
        const double release = in.number("release", 0.25);
        outputs.set("level", levelFollower_.step(std::clamp(level * gain, 0.0, 1.0), attack, release, dt));
        outputs.set("peak", peakFollower_.step(std::clamp(peak * gain, 0.0, 1.0), attack, release, dt));
        MonitorView view;  // Spektrum zur Orientierung, ohne markierten Bereich (wie alle Audio-Nodes mit Anzeigestreifen)
        if (frame) {
            view.bands = frame->spectrum;
        }
        outputs.setMonitor(view);
        outputs.set("present", frame.has_value());
    }

private:
    std::shared_ptr<AudioStore> store_;
    Follower levelFollower_;
    Follower peakFollower_;
    double reference_{0.05};
};

// --- Frequenzband -----------------------------------------------------------------------------

/// Größter Wert unter allen Bändern, die den Bereich [from, to] Hz berühren.
double bandValue(const Spectrum& spectrum, double from, double to) {
    const auto [first, last] = audioBandRange(from, to);
    double best = 0.0;
    for (std::size_t i = first; i <= last; ++i) {
        best = std::max(best, static_cast<double>(spectrum.bands[i]));
    }
    return best;
}

class AudioBandKernel final : public values::ICpuKernel {
public:
    explicit AudioBandKernel(std::shared_ptr<AudioStore> store) : store_{std::move(store)} {}

    void evaluate(const KernelContext& context, KernelOutputs& outputs) override {
        const auto& in = context.inputs;
        const double dt = context.time.delta.count();
        const auto frame = freshFrame(*store_);

        const double from = std::min(in.number("from", 60.0), in.number("to", 250.0));
        const double to = std::max(in.number("from", 60.0), in.number("to", 250.0));
        double raw = 0.0;
        if (frame) {
            raw = bandValue(frame->spectrum, from, to);
        }
        const double gain = in.number("gain", 1.0);
        const double floor = in.number("floor", 0.0);
        const double shaped = shape(raw, gain, floor);

        // Anzeigestreifen: das ganze Spektrum nach Verstärkung und Schwelle, der ausgewertete Bereich markiert.
        MonitorView view;
        const auto [first, last] = audioBandRange(from, to);
        view.rangeFirst = static_cast<int>(first);
        view.rangeLast = static_cast<int>(last);
        if (frame) {
            for (std::size_t i = 0; i < kSpectrumBands; ++i) {
                view.bands.bands[i] = static_cast<float>(shape(static_cast<double>(frame->spectrum.bands[i]), gain, floor));
            }
        }
        outputs.setMonitor(view);
        outputs.set("value", follower_.step(shaped, in.number("attack", 0.01), in.number("release", 0.2), dt));
        outputs.set("present", frame.has_value());
    }

private:
    std::shared_ptr<AudioStore> store_;
    Follower follower_;
};

// --- Spektrum ---------------------------------------------------------------------------------

class AudioSpectrumKernel final : public values::ICpuKernel {
public:
    explicit AudioSpectrumKernel(std::shared_ptr<AudioStore> store) : store_{std::move(store)} {}

    void evaluate(const KernelContext& context, KernelOutputs& outputs) override {
        const auto& in = context.inputs;
        const double dt = context.time.delta.count();
        const auto frame = freshFrame(*store_);
        const double gain = in.number("gain", 1.0);
        const double floor = in.number("floor", 0.0);
        const double attack = in.number("attack", 0.01);
        const double release = in.number("release", 0.2);

        Spectrum out;
        for (std::size_t i = 0; i < kSpectrumBands; ++i) {
            const double raw = frame ? static_cast<double>(frame->spectrum.bands[i]) : 0.0;
            out.bands[i] = static_cast<float>(followers_[i].step(shape(raw, gain, floor), attack, release, dt));
        }
        outputs.setSpectrum("spectrum", out);
        MonitorView view;
        view.bands = out;
        outputs.setMonitor(view);
        outputs.set("present", frame.has_value());
    }

private:
    std::shared_ptr<AudioStore> store_;
    std::array<Follower, kSpectrumBands> followers_{};
};

const std::vector<std::string> kLevelScale{"Linear", "dB"};

std::vector<graph::ParameterDescriptor> followParameters(double release) {
    return {number("gain", "Gain", 1.0, 0.0, 50.0), number("attack", "Attack (s)", 0.01, 0.0, 5.0),
            number("release", "Release (s)", release, 0.0, 10.0)};
}

}  // namespace

/// Die Bänder [first, last], die den Bereich [from, to] Hz berühren; liegt er zwischen zwei Grenzen oder außerhalb, das
/// nächste Band. Der Editor hebt genau diese Bänder hervor.
std::pair<std::size_t, std::size_t> audioBandRange(double from, double to) {
    const auto& edges = audio::bandEdgesHz();
    std::size_t first = kSpectrumBands;
    std::size_t last = 0;
    for (std::size_t i = 0; i < kSpectrumBands; ++i) {
        if (edges[i + 1] > from && edges[i] < to) {
            first = std::min(first, i);
            last = i;
        }
    }
    if (first == kSpectrumBands) {
        const double center = std::sqrt(std::max(from, 1.0) * std::max(to, 1.0));
        std::size_t nearest = center < edges.front() ? 0 : kSpectrumBands - 1;
        for (std::size_t i = 0; i < kSpectrumBands; ++i) {
            if (center >= edges[i] && center < edges[i + 1]) {
                nearest = i;
            }
        }
        return {nearest, nearest};
    }
    return {first, last};
}

std::vector<values::CpuNodeDefinition> audioNodes(std::shared_ptr<audio::AudioStore> store) {
    using graph::PortType;
    if (!store) {
        store = std::make_shared<AudioStore>();  // ohne Quelle: dauerhaft "kein Signal"
    }
    std::vector<values::CpuNodeDefinition> nodes;

    auto levelParameters = followParameters(0.25);
    levelParameters.push_back(choice("scale", "Scale", kLevelScale, 1));
    levelParameters.push_back(toggle("auto", "Auto gain", false));
    nodes.push_back(cpuNode("wh.value.audiolevel", "Audio Level", "Audio",
                            {valueOutput("level", "Level", PortType::Scalar), valueOutput("peak", "Peak", PortType::Scalar),
                             valueOutput("present", "Signal", PortType::Boolean)},
                            std::move(levelParameters), [store] { return std::make_unique<AudioLevelKernel>(store); }));
    nodes.back().descriptor.liveView = graph::LiveView::Spectrum;

    auto bandParameters = followParameters(0.2);
    bandParameters.insert(bandParameters.begin(), number("to", "To (Hz)", 250.0, 40.0, 16000.0));
    bandParameters.insert(bandParameters.begin(), number("from", "From (Hz)", 60.0, 40.0, 16000.0));
    bandParameters.push_back(number("floor", "Noise floor", 0.0, 0.0, 0.95));
    nodes.push_back(cpuNode("wh.value.audioband", "Audio Band", "Audio",
                            {valueOutput("value", "Value", PortType::Scalar), valueOutput("present", "Signal", PortType::Boolean)},
                            std::move(bandParameters), [store] { return std::make_unique<AudioBandKernel>(store); }));
    nodes.back().descriptor.liveView = graph::LiveView::Spectrum;

    auto spectrumParameters = followParameters(0.2);
    spectrumParameters.push_back(number("floor", "Noise floor", 0.0, 0.0, 0.95));
    nodes.push_back(cpuNode("wh.value.audiospectrum", "Audio Spectrum", "Audio",
                            {valueOutput("spectrum", "Spectrum", PortType::AudioSpectrum),
                             valueOutput("present", "Signal", PortType::Boolean)},
                            std::move(spectrumParameters), [store] { return std::make_unique<AudioSpectrumKernel>(store); }));
    nodes.back().descriptor.liveView = graph::LiveView::Spectrum;

    return nodes;
}

}  // namespace whitehole::nodes::detail
