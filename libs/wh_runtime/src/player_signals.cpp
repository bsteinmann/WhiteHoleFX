// player_signals.cpp: Live-Werte der CPU-Nodes für den Editor (Teil des Players, ausgelagert wegen der Dateigröße).
//
// Warum es das gibt: Der Editor soll zeigen, was an den Ausgängen gerade anliegt. Die Werte entstehen im Frame
// (Session -> Abtast-Stage -> ValueStore); hier wird nur gelesen, nie geschrieben.
#include "whitehole/runtime/player.hpp"

namespace whitehole::runtime {

std::vector<LiveSignal> Player::liveSignals() const {
    if (!session_) {
        return {};
    }
    std::vector<LiveSignal> signals = collectLiveSignals(session_->values());
    if (!live_) {
        return signals;
    }
    // Im Live-Betrieb gehören die Nummern der Session zum Live-Graphen: nur die Kopien der Werkbank zählen, unter der
    // Nummer ihres Editor-Nodes; alles andere (die Decks) kennt der Editor nicht.
    std::vector<LiveSignal> mapped;
    for (LiveSignal& signal : signals) {
        if (const std::optional<NodeId> editor = live_->editorNodeOf(signal.node)) {
            signal.node = *editor;
            mapped.push_back(std::move(signal));
        }
    }
    return mapped;
}

}  // namespace whitehole::runtime
