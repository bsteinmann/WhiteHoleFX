// main_window_live_window.cpp: das Live-Panel im eigenen Fenster (Strg+F9) statt im Dock.
//
// Warum eine eigene Datei: main_window_live.cpp liegt über der 400-Zeilen-Grenze. Hier steht alles, was nur das Fenster
// betrifft: Aktion, Umziehen des Panels zwischen Dock und Fenster und der Rauchtest dafür.
//
// Im Live-Fenster bleibt das Hauptfenster ein Editor (docs/entwurf-live-fenster.md, Stufe 3): Editor, Parameter, Looks und
// Rückgängig bleiben, die Vorschau zeigt den Effekt im Editor (Werkbank des Players), das Live-Fenster die Ausgabe. Gesperrt
// bleiben wie im Vollbild-Live-Modus Stage Config, Neu/Öffnen und die Leertaste als Start/Stopp.
#include <QAction>
#include <QApplication>
#include <QImage>
#include <QDockWidget>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>

#include <algorithm>
#include <string>

#include "live_panel.hpp"
#include "live_window.hpp"
#include "look_panel.hpp"
#include "main_window.hpp"
#include "preview_controller.hpp"

namespace whitehole::studio {

namespace {

QString fromStd(const std::string& text) { return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())); }

}  // namespace

void MainWindow::buildLiveWindow() {
    // Ohne Elternfenster: ein Kindfenster hält das Betriebssystem immer über dem Hauptfenster, hier soll es frei dahinter
    // und auf einen zweiten Bildschirm wandern können. Es wird mit dem Hauptfenster zusammen aufgeräumt.
    liveWindow_ = new LiveWindow{nullptr};
    connect(this, &QObject::destroyed, liveWindow_, &QObject::deleteLater);
    connect(liveWindow_, &LiveWindow::closeRequested, this, [this]() {
        if (liveMode_) {
            leaveLive();
        } else {
            liveWindow_->hide();
        }
    });
    liveWindowAction_ = new QAction{tr("Live-&Fenster"), this};
    liveWindowAction_->setShortcut(QKeySequence{Qt::CTRL | Qt::Key_F9});
    liveWindowAction_->setToolTip(tr("Live-Betrieb in einem eigenen Fenster, z. B. auf dem zweiten Bildschirm (Strg+F9)"));
    connect(liveWindowAction_, &QAction::triggered, this, [this]() {
        if (liveMode_) {
            leaveLive();
        } else {
            enterLive(std::max(lookPanel_->selectedIndex(), 0), true);
        }
    });
}

void MainWindow::showLiveSurface(bool inWindow) {
    liveInWindow_ = inWindow;
    if (inWindow) {
        liveWindow_->adopt(livePanel_);
        liveWindow_->show();
        liveWindow_->raise();
        liveWindow_->activateWindow();
        return;
    }
    liveDock_->show();
    // Das Vorschaubild darf klein sein: das Look-Raster bekommt den größten Teil der Höhe
    resizeDocks({liveDock_}, {std::max(320, height() * 2 / 3)}, Qt::Vertical);
}

void MainWindow::restoreLivePanel() {
    if (!liveInWindow_) {
        return;
    }
    liveInWindow_ = false;
    liveWindow_->hide();
    liveDock_->setWidget(livePanel_);  // zurück an den alten Platz, damit F9 wieder das Dock zeigt
}

void MainWindow::refreshLiveWindowImage() {
    if (!liveInWindow_ || !liveWindow_->isVisible()) {
        return;
    }
    const QSize size = liveWindow_->previewSize();
    preview::PreviewOptions options;
    options.width = static_cast<std::uint32_t>(std::clamp(size.width(), 64, 4096));
    options.height = static_cast<std::uint32_t>(std::clamp(size.height(), 64, 4096));
    const auto image = player_->image(options);
    if (!image.ok()) {
        liveWindow_->showMessage(fromStd(image.error().message));
        return;
    }
    const preview::Image& img = image.value();
    const QImage view{img.rgba.data(), static_cast<int>(img.width), static_cast<int>(img.height),
                      static_cast<qsizetype>(img.width) * 4, QImage::Format_RGBA8888};
    liveWindow_->showImage(view.copy());  // eigener Speicher: das Bild überlebt den Rückgabewert
}

QString MainWindow::exerciseLiveWindow() {
    if (!newProject(false)) {
        return tr("Live-Fenster: Vorlage lässt sich nicht anlegen: %1").arg(problem());
    }
    if (!startPlayback(false) || !lookPanel_->saveLookAs(QStringLiteral("Eins"))) {
        return tr("Live-Fenster: Start oder Look speichern scheitert: %1").arg(problem());
    }
    if (!enterLive(0, true) || !player_->liveActive() || !liveWindow_->isVisible() || livePanel_->window() != liveWindow_ ||
        liveDock_->isVisible()) {
        return tr("Live-Fenster: Öffnen scheitert");
    }
    if (!menuBar()->isVisibleTo(this) || !editorDock_->isVisible() || !lookDock_->isVisible() || newAction_->isEnabled() ||
        stageMenu_->isEnabled() || !player_->liveWorkbench()) {
        return tr("Live-Fenster: Menüleiste oder Editor fehlen, oder Neu/Stage Config sind nicht gesperrt");
    }
    if (previewController_->editAidsHidden()) {
        return QStringLiteral("Live-Fenster: Die Auswahlrahmen sind im Editor ausgeblendet, obwohl er bedienbar bleibt");
    }
    // Bearbeiten neben dem Live-Betrieb: der Effekt im Editor ändert sich, die Ausgabe läuft weiter
    if (!player_->addNode("wh.generator.noise", Vec2{}).ok() || !player_->liveActive()) {
        return QStringLiteral("Live-Fenster: Bearbeiten im Editor scheitert");
    }
    updateActions();
    if (!undoAction_->isEnabled() || !saveLookAction_->isEnabled()) {
        return QStringLiteral("Live-Fenster: Rückgängig oder Look speichern sind gesperrt");
    }
    if (!lookPanel_->saveLookAs(QStringLiteral("Zwei")) || player_->looks().size() != 2) {
        return QStringLiteral("Live-Fenster: Look speichern im Live-Betrieb scheitert");
    }
    for (int i = 0; i < 3; ++i) {
        tick();
        QApplication::processEvents();
    }
    if (const auto* preview = liveWindow_->findChild<QWidget*>(QStringLiteral("liveWindowPreview"));
        preview == nullptr || !preview->isVisible()) {
        return QStringLiteral("Live-Fenster: Bild der Ausgabe fehlt");
    }
    liveWindow_->close();  // wie das Fensterkreuz: das Hauptfenster beendet den Live-Betrieb
    if (player_->liveActive() || player_->liveWorkbench() || liveWindow_->isVisible() || livePanel_->window() != this) {
        return tr("Live-Fenster: Schließen beendet den Live-Betrieb nicht oder lässt das Panel im Fenster");
    }
    if (!newAction_->isEnabled() || !editorDock_->isVisible() || runAction_->shortcut().isEmpty()) {
        return tr("Live-Fenster: Nach dem Schließen kommt der Editor nicht zurück");
    }
    if (!enterLive(0) || !liveDock_->isVisible() || livePanel_->window() != this || menuBar()->isVisibleTo(this)) {
        return tr("Live-Fenster: Das Dock funktioniert nach dem Fenster nicht mehr");
    }
    leaveLive();
    if (player_->liveActive() || liveDock_->isVisible() || !menuBar()->isVisibleTo(this)) {
        return tr("Live-Fenster: Zurück aus dem Dock scheitert");
    }
    return problem();
}

}  // namespace whitehole::studio
