// cue_runner.hpp: der Ablauf einer Cuelist als reine Zustandsmaschine (Issue #21).
//
// Warum es diese Datei gibt: Welcher Cue wann dran ist, hängt von Auslösern ab (Knopf, Zeit, Taste, DMX-Wert, Beat) und
// von Zeiten (Delay, Fade). Das ist Logik ohne GPU, ohne Uhr und ohne Netzwerk: Die Zeit und die Ereignisse kommen als
// Parameter herein, heraus kommt "führe jetzt Cue N aus". Dadurch lässt sich jeder Fall genau testen; der Player
// (player_cues.cpp) übersetzt nur noch in Look-Wechsel auf den Live-Decks.
//
// Ablauf wie am Pult: Es gibt immer einen "nächsten" Cue (nach dem zuletzt ausgelösten). Er wartet auf seinen Auslöser:
//   Go     nur auf den GO-Knopf,           Time   auf `time` Sekunden nach dem Ende der vorigen Überblendung,
//   Key    auf seine Taste (von jedem Stand aus, springt auch rückwärts),
//   Dmx    auf einen Anstieg des Kanals auf die Schwelle (ein schon hoher Regler löst nicht aus),
//   Audio  auf den nächsten Beat.
// Der GO-Knopf löst den nächsten Cue immer aus, gleich welcher Auslöser dort steht. Nach dem Auslösen vergeht `delay`,
// dann soll die Überblendung beginnen (execute); ein neuer Auslöser in der Wartezeit ersetzt den wartenden Cue.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "whitehole/project/cue.hpp"

namespace whitehole::runtime {

/// Was seit dem letzten update() von außen geschah.
struct CueEvents {
    bool go{false};                  // GO-Knopf
    std::vector<std::string> keys;   // gedrückte Tasten (Namen wie im Cue)
    bool beat{false};                // seit dem letzten Aufruf kam mindestens ein Beat
    /// Wert (0..255) des DMX-Kanals, den der Cue beobachtet; leer, wenn kein frisches Signal da ist.
    std::function<std::optional<int>(const project::Cue&)> dmx;
};

struct CueRunnerStatus {
    bool running{false};
    int current{-1};   // zuletzt ausgelöster Cue (auch wenn seine Überblendung noch wartet); -1 = keiner
    int next{-1};      // wartet auf seinen Auslöser; -1 = Ende der Liste
    int pending{-1};   // ausgelöst, Delay läuft noch
    double pendingSeconds{0.0};  // Rest des Delays
    bool fading{false};          // die Überblendung des aktuellen Cues läuft
    double fadeProgress{1.0};    // 0..1
    int manual{-1};              // Cue, zu dem der Fader gerade von Hand blendet; -1 = keiner
};

class CueRunner {
public:
    /// Setzt die Liste und hält an.
    void load(std::vector<project::Cue> cues);
    [[nodiscard]] const std::vector<project::Cue>& cues() const noexcept { return cues_; }

    /// Beginnt bei Cue 0, der sofort und ohne Überblendung gilt (der Player zeigt seinen Look direkt).
    /// Ohne Cues ein No-op. Liefert, ob die Liste läuft.
    bool start(double now);
    void stop();
    [[nodiscard]] bool running() const noexcept { return running_; }

    /// Löst einen bestimmten Cue aus (Doppelklick in der Liste): Delay, dann Überblendung.
    /// Außerhalb 0..n-1 oder angehalten: false.
    bool fire(int index, double now);

    /// Tauscht die Liste im Lauf aus (Cuelist bearbeiten, während sie läuft). `origin[i]` ist der alte Index des neuen
    /// Cues i, -1 für einen neuen. Aktueller, wartender und vorgemerkter Cue folgen ihrem Cue, nicht der Position; ist der
    /// aktuelle Cue entfernt, gilt der davor erhaltene als aktueller (der nächste bleibt der Nachfolger der Lücke). Ein
    /// laufendes Delay/Fade und die Zeiten laufen unverändert weiter: Änderungen gelten ab dem nächsten Auslösen.
    /// Passt `origin` nicht zur Länge, gilt die Reihenfolge als unverändert (Index i bleibt Index i).
    void replace(std::vector<project::Cue> cues, const std::vector<int>& origin);

    /// Merkt einen Cue als nächsten vor: GO löst ihn aus, die Vorschau zeigt ihn, der aktuelle läuft ungestört weiter.
    /// Bis zum nächsten Auslösen gültig. Außerhalb 0..n-1 oder angehalten: false.
    bool setNext(int index);

    /// Ein Cue zurück: löst den Cue vor dem aktuellen aus, mit dessen eigenem Delay und eigener Fadezeit.
    /// Beim ersten Cue oder angehalten: false.
    bool goBack(double now);

    /// Manuelles Überblenden (Pult-Fader, Cuelist-Schritt 3). Der Runner merkt sich nur, zu welchem Cue von Hand geblendet
    /// wird; das Mischen selbst machen die Live-Decks. Solange von Hand geblendet wird, lösen Zeit, Beat und DMX den
    /// nächsten Cue nicht aus (GO übergibt an die Uhr, siehe takeOverManual).
    ///
    /// Beginnt eine manuelle Überblendung zum nächsten Cue und liefert ihn (der Player lädt seinen Look vor). Läuft schon
    /// eine, kommt derselbe Cue zurück. Nichts, wenn angehalten, am Ende der Liste oder während ein Cue im Delay wartet.
    [[nodiscard]] std::optional<int> beginManual();
    /// Fader zurück auf 0: Die manuelle Überblendung entfällt, der aktuelle Cue bleibt.
    void cancelManual();
    /// Fader auf 100 %: Der von Hand eingeblendete Cue wird aktuell (ohne Delay, die Zeit-Auslöser zählen ab `now`).
    void completeManual(double now);
    /// GO während der manuellen Überblendung: Die Uhr blendet von `progress` (0..1) mit der Fadezeit `fadeSeconds` des Cues
    /// zu Ende (Rest: (1 - progress) · fadeSeconds); der Cue gilt als ausgelöst.
    void takeOverManual(double now, double fadeSeconds, double progress);
    [[nodiscard]] int manualIndex() const noexcept { return manual_; }

    /// Zeit und Ereignisse einarbeiten. Liefert den Cue, dessen Überblendung jetzt beginnen soll.
    [[nodiscard]] std::optional<int> update(double now, const CueEvents& events);

    [[nodiscard]] CueRunnerStatus status(double now) const;

private:
    [[nodiscard]] int nextIndex() const noexcept;
    void trigger(int index, double now);
    void becomeCurrent(int index, double fadeStart, double fadeEnd);

    std::vector<project::Cue> cues_;
    bool running_{false};
    int current_{-1};
    int pending_{-1};
    int nextOverride_{-1};
    int manual_{-1};  // Ziel der manuellen Überblendung; -1 = keine  // per setNext vorgemerkter Cue; -1 = der Nachfolger des aktuellen
    double pendingDue_{0.0};
    double fadeStart_{0.0};
    double fadeEnd_{0.0};  // Ende der Überblendung des aktuellen Cues (Bezug für Time-Auslöser)
    // DMX-Flanke: für welchen Cue der letzte Zustand gilt und ob er hoch war
    int dmxFor_{-1};
    bool dmxHigh_{false};
};

}  // namespace whitehole::runtime
