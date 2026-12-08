// cue_runner.cpp: Zustandsmaschine der Cuelist (siehe cue_runner.hpp).
#include "whitehole/runtime/cue_runner.hpp"

#include <algorithm>
#include <cctype>

namespace whitehole::runtime {

namespace {

bool sameKey(const std::string& a, const std::string& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
           });
}

}  // namespace

void CueRunner::load(std::vector<project::Cue> cues) {
    cues_ = std::move(cues);
    stop();
}

bool CueRunner::start(double now) {
    stop();
    if (cues_.empty()) {
        return false;
    }
    running_ = true;
    current_ = 0;
    fadeStart_ = now;
    fadeEnd_ = now;  // Cue 0 steht sofort; der Time-Auslöser des zweiten zählt ab jetzt
    return true;
}

void CueRunner::stop() {
    running_ = false;
    current_ = -1;
    pending_ = -1;
    nextOverride_ = -1;
    manual_ = -1;
    dmxFor_ = -1;
    dmxHigh_ = false;
    fadeStart_ = 0.0;
    fadeEnd_ = 0.0;
}

int CueRunner::nextIndex() const noexcept {
    if (nextOverride_ >= 0 && nextOverride_ < static_cast<int>(cues_.size())) {
        return nextOverride_;
    }
    const int next = current_ + 1;
    return next < static_cast<int>(cues_.size()) ? next : -1;
}

void CueRunner::trigger(int index, double now) {
    const project::Cue& cue = cues_[static_cast<std::size_t>(index)];
    current_ = index;
    nextOverride_ = -1;  // ein Auslösen verbraucht die Vormerkung
    manual_ = -1;        // ein anderer Auslöser beendet die Überblendung von Hand
    pending_ = index;
    pendingDue_ = now + cue.delay;
    fadeStart_ = pendingDue_;
    fadeEnd_ = pendingDue_ + cue.fade;
    dmxFor_ = -1;  // der nächste Cue merkt sich den Zustand seines Kanals neu
}

bool CueRunner::fire(int index, double now) {
    if (!running_ || index < 0 || index >= static_cast<int>(cues_.size())) {
        return false;
    }
    trigger(index, now);
    return true;
}

void CueRunner::replace(std::vector<project::Cue> cues, const std::vector<int>& origin) {
    std::vector<int> from = origin;
    if (from.size() != cues.size()) {
        from.resize(cues.size());
        for (std::size_t i = 0; i < from.size(); ++i) {
            from[i] = static_cast<int>(i);
        }
    }
    const auto newIndexOf = [&from](int old) {
        if (old >= 0) {
            for (std::size_t i = 0; i < from.size(); ++i) {
                if (from[i] == old) {
                    return static_cast<int>(i);
                }
            }
        }
        return -1;
    };
    if (running_) {
        int current = newIndexOf(current_);
        if (current < 0) {  // entfernt: der davor erhaltene Cue gilt als aktuell
            for (int i = static_cast<int>(from.size()) - 1; i >= 0; --i) {
                if (from[static_cast<std::size_t>(i)] >= 0 && from[static_cast<std::size_t>(i)] < current_) {
                    current = i;
                    break;
                }
            }
        }
        current_ = current;
        pending_ = newIndexOf(pending_);  // ein entfernter wartender Cue fällt weg
        nextOverride_ = newIndexOf(nextOverride_);
        manual_ = newIndexOf(manual_);  // ein gelöschtes Ziel beendet die Überblendung von Hand
        dmxFor_ = -1;
    }
    cues_ = std::move(cues);
}

bool CueRunner::setNext(int index) {
    if (!running_ || index < 0 || index >= static_cast<int>(cues_.size())) {
        return false;
    }
    nextOverride_ = index;
    dmxFor_ = -1;  // der neue nächste Cue merkt sich den Zustand seines Kanals neu
    return true;
}

std::optional<int> CueRunner::beginManual() {
    if (!running_ || pending_ >= 0) {
        return std::nullopt;
    }
    if (manual_ >= 0) {
        return manual_;
    }
    const int next = nextIndex();
    if (next < 0) {
        return std::nullopt;
    }
    manual_ = next;
    return next;
}

void CueRunner::cancelManual() { manual_ = -1; }

void CueRunner::becomeCurrent(int index, double fadeStart, double fadeEnd) {
    current_ = index;
    manual_ = -1;
    pending_ = -1;
    if (nextOverride_ == index) {
        nextOverride_ = -1;  // die Vormerkung galt dem gerade eingeblendeten Cue
    }
    fadeStart_ = fadeStart;
    fadeEnd_ = fadeEnd;
    dmxFor_ = -1;
}

void CueRunner::completeManual(double now) {
    if (running_ && manual_ >= 0) {
        becomeCurrent(manual_, now, now);
    }
}

void CueRunner::takeOverManual(double now, double fadeSeconds, double progress) {
    if (running_ && manual_ >= 0) {
        const double fade = std::max(0.0, fadeSeconds);
        const double done = std::clamp(progress, 0.0, 1.0);
        becomeCurrent(manual_, now - done * fade, now + (1.0 - done) * fade);  // status() zeigt den Fortschritt weiter
    }
}

bool CueRunner::goBack(double now) {
    if (!running_ || current_ < 1) {
        return false;
    }
    trigger(current_ - 1, now);
    return true;
}

std::optional<int> CueRunner::update(double now, const CueEvents& events) {
    if (!running_) {
        return std::nullopt;
    }
    // 1. Tasten springen zu "ihrem" Cue, von jedem Stand aus.
    for (const std::string& key : events.keys) {
        for (std::size_t i = 0; i < cues_.size(); ++i) {
            if (cues_[i].trigger == project::CueTrigger::Key && sameKey(cues_[i].key, key)) {
                trigger(static_cast<int>(i), now);
                break;
            }
        }
    }
    // 2. Der nächste Cue wartet auf seinen Auslöser (GO löst immer aus). Während von Hand geblendet wird, entscheidet
    //    der Fader (GO übergibt dann im Player an die Uhr, siehe takeOverManual).
    if (const int next = nextIndex(); next >= 0 && manual_ < 0) {
        const project::Cue& cue = cues_[static_cast<std::size_t>(next)];
        bool fires = events.go;
        switch (cue.trigger) {
            case project::CueTrigger::Go: break;
            case project::CueTrigger::Time: fires = fires || now >= fadeEnd_ + cue.time; break;
            case project::CueTrigger::Key: break;
            case project::CueTrigger::Audio: fires = fires || events.beat; break;
            case project::CueTrigger::Dmx: {
                const std::optional<int> value = events.dmx ? events.dmx(cue) : std::nullopt;
                const bool high = value && *value >= static_cast<int>(cue.dmxThreshold);
                if (dmxFor_ != next) {
                    dmxFor_ = next;  // erster Blick auf diesen Kanal: ein schon hoher Regler löst nicht aus
                    dmxHigh_ = high;
                } else {
                    fires = fires || (high && !dmxHigh_);
                    dmxHigh_ = high;
                }
                break;
            }
        }
        if (fires) {
            trigger(next, now);
        }
    }
    // 3. Ist die Wartezeit des ausgelösten Cues um, beginnt seine Überblendung.
    if (pending_ >= 0 && now >= pendingDue_) {
        const int due = pending_;
        pending_ = -1;
        return due;
    }
    return std::nullopt;
}

CueRunnerStatus CueRunner::status(double now) const {
    CueRunnerStatus s;
    s.running = running_;
    if (!running_) {
        return s;
    }
    s.current = current_;
    s.next = nextIndex();
    s.pending = pending_;
    s.manual = manual_;
    s.pendingSeconds = pending_ >= 0 ? std::max(0.0, pendingDue_ - now) : 0.0;
    if (pending_ < 0 && now < fadeEnd_ && fadeEnd_ > fadeStart_) {
        s.fading = true;
        s.fadeProgress = std::clamp((now - fadeStart_) / (fadeEnd_ - fadeStart_), 0.0, 1.0);
    }
    return s;
}

}  // namespace whitehole::runtime
