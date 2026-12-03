// player_edit_live.cpp: Änderungen am Editor-Graphen während des Live-Betriebs (Teil des Players).
//
// Warum es diese Datei gibt: Im Live-Betrieb rechnet die Session den Graphen der Decks (LiveDecks), nicht den des
// Editors. Bis Stufe 1 des Live-Fensters war der Editor dann gesperrt. Damit man Looks auf der Bühne nachbessern und neu
// anlegen kann (docs/entwurf-live-fenster.md, Stufe 2), dürfen Editier-Aufrufe die Session im Live-Betrieb nicht mehr
// anfassen: ein neu übersetzter Live-Graph hielte die Überblendung an, ein Neuaufbau ließe die Ausgabe abreißen. Alle
// Editier-Aufrufe melden ihre Änderung deshalb hier, statt die Markierungen für step() selbst zu setzen.
#include "whitehole/runtime/player.hpp"

namespace whitehole::runtime {

void Player::editorChanged(EditorChange change) noexcept {
    if (live_) {
        editorPending_ = true;  // Stufe 3 zeigt es in der Werkbank; stopLive baut ohnehin neu auf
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

}  // namespace whitehole::runtime
