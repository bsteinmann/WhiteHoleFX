// cue_table.hpp: die Tabelle der Cuelist mit Zeilen-Ziehen und Zell-Editoren (Cuelist-Schritt 1).
//
// Warum es das gibt: Die Cuelist soll sich direkt in der Liste bearbeiten lassen (Klick in ein Feld, Look per
// Auswahl, Zeiten per Zahlenfeld) und per Ziehen umsortieren lassen, auch während sie läuft. Die Standard-Tabelle von Qt
// kopiert beim Ziehen Zellen statt Zeilen zu verschieben; hier meldet das Ziehen nur "Zeile von nach" und der Player
// sortiert um (damit aktueller und nächster Cue ihrem Cue folgen). Gezogen wird an der Nummernspalte, weil die anderen
// Spalten beim Anklicken einen Editor öffnen.
#pragma once

#include <QStyledItemDelegate>
#include <QStringList>
#include <QTableWidget>

#include <functional>

class QDropEvent;

namespace whitehole::studio {

class CueTable : public QTableWidget {
    Q_OBJECT

public:
    explicit CueTable(int rows, int columns, QWidget* parent = nullptr);

Q_SIGNALS:
    /// Eine Zeile wurde auf eine andere gezogen: der Cue soll danach an Position `to` stehen.
    void rowMoveRequested(int from, int to);

protected:
    void dropEvent(QDropEvent* event) override;
};

/// Editoren je Spalte: Look als Auswahlliste (mit "(Schwarz)"), Delay und Fade als Zahlenfeld, sonst Text.
class CueCellDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    CueCellDelegate(std::function<QStringList()> lookNames, QObject* parent = nullptr);

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;

    static constexpr int kLookColumn = 2;
    static constexpr int kTriggerColumn = 3;  // nicht per Klick bearbeitbar: Rechtsklick wählt den Auslöser
    static constexpr int kDelayColumn = 4;
    static constexpr int kFadeColumn = 5;

private:
    std::function<QStringList()> lookNames_;
};

}  // namespace whitehole::studio
