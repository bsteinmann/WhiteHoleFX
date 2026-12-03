// builtin_tap_tempo.hpp: der Takt aus Tipp-Schaltern (und festem Tempo) als eigener Rechenkern.
//
// Warum es diese Datei gibt: Den Takt aus Tipps brauchen zwei Nodes: der ältere "Tap Tempo" (wh.value.tap, jetzt in der
// Palette ausgeblendet) und der Node "Tempo" in der Quelle "Eigenes Tempo". Statt die Rechnung zu kopieren, steht sie hier
// einmal, zusammen mit BeatClock (Puls und Phase aus Schlagzeit und Tempo), das auch der Node Beat benutzt.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "builtin_internal.hpp"

namespace whitehole::nodes::detail {

/// Gemeinsame Ausgabe für Beat und Tap-Tempo: Puls, Phase und Trigger aus Schlagzeit und Tempo.
struct BeatClock {
    double lastBeat{-1e9};  // Engine-Zeit des letzten Schlags

    /// `beatNow`: in diesem Bild fällt ein Schlag, zur Zeit `beatTime`.
    void emit(const values::KernelContext& context, bool beatNow, double beatTime, double bpm, double decay,
              values::KernelOutputs& outputs) {
        const double now = context.time.time.count();
        if (beatNow) {
            lastBeat = beatTime;
        }
        const double elapsed = std::max(0.0, now - lastBeat);
        const double pulse = decay > 1e-6 ? std::exp(-elapsed / decay) : (beatNow ? 1.0 : 0.0);
        const double phase = bpm > 0.0 ? std::fmod(elapsed * bpm / 60.0, 1.0) : 0.0;
        outputs.set("beat", beatNow);
        outputs.set("pulse", pulse);
        outputs.set("phase", phase);
        outputs.set("bpm", bpm);
    }
};

class TapTempoKernel final : public values::ICpuKernel {
public:
    void evaluate(const values::KernelContext& context, values::KernelOutputs& outputs) override {
        const auto& in = context.inputs;
        const double now = context.time.time.count();

        const bool tap = in.boolean("tap", false);
        const bool tapped = tap && !wasTapping_;  // steigende Flanke zählt
        wasTapping_ = tap;
        if (tapped) {
            if (haveTap_ && now - lastTap_ <= 2.0) {
                intervals_.push_back(now - lastTap_);
                if (intervals_.size() > 4) {
                    intervals_.erase(intervals_.begin());
                }
                double sum = 0.0;
                for (const double v : intervals_) {
                    sum += v;
                }
                tapBpm_ = std::clamp(60.0 / (sum / static_cast<double>(intervals_.size())), 30.0, 300.0);
            } else {
                intervals_.clear();  // zu lange Pause: neue Folge
            }
            lastTap_ = now;
            haveTap_ = true;
            periodsDone_ = 0.0;
        }

        const double manual = in.number("manualBpm", 0.0);
        const double bpm = manual > 0.0 ? manual : tapBpm_;
        bool beatNow = tapped;
        double beatTime = now;
        if (!tapped && haveTap_ && bpm > 0.0) {
            // Nach dem letzten Tipp läuft der Takt weiter: ein Schlag je ganzer Periode.
            const double periods = std::floor((now - lastTap_) * bpm / 60.0);
            if (periods > periodsDone_) {
                beatNow = true;
                periodsDone_ = periods;
                beatTime = lastTap_ + periods * 60.0 / bpm;
            }
        }
        if (beatNow) {
            ++beats_;
        }
        clock_.emit(context, beatNow, beatTime, bpm, in.number("decay", 0.25), outputs);
    }

    /// Zahl der bisherigen Schläge (für den Ausgang "Count" des Nodes Tempo).
    [[nodiscard]] std::int64_t beats() const { return beats_; }

private:
    BeatClock clock_;
    std::int64_t beats_{0};
    bool wasTapping_{false};
    bool haveTap_{false};
    double lastTap_{0.0};
    double tapBpm_{0.0};
    double periodsDone_{0.0};
    std::vector<double> intervals_;
};

}  // namespace whitehole::nodes::detail
