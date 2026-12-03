// main_window_live_window.cpp: das Live-Panel im eigenen Fenster (Strg+F9) statt im Dock.
//
// Warum eine eigene Datei: main_window_live.cpp liegt über der 400-Zeilen-Grenze. Hier steht alles, was nur das Fenster
// betrifft: Aktion, Umziehen des Panels zwischen Dock und Fenster und der Rauchtest dafür.
//
// Stufe 1 des Entwurfs (docs/entwurf-live-fenster.md): Der Live-Betrieb selbst bleibt unverändert (Editor-Docks versteckt,
// Rückgängig und Datei-Einträge gesperrt). Neu ist nur, dass die Menüleiste im Hauptfenster sichtbar bleibt und das Panel auf
// einen zweiten Bildschirm wandern kann. Die Sperren fallen erst in Stufe 2 und 3 weg.
#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QKeySequence>
#include <QMenuBar>

#include <algorithm>

#include "live_panel.hpp"
#include "live_window.hpp"
#include "look_panel.hpp"
#include "main_window.hpp"

namespace whitehole::studio {

void MainWindow::buildLiveWindow() {
    liveWindow_ = new LiveWindow{this};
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
    if (!menuBar()->isVisibleTo(this) || editorDock_->isVisible() || newAction_->isEnabled()) {
        return tr("Live-Fenster: Menüleiste fehlt oder der Editor ist nicht gesperrt");
    }
    for (int i = 0; i < 3; ++i) {
        tick();
        QApplication::processEvents();
    }
    liveWindow_->close();  // wie das Fensterkreuz: das Hauptfenster beendet den Live-Betrieb
    if (player_->liveActive() || liveWindow_->isVisible() || livePanel_->window() != this) {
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
