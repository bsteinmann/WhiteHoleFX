// player_cue_preview.cpp: Vorschau des nächsten Cues im Cuelist-Fenster (Cuelist-Schritt 5/6, docs/entwurf-cuelist.md).
//
// Warum eine eigene Datei: Das Fenster zeigt neben der Ausgabe, was der nächste Cue bringt. Dazu muss sein Look schon im
// verdeckten Deck liegen, bevor GO kommt - das ist die geteilte Vorschau des Live-Betriebs (player_live_preview.cpp), nur
// dass hier nicht der Bediener den Look vorlädt, sondern der Player ihn aus der Cuelist nimmt. Das Vorladen ist
// abschaltbar (setCuePreview), weil es Arbeit kostet und `liveStatus().armed` sonst bei laufender Cuelist leer bleibt.
#include "whitehole/runtime/live_look.hpp"
#include "whitehole/runtime/player.hpp"

namespace whitehole::runtime {

void Player::setCuePreview(bool on) {
    cuePreview_ = on;
    cuePreviewFor_ = -1;
}

const project::LookThumbnail* Player::cueThumbnail(int index) const {
    if (!project_ || index < 0 || static_cast<std::size_t>(index) >= project_->cues.size()) {
        return nullptr;
    }
    const project::Cue& cue = project_->cues[static_cast<std::size_t>(index)];
    if (cue.look.empty()) {
        return nullptr;  // Schwarz
    }
    const int look = findLook(project_->looks, cue.look);
    if (look < 0) {
        return nullptr;
    }
    const auto& thumbnail = project_->looks[static_cast<std::size_t>(look)].thumbnail;
    return thumbnail ? &*thumbnail : nullptr;
}

void Player::previewNextCue() {
    if (!cuePreview_ || !live_ || !project_ || !cueRunner_.running()) {
        return;
    }
    // Nur im ruhigen Zustand: Während einer Überblendung (Zeit oder Fader) oder eines Delays liegt im verdeckten Deck
    // gerade das Ziel; ein neues Vorladen würde die Überblendung abbrechen.
    const CueRunnerStatus status = cueRunner_.status(liveNow());
    if (cueRunner_.manualIndex() >= 0 || status.pending >= 0 || live_->status().fading) {
        return;
    }
    if (status.next < 0 || static_cast<std::size_t>(status.next) >= project_->cues.size() || cuePreviewFor_ == status.next) {
        return;
    }
    cuePreviewFor_ = status.next;  // auch bei einem Fehler (Look fehlt): nicht jeden Frame neu versuchen
    (void)armCue(status.next);
}

}  // namespace whitehole::runtime
