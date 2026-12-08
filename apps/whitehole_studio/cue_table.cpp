// cue_table.cpp: Umsetzung zu cue_table.hpp.
#include "cue_table.hpp"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QDropEvent>
#include <QItemSelectionModel>

#include <utility>

namespace whitehole::studio {

CueTable::CueTable(int rows, int columns, QWidget* parent) : QTableWidget{rows, columns, parent} {
    setDragEnabled(true);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::InternalMove);
    setDefaultDropAction(Qt::MoveAction);
}

void CueTable::dropEvent(QDropEvent* event) {
    if (event->source() != this) {
        event->ignore();
        return;
    }
    const QModelIndexList rows = selectionModel()->selectedRows();
    int to = rowAt(static_cast<int>(event->position().y()));
    if (to < 0) {
        to = rowCount() - 1;  // unterhalb der letzten Zeile losgelassen
    }
    // Die Standardbehandlung (Zellen kopieren und die Quelle löschen) wird übergangen: Der Player sortiert um.
    event->setDropAction(Qt::IgnoreAction);
    event->accept();
    if (!rows.isEmpty() && rows.first().row() != to) {
        Q_EMIT rowMoveRequested(rows.first().row(), to);
    }
}

CueCellDelegate::CueCellDelegate(std::function<QStringList()> lookNames, QObject* parent)
    : QStyledItemDelegate{parent}, lookNames_{std::move(lookNames)} {}

QWidget* CueCellDelegate::createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    if (index.column() == kLookColumn) {
        auto* box = new QComboBox{parent};
        box->addItem(tr("(Schwarz)"));
        box->addItems(lookNames_());
        // Die Auswahl gilt sofort, nicht erst beim Verlassen des Feldes.
        auto* self = const_cast<CueCellDelegate*>(this);
        connect(box, &QComboBox::activated, self, [self, box]() {
            Q_EMIT self->commitData(box);
            Q_EMIT self->closeEditor(box);
        });
        return box;
    }
    if (index.column() == kDelayColumn || index.column() == kFadeColumn) {
        auto* spin = new QDoubleSpinBox{parent};
        spin->setRange(0.0, 3600.0);
        spin->setDecimals(2);
        spin->setSingleStep(0.5);
        spin->setSuffix(QStringLiteral(" s"));
        return spin;
    }
    return QStyledItemDelegate::createEditor(parent, option, index);
}

void CueCellDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const {
    if (auto* box = qobject_cast<QComboBox*>(editor)) {
        const int at = box->findText(index.data(Qt::EditRole).toString());
        box->setCurrentIndex(at < 0 ? 0 : at);
    } else if (auto* spin = qobject_cast<QDoubleSpinBox*>(editor)) {
        spin->setValue(index.data(Qt::UserRole).toDouble());
    } else {
        QStyledItemDelegate::setEditorData(editor, index);
    }
}

void CueCellDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const {
    if (auto* box = qobject_cast<QComboBox*>(editor)) {
        model->setData(index, box->currentText(), Qt::EditRole);
    } else if (auto* spin = qobject_cast<QDoubleSpinBox*>(editor)) {
        model->setData(index, spin->value(), Qt::UserRole);  // der Zahlenwert; die Anzeige baut das Panel neu auf
        model->setData(index, QStringLiteral("%1 s").arg(spin->value(), 0, 'g', 4), Qt::EditRole);
    } else {
        QStyledItemDelegate::setModelData(editor, model, index);
    }
}

}  // namespace whitehole::studio
