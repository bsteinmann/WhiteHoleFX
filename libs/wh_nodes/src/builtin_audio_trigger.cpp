// Audio Trigger: ein Node für alles, was bei Musik "einmal etwas auslösen" soll (Beat, Kick, Snare, Hi-Hat, eigener Bereich).
//
// Warum es diese Datei gibt: Bisher gab es zwei Nodes mit fast demselben Zweck. "Beat" löste auf den Takt aus und kannte
// Tempo (Phase, BPM), "Audio Trigger" löste auf ein Instrument aus und kannte Stärke und Alter des Treffers. Wer beides
// brauchte, setzte zwei Nodes und musste wissen, welcher was kann. Jetzt wählt der Parameter `band`, worauf der Node
// reagiert; Hit, Pulse, Strength und Age gelten für diese Quelle. Phase und BPM beschreiben immer das Tempo der Musik
// (oder der gemeinsamen Tempo-Uhr mit "Globales Tempo"), auch wenn man auf die Kick hört.
//
// Quellen (`band`): 0 Kick, 1 Snare, 2 Hi-Hat, 3 eigener Bereich (From/To in Hz), 4 Beat (der Takt der Musik). Die Nummern
// 0 bis 3 sind die des früheren "Audio Trigger" (Projekte damit laden unverändert); der frühere Node "Beat" ist jetzt 4.
//
// Wie bei den anderen Audio-Nodes hängt der Wert vom Eingangssignal ab, nicht von der Zeit allein (Offline-Rendern ist
// nicht reproduzierbar). Ohne Signal bleibt Signal (`present`) aus, der Puls klingt aus.
#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

#include "builtin_internal.hpp"
#include "whitehole/audio/analyzer.hpp"
#include "whitehole/audio/audio_store.hpp"
#include "whitehole/audio/onset_detector.hpp"

namespace whitehole::nodes::detail {

namespace {

using audio::AudioStore;
using values::KernelContext;
using values::KernelOutputs;

constexpr int kBandCustom = 3;
constexpr int kBandBeat = 4;
constexpr double kCustomMinInterval = 0.1;  // kürzester Abstand zweier Treffer im eigenen Bereich (s)

const std::vector<std::string> kSources{"Kick", "Snare", "Hi-Hat", "Custom range (From / To)", "Beat (rhythm)"};

/// 1 = gerade über der Schwelle, 4 und mehr = sehr deutlich -> 0.5 .. 1
double accentOf(double strength) { return std::clamp((strength - 1.0) / 3.0, 0.0, 1.0) * 0.5 + 0.5; }

class AudioTriggerKernel final : public values::ICpuKernel {
public:
    AudioTriggerKernel(std::shared_ptr<AudioStore> store, std::shared_ptr<values::TempoClock> tempo)
        : store_{std::move(store)}, tempo_{std::move(tempo)} {}

    void evaluate(const KernelContext& context, KernelOutputs& outputs) override {
        const auto& in = context.inputs;
        const auto frame = freshAudioFrame(*store_);
        const double now = context.time.time.count();
        const auto band = std::clamp(static_cast<int>(std::lround(in.number("band", 0.0))), 0, kBandBeat);
        const double threshold = in.number("threshold", 1.0);
        const bool useGlobal = in.boolean("globalTempo", false) && tempo_;

        std::pair<std::size_t, std::size_t> range{0, 0};
        if (band == kBandCustom) {
            const double a = in.number("from", 100.0);
            const double b = in.number("to", 400.0);
            range = audioBandRange(std::min(a, b), std::max(a, b));
        }

        // Tempo der Musik (Phase, BPM) und, wenn man auf den Beat hört, auch der Treffer selbst.
        bool beatNow = false;
        double bpm = 0.0;
        if (frame) {
            if (!beatSeen_ || frame->beat.count < lastBeatCount_) {
                lastBeatCount_ = frame->beat.count;  // erster Blick (oder Quelle neu gestartet): nichts nachholen
                beatSeen_ = true;
            }
            if (frame->beat.count > lastBeatCount_) {
                lastBeatCount_ = frame->beat.count;
                // Auf den Beat hört man mit der gewählten Schwelle; fürs Tempo zählt jeder Schlag (Schwelle 1).
                beatNow = frame->beat.strength >= (band == kBandBeat ? threshold : 1.0);
                if (beatNow) {
                    lastBeat_ = now;
                    beatAccent_ = accentOf(static_cast<double>(frame->beat.strength));
                }
            }
            bpm = in.number("manualBpm", 0.0) > 0.0 ? in.number("manualBpm", 0.0) : static_cast<double>(frame->beat.bpm);
        } else {
            beatSeen_ = false;
        }

        double phase = bpm > 0.0 ? std::fmod(std::max(0.0, now - lastBeat_) * bpm / 60.0, 1.0) : 0.0;
        bool hit = false;
        double elapsed = 0.0;
        double accent = 1.0;
        if (useGlobal) {
            // "Globales Tempo": Phase, BPM (und beim Beat auch der Treffer) kommen von der gemeinsamen Tempo-Uhr
            const values::TempoClock::Snapshot s = tempo_->snapshot();
            phase = s.phase;
            bpm = s.bpm;
            if (band == kBandBeat) {
                hit = s.beatNow;
                elapsed = s.sinceBeat;
            }
        } else if (band == kBandBeat) {
            hit = beatNow;
            elapsed = std::max(0.0, now - lastBeat_);
            accent = beatAccent_;
        }
        if (band != kBandBeat) {
            hit = instrumentHit(context, frame, band, range, threshold, now);
            elapsed = std::max(0.0, now - lastInstrument_);
            accent = instrumentAccent_;
        }

        setMonitor(outputs, frame, band, range);
        const double decay = in.number("decay", 0.2);
        const double pulse = decay > 1e-6 ? std::exp(-elapsed / decay) : (hit ? 1.0 : 0.0);
        outputs.set("beat", hit);
        outputs.set("pulse", pulse);
        outputs.set("strength", pulse * accent);
        outputs.set("age", std::min(elapsed, 60.0));
        outputs.set("phase", phase);
        outputs.set("bpm", bpm);
        outputs.set("present", (useGlobal && band == kBandBeat) || frame.has_value());
    }

private:
    /// Ob in diesem Frame ein Einsatz im gewählten Instrument fällt (Kick, Snare, Hi-Hat oder eigener Bereich).
    /// Die drei Instrumente rechnet der Analysator vor; für den eigenen Bereich führt der Node einen eigenen Erkenner,
    /// den er mit jedem neuen Audio-Frame füttert (er sieht so viele Spektren, wie der Node ausgewertet wird).
    bool instrumentHit(const KernelContext& context, const std::optional<audio::AudioFrame>& frame, int band,
                       std::pair<std::size_t, std::size_t> range, double threshold, double now) {
        if (!frame) {
            instrumentSeen_ = false;
            custom_.reset();
            return false;
        }
        const bool custom = band == kBandCustom;
        if (custom) {
            feedCustom(*frame, range, context.time.delta.count());
        }
        const audio::OnsetInfo& onset = custom ? custom_->info() : (band == 1 ? frame->snare : (band == 2 ? frame->hat : frame->kick));
        if (!instrumentSeen_ || onset.count < lastInstrumentCount_ || band != lastBand_) {
            lastInstrumentCount_ = onset.count;  // erster Blick, Quelle neu gestartet oder Bereich gewechselt: nichts nachholen
            lastBand_ = band;
            instrumentSeen_ = true;
        }
        if (onset.count > lastInstrumentCount_) {
            lastInstrumentCount_ = onset.count;
            if (static_cast<double>(onset.strength) >= threshold) {
                lastInstrument_ = now;
                instrumentAccent_ = accentOf(static_cast<double>(onset.strength));
                return true;
            }
        }
        return false;
    }

    /// Spektrum für den Anzeigestreifen; bei einem Instrument oder eigenen Bereich mit den ausgewerteten Bändern markiert.
    static void setMonitor(KernelOutputs& outputs, const std::optional<audio::AudioFrame>& frame, int band,
                           std::pair<std::size_t, std::size_t> range) {
        MonitorView view;
        if (frame) {
            view.bands = frame->spectrum;
        }
        if (band == kBandCustom) {
            view.rangeFirst = static_cast<int>(range.first);
            view.rangeLast = static_cast<int>(range.second);
        } else if (band != kBandBeat) {
            const bool hat = band == 2;
            view.rangeFirst = static_cast<int>(band == 1 ? audio::kSnareFirstBand : (hat ? audio::kHatFirstBand : audio::kKickFirstBand));
            view.rangeLast = static_cast<int>((band == 1 ? audio::kSnareEndBand : (hat ? kSpectrumBands : audio::kKickEndBand)) - 1);
        }
        outputs.setMonitor(view);
    }

    /// Füttert den eigenen Erkenner; ein neuer Bereich beginnt mit leerem Erkenner (und Zählerstand 0).
    void feedCustom(const audio::AudioFrame& frame, std::pair<std::size_t, std::size_t> range, double delta) {
        if (!custom_ || range != customRange_) {
            const double hop = delta > 0.001 ? delta : 0.02;  // so oft sieht der Erkenner ein neues Spektrum
            custom_.emplace(hop, range.first, range.second + 1, kCustomMinInterval);
            customRange_ = range;
            lastFrameCount_ = frame.frameCount + 1;  // das aktuelle Spektrum zählt als neu
        }
        if (frame.frameCount != lastFrameCount_) {
            custom_->push(frame.spectrum, frame.audioTime);
            lastFrameCount_ = frame.frameCount;
        }
    }

    std::shared_ptr<AudioStore> store_;
    std::shared_ptr<values::TempoClock> tempo_;
    // Beat der Musik (Tempo, und Treffer bei Quelle "Beat")
    bool beatSeen_{false};
    std::uint64_t lastBeatCount_{0};
    double lastBeat_{-1e9};
    double beatAccent_{1.0};
    // Instrument (Kick, Snare, Hi-Hat, eigener Bereich)
    bool instrumentSeen_{false};
    std::uint64_t lastInstrumentCount_{0};
    int lastBand_{0};
    double lastInstrument_{-1e9};
    double instrumentAccent_{1.0};
    std::optional<audio::OnsetDetector> custom_;
    std::pair<std::size_t, std::size_t> customRange_{0, 0};
    std::uint64_t lastFrameCount_{0};
};

}  // namespace

std::vector<values::CpuNodeDefinition> audioTriggerNodes(std::shared_ptr<audio::AudioStore> store, std::shared_ptr<values::TempoClock> tempo) {
    using graph::PortType;
    if (!store) {
        store = std::make_shared<AudioStore>();  // ohne Quelle: dauerhaft "kein Signal"
    }
    std::vector<values::CpuNodeDefinition> nodes;
    nodes.push_back(cpuNode("wh.value.onset", "Audio Trigger", "Audio",
                            {valueOutput("beat", "Hit", PortType::Trigger), valueOutput("pulse", "Pulse", PortType::Scalar),
                             valueOutput("strength", "Strength", PortType::Scalar), valueOutput("age", "Age (s)", PortType::Scalar),
                             valueOutput("phase", "Phase", PortType::Scalar), valueOutput("bpm", "BPM", PortType::Scalar),
                             valueOutput("present", "Signal", PortType::Boolean)},
                            {choice("band", "Listen to", kSources, 0), number("from", "From (Hz, custom range)", 100.0, 40.0, 16000.0),
                             number("to", "To (Hz, custom range)", 400.0, 40.0, 16000.0), number("threshold", "Min. strength", 1.0, 1.0, 6.0),
                             number("decay", "Pulse decay (s)", 0.2, 0.0, 5.0),
                             number("manualBpm", "Fixed tempo (BPM, 0 = detect)", 0.0, 0.0, 300.0),
                             toggle("globalTempo", "Global tempo (shared tempo clock)", false)},
                            [store, tempo] { return std::make_unique<AudioTriggerKernel>(store, tempo); }));
    nodes.back().descriptor.liveView = graph::LiveView::Spectrum;
    return nodes;
}

}  // namespace whitehole::nodes::detail
