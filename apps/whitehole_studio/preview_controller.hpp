// preview_controller.hpp: Bedienung der Vorschau mit der Maus.
//
// Warum es diese Datei gibt: Die Vorschau zeigt nicht nur, sie ist auch eine Arbeitsfläche. Hier
// steht, was Mausklicks und Pfeiltasten bedeuten:
//  - Klick auf ein Fixture wählt es (Strg/Umschalt: dazu- oder abwählen), Ziehen verschiebt die
//    gewählten Fixtures gemeinsam, Pfeiltasten schieben um 1 (Umschalt 10, Strg 0,1).
//  - Ziehen auf leerer Fläche spannt einen Auswahlrahmen auf.
//  - Ist im Node-Editor ein Region- oder Ausgangs-Node gewählt, zeigt die Vorschau sein Rechteck (orange). Die
//    Eckgriffe ändern es, der Mittelgriff verschiebt es, Pfeiltasten schieben es, solange kein
//    Fixture gewählt ist. Geschrieben werden die Parameter left/top/width/height des Nodes.
// Die Rechnung (Pixel <-> Welt, Treffer, Bereichsgeometrie) steckt in wh_preview/wh_mapping und
// ist dort getestet; der Controller verbindet sie mit Widget, Player und Layout-Panel.
//
// Während einer Ziehbewegung bleibt der Bildausschnitt eingefroren (`frozenFrame`), sonst würde
// sich die Ansicht unter der Maus verschieben, wenn die Box der Fixtures wächst oder schrumpft.
// Jede Ziehbewegung ist ein Undo-Schritt.
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QString>

#include <optional>
#include <vector>

#include "preview_widget.hpp"
#include "whitehole/mapping/region_edit.hpp"
#include "whitehole/preview/fixture_snap.hpp"
#include "whitehole/preview/view.hpp"
#include "whitehole/runtime/player.hpp"

namespace whitehole::studio {

class LayoutPanel;

class PreviewController : public QObject {
    Q_OBJECT

public:
    PreviewController(runtime::Player& player, PreviewWidget* widget, LayoutPanel* panel, QObject* parent = nullptr);

    /// Der Ausschnitt, den das nächste Bild verwenden soll (nur während einer Ziehbewegung gesetzt).
    [[nodiscard]] std::optional<preview::ViewFrame> frozenFrame() const { return frozen_; }
    /// Meldet den Ausschnitt des zuletzt gezeichneten Bildes und frischt die Rahmen auf.
    void imageRendered(const preview::ViewFrame& frame);
    /// Das Hauptfenster konnte kein Bild liefern (z. B. leere Bühne): Rahmen und Griffe des letzten Bildes verwerfen.
    void imageLost();
    /// Zeichnet Auswahl- und Bereichsrahmen neu (nach Auswahl- oder Projektänderung).
    void refreshOverlay();
    /// Blendet die Bearbeitungsrahmen (Fixture-Auswahl, Bereich) aus, solange der Live-Betrieb die Vorschau nur zeigt.
    void setEditAidsHidden(bool hidden);
    [[nodiscard]] bool editAidsHidden() const { return editAidsHidden_; }

    /// Setzt den Region-Node, dessen Rechteck die Vorschau zeigt und bearbeitbar macht (nullopt: keiner).
    void setRegionNode(std::optional<NodeId> node);

    /// Text über die LED unter dem Bildpunkt (Fixture, Nummer am Kabel, Adresse, Farbe); leer, wenn dort
    /// keine LED näher als `maxDistance` Pixel liegt. Der Tooltip beim Überfahren zeigt diesen Text.
    [[nodiscard]] QString ledText(QPointF position, float maxDistance = 10.0F) const;

    /// Rauchtest für die CI: Fixture ziehen, Gummiband, Pfeiltaste, Rechteck eines Region-Nodes ziehen
    /// und verschieben. Leer bei Erfolg.
    QString exercise();

Q_SIGNALS:
    void edited();
    /// Das Rechteck des Region-Nodes hat sich geändert: das Parameter-Panel muss seine Regler nachziehen.
    void regionEdited();
    void failed(const QString& message);

private:
    enum class Mode { Idle, MoveFixtures, RubberBand, RegionDrag };

    void onPressed(QPointF position, Qt::KeyboardModifiers modifiers);
    void onDragged(QPointF position);
    void onReleased(QPointF position);
    void onNudged(int dx, int dy, Qt::KeyboardModifiers modifiers);
    void onHover(QPointF position);
    bool pressRegion(QPointF position);
    void applyDrag(QPointF position, bool force);
    /// Linke untere Ecke (x, y) der Gesamtbox der gezogenen Fixtures.
    [[nodiscard]] Vec3 dragCorner() const;
    [[nodiscard]] preview::SnapRect dragRect() const;
    void finish();
    void select(const std::vector<mapping::FixtureId>& ids);
    void report(const Result<void>& result);

    [[nodiscard]] QRectF wallRect() const;
    [[nodiscard]] QRectF regionRect(const mapping::Region& region) const;
    /// Rechteck des gewählten Region-Nodes; nullopt, wenn keiner gewählt ist oder er nicht mehr existiert.
    [[nodiscard]] std::optional<mapping::Region> nodeRegion() const;
    [[nodiscard]] QPointF toFraction(QPointF position) const;

    runtime::Player& player_;
    PreviewWidget* widget_;
    LayoutPanel* panel_;

    std::optional<NodeId> regionNode_;
    bool haveFrame_{false};
    bool editAidsHidden_{false};
    preview::ViewFrame lastFrame_;
    std::optional<preview::ViewFrame> frozen_;

    Mode mode_{Mode::Idle};
    QPointF press_;
    bool moved_{false};
    Vec3 dragOrigin_;                             // linke untere Ecke der gezogenen Fixtures beim Drücken
    Vec3 applied_;                                // bereits angewendeter Versatz der Ziehbewegung
    preview::SnapRect dragRect_;                  // Rechteck der gezogenen Fixtures beim Drücken (Welteinheiten)
    std::vector<preview::SnapGuide> guides_;      // Hilfslinien des letzten Einrastens an Fixtures
    std::vector<mapping::FixtureId> dragged_;     // die Fixtures, die gezogen werden
    std::vector<mapping::FixtureId> base_;        // Auswahl vor dem Gummiband (bei Strg/Umschalt)
    std::optional<mapping::FixtureId> clicked_;   // Klick ohne Ziehen wählt nur dieses
    QRectF rubber_;
    mapping::Region regionStart_;
    mapping::RegionHandle handle_{mapping::RegionHandle::Move};
    QElapsedTimer throttle_;
    QElapsedTimer hoverThrottle_;
};

}  // namespace whitehole::studio
