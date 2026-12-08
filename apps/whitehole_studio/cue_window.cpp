// cue_window.cpp: das eigene Fenster der Cuelist (siehe cue_window.hpp).
#include "cue_window.hpp"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QShortcut>
#include <QVBoxLayout>

namespace whitehole::studio {

namespace {

constexpr const char* kImageStyle = "background: black; color: #aaa;";
constexpr const char* kCaptionStyle = "font-weight: bold; padding: 2px 0;";

/// Ein schwarzes Bildfeld, das dem Fenster folgt und nicht umgekehrt.
QLabel* makeImageLabel(const QString& objectName, QWidget* parent) {
    auto* label = new QLabel{parent};
    label->setObjectName(objectName);
    label->setAlignment(Qt::AlignCenter);
    label->setMinimumSize(160, 90);
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    label->setStyleSheet(QString::fromLatin1(kImageStyle));
    return label;
}

QLabel* makeCaption(const QString& text, QWidget* parent) {
    auto* label = new QLabel{text, parent};
    label->setStyleSheet(QString::fromLatin1(kCaptionStyle));
    return label;
}

}  // namespace

CueWindow::CueWindow(QWidget* parent) : QWidget{parent, Qt::Window} {
    setWindowTitle(QStringLiteral("WhiteHole Cuelist"));
    resize(1100, 760);
    auto* layout = new QVBoxLayout{this};
    layout->setContentsMargins(6, 6, 6, 6);
    // Oben die beiden Bilder nebeneinander (je Überschrift darüber), darunter die Liste mit dem größeren Teil der Höhe
    auto* images = new QHBoxLayout;
    images->setSpacing(8);
    auto* outputColumn = new QVBoxLayout;
    outputColumn->setSpacing(0);
    outputColumn->addWidget(makeCaption(tr("Ausgabe"), this));
    output_ = makeImageLabel(QStringLiteral("cueWindowOutput"), this);
    outputColumn->addWidget(output_, 1);
    auto* nextColumn = new QVBoxLayout;
    nextColumn->setSpacing(0);
    nextCaption_ = makeCaption(QString{}, this);
    nextColumn->addWidget(nextCaption_);
    next_ = makeImageLabel(QStringLiteral("cueWindowNext"), this);
    nextColumn->addWidget(next_, 1);
    images->addLayout(outputColumn, 1);
    images->addLayout(nextColumn, 1);
    layout->addLayout(images, 2);
    go_ = new QShortcut{QKeySequence{Qt::Key_Space}, this};  // die Taste ist einstellbar (setKeys)
    connect(go_, &QShortcut::activated, this, &CueWindow::goRequested);
    back_ = new QShortcut{QKeySequence{}, this};
    connect(back_, &QShortcut::activated, this, &CueWindow::backRequested);
}

void CueWindow::setKeys(const QString& goKey, const QString& backKey) {
    go_->setKey(QKeySequence{goKey, QKeySequence::PortableText});
    back_->setKey(QKeySequence{backKey, QKeySequence::PortableText});
}

QKeySequence CueWindow::goKey() const { return go_->key(); }

QKeySequence CueWindow::backKey() const { return back_->key(); }

void CueWindow::adopt(QWidget* panel) {
    static_cast<QVBoxLayout*>(layout())->addWidget(panel, 3);
    panel->show();
}

QSize CueWindow::previewSize() const { return output_->size(); }

void CueWindow::showOutput(const QImage& image) { output_->setPixmap(QPixmap::fromImage(image)); }

void CueWindow::showOutputMessage(const QString& text) {
    output_->setPixmap(QPixmap{});
    output_->setText(text);
}

void CueWindow::showNext(const QImage& image, const QString& caption) {
    nextCaption_->setText(caption);
    next_->setPixmap(QPixmap::fromImage(image));
}

void CueWindow::showNextStill(const QImage& still, const QString& caption) {
    nextCaption_->setText(caption);
    // Das Standbild ist winzig (Vorschaubild des Looks): auf die Größe des Feldes bringen, Seitenverhältnis bleibt
    next_->setPixmap(QPixmap::fromImage(still).scaled(next_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void CueWindow::showNextMessage(const QString& text, const QString& caption) {
    nextCaption_->setText(caption);
    next_->setPixmap(QPixmap{});
    next_->setText(text);
}

void CueWindow::closeEvent(QCloseEvent* event) {
    event->ignore();  // das MainWindow schließt das Fenster selbst und gibt die Tabelle an ihr Dock zurück
    Q_EMIT closeRequested();
}

}  // namespace whitehole::studio
