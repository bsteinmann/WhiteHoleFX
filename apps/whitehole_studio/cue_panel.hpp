// cue_panel.hpp: die Cuelist im Fenster (Issue #21): Tabelle der Cues, Start/Stopp, GO.
//
// Warum es das gibt: Looks einzeln abzurufen genügt für Improvisation, eine Show braucht eine Reihenfolge mit
// Auslösern (GO, Zeit, Taste, DMX, Beat) und Zeiten (Delay, Fade). Die Liste gehört zum Projekt; dieses Panel zeigt und
// bearbeitet sie und zeigt im Betrieb, welcher Cue läuft (grün), welcher als Nächstes dran ist (orange) und welcher
// noch im Delay wartet (gelb). Der Ablauf selbst steckt im Player (cuesStart, cueGo, ...).
//
// Die Liste lässt sich auch bei laufender Cuelist bearbeiten (Klick in ein Feld, Ziehen an der Nummer, Cue +/−, Pfeile):
// Aktueller und nächster Cue folgen ihrem Cue, Änderungen gelten ab dem nächsten Auslösen. Springen geht nur in zwei
// Schritten: "Als Nächsten setzen" (Knopf oder Rechtsklick), dann GO; "GO −" geht einen Cue zurück.
//
// Jede Zeile zeigt in der Look-Spalte ein Mini-Bild des Looks (das Standbild vom Speichern, wie auf dem Look-Knopf im
// Live-Fenster); Schwarz-Cues haben keins.
//
// Start und Stopp erledigt das Hauptfenster (es muss dafür in den Live-Modus wechseln); das Panel meldet nur den
// Wunsch. Tasten-Cues bekommen beim Start je ein Tastenkürzel, das beim Stopp wieder verschwindet.
#pragma once

#include <QWidget>

#include <vector>

#include "cue_table.hpp"
#include "whitehole/runtime/player.hpp"

class QIcon;
class QLabel;
class QMenu;
class QPushButton;
class QSlider;
class QShortcut;
class QVariant;

namespace whitehole::studio {

class CuePanel : public QWidget {
    Q_OBJECT

public:
    explicit CuePanel(runtime::Player& player, QWidget* parent = nullptr);

    /// Baut die Tabelle aus der Liste im Player neu auf (nach Laden oder Ändern).
    void rebuild();
    /// Setzt die Mini-Bilder der Looks in der Liste neu (nach Speichern, Überschreiben oder Löschen eines Looks).
    void refreshThumbnails();
    /// Zeigt die Zeile ein Mini-Bild? (für den Rauchtest)
    [[nodiscard]] bool hasThumbnail(int row) const;
    /// Färbt die Zeilen nach dem Zustand des Ablaufs und gleicht die Tastenkürzel ab (jeden Frame; billig).
    void refresh();

    [[nodiscard]] int cueCount() const;
    /// Hängt einen Cue an (Look: der gewählte oder der erste). Gibt es keine Looks, wird es ein Schwarz-Cue.
    bool addCue();
    bool removeSelected();
    bool moveSelected(int delta);
    /// Setzt den Cue in Zeile `from` an die Stelle `to` (Ziehen in der Liste); die anderen rücken nach.
    bool moveRow(int from, int to);
    /// Ändert ein Feld (Spalte 1 Name, 2 Look, 4 Delay, 5 Fade, 6 Notiz); das Ziel der Zell-Editoren, auch für den Rauchtest.
    bool editCell(int row, int column, const QVariant& value);
    /// Merkt die gewählte Zeile als nächsten Cue vor (GO löst ihn aus); nur bei laufender Cuelist.
    bool setNextSelected();
    /// Ein Cue zurück (GO −).
    bool goBack();
    /// Stellt den Fader (0..1) wie von Hand; Ziel ist Player::cueFader. Für den Rauchtest; ein Regler am MIDI-Controller oder
    /// DMX-Kanal stellt Player::cueFader selbst, der Schieber hier folgt ihm (refresh).
    void setFaderPosition(double position);
    /// Zeigt die Tasten für GO und GO − (Tastenkürzel im PortableText, leer = keine) in den Tipps der Knöpfe.
    void setKeyHints(const QString& goKey, const QString& backKey);
    /// Stellung des Schiebers 0..1 (für den Rauchtest).
    [[nodiscard]] double faderValue() const;
    /// Ersetzt den Cue in einer Zeile (der Dialog ruft das auf, der Rauchtest auch).
    bool applyCue(int row, const project::Cue& cue);
    bool editRow(int row);
    /// Setzt den Auslöser eines Cues (Kontextmenü der Auslöser-Spalte). Die anderen Werte (Zeit, DMX-Kanal, ...) bleiben, wie sie
    /// sind. Ein Tasten-Auslöser ohne Taste ist ungültig: dann fragt der Dialog die Taste ab (Abbrechen lässt alles, wie es war).
    bool setTrigger(int row, project::CueTrigger trigger);
    /// Das Kontextmenü für einen Rechtsklick auf Zeile `row`, Spalte `column`. In der Auslöser-Spalte stehen die Auslöser direkt zur
    /// Auswahl (der aktuelle ist angehakt). Gehört dem Aufrufer (deleteLater); getrennt von showContextMenu, damit der Rauchtest
    /// es prüfen kann, ohne es auszuführen.
    [[nodiscard]] QMenu* buildContextMenu(int row, int column);
    /// Ein Klick auf eine Zelle, wie ihn die Maus auslöst (Editor des Feldes; Nummer und Auslöser tun nichts). Auch für den Rauchtest.
    void clickCell(int row, int column);
    [[nodiscard]] int selectedRow() const;

Q_SIGNALS:
    void failed(const QString& message);
    void changed();         // die Liste wurde verändert
    void startRequested();  // "Start": das Hauptfenster geht in den Live-Modus und startet den Ablauf
    void stopRequested();

private:
    bool commit(std::vector<project::Cue> cues, std::vector<int> origin, int selectRow);
    void syncShortcuts();
    void updateButtons();
    void showContextMenu(const QPoint& at);
    [[nodiscard]] QIcon thumbnailOf(int row) const;

    runtime::Player& player_;
    CueTable* table_{nullptr};
    QPushButton* startButton_{nullptr};
    QPushButton* goButton_{nullptr};
    QPushButton* backButton_{nullptr};
    QPushButton* nextButton_{nullptr};
    QSlider* fader_{nullptr};
    QLabel* faderLabel_{nullptr};
    bool faderLatchedShown_{false};
    QPushButton* addButton_{nullptr};
    QPushButton* removeButton_{nullptr};
    QPushButton* editButton_{nullptr};
    QPushButton* upButton_{nullptr};
    QPushButton* downButton_{nullptr};
    std::vector<QShortcut*> shortcuts_;
    bool shortcutsActive_{false};
    int lastCurrent_{-2};
    int lastNext_{-2};
    int lastPending_{-2};
    int lastManual_{-2};
};

}  // namespace whitehole::studio
