// dmx_cell_colors.cpp: Umsetzung zu dmx_cell_colors.hpp.
#include "dmx_cell_colors.hpp"

#include <QColorDialog>
#include <QPointer>
#include <QWidget>

namespace whitehole::studio {

void pickDmxCellColor(QWidget* owner, const QColor& initial, const QString& title, std::function<void(const QColor&)> onChosen) {
    // Dem Fenster des Eigentümers anhängen (nicht dem Panel): schließt man den Monitor, geht der Dialog mit.
    auto* dialog = new QColorDialog{initial, owner != nullptr ? owner->window() : nullptr};
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setOption(QColorDialog::DontUseNativeDialog);
    dialog->setWindowModality(Qt::NonModal);
    dialog->setWindowTitle(title);
    const QPointer<QWidget> guard{owner};
    QObject::connect(dialog, &QColorDialog::colorSelected, dialog, [guard, onChosen = std::move(onChosen)](const QColor& color) {
        if (guard && color.isValid()) {
            onChosen(color);
        }
    });
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

QColor dmxCellColor(DmxCellCategory category) {
    switch (category) {
        case DmxCellCategory::Fixture:
            return QColor{173, 216, 230};  // helles Blau
        case DmxCellCategory::Pool:
            return QColor{197, 224, 165};  // helles Grün
        case DmxCellCategory::Master:
            return QColor{255, 213, 128};  // helles Orange
        case DmxCellCategory::Live:
            return QColor{206, 180, 240};  // helles Violett
        case DmxCellCategory::Node:
            return QColor{255, 236, 139};  // helles Gelb
        case DmxCellCategory::None:
        default:
            return QColor{};  // ungültig: Aufrufer setzt den normalen Hintergrund zurück
    }
}

DmxCellCategory dmxCellCategory(const runtime::DmxInputListener& listener) {
    switch (listener.kind) {
        case runtime::DmxInputListener::Kind::Master:
            return DmxCellCategory::Master;
        case runtime::DmxInputListener::Kind::LiveSelect:
        case runtime::DmxInputListener::Kind::LiveFade:
            return DmxCellCategory::Live;
        case runtime::DmxInputListener::Kind::Node:
        default:
            return DmxCellCategory::Node;
    }
}

DmxCellCategory dmxCellCategory(const runtime::DmxOutputOccupant& occupant) {
    return occupant.kind == runtime::DmxOutputOccupant::Kind::Fixture ? DmxCellCategory::Fixture : DmxCellCategory::Pool;
}

}  // namespace whitehole::studio
