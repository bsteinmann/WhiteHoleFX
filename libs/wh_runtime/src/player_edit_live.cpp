// player_edit_live.cpp: Änderungen am Editor-Graphen während des Live-Betriebs (Teil des Players).
//
// Warum es diese Datei gibt: Im Live-Betrieb rechnet die Session den Graphen der Decks (LiveDecks), nicht den des
// Editors. Bis Stufe 1 des Live-Fensters war der Editor dann gesperrt. Damit man Looks auf der Bühne nachbessern und neu
// anlegen kann (docs/entwurf-live-fenster.md, Stufe 2), dürfen Editier-Aufrufe die Session im Live-Betrieb nicht mehr
// anfassen: ein neu übersetzter Live-Graph hielte die Überblendung an, ein Neuaufbau ließe die Ausgabe abreißen. Alle
// Editier-Aufrufe melden ihre Änderung deshalb hier, statt die Markierungen für step() selbst zu setzen.
#include "whitehole/runtime/player.hpp"

namespace whitehole::runtime {

void Player::editorChanged(EditorChange change) {
    if (live_) {
        if (workbench_ && change == EditorChange::Values) {
            live_->syncWorkbenchParameters(project_->graph);  // ein Regler: nur Werte, kein neuer Shader
            valuesDirty_ = true;
            return;
        }
        editorPending_ = true;  // stopLive baut ohnehin neu auf
        if (workbench_) {
            benchDirty_ = true;  // advanceWorkbench baut die Kopie neu, sobald es ruhig ist
            benchEditedAt_ = liveNow();
        }
        return;
    }
    switch (change) {
        case EditorChange::Values: valuesDirty_ = true; break;
        case EditorChange::Graph: graphDirty_ = true; break;
        case EditorChange::Rebuild:
            graphDirty_ = true;
            rebuildDirty_ = true;
            break;
    }
}

void Player::setLiveWorkbench(bool on) {
    if (workbench_ == on) {
        return;
    }
    workbench_ = on;
    benchDirty_ = false;
    if (!live_ || !project_) {
        return;
    }
    if (on) {
        (void)live_->setWorkbench(project_->graph, project_->target);  // ein Fehler zeigt sich als leere Vorschau
        editorPending_ = false;
    } else {
        live_->clearWorkbench();
    }
}

void Player::advanceWorkbench(double now) {
    if (!live_ || !workbench_ || !benchDirty_ || !project_) {
        return;
    }
    // Ein neuer Shader hielte eine laufende Überblendung an (die Ausgabe zeigt bis zum Ende des Übersetzens den alten
    // Stand): erst danach. Und erst, wenn der Editor eine Weile Ruhe gibt, damit nicht jeder Zwischenschritt übersetzt.
    if (live_->status().fading || now - benchEditedAt_ < kWorkbenchSettleSeconds) {
        return;
    }
    benchDirty_ = false;
    editorPending_ = false;
    (void)live_->setWorkbench(project_->graph, project_->target);
    if (session_) {
        session_->cancelPrefetches();  // die vorab übersetzten Felder enthielten noch die alte Werkbank
    }
    livePrefetch_ = LivePrefetch{};
}

std::vector<graph::PortRef> Player::extrasOf(const LiveDecks& decks) const {
    std::vector<graph::PortRef> extras = splitPreview_ ? decks.deckOutputs() : std::vector<graph::PortRef>{};
    if (const std::optional<graph::PortRef> bench = decks.workbenchOutput()) {
        extras.push_back(*bench);
    }
    return extras;
}

}  // namespace whitehole::runtime
