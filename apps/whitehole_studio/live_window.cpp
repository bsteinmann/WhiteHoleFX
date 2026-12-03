// live_window.cpp: das eigene Fenster für den Live-Betrieb (siehe live_window.hpp).
#include "live_window.hpp"

#include <QCloseEvent>
#include <QKeySequence>
#include <QShortcut>
#include <QVBoxLayout>

namespace whitehole::studio {

LiveWindow::LiveWindow(QWidget* parent) : QWidget{parent, Qt::Window} {
    setWindowTitle(QStringLiteral("WhiteHole Live"));
    resize(960, 640);
    auto* layout = new QVBoxLayout{this};
    layout->setContentsMargins(0, 0, 0, 0);
    // F9 beendet den Live-Betrieb auch dann, wenn dieses Fenster den Fokus hat (die Aktion gehört dem Hauptfenster)
    auto* leave = new QShortcut{QKeySequence{Qt::Key_F9}, this};
    connect(leave, &QShortcut::activated, this, &LiveWindow::closeRequested);
}

void LiveWindow::adopt(QWidget* panel) {
    layout()->addWidget(panel);
    panel->show();
}

void LiveWindow::closeEvent(QCloseEvent* event) {
    event->ignore();  // das MainWindow beendet den Live-Betrieb und versteckt das Fenster selbst
    Q_EMIT closeRequested();
}

}  // namespace whitehole::studio
