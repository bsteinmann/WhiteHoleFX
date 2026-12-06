// node_editor.hpp: Ansicht zum Bearbeiten des Effektgraphen.
//
// Was man tun kann:
//   Node hinzufügen      Rechtsklick auf freie Fläche, Menü nach Kategorien; oder Strg+Leertaste
//                        und tippen (Suchfeld); oder aus der Node-Palette hereinziehen
//   Node entfernen       Entf, oder den Node auf die Node-Palette ziehen und loslassen
//   verschieben          Node ziehen (die Lage wird in der Projektdatei gespeichert)
//   verbinden            von einem Port zu einem passenden anderen ziehen; ein belegter Eingang
//                        wird ersetzt
//   löschen              Node oder Kabel anklicken, Entf (Mehrfachauswahl mit Strg oder Rahmen)
//   kopieren             Strg+C, einfügen Strg+V (an der Maus), duplizieren Strg+D; mit den Kabeln
//                        zwischen den ausgewählten Nodes, ein Schritt für Rückgängig
//   Ausgang wählen       Rechtsklick auf einen Field-Ausgang, "Als Ausgang setzen" (orange)
//   Ansicht              Mausrad zoomt, mittlere Taste verschiebt, Taste F zeigt alles
//
// Der Editor hält keinen eigenen Graphen: Jede Änderung geht über den Player, danach wird die
// Szene aus dem Graphen neu aufgebaut. So gibt es nur eine Wahrheit, und Fehler (Typ passt nicht,
// Zyklus) kommen als Text vom Player und erscheinen über `failed`.
#pragma once

#include <QGraphicsScene>
#include <QGraphicsView>
#include <QPointF>
#include <QSize>
#include <QString>

#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "node_items.hpp"
#include "whitehole/runtime/node_preset.hpp"
#include "whitehole/runtime/player.hpp"

class QDragEnterEvent;
class QDragLeaveEvent;
class QDragMoveEvent;
class QDropEvent;
class QEvent;
class QMenu;
class QMimeData;

namespace whitehole::studio {

class NodeEditor : public QGraphicsView {
    Q_OBJECT

public:
    explicit NodeEditor(runtime::Player& player, QWidget* parent = nullptr);
    ~NodeEditor() override;

    /// Baut die Szene neu auf und zeigt alle Nodes (nach dem Laden eines Projekts).
    void reset();
    /// Baut die Szene neu auf, die Ansicht bleibt.
    void rebuild();
    /// Zoomt so, dass alle Nodes zu sehen sind (höchstens im Maßstab 1:1).
    void showAll();
    /// Sicherung gegen eine leere Ansicht: Ist kein Node im sichtbaren Bereich (oder der Maßstab praktisch null),
    /// wird wie bei `showAll` alles eingepasst. Nach dem Ablegen aus der Palette aufgerufen.
    void ensureNodesVisible();

    /// Kopieren, Einfügen, Duplizieren (Strg+C, Strg+V, Strg+D). Eingefügt wird an `scenePos`
    /// (linke obere Ecke der Kopie) oder, ohne Angabe, an der Maus (sonst leicht versetzt).
    /// Die Kopie ist danach ausgewählt. Wahr, wenn etwas eingefügt wurde.
    bool copySelection();
    bool paste(const std::optional<QPointF>& scenePos = std::nullopt);
    bool duplicateSelection();
    [[nodiscard]] bool canPaste() const noexcept { return !clipboard_.empty(); }

    /// Presets: ausgewählte Nodes samt Kabeln als Datei merken und später als normale Nodes einfügen
    /// (siehe runtime/node_preset.hpp). Der Ordner gehört dem Aufrufer und muss den Editor überleben;
    /// ohne Ordner gibt es die Menüpunkte nicht.
    void setPresetStore(const runtime::PresetStore* store) noexcept { presets_ = store; }
    /// Speichert die ausgewählten Nodes unter `name` (ersetzt ein gleichnamiges Preset). Meldet Fehler
    /// über `failed`, Erfolg über `notice`.
    bool savePreset(const QString& name);
    /// Fragt nach einem Namen (und beim Ersetzen nach Bestätigung), dann savePreset.
    bool savePresetInteractive();
    /// Fügt das Preset mit der linken oberen Ecke an `scenePos` ein; die Kopie ist danach ausgewählt.
    bool insertPreset(const QString& name, const QPointF& scenePos);
    /// Löscht ein Preset (ohne Rückfrage; die fragt das Menü).
    bool deletePreset(const QString& name);

    /// Bibliothek der Gruppen (node_editor_library.cpp): eine Datei je Gruppe wie bei den Presets, mit den Gruppendaten.
    /// Der Ordner gehört dem Aufrufer.
    void setGroupStore(const runtime::PresetStore* store) noexcept { groups_ = store; }
    /// Speichert die Gruppe samt Nodes und Kabeln in der Bibliothek; `askReplace` fragt vor dem Ersetzen.
    bool saveGroupToLibrary(const std::string& groupName, bool askReplace);
    /// Fügt einen Eintrag der Bibliothek ein: `kind` "preset" (lose Nodes) oder "group" (zugeklappte Gruppe).
    /// Mitte der sichtbaren Fläche in Szenenkoordinaten.
    [[nodiscard]] QPointF sceneCenter() const { return mapToScene(viewport()->rect().center()); }
    bool insertLibraryItem(const QString& kind, const QString& name, const QPointF& scenePos);
    /// Zugriff für die Prüfung: Zahl der Einträge je Art.
    [[nodiscard]] bool hasGroupStore() const noexcept { return groups_ != nullptr; }

    /// Der Node, der als einziges ausgewählt ist (leer bei keiner oder mehreren Auswahlen).
    [[nodiscard]] std::optional<NodeId> selectedNode() const;
    /// Wählt genau diesen Node aus (und sonst nichts); wahr, wenn es ihn gibt.
    bool selectNode(NodeId id);

    /// Legt einen Node in der Mitte der sichtbaren Fläche an (Doppelklick in der Palette).
    std::optional<NodeId> addNodeAtCenter(const std::string& typeId);
    /// Legt den Node an, den ein Drag aus der Palette mitbringt (Typ-ID im MIME-Typ), an der Stelle `viewportPos`.
    /// Falsch, wenn die Daten keinen Node-Typ tragen. Von dropEvent benutzt; der Rauchtest ruft es direkt auf,
    /// weil sich Drag-Ereignisse nicht per sendEvent einspeisen lassen.
    bool handleNodeDrop(const QMimeData* mime, const QPoint& viewportPos);
    /// Rauchtest: Ein Drop (Node und Bibliothekseintrag) ohne geöffnetes Projekt darf nichts anlegen und nicht abstürzen.
    /// Leer, wenn schon ein Projekt da ist oder alles stimmt.
    QString exerciseEmptyDrop();
    /// Das Widget, auf dem losgelassene Nodes gelöscht werden (die Palette). Gehört dem Aufrufer.
    void setDeleteZone(QWidget* zone);

    /// Legt einen Node an; meldet Fehler über `failed`. Mit `plan` (siehe dockPlanAt) wird er gleich verdrahtet,
    /// alles in einem Schritt für Rückgängig. `moves`: Nodes, die dafür Platz machen.
    std::optional<NodeId> addNodeAt(const std::string& typeId, const QPointF& scenePos, const graph::DockPlan* plan = nullptr,
                                    const std::vector<graph::NodeMove>* moves = nullptr);

    /// Einrasten (siehe graph/node_docking.hpp): Wohin würde ein Node vom Typ `typeId` einrasten, wenn der Mauszeiger
    /// bei `scenePos` loslässt? Auf einem Node: links davor, rechts dahinter; auf einem Kabel: dazwischen. Mit `alt`
    /// (oder beim Ausgangs-Node) nie. Nichts, wenn nichts passt.
    [[nodiscard]] std::optional<graph::DockPlan> dockPlanAt(const std::string& typeId, const QPointF& scenePos, bool alt) const;
    /// Zeigt die Vorschau eines Einrastens (hellblauer Rahmen, Kabel, Port, gestrichelte Linien) bzw. nimmt sie weg.
    void showDockPreview(const std::string& typeId, const QPointF& scenePos, bool alt);
    void clearDockPreview();
    /// Verbindet Ausgang `from` mit Eingang `to`. Meldet Fehler über `failed`.
    bool connectPorts(const graph::PortRef& from, const graph::PortRef& to);
    /// Löscht die ausgewählten Nodes und Kabel.
    void removeSelected();
    /// Untermenü "Ziel zuweisen" für einen Output-Node (Fixtures, Gruppen, Regionen zum Anhaken).
    void addTargetMenu(QMenu& menu, NodeId id);
    /// Wählt den Ausgang, der auf die LEDs abgetastet wird.
    bool setTarget(const graph::PortRef& port);

    /// Rauchtest für die CI: legt zwei Nodes an, zieht ein Kabel zwischen ihnen auf dem Weg der
    /// Maus (Treffer auf Ports), löscht es und die Nodes wieder. Leer, wenn alles wie erwartet war,
    /// sonst eine Meldung, welcher Schritt scheiterte.
    QString exercise();
    /// Teil von exercise() (node_editor_exercise_rename.cpp, ausgelagert wegen der 400-Zeilen-Grenze):
    /// eigener Name über renameNode, Titel fällt ohne eigenen Namen auf den Typ zurück.
    QString exerciseRename(NodeId sink, const QString& defaultTitle);

    /// Schaltet die Überbrückung des Nodes (Schalter im Kopf, Taste B, Kontextmenü). Rückgängig-fähig.
    bool toggleBypass(NodeId id);
    /// Wie toggleBypass für alle ausgewählten Field-Nodes in einem Schritt: Ist der erste noch aktiv, werden alle
    /// überbrückt, sonst alle wieder eingeschaltet.
    bool toggleBypassOfSelection();

    /// Fragt nach einem eigenen Namen für den Node (vorbefüllt mit dem reinen eigenen Namen, nicht dem
    /// im Titel gezeigten Automatikname+eigener-Name - sonst würde ein unverändertes Bestätigen den
    /// Automatiknamen in den eigenen Namen zurückschreiben) und setzt ihn über Player::renameNode; leer
    /// löscht den eigenen Namen wieder. Meldet Fehler über `failed` (zu lang), Abbruch tut nichts.
    bool renameNodeInteractive(NodeId id);

    /// Zoomt um `factor`. Der Bereich ist 0,25 bis 3; liegt die Ansicht schon außerhalb (etwa nach "Alles
    /// zeigen" bei vielen Nodes), geht es nur in Richtung des Bereichs - das Rad blockiert nie ganz.
    void zoomBy(double factor);

    /// Gruppen (node_editor_group.cpp, siehe graph/node_group.hpp). "Gruppieren": fragt nach Name, Farbe und der Schnittstelle
    /// (Ports, Parameter) und legt eine zugeklappte Gruppe aus den ausgewählten Nodes an.
    bool groupSelection();
    /// Dialog für eine bestehende Gruppe (Name, Farbe, Schnittstelle ändern).
    bool editGroup(const std::string& name);
    /// Löst die Gruppe auf; die Nodes bleiben.
    bool ungroup(const std::string& name);
    /// Klappt die Gruppe zu (Kachel) oder auf (die Nodes einzeln, mit Rahmen).
    bool setGroupCollapsed(const std::string& name, bool collapsed);
    /// Anzahl der Kacheln zugeklappter Gruppen und der Rahmen aufgeklappter Gruppen (für den Rauchtest).
    [[nodiscard]] int groupTileCount() const noexcept { return static_cast<int>(tileCount_); }
    [[nodiscard]] int groupFrameCount() const noexcept { return static_cast<int>(frames_.size()); }
    /// Rauchtest der Gruppen: gruppieren, zuklappen, verbinden an der Kachel, aufklappen, auflösen. Leer = in Ordnung.
    QString exerciseGroups();

    // --- Live-Anzeige (node_editor_live.cpp) ---
    /// Pegelbalken in den Nodes und leuchtende Kabel, solange Werte laufen. Die Einstellung bleibt gespeichert.
    [[nodiscard]] bool liveEnabled() const noexcept;
    void setLiveEnabled(bool on);
    /// Holt die Werte des letzten Frames vom Player und zeigt sie an (nach jedem Frame aufrufen; billig, wenn
    /// nichts läuft oder die Anzeige aus ist).
    void refreshLive();
    /// Gleicht den Ein/Aus-Zustand der Output-Kacheln mit dem Parameter "active" ab (er ändert sich auch im
    /// Parameterfenster oder über ein Kabel-freies Umschalten, ohne dass der Editor neu aufgebaut wird).
    void syncPowerSwitches();
    /// Rauchtest der Live-Anzeige ohne laufende Wiedergabe: Balken setzen, Kabel folgen, Aufräumen. Leer = in Ordnung.
    QString exerciseLive();
    QString exerciseMonitor();
    QString exerciseLiveNumbers();
    QString exerciseWireFit();

    [[nodiscard]] int nodeCount() const noexcept { return static_cast<int>(nodes_.size()); }
    /// Wie oft `showAll` bisher eingepasst hat (für den Rauchtest gegen die Einpass-Schleife).
    [[nodiscard]] int fitCount() const noexcept { return fitCount_; }
    [[nodiscard]] int wireCount() const noexcept { return static_cast<int>(wires_.size()); }

    [[nodiscard]] QSize sizeHint() const override { return {720, 300}; }

Q_SIGNALS:
    /// Der Graph hat sich geändert. `structural`: Nodes oder Kabel (das Parameterdock muss neu
    /// aufgebaut werden); sonst nur Positionen.
    void edited(bool structural);
    void failed(const QString& message);
    /// Hinweis, der kein Fehler ist (z. B. der Ausgang ist umgezogen).
    void notice(const QString& message);
    /// Presets oder Gruppen der Bibliothek haben sich geändert (die Palette liest neu ein).
    void libraryChanged();
    /// Die Auswahl hat sich durch Anklicken oder selectNode geändert (nicht durch Neuaufbau).
    void selectionChanged();
    /// Ein Node wird gerade über die Löschzone gezogen (true) oder wieder davon weg (false).
    void deleteZoneHover(bool over);
    /// Ein Kabel wird aus einem Port gezogen (Porttyp als Zahl, `fromOutput`: aus einem Ausgang) bzw. ist beendet.
    /// Die Palette hebt damit die Nodes hervor, die sich anschließen lassen.
    void wireDragBegan(int portType, bool fromOutput);
    void wireDragEnded();

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    /// Fängt Drags mit Node-Typ schon am Viewport ab (dorthin liefert Qt die Drops; QGraphicsView leitet sie sonst an die Szene).
    bool viewportEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    struct Hit {
        NodeItem* node{nullptr};
        const PortSlot* port{nullptr};
    };

    /// Worauf fiele ein Node, der bei `scenePos` losgelassen wird? Ein Node (Hälfte und nächster Port nach Mausspitze
    /// gewählt) geht vor einem Kabel in der Nähe.
    /// Teil von exercise(): prüft das Einrasten (leer = in Ordnung, sonst die Meldung).
    QString exerciseDocking(NodeId source, NodeId sink);
    [[nodiscard]] std::optional<graph::DockTarget> findDockTarget(const QPointF& scenePos) const;
    [[nodiscard]] Hit portAt(const QPointF& scenePos) const;
    [[nodiscard]] NodeItem* nodeAt(const QPointF& scenePos) const;
    [[nodiscard]] WireItem* wireAt(const QPointF& scenePos) const;
    [[nodiscard]] NodeItem* itemOf(NodeId id) const;
    void fail(const std::string& message);
    void commitMoves();
    [[nodiscard]] bool overDeleteZone(const QPoint& globalPos) const;

    // Kabel ziehen (Maus und exercise() benutzen dieselben Schritte)
    bool beginWire(const QPointF& scenePos);
    void moveWire(const QPointF& scenePos);
    bool endWire(const QPointF& scenePos);
    void cancelWire();

    void buildAddMenu(QMenu& menu, const QPointF& scenePos);
    /// Rechtsklick auf einen Port: Untermenü mit Nodes, die einen passenden Port haben (node_editor_connect.cpp).
    void buildConnectMenu(QMenu& menu, const Hit& hit);
    /// Legt einen Node vom Typ `typeId` neben dem Node von `port` an und verbindet `port` mit seinem Port `newPortKey`.
    bool connectNewNode(const graph::PortRef& port, bool portIsOutput, const std::string& typeId, const std::string& newPortKey);
    /// Teil von exercise(): prüft das Port-Menü (Ausgang und Eingang). Leer = in Ordnung.
    QString exerciseConnectMenu();
    /// Untermenüs "Preset einfügen" und "Preset löschen" (nur mit Preset-Ordner).
    void buildPresetMenus(QMenu& menu, const QPointF& scenePos);
    /// Suchfeld zum Hinzufügen eines Nodes an `scenePos`.
    void showSearch(const QPointF& scenePos);
    /// Baut die Szene aus dem Graphen auf (ohne Auswahl zu retten, siehe rebuild).
    void buildScene();

    [[nodiscard]] std::vector<NodeId> selectedNodes() const;

    // Gruppen (node_editor_group.cpp)
    /// Das Gegenstück zu einem Port im Graphen: wo im Bild (Node oder Kachel) und unter welchem Schlüssel er sitzt.
    struct Endpoint {
        NodeItem* item{nullptr};
        std::string key;
    };
    [[nodiscard]] Endpoint endpointOf(const graph::PortRef& ref) const;
    /// Die Mitglieder der Gruppe, für die `tile` steht.
    [[nodiscard]] std::vector<NodeId> groupMembersOf(const NodeItem& tile) const;
    [[nodiscard]] const graph::NodeGroup* groupOfItem(const NodeItem& item) const;
    /// Gruppe unter einem Punkt: eine Kachel, ein Mitglied oder der Rahmen einer aufgeklappten Gruppe.
    [[nodiscard]] const graph::NodeGroup* groupAt(const QPointF& scenePos) const;
    void buildGroupItems();
    void onItemMoved(NodeItem& moved);
    bool moveGroupTile(const NodeItem& tile, Vec2 position);
    void addGroupMenu(QMenu& menu, NodeItem* node, const QPointF& scenePos);
    /// Rechtsklick auf einen Port einer Gruppe: nach außen führen oder auf der Kachel ausblenden.
    void addGroupPortMenu(QMenu& menu, const Hit& hit);
    bool setGroupPortExposed(const std::string& groupName, const graph::PortRef& port, const std::string& label, bool exposed);
    bool insertFromStore(const runtime::PresetStore* store, const QString& name, const QPointF& scenePos, bool collapseGroups);
    bool handleLibraryDrop(const QMimeData* mime, const QPoint& viewportPos);
    bool openGroupDialog(const graph::NodeGroup* existing, const std::vector<NodeId>& members);
    bool pasteWithOffset(const runtime::NodeClipboard& clip, const QPointF& offset);

    runtime::Player& player_;
    runtime::NodeClipboard clipboard_;
    const runtime::PresetStore* presets_{nullptr};
    const runtime::PresetStore* groups_{nullptr};
    QGraphicsScene scene_;
    std::unordered_map<std::uint64_t, NodeItem*> nodes_;
    std::vector<WireItem*> wires_;
    std::unordered_map<std::uint64_t, NodeItem*> tiles_;  // Mitglied zugeklappter Gruppe -> Kachel
    std::size_t tileCount_{0};
    bool liveEnabled_{true};
    bool liveShown_{false};  // gerade steht eine Live-Anzeige in den Items
    std::map<std::string, runtime::LiveRange> liveRanges_;  // je Ausgang "Node/Port"
    void loadLiveSetting();
    void clearLive();
    /// Gibt die Live-Anzeige jedes Ausgangs an den Eingang am anderen Ende seines Kabels weiter (und räumt Eingänge ohne
    /// Wert auf): so sieht man, was in einen Node hineingeht. Läuft am Ende von refreshLive().
    void feedLiveInputs();
    std::vector<GroupFrameItem*> frames_;                 // Rahmen aufgeklappter Gruppen

    NodeItem* wireNode_{nullptr};
    NodeItem* wireHover_{nullptr};  // Node, dessen Port unter dem gezogenen Kabel einen Ring trägt
    PortSlot wireSlot_;
    QGraphicsPathItem* tempWire_{nullptr};

    // Einrast-Vorschau (leer, wenn nichts einrastet)
    WireItem* dockWire_{nullptr};
    NodeItem* dockNode_{nullptr};
    std::vector<QGraphicsPathItem*> dockLines_;

    QWidget* deleteZone_{nullptr};
    bool nodeDragging_{false};  // die linke Maustaste ist auf einem Node gedrückt (Verschieben läuft)
    bool overZone_{false};
    bool rebuilding_{false};  // während des Neuaufbaus kein selectionChanged melden
    bool panning_{false};
    QPoint panLast_;
    bool fitPending_{false};
    QSize fitArea_;  // verfügbare Fläche (ohne Scrollbalken) beim letzten Einpassen
    int fitCount_{0};
};

}  // namespace whitehole::studio
