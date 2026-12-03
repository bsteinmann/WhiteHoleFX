// live_window.cpp: das eigene Fenster für den Live-Betrieb (siehe live_window.hpp).
#include "live_window.hpp"

#include <QCloseEvent>
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QKeySequence>
#include <QShortcut>
#include <QVBoxLayout>

namespace whitehole::studio {

LiveWindow::LiveWindow(QWidget* parent) : QWidget{parent, Qt::Window} {
    setWindowTitle(QStringLiteral("WhiteHole Live"));
    resize(960, 640);
    auto* layout = new QVBoxLayout{this};
    layout->setContentsMargins(0, 0, 0, 0);
    preview_ = new QLabel{this};
    preview_->setObjectName(QStringLiteral("liveWindowPreview"));
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumHeight(120);
    preview_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);  // das Bild folgt dem Fenster, nicht umgekehrt
    preview_->setStyleSheet(QStringLiteral("background: black; color: #aaa;"));
    layout->addWidget(preview_, 1);  // ein Drittel für das Bild, der Rest für das Raster (wie im Dock)
    // F9 beendet den Live-Betrieb auch dann, wenn dieses Fenster den Fokus hat (die Aktion gehört dem Hauptfenster)
    auto* leave = new QShortcut{QKeySequence{Qt::Key_F9}, this};
    connect(leave, &QShortcut::activated, this, &LiveWindow::closeRequested);
}

void LiveWindow::adopt(QWidget* panel) {
    static_cast<QVBoxLayout*>(layout())->addWidget(panel, 2);
    panel->show();
}

QSize LiveWindow::previewSize() const { return preview_->size(); }

void LiveWindow::showImage(const QImage& image) { preview_->setPixmap(QPixmap::fromImage(image)); }

void LiveWindow::showMessage(const QString& text) {
    preview_->setPixmap(QPixmap{});
    preview_->setText(text);
}

void LiveWindow::closeEvent(QCloseEvent* event) {
    event->ignore();  // das MainWindow beendet den Live-Betrieb und versteckt das Fenster selbst
    Q_EMIT closeRequested();
}

}  // namespace whitehole::studio
