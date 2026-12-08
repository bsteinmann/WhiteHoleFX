// player_cue_fader.cpp: der manuelle Cue-Fader im Player (Cuelist-Schritt 3, siehe docs/entwurf-cuelist.md).
//
// Warum eine eigene Datei: Der Fader verbindet drei Zustände, die sonst getrennt leben: den Ablauf der Cuelist
// (CueRunner: welcher Cue ist das Ziel), die Live-Decks (das Mischverhältnis, LiveDecks::setManualProgress) und die
// Stellung des Bedienelements (muss nach einem fertigen Übergang erst zurück auf 0, wie am Pult). player_cues.cpp ist
// dafür zu voll, und die Regeln stehen so an einer Stelle.
#include <algorithm>
#include <cmath>

#include "whitehole/runtime/player.hpp"

namespace whitehole::runtime {

Result<void> Player::cueFader(double position) {
    if (!std::isfinite(position)) {
        return Error{ErrorCode::InvalidArgument, "Die Fader-Stellung ist ungültig"};
    }
    position = std::clamp(position, 0.0, 1.0);
    cueFaderPosition_ = position;
    if (!cueRunner_.running() || !live_ || !project_) {
        return {};  // nur die Stellung merken: beim Start entscheidet sie, ob der Fader erst zurück muss
    }
    if (cueFaderLatched_) {
        if (position <= 0.0) {
            cueFaderLatched_ = false;
        }
        return {};
    }
    if (cueRunner_.manualIndex() < 0) {
        if (position <= 0.0) {
            return {};
        }
        if (live_->status().fading || cueRunner_.status(liveNow()).pending >= 0) {
            // Ein Zeit-Fade oder Delay läuft: nicht hineingreifen. Danach erst wieder ab 0, damit nichts springt.
            cueFaderLatched_ = true;
            return {};
        }
        const std::optional<int> target = cueRunner_.beginManual();
        if (!target) {
            return {};  // Ende der Liste
        }
        clearFlash();
        cuePreviewFor_ = -1;
        if (const Result<void> armed = armCue(*target); !armed.ok()) {
            cueRunner_.cancelManual();
            return armed;
        }
        cuePreviewFor_ = *target;  // das verdeckte Deck trägt jetzt den Look des Ziels (zurück auf 0: bleibt als Vorschau)
    }
    if (live_->setManualProgress(position)) {
        valuesDirty_ = true;
        liveLast_.reset();
    }
    if (position >= 1.0) {
        cueRunner_.completeManual(liveNow());
        cueFaderLatched_ = true;  // für den folgenden Cue zurück auf 0
    } else if (position <= 0.0) {
        cueRunner_.cancelManual();
    }
    return {};
}

void Player::takeOverCueFader() {
    const int index = cueRunner_.manualIndex();
    const project::Cue& cue = project_->cues[static_cast<std::size_t>(index)];
    const double progress = live_->status().progress;
    if (const Result<void> go = live_->go(cue.fade); !go.ok()) {
        cueError_ = go.error();
        return;
    }
    cueRunner_.takeOverManual(liveNow(), cue.fade, progress);
    cueFaderLatched_ = cueFaderPosition_ > 0.0;
    valuesDirty_ = true;
    liveLast_.reset();  // die Uhr zählt ab dem nächsten Frame
}

}  // namespace whitehole::runtime
