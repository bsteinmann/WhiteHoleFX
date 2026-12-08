// main_window_cues.cpp: Cuelist im Hauptfenster (Issue #21): Start, Stopp und der Rauchtest dafür.
//
// Warum eine eigene Datei: main_window_live.cpp ist mit den Looks gut gefüllt. Die Cuelist läuft im Live-Modus des Players
// (zwei Decks mit Überblendung); Start wechselt dorthin, Stopp lässt den Live-Modus stehen, damit man danach
// mit den Look-Knöpfen weitermachen kann. Zurück zum Editor geht wie immer mit F9 oder Esc.
#include <QApplication>
#include <QKeySequence>
#include <QDockWidget>
#include <QStatusBar>

#include <cmath>
#include <string>

#include "cue_panel.hpp"
#include "cue_window.hpp"
#include "live_panel.hpp"
#include "look_panel.hpp"
#include "main_window.hpp"

namespace whitehole::studio {

namespace {

QString fromStd(const std::string& text) { return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())); }

}  // namespace

void MainWindow::startCues() {
    if (player_->cues().empty()) {
        statusBar()->showMessage(tr("Die Cuelist ist leer. Erst Cues anlegen (Dock „Cuelist“)."), 8000);
        cuePanel_->rebuild();
        return;
    }
    if (!liveMode_) {
        // Der Live-Modus beginnt mit dem Look des ersten Cues (ohne Look: dem ersten der Liste).
        int first = 0;
        const project::Cue& firstCue = player_->cues().front();
        for (std::size_t i = 0; i < player_->looks().size(); ++i) {
            if (player_->looks()[i].name == firstCue.look) {
                first = static_cast<int>(i);
            }
        }
        if (!enterLive(first)) {
            cuePanel_->rebuild();
            return;
        }
    }
    if (const Result<void> started = player_->cuesStart(); !started.ok()) {
        statusBar()->showMessage(fromStd(started.error().message), 8000);
    }
    if (cueWindowShown()) {
        cueWindow_->raise();  // die Tabelle steckt im Fenster, das Dock bleibt zu
    } else {
        cueDock_->show();
    }
    cuePanel_->rebuild();
}

void MainWindow::applyCueKeys() {
    if (livePanel_ != nullptr) {
        livePanel_->setCueKeys(appSettings_.cueGoKey, appSettings_.cueBackKey);
    }
    if (cuePanel_ != nullptr) {
        cuePanel_->setKeyHints(appSettings_.cueGoKey, appSettings_.cueBackKey);
    }
    if (cueWindow_ != nullptr) {
        cueWindow_->setKeys(appSettings_.cueGoKey, appSettings_.cueBackKey);
    }
}

void MainWindow::stopCues() {
    player_->cuesStop();
    cuePanel_->rebuild();
}

QString MainWindow::exerciseCues() {
    if (!newProject(false)) {
        return tr("Cuelist: Vorlage lässt sich nicht anlegen: %1").arg(problem());
    }
    if (!startPlayback(false)) {
        return tr("Cuelist: Start scheitert: %1").arg(problem());
    }
    if (!lookPanel_->saveLookAs(QStringLiteral("CueA")) || !lookPanel_->saveLookAs(QStringLiteral("CueB"))) {
        return tr("Cuelist: Looks lassen sich nicht speichern");
    }
    // Anlegen, ändern, löschen, ordnen
    for (int i = 0; i < 4; ++i) {
        if (!cuePanel_->addCue()) {
            return tr("Cuelist: Cue lässt sich nicht anlegen");
        }
    }
    project::Cue withB = player_->cues()[1];
    withB.name = "Zwei";
    withB.look = "CueB";
    withB.fade = 0.0;
    project::Cue black = player_->cues()[2];
    black.look.clear();  // Schwarz
    black.fade = 0.0;
    if (!cuePanel_->applyCue(1, withB) || !cuePanel_->applyCue(2, black) || !cuePanel_->applyCue(3, black)) {
        return tr("Cuelist: Cue lässt sich nicht ändern");
    }
    if (!cuePanel_->removeSelected() || cuePanel_->cueCount() != 3) {  // gewählt ist die Zeile 4
        return tr("Cuelist: Cue lässt sich nicht löschen");
    }
    if (!cuePanel_->moveSelected(-1) || !player_->cues()[1].look.empty() || player_->cues()[2].look != "CueB") {
        return tr("Cuelist: Cue lässt sich nicht verschieben");
    }
    // Ablauf: Start zeigt Cue 1, GO schaltet weiter (Schwarz, dann CueB), Looks von Hand sind gesperrt
    startCues();
    if (!player_->cuesRunning() || !liveMode_ || !cueDock_->isVisible()) {
        return tr("Cuelist: Start scheitert: %1").arg(problem());
    }
    for (int i = 0; i < 3; ++i) {
        tick();
        QApplication::processEvents();
    }
    if (player_->cueStatus().current != 0 || player_->liveStatus().current != 0) {
        return tr("Cuelist: Cue 1 zeigt nicht den ersten Look");
    }
    if (livePanel_->trigger(1)) {
        return tr("Cuelist: Look-Knöpfe hätten gesperrt sein müssen");
    }
    player_->cueGo();
    tick();
    if (player_->cueStatus().current != 1) {
        return tr("Cuelist: GO schaltet nicht zum zweiten Cue");
    }
    player_->cueGo();
    tick();
    QApplication::processEvents();
    if (player_->cueStatus().current != 2 || player_->liveStatus().current != 1 || player_->cueError()) {
        return tr("Cuelist: GO schaltet nicht zum dritten Cue");
    }
    // Bearbeiten im Ablauf: die Cuelist läuft weiter, aktueller Cue folgt seinem Cue (Liste: CueA, Schwarz, CueB)
    if (!cuePanel_->moveRow(2, 0) || !player_->cuesRunning() || player_->cueStatus().current != 0 ||
        player_->cues()[0].look != "CueB") {
        return tr("Cuelist: Umsortieren im Ablauf scheitert");
    }
    if (!cuePanel_->moveRow(0, 1) || player_->cueStatus().current != 1 || player_->cues()[1].look != "CueB") {
        return tr("Cuelist: Ziehen in der Liste verliert den aktuellen Cue");
    }
    if (!cuePanel_->editCell(1, 4, 0.5) || player_->cues()[1].delay != 0.5 || !player_->cuesRunning()) {
        return tr("Cuelist: Feld lässt sich im Ablauf nicht ändern");
    }
    if (!cuePanel_->setNextSelected() || player_->cueStatus().next != 1) {
        return tr("Cuelist: Cue lässt sich nicht als nächster vormerken");
    }
    if (!cuePanel_->editCell(0, 5, 0.0) || player_->cueStatus().next != 1) {  // CueA ohne Fade: GO − steht sofort
        return tr("Cuelist: Vormerkung geht beim Bearbeiten verloren");
    }
    if (!cuePanel_->goBack() || player_->cueStatus().current != 0) {
        return tr("Cuelist: GO − geht nicht einen Cue zurück");
    }
    // Fader: von Hand zum nächsten Cue, bei 100 % aktuell, danach erst zurück auf 0
    for (int i = 0; i < 3; ++i) {
        tick();  // GO − blendet zu Ende
    }
    cuePanel_->setFaderPosition(0.0);
    cuePanel_->setFaderPosition(0.5);
    if (player_->cueStatus().manual != 1 || !player_->liveStatus().manual) {
        return tr("Cuelist: Fader blendet nicht von Hand zum nächsten Cue");
    }
    cuePanel_->setFaderPosition(1.0);
    tick();
    if (player_->cueStatus().current != 1 || !player_->cueFaderLatched()) {
        return tr("Cuelist: Fader auf 100 % macht den nächsten Cue nicht aktuell");
    }
    cuePanel_->setFaderPosition(0.0);
    // Tasten und Regler am Controller: GO − per eingestellter Taste, der Schieber folgt dem Fader des Players
    const AppSettings keysBefore = appSettings_;
    appSettings_.cueGoKey = QStringLiteral("F8");
    appSettings_.cueBackKey = QStringLiteral("Ctrl+Left");
    applyCueKeys();
    const bool keysSet = livePanel_->goKey() == QKeySequence{QStringLiteral("F8")} &&
                         livePanel_->backKey() == QKeySequence{QStringLiteral("Ctrl+Left")};
    appSettings_ = keysBefore;
    applyCueKeys();
    if (!keysSet || livePanel_->goKey() != QKeySequence{Qt::Key_Space} || !livePanel_->backKey().isEmpty()) {
        return tr("Cuelist: Die Tasten für GO und GO − kommen nicht im Live-Fenster an");
    }
    if (!livePanel_->goBack() || player_->cueStatus().current != 0) {
        return tr("Cuelist: GO − vom Live-Fenster geht nicht einen Cue zurück");
    }
    for (int i = 0; i < 3; ++i) {
        tick();  // GO − blendet zu Ende
    }
    if (const Result<void> moved = player_->cueFader(0.25); !moved.ok()) {
        return tr("Cuelist: Fader des Players lässt sich nicht stellen: %1").arg(fromStd(moved.error().message));
    }
    cuePanel_->refresh();
    if (std::abs(cuePanel_->faderValue() - 0.25) > 0.002) {
        return tr("Cuelist: Der Schieber folgt dem Fader des Players nicht");
    }
    static_cast<void>(player_->cueFader(0.0));
    cuePanel_->refresh();
    stopCues();
    if (player_->cuesRunning() || !livePanel_->trigger(0)) {
        return tr("Cuelist: Stopp gibt die Look-Knöpfe nicht frei");
    }
    leaveLive();
    for (int i = 0; i < 3; ++i) {
        tick();
        QApplication::processEvents();
    }
    return problem();
}

}  // namespace whitehole::studio
