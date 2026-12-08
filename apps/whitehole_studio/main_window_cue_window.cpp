// main_window_cue_window.cpp: die Cuelist im eigenen Fenster (Ansicht → Cuelist-Fenster) und der Rauchtest dafür.
//
// Warum eine eigene Datei: main_window_live.cpp und main_window.cpp sind schon voll. Hier steht alles, was nur das Fenster
// betrifft (Cuelist-Schritt 5, docs/entwurf-cuelist.md): Öffnen und Schließen (die Tabelle zieht zwischen Dock und Fenster
// um), die beiden Bilder in jedem Frame und das Zuschalten des Vorladens im Player.
//
// Die Bilder: Links die Ausgabe. Rechts der nächste Cue: lebendig, wenn der Player ihn im verdeckten Deck vorgeladen hat
// (Player::setCuePreview, gilt nur, solange das Fenster offen ist); sonst, etwa vor dem Start der Cuelist oder im Live-Fenster,
// in dem die Werkbank das zweite Bild belegt, das Vorschaubild seines Looks. Die geteilte Vorschau des Players braucht das
// Fenster ebenfalls und schaltet sie ein, auch wenn der Haken im Live-Panel aus ist (updateSplitPreview).
#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QImage>
#include <QKeySequence>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "cue_panel.hpp"
#include "cue_window.hpp"
#include "look_panel.hpp"
#include "look_thumbnail.hpp"
#include "main_window.hpp"
#include "whitehole/runtime/live_look.hpp"

namespace whitehole::studio {

namespace {

QString fromStd(const std::string& text) { return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())); }

QImage toQImage(const preview::Image& img) {
    const QImage view{img.rgba.data(), static_cast<int>(img.width), static_cast<int>(img.height),
                      static_cast<qsizetype>(img.width) * 4, QImage::Format_RGBA8888};
    return view.copy();  // eigener Speicher: das Bild überlebt den Rückgabewert
}

}  // namespace

void MainWindow::buildCueWindow() {
    // Ohne Elternfenster wie das Live-Fenster: Es soll frei auf einen zweiten Bildschirm wandern können.
    cueWindow_ = new CueWindow{nullptr};
    connect(this, &QObject::destroyed, cueWindow_, &QObject::deleteLater);
    connect(cueWindow_, &CueWindow::closeRequested, this, [this]() { closeCueWindow(); });
    // GO und GO − auch bei Fokus im Fenster (die Kürzel des Live-Panels gelten nur im Hauptfenster)
    connect(cueWindow_, &CueWindow::goRequested, this, [this]() {
        if (player_->cuesRunning()) {
            player_->cueGo();
        }
    });
    connect(cueWindow_, &CueWindow::backRequested, this, [this]() { cuePanel_->goBack(); });
    applyCueKeys();  // die gespeicherten Tasten (cueWindow_ steht jetzt)
    cueWindowAction_ = new QAction{tr("&Cuelist-Fenster"), this};
    cueWindowAction_->setShortcut(QKeySequence{Qt::CTRL | Qt::Key_F10});
    cueWindowAction_->setToolTip(tr("Cuelist in einem eigenen Fenster: Ausgabe, nächster Cue und die Liste (Strg+F10)"));
    addAction(cueWindowAction_);  // das Kürzel gilt auch bei ausgeblendeter Menüleiste (Live-Modus)
    connect(cueWindowAction_, &QAction::triggered, this, [this]() {
        if (cueWindowShown()) {
            closeCueWindow();
        } else {
            openCueWindow();
        }
    });
}

bool MainWindow::cueWindowShown() const { return cueWindow_ != nullptr && cueWindow_->isVisible(); }

void MainWindow::openCueWindow() {
    if (cueWindowShown()) {
        cueWindow_->raise();
        return;
    }
    cueDockWasVisible_ = cueDock_->isVisible();
    cueDock_->hide();
    cueDock_->toggleViewAction()->setEnabled(false);  // die Tabelle steckt im Fenster: ein leeres Dock wäre verwirrend
    cueWindow_->adopt(cuePanel_);
    cueWindow_->show();
    cueWindow_->raise();
    cueWindow_->activateWindow();
    updateSplitPreview();
    refreshCueWindowImages();
}

void MainWindow::closeCueWindow() {
    if (!cueWindowShown()) {
        return;
    }
    cueWindow_->hide();
    cueDock_->setWidget(cuePanel_);  // zurück an den alten Platz
    cueDock_->toggleViewAction()->setEnabled(true);
    cueDock_->setVisible(cueDockWasVisible_);
    updateSplitPreview();
}

void MainWindow::updateSplitPreview() {
    // Das Fenster braucht das zweite Bild (vorgeladener Cue) auch dann, wenn der Haken im Live-Panel aus ist; das Hauptfenster
    // teilt seine Vorschau trotzdem nur nach dem Haken (refreshImage).
    const bool shown = cueWindowShown();
    player_->setSplitPreview(appSettings_.liveSplitPreview || shown);
    player_->setCuePreview(shown);
}

void MainWindow::refreshCueWindowImages() {
    if (!cueWindowShown() || player_->project() == nullptr) {
        return;
    }
    const QSize size = cueWindow_->previewSize();
    preview::PreviewOptions options;
    options.width = static_cast<std::uint32_t>(std::clamp(size.width(), 64, 4096));
    options.height = static_cast<std::uint32_t>(std::clamp(size.height(), 64, 4096));
    if (const auto output = player_->image(options); output.ok()) {
        cueWindow_->showOutput(toQImage(output.value()));
    } else {
        cueWindow_->showOutputMessage(fromStd(output.error().message));
    }
    refreshCueNext(options);
}

void MainWindow::refreshCueNext(const preview::PreviewOptions& options) {
    const std::vector<project::Cue>& cues = player_->cues();
    const runtime::CueRunnerStatus status = player_->cueStatus();
    // Welcher Cue gemeint ist, hängt vom Zustand ab: vor dem Start der, den "Start" zeigen würde (gewählt oder der erste),
    // im Ablauf der nächste, bei laufendem Fader, Delay oder Fade der, der gerade kommt.
    int index = -1;
    QString title = tr("Nächster Cue %1");
    if (!status.running) {
        index = std::max(cuePanel_->selectedRow(), 0);
        title = tr("Start mit Cue %1");
    } else if (status.manual >= 0) {
        index = status.manual;
        title = tr("Blendet ein: Cue %1");
    } else if (status.pending >= 0) {
        index = status.pending;
        title = tr("Wartet: Cue %1");
    } else if (player_->liveStatus().fading) {
        index = status.current;
        title = tr("Blendet ein: Cue %1");
    } else {
        index = status.next;
    }
    if (index < 0 || static_cast<std::size_t>(index) >= cues.size()) {
        cueWindow_->showNextMessage(status.running ? tr("Ende der Cuelist") : tr("Die Cuelist ist leer"), tr("Nächster Cue"));
        return;
    }
    const project::Cue& cue = cues[static_cast<std::size_t>(index)];
    const QString what = !cue.name.empty() ? fromStd(cue.name) : cue.look.empty() ? tr("Schwarz") : fromStd(cue.look);
    const QString caption = QStringLiteral("%1 · %2").arg(title.arg(index + 1), what);

    // Lebendes Bild nur, wenn das verdeckte Deck wirklich den Look dieses Cues trägt (Schwarz zählt als -1)
    if (status.running) {
        const std::optional<int> shown = player_->previewLook();
        if (shown && *shown == runtime::findLook(player_->looks(), cue.look)) {
            if (const auto live = player_->previewImage(options); live.ok()) {
                cueWindow_->showNext(toQImage(live.value()), caption);
                return;
            }
        }
    }
    if (const project::LookThumbnail* thumbnail = player_->cueThumbnail(index); thumbnail != nullptr) {
        if (const QImage still = lookThumbnailImage(*thumbnail); !still.isNull()) {
            cueWindow_->showNextStill(still, caption);
            return;
        }
    }
    cueWindow_->showNextMessage(cue.look.empty() ? tr("Schwarz") : tr("Kein Vorschaubild"), caption);
}

QString MainWindow::exerciseCueWindow() {
    const auto fail = [this](const QString& what) { return QStringLiteral("Cuelist-Fenster: ") + what + problem(); };
    if (!newProject(false) || !startPlayback(false)) {
        return fail(QStringLiteral("Vorlage oder Start scheitert: "));
    }
    if (!lookPanel_->saveLookAs(QStringLiteral("FensterA")) || !lookPanel_->saveLookAs(QStringLiteral("FensterB"))) {
        return fail(QStringLiteral("Looks lassen sich nicht speichern: "));
    }
    for (int i = 0; i < 3; ++i) {
        if (!cuePanel_->addCue()) {
            return fail(QStringLiteral("Cue lässt sich nicht anlegen: "));
        }
    }
    project::Cue first = player_->cues()[0];
    project::Cue second = player_->cues()[1];
    first.fade = 0.0;  // ohne Überblendung: die Prüfungen unten hängen nicht von der Uhr ab
    second.look = "FensterB";
    second.fade = 0.0;
    if (!cuePanel_->applyCue(0, first) || !cuePanel_->applyCue(1, second)) {
        return fail(QStringLiteral("Cue lässt sich nicht ändern: "));
    }
    // Mini-Bilder: eine Zeile zeigt eines genau dann, wenn ihr Look ein Vorschaubild hat
    cuePanel_->rebuild();
    for (int row = 0; row < 3; ++row) {
        if (cuePanel_->hasThumbnail(row) != (player_->cueThumbnail(row) != nullptr)) {
            return fail(QStringLiteral("Mini-Bild der Zeile stimmt nicht mit dem Look überein: "));
        }
    }
    // Öffnen: die Tabelle zieht ins Fenster, das Dock bleibt zu, der Player teilt die Vorschau und lädt vor (auch bei
    // ausgeschaltetem Haken im Live-Panel)
    const bool splitBefore = appSettings_.liveSplitPreview;
    const bool dockBefore = cueDock_->isVisible();  // der Rauchtest der Cuelist davor lässt das Dock offen
    appSettings_.liveSplitPreview = false;
    cueWindowAction_->trigger();
    if (!cueWindow_->isVisible() || cuePanel_->window() != cueWindow_ || cueDock_->isVisible() ||
        cueDock_->toggleViewAction()->isEnabled() || !player_->cuePreview() || !player_->splitPreview()) {
        appSettings_.liveSplitPreview = splitBefore;
        return fail(QStringLiteral("Öffnen scheitert: "));
    }
    for (int i = 0; i < 3; ++i) {
        tick();
        QApplication::processEvents();
    }
    for (const QString& name : {QStringLiteral("cueWindowOutput"), QStringLiteral("cueWindowNext")}) {
        if (const auto* image = cueWindow_->findChild<QWidget*>(name); image == nullptr || !image->isVisible()) {
            appSettings_.liveSplitPreview = splitBefore;
            return fail(QStringLiteral("Ein Bildfeld fehlt: "));
        }
    }
    if (cueWindow_->goKey() != QKeySequence{Qt::Key_Space} || !cueWindow_->backKey().isEmpty()) {
        appSettings_.liveSplitPreview = splitBefore;
        return fail(QStringLiteral("Die Tasten für GO und GO − fehlen im Fenster: "));
    }
    // Ablauf: der nächste Cue (Cue 2, Look FensterB) liegt vorgeladen im verdeckten Deck, GO löst ihn aus
    startCues();
    if (!player_->cuesRunning() || cueDock_->isVisible() || cuePanel_->window() != cueWindow_) {
        appSettings_.liveSplitPreview = splitBefore;
        return fail(QStringLiteral("Start mit offenem Fenster scheitert: "));
    }
    for (int i = 0; i < 4; ++i) {
        tick();
        QApplication::processEvents();
    }
    const int lookB = runtime::findLook(player_->looks(), "FensterB");
    if (player_->cueStatus().next != 1 || player_->previewLook() != std::optional<int>{lookB}) {
        appSettings_.liveSplitPreview = splitBefore;
        return fail(QStringLiteral("Der nächste Cue ist nicht vorgeladen: "));
    }
    player_->cueGo();
    tick();
    if (player_->cueStatus().current != 1) {
        appSettings_.liveSplitPreview = splitBefore;
        return fail(QStringLiteral("GO schaltet nicht zum vorgeladenen Cue: "));
    }
    stopCues();
    // Schließen wie mit dem Kreuz: Tabelle zurück ins Dock, Vorladen und (bei ausgeschaltetem Haken) Teilen wieder aus
    cueWindow_->close();
    const bool closed = !cueWindow_->isVisible() && cuePanel_->window() == this && !player_->cuePreview() &&
                        !player_->splitPreview() && cueDock_->toggleViewAction()->isEnabled() && cueDock_->isVisible() == dockBefore;
    appSettings_.liveSplitPreview = splitBefore;
    updateSplitPreview();
    if (!closed) {
        return fail(QStringLiteral("Schließen stellt den alten Zustand nicht her: "));
    }
    leaveLive();
    for (int i = 0; i < 3; ++i) {
        tick();
        QApplication::processEvents();
    }
    return problem();
}

}  // namespace whitehole::studio
