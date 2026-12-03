// live_decks.hpp: zwei Decks und eine Überblendung, damit ein Look in den nächsten übergehen kann.
//
// Warum es diese Datei gibt: Der Renderer rechnet einen einzigen Field-Graphen. Um von einem Effekt zum
// nächsten weich zu wechseln, müssen beide gleichzeitig laufen und gemischt werden. Dafür baut dieses
// Objekt einen eigenen Live-Graphen:
//
//     Deck A (Nodes von Look 1) ──┐
//                                 ├─ Crossfade ── Ausgang
//     Deck B (Nodes von Look 2) ──┘
//
// Ablauf wie am Lichtpult:
//   1. arm():  der nächste Look wird in das verdeckte Deck geladen (hier entsteht, wenn sich die Struktur
//              ändert, eine neue Shader-Pipeline - ein kurzer Ruckler, deshalb am besten vorher);
//   2. go():   die Überblendung läuft über die Fade-Zeit; dabei ändert sich nur ein Zahlenwert, es wird
//              nichts neu übersetzt;
//   3. advance() wird pro Frame mit der vergangenen Zeit aufgerufen und schiebt die Überblendung weiter.
// Nach dem Fade ist das neue Deck das sichtbare und das alte frei für den nächsten arm().
//
// Reine Logik auf einem Graphen: ohne GPU, ohne Uhr (die Zeit kommt als Parameter), daher genau testbar.
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "whitehole/core/result.hpp"
#include "whitehole/graph/graph_model.hpp"
#include "whitehole/project/project.hpp"

namespace whitehole::runtime {

struct LiveStatus {
    int current{-1};     // Look, der zu sehen ist (während eines Fades: der alte); -1 = keiner
    int armed{-1};       // vorgeladen und bereit für go(); -1 = keiner
    bool fading{false};
    int incoming{-1};    // während eines Fades: der neue Look
    double progress{1.0};  // 0..1 des laufenden Fades (1 = kein Fade)
    double fadeSeconds{0.0};
    bool manual{false};  // der laufende Fade folgt einem Fader (setManualProgress), nicht der Uhr
    /// Feld des Live-Rasters, aus dem der jeweilige Look kam (-1 = nicht über ein Feld, z. B. Cue oder Look-Auswahl).
    /// Liegt ein Look in zwei Feldern, zeigt nur das abgerufene Feld ihn als aktiv.
    int currentCell{-1};
    int armedCell{-1};
    int incomingCell{-1};
    /// Flash als Overlay (goOverlay): das verdeckte Deck liegt mit `overlayLevel` (0..1) Deckkraft über dem laufenden Look,
    /// der sichtbar und `current` bleibt. Ein Overlay und ein Fade schließen sich aus.
    bool overlay{false};
    int overlayLook{-1};
    int overlayCell{-1};
    double overlayLevel{0.0};
};

class LiveDecks {
public:
    explicit LiveDecks(std::shared_ptr<const graph::INodeRegistry> registry);

    /// Baut den Live-Graphen auf und zeigt `look` sofort (Deck A). Fehler: die von placeLook und connect.
    Result<void> start(const project::Look& look, int index, int cell = -1);

    /// Lädt `look` in das verdeckte Deck. Läuft gerade ein Fade, wird er zuerst abgeschlossen (die Ansicht
    /// springt dann sofort auf den neuen Look). Fehler: die von placeLook; bei einem Fehler bleibt das
    /// sichtbare Deck unberührt, das verdeckte zeigt einen durchsichtigen Platzhalter.
    Result<void> arm(const project::Look& look, int index, int cell = -1);

    /// Lädt Schwarz (eine durchsichtige Fläche) ins verdeckte Deck: go() blendet dann den aktuellen Look aus (Cuelist).
    Result<void> armBlank();

    /// Startet die Überblendung zum vorgeladenen Look in `fadeSeconds` (0 = sofort).
    /// Fehler: InvalidArgument (nichts vorgeladen, Zeit negativ oder nicht endlich).
    Result<void> go(double fadeSeconds);

    /// Schiebt einen laufenden Fade um `seconds` weiter (negativ oder nicht endlich zählt als 0).
    /// Liefert true, wenn sich dadurch ein Wert im Graphen geändert hat.
    bool advance(double seconds);

    /// Manuelle Überblendung (Fader): setzt den Fortschritt zum vorgeladenen Look direkt auf `progress` (0..1).
    /// Über 0 beginnt ein Fade, der nicht mit der Zeit läuft (advance() lässt ihn stehen); bei 1 ist der neue Look
    /// sichtbar und der Fade beendet; zurück auf 0 ist der Look wieder nur vorgeladen. go() während eines manuellen
    /// Fades übergibt an die Uhr und blendet von der erreichten Stelle zu Ende. Ohne vorgeladenen Look (oder während
    /// eines Zeit-Fades) wirkungslos. Liefert true, wenn sich dadurch ein Wert im Graphen geändert hat.
    bool setManualProgress(double progress);

    /// Legt den vorgeladenen Look als Overlay über den sichtbaren, statt zu ihm überzublenden: der sichtbare Look läuft weiter,
    /// der vorgeladene blendet in `fadeSeconds` (0 = sofort) auf volle Deckkraft ein. Folgt goOverlay direkt auf ein arm(),
    /// das ein anderes Overlay beendet hat, beginnt es bei dessen Deckkraft (kein Flackern beim Wechsel zwischen Overlays).
    /// Fehler: InvalidArgument (nichts vorgeladen, Zeit ungültig).
    Result<void> goOverlay(double fadeSeconds);
    /// Blendet ein Overlay in `fadeSeconds` (0 = sofort) aus; danach ist nur der sichtbare Look zu sehen. Ohne Overlay
    /// wirkungslos (false).
    bool releaseOverlay(double fadeSeconds);
    /// Beendet ein Overlay sofort (arm(), armBlank() und start() tun das auch). Der Look bleibt im verdeckten Deck liegen,
    /// wie nach einem gewöhnlichen Fade.
    void endOverlay() noexcept;

    /// Hat arm() oder start() den Aufbau des Graphen verändert (Nodes kamen oder gingen)? Wird mit dem
    /// Abfragen zurückgesetzt. Danach genügt ein Wertabgleich, bis der nächste Look geladen wird.
    [[nodiscard]] bool takeStructureChanged() noexcept;

    [[nodiscard]] const graph::Graph& graph() const noexcept { return graph_; }
    [[nodiscard]] const graph::PortRef& target() const noexcept { return target_; }
    [[nodiscard]] LiveStatus status() const noexcept;
    /// Ist gerade Deck A zu sehen (sonst B)? Davon hängt ab, in welches Deck der nächste Look kommt.
    [[nodiscard]] bool showsDeckA() const noexcept { return visible_ == Deck::A; }

    /// Die Ausgänge, die an den Mischer gehen: [0] = Deck A, [1] = Deck B (für die geteilte Vorschau als
    /// Zusatzausgänge des Shaders; sie ändern sich nur, wenn ein Look geladen wird). Leer vor start().
    [[nodiscard]] std::vector<graph::PortRef> deckOutputs() const;
    /// Welches Deck (0 = A, 1 = B) gerade den vorgeladenen oder einblendenden Look hält; nullopt, wenn nichts
    /// vorgeladen ist und nichts einblendet. Der Look dazu steht in status() (armed bzw. incoming, -1 = Schwarz).
    [[nodiscard]] std::optional<std::uint32_t> previewDeck() const noexcept;

    // --- Werkbank (Live-Fenster, docs/entwurf-live-fenster.md Stufe 3, live_workbench.cpp) ---------------------------
    // Eine Kopie des Editor-Graphen im Live-Graphen, damit der Editor im Live-Betrieb seinen Effekt sieht. Sie hängt nie
    // am Mischer, die Ausgabe sieht sie also nicht; die Session rechnet sie nur als Zusatzausgang (workbenchOutput).
    // Mehrere Output-Nodes werden wie im Editor zusammengefasst. Nodes mit Wirkung nach außen (DMX-Ausgang) bleiben
    // draußen, sonst sendete der Editor auf der Bühne mit.

    /// Ersetzt die Werkbank durch eine Kopie von `editor` mit Ausgang `target`. Ohne (gültigen) Ausgang bleibt sie leer.
    /// Fehler: die von applyClipboard; die Werkbank ist dann leer, die Decks bleiben unberührt.
    Result<void> setWorkbench(const graph::Graph& editor, const std::optional<graph::PortRef>& target);
    void clearWorkbench();
    /// Übernimmt die Parameter der Editor-Nodes in ihre Kopien (nur Werte, die Struktur bleibt): ein Regler im Editor
    /// braucht so keinen neuen Shader.
    void syncWorkbenchParameters(const graph::Graph& editor);
    [[nodiscard]] std::optional<graph::PortRef> workbenchOutput() const noexcept { return bench_.output; }
    /// Der Editor-Node, dessen Kopie `liveNode` ist; nullopt, wenn `liveNode` nicht zur Werkbank gehört.
    [[nodiscard]] std::optional<NodeId> editorNodeOf(NodeId liveNode) const;

private:
    enum class Deck { A, B };
    struct Slot {
        std::vector<NodeId> nodes;
        int look{-1};
        int cell{-1};  // Feld des Live-Rasters, aus dem der Look kam; -1 = keines
    };

    [[nodiscard]] Slot& slot(Deck deck) noexcept { return deck == Deck::A ? a_ : b_; }
    Result<void> load(Deck deck, const project::Look& look, int index, int cell);
    void clear(Deck deck);
    void fill(Deck deck);  // durchsichtiger Platzhalter in einem leeren Deck
    void finishFade();
    void setAmount(double amount);
    void showProgress();  // Mischwert aus progress_ und dem sichtbaren Deck
    void setMode(std::int64_t mode) noexcept;  // Modus des Mischers (0 Linear, 2/3 Overlay, builtin_blends.cpp)
    bool advanceOverlay(double seconds);
    [[nodiscard]] static Deck other(Deck deck) noexcept { return deck == Deck::A ? Deck::B : Deck::A; }
    /// Entfernt alle Nodes, die weder Mischer noch Deck noch Werkbank sind (Reste eines gescheiterten Einsetzens).
    void removeStray();

    struct Bench {
        std::vector<NodeId> nodes;                       // die Kopien im Live-Graphen
        std::vector<std::pair<NodeId, NodeId>> editor;   // Editor-Node -> Kopie
        std::optional<graph::PortRef> output;
    };

    graph::Graph graph_;
    graph::PortRef target_;
    NodeId mixer_;
    Slot a_;
    Slot b_;
    Deck visible_{Deck::A};
    bool armed_{false};
    bool fading_{false};
    bool manual_{false};
    double progress_{1.0};
    double fadeSeconds_{0.0};
    double amount_{0.0};
    bool structureChanged_{false};
    bool overlay_{false};
    double overlayLevel_{0.0};
    double overlayTarget_{0.0};
    double overlaySeconds_{0.0};
    std::optional<double> overlayCarry_;
    Bench bench_;  // Deckkraft eines von arm() beendeten Overlays, für ein direkt folgendes goOverlay
};

}  // namespace whitehole::runtime
