// main_window_live.cpp: Looks und Live-Betrieb im Hauptfenster.
//
// Warum eine eigene Datei: main_window.cpp ist an der 400-Zeilen-Grenze. Hier steht alles, was Look-Liste
// (Dock "Looks", zum Bearbeiten) und Live-Panel (Dock "Live", zum Auftreten) mit dem Fenster verbindet:
// der Wechsel zwischen beiden Betriebsarten (F9), das Verstecken der Editor-Docks im Live-Betrieb und der
// Rauchtest dafür.
//
// Im Live-Betrieb ist das Fenster bewusst leer: Vorschau, große Look-Knöpfe, Master und Blackout. Was man
// im Editor ändern könnte, ist weg (Docks versteckt, Rückgängig gesperrt), damit auf der Bühne nichts
// versehentlich verstellt wird.
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QPushButton>
#include <QScrollArea>
#include <QDockWidget>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QToolBar>

#include <algorithm>
#include <string>

#include "cue_panel.hpp"
#include "live_panel.hpp"
#include "look_button.hpp"
#include "look_panel.hpp"
#include "preview_controller.hpp"
#include <memory>
#include "main_window.hpp"
#include "stage_setup_window.hpp"

namespace whitehole::studio {

namespace {

QString fromStd(const std::string& text) { return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())); }

}  // namespace

void MainWindow::buildLive() {
    lookPanel_ = new LookPanel{*player_, this};
    livePanel_ = new LivePanel{*player_, this};
    const auto toStatus = [this](const QString& message) { statusBar()->showMessage(message, 8000); };
    connect(lookPanel_, &LookPanel::failed, this, toStatus);
    connect(livePanel_, &LivePanel::failed, this, toStatus);
    connect(lookPanel_, &LookPanel::changed, this, [this]() {
        livePanel_->rebuild();
        if (cuePanel_ != nullptr) {
            cuePanel_->refreshThumbnails();  // ein gespeicherter oder überschriebener Look hat ein neues Vorschaubild
        }
        updateTitle();
        updateActions();
    });
    connect(lookPanel_, &LookPanel::loadedIntoEditor, this, &MainWindow::afterRestore);
    connect(lookPanel_, &LookPanel::liveRequested, this, [this](int first) { enterLive(first); });
    connect(lookPanel_, &LookPanel::liveWindowRequested, this, [this](int first) { enterLive(first, true); });
    connect(livePanel_, &LivePanel::gridChanged, this, [this](int columns, int rows) {
        appSettings_.liveColumns = columns;
        appSettings_.liveRows = rows;
        saveAppSettings(appSettings_);
    });
    connect(livePanel_, &LivePanel::splitPreviewChanged, this, [this](bool on) {
        appSettings_.liveSplitPreview = on;
        saveAppSettings(appSettings_);
        updateSplitPreview();  // im laufenden Live-Betrieb: einmal neu aufbauen (das Cuelist-Fenster braucht es auch ohne Haken)
    });
    connect(livePanel_, &LivePanel::leaveRequested, this, [this]() { leaveLive(); });
    // Die Schaltfläche "Einstellungen" im Live-Fenster blendet mit den Einstellungen auch die Menüleiste ein und aus
    connect(livePanel_, &LivePanel::settingsToggled, this, [this](bool shown) {
        if (liveMode_ && !liveInWindow_) {
            menuBar()->setVisible(shown);
        }
    });
    livePanel_->setLearning(library_->midi, library_->dmx,
                            [this](runtime::LiveFunction function, const LearnedSource& found) { learnLiveControl(function, found); });

    cuePanel_ = new CuePanel{*player_, this};
    cuePanel_->setLearning(library_->midi, library_->dmx,
                           [this](runtime::LiveFunction function, const LearnedSource& found) { learnLiveControl(function, found); });
    applyCueLearnHints();
    applyCueKeys();  // beide Panels stehen jetzt: die gespeicherten Tasten für GO und GO −
    connect(cuePanel_, &CuePanel::failed, this, toStatus);
    connect(cuePanel_, &CuePanel::changed, this, [this]() {
        updateTitle();
        updateActions();
    });
    connect(cuePanel_, &CuePanel::startRequested, this, [this]() { startCues(); });
    connect(cuePanel_, &CuePanel::stopRequested, this, [this]() { stopCues(); });
    cueDock_ = new QDockWidget{tr("Cuelist"), this};
    cueDock_->setWidget(cuePanel_);
    addDockWidget(Qt::RightDockWidgetArea, cueDock_);
    cueDock_->hide();  // erst auf Wunsch (Ansicht → Cuelist), damit das Fenster so bleibt, wie man es kennt

    lookDock_ = new QDockWidget{tr("Looks"), this};
    lookDock_->setWidget(lookPanel_);
    addDockWidget(Qt::LeftDockWidgetArea, lookDock_);  // links, immer in Reichweite
    resizeDocks({lookDock_}, {250}, Qt::Horizontal);

    liveDock_ = new QDockWidget{tr("Live"), this};
    liveDock_->setWidget(livePanel_);
    liveDock_->setFeatures(QDockWidget::NoDockWidgetFeatures);
    liveDock_->setTitleBarWidget(new QWidget{liveDock_});  // keine Titelleiste: nichts zum Verschieben
    addDockWidget(Qt::BottomDockWidgetArea, liveDock_);
    liveDock_->hide();

    saveLookAction_ = new QAction{tr("&Look speichern …"), this};
    saveLookAction_->setShortcut(QKeySequence{Qt::CTRL | Qt::Key_L});
    saveLookAction_->setToolTip(tr("Den aktuellen Effekt als Look in die Liste legen (Strg+L)"));
    connect(saveLookAction_, &QAction::triggered, this, [this]() { lookPanel_->promptSave(); });

    buildLiveWindow();
    buildCueWindow();
    liveAction_ = new QAction{tr("&Live-Modus"), this};
    liveAction_->setCheckable(true);
    liveAction_->setShortcut(QKeySequence{Qt::Key_F9});
    addAction(liveAction_);  // F9 gilt auch bei ausgeblendeter Menüleiste
    liveAction_->setToolTip(tr("Zwischen Bearbeiten und Live-Betrieb wechseln (F9)"));
    connect(liveAction_, &QAction::toggled, this, [this](bool on) {
        if (on) {
            enterLive(std::max(lookPanel_->selectedIndex(), 0));
        } else {
            leaveLive();
        }
    });
}

bool MainWindow::enterLive(int first, bool inWindow) {
    if (liveMode_) {
        return true;
    }
    const auto setChecked = [this](bool on) {
        const QSignalBlocker blocker{liveAction_};
        liveAction_->setChecked(on);
    };
    if (!player_->status().loaded || player_->looks().empty()) {
        statusBar()->showMessage(tr("Für den Live-Modus erst Looks speichern (Dock „Looks“)."), 8000);
        setChecked(false);
        return false;
    }
    updateSplitPreview();  // vor dem Start: kein zusätzlicher Neuaufbau
    livePanel_->setSplitPreview(appSettings_.liveSplitPreview);
    player_->setLiveWorkbench(inWindow);  // vor dem Start: die Werkbank kommt gleich mit in den Live-Graphen
    const Result<void> r = player_->startLive(first);
    if (!r.ok()) {
        player_->setLiveWorkbench(false);
        statusBar()->showMessage(fromStd(r.error().message), 8000);
        setChecked(false);
        return false;
    }
    hideEditDocks(inWindow);
    showLiveSurface(inWindow);
    livePanel_->setDefaultGrid(appSettings_.liveColumns, appSettings_.liveRows);  // gilt nur für Projekte ohne Raster
    liveMode_ = true;
    setLiveChrome(true);
    setChecked(true);
    livePanel_->rebuild();
    if (!player_->status().running) {
        startPlayback(false);
    }
    updateActions();
    return true;
}

void MainWindow::leaveLive() {
    if (!liveMode_) {
        return;
    }
    player_->stopLive();
    player_->setLiveWorkbench(false);
    liveMode_ = false;
    restoreLivePanel();
    setLiveChrome(false);
    showEditDocks();
    {
        const QSignalBlocker blocker{liveAction_};
        liveAction_->setChecked(false);
    }
    afterRestore();
    refreshImage();
}

void MainWindow::setLiveChrome(bool live) {
    // Erst die Einstellungen zu (liveMode_ entscheidet, ob das die Menüleiste anfasst), dann die Menüleiste selbst.
    livePanel_->setSettingsShown(false);
    // Auswahlrahmen aus dem Layout gehören nicht auf die Live-Vorschau; im eigenen Fenster bleibt der Editor bedienbar,
    // dort sieht man sie weiter.
    previewController_->setEditAidsHidden(live && !liveInWindow_);
    menuBar()->setVisible(!live || liveInWindow_);  // im eigenen Fenster bleibt das Hauptfenster bedienbar
}

void MainWindow::hideEditDocks(bool keepEditor) {
    for (QAction* action : liveLockedActions_) {
        action->setEnabled(false);
    }
    runShortcut_ = runAction_->shortcut();
    runAction_->setShortcut(QKeySequence{});  // Leertaste ist im Live-Modus GO, nicht Start/Stopp
    hiddenByLive_.clear();
    stageWasOpen_ = stageSetup_->isVisible();  // auch das Fenster Stage Config: auf der Bühne wird nichts umgebaut
    stageSetup_->hide();
    stageMenu_->setEnabled(false);
    if (keepEditor) {
        return;  // Live-Fenster: Editor, Parameter und Looks bleiben, die Vorschau zeigt den Effekt im Editor
    }
    for (QDockWidget* dock : {editorDock_, dock_, lookDock_}) {
        if (dock->isVisible()) {
            hiddenByLive_.push_back(dock);
        }
        dock->hide();
    }
}

void MainWindow::showEditDocks() {
    for (QAction* action : liveLockedActions_) {
        action->setEnabled(true);
    }
    stageMenu_->setEnabled(true);
    if (!runShortcut_.isEmpty()) {
        runAction_->setShortcut(runShortcut_);
    }
    liveDock_->hide();
    for (QDockWidget* dock : hiddenByLive_) {
        dock->show();
    }
    hiddenByLive_.clear();
    if (stageWasOpen_) {
        stageSetup_->open(stageSetup_->page());
        stageWasOpen_ = false;
    }
}

void MainWindow::resetLive() {
    // Ein Projekt wurde geladen (der Player hat den Live-Betrieb schon beendet): Oberfläche nachziehen.
    if (liveMode_) {
        liveMode_ = false;
        player_->setLiveWorkbench(false);
        restoreLivePanel();
        setLiveChrome(false);
        showEditDocks();
        const QSignalBlocker blocker{liveAction_};
        liveAction_->setChecked(false);
    }
    lookPanel_->rebuild();
    livePanel_->rebuild();
    cuePanel_->rebuild();
}

QString MainWindow::exerciseLive() {
    if (!newProject(false)) {
        return tr("Live: Vorlage lässt sich nicht anlegen: %1").arg(problem());
    }
    if (!startPlayback(false)) {
        return tr("Live: Start scheitert: %1").arg(problem());
    }
    if (enterLive(0)) {
        return tr("Live: Modus ohne Looks hätte scheitern müssen");
    }
    if (!lookPanel_->saveLookAs(QStringLiteral("Eins")) || !lookPanel_->saveLookAs(QStringLiteral("Zwei"))) {
        return tr("Live: Looks lassen sich nicht speichern");
    }
    const auto occupied = [this]() {
        const auto& cells = player_->liveGrid().cells;
        return static_cast<int>(std::count_if(cells.begin(), cells.end(), [](const project::LiveCell& c) { return !c.empty(); }));
    };
    if (lookPanel_->lookCount() != 2 || occupied() != 2 || livePanel_->buttonCount() != player_->liveGrid().cellCount()) {
        return tr("Live: Listen zeigen %1 Looks, %2 belegte von %3 Feldern statt 2 Looks")
            .arg(lookPanel_->lookCount()).arg(occupied()).arg(livePanel_->buttonCount());
    }
    if (!lookPanel_->moveSelected(-1) || !lookPanel_->renameLook(0, QStringLiteral("Zwei neu"))) {
        return tr("Live: Ordnen oder Umbenennen scheitert");
    }
    // Die Felder hängen am Namen, nicht an der Reihenfolge der Looks: für die Tests unten Feld i = Look i legen
    if (player_->liveGrid().cells[0].look != player_->looks()[1].name || player_->liveGrid().cells[1].look != "Zwei neu" ||
        !livePanel_->assignLook(0, player_->looks()[0].name) || !livePanel_->assignLook(1, player_->looks()[1].name)) {
        return QStringLiteral("Live: Die Felder folgen dem Umbenennen oder Ordnen nicht");
    }
    if (!enterLive(0) || !player_->liveActive() || !liveDock_->isVisible() || editorDock_->isVisible()) {
        return tr("Live: Wechsel in den Live-Modus scheitert");
    }
    if (!previewController_->editAidsHidden()) {
        return QStringLiteral("Live: Auswahlrahmen aus dem Layout bleiben in der Live-Vorschau sichtbar");
    }
    if (newAction_->isEnabled() || openAction_->isEnabled() || !runAction_->shortcut().isEmpty() || undoAction_->isEnabled()) {
        return tr("Live: Neu/Öffnen, Leertaste oder Rückgängig sind im Live-Modus nicht gesperrt");
    }
    if (const auto* scroll = livePanel_->findChild<QScrollArea*>(QStringLiteral("liveGridScroll"));
        scroll == nullptr || !scroll->widgetResizable() || scroll->widget()->findChildren<QPushButton*>().size() < livePanel_->buttonCount()) {
        return QStringLiteral("Live: Das Look-Raster liegt nicht im Scrollbereich");
    }
    if (!player_->looks()[0].thumbnail || !player_->looks()[1].thumbnail) {
        return QStringLiteral("Live: Gespeicherte Looks haben kein Vorschaubild");
    }
    {
        int withIcon = 0;
        for (const QPushButton* button : livePanel_->findChildren<QPushButton*>()) {
            withIcon += button->icon().isNull() ? 0 : 1;
        }
        if (withIcon != occupied()) {
            return QStringLiteral("Live: Die belegten Felder zeigen nicht alle ihr Vorschaubild (%1 von %2)")
                .arg(withIcon)
                .arg(occupied());
        }
    }
    if (const QString iconError = checkLookIconSize(); !iconError.isEmpty()) {
        return iconError;
    }
    if (const QString gridError = exerciseLiveGrid(); !gridError.isEmpty()) {
        return gridError;
    }
    // Auftrittsansicht: ohne Menüleiste und ohne Einstellungen; die Schaltfläche blendet beides gemeinsam ein
    QApplication::processEvents();  // Qt zeigt Widgets, die nach dem Anzeigen des Fensters entstehen, erst über die Ereignisschleife
    if (menuBar()->isVisibleTo(this) || livePanel_->settingsShown() || livePanel_->flashCheck(0) == nullptr ||
        livePanel_->flashCheck(0)->isVisibleTo(livePanel_)) {
        return QStringLiteral("Live: Menüleiste oder Einstellungen sind zu Beginn nicht ausgeblendet");
    }
    livePanel_->setSettingsShown(true);
    if (!menuBar()->isVisibleTo(this) || !livePanel_->flashCheck(0)->isVisibleTo(livePanel_)) {
        return QStringLiteral("Live: Die Einstellungen blenden Menüleiste und Flash-Haken nicht ein");
    }
    livePanel_->flashCheck(0)->click();
    if (player_->liveGrid().cells[0].trigger != project::LookTrigger::Flash) {
        return QStringLiteral("Live: Der Flash-Haken stellt das Feld nicht auf Flash");
    }
    livePanel_->flashCheck(0)->click();
    if (player_->liveGrid().cells[0].trigger != project::LookTrigger::Toggle || livePanel_->flashCheck(0)->isChecked()) {
        return QStringLiteral("Live: Der Flash-Haken stellt das Feld nicht auf Umschalten zurück");
    }
    livePanel_->setSettingsShown(false);
    if (menuBar()->isVisibleTo(this) || livePanel_->flashCheck(0)->isVisibleTo(livePanel_)) {
        return QStringLiteral("Live: Ausblenden der Einstellungen lässt Menüleiste oder Flash-Haken stehen");
    }
    for (int i = 0; i < 3; ++i) {
        tick();
        QApplication::processEvents();
    }
    // Direkt überblenden (Zeit des Looks), ein paar Frames mitlaufen lassen
    if (!livePanel_->trigger(1) || !player_->liveStatus().fading) {
        return tr("Live: Klick startet keine Überblendung");
    }
    for (int i = 0; i < 5; ++i) {
        tick();
        QApplication::processEvents();
    }
    // Mit GO: vorladen, dann auslösen; hart (0 s) ist sofort fertig
    livePanel_->setFadeOverride(0.0);
    livePanel_->setUseGo(true);
    if (!livePanel_->trigger(0) || player_->liveStatus().armed != 0) {
        return tr("Live: Vorladen merkt sich den Look nicht");
    }
    // Geteilte Vorschau: rechts der vorgeladene Look; der Haken schaltet sie um (und zurück)
    if (player_->splitPreview() != appSettings_.liveSplitPreview ||
        (player_->splitPreview() && player_->previewLook() != std::optional<int>{0})) {
        return QStringLiteral("Live: Die geteilte Vorschau zeigt den vorgeladenen Look nicht");
    }
    if (auto* split = livePanel_->findChild<QCheckBox*>(QStringLiteral("liveSplitPreview")); split != nullptr) {
        const bool before = player_->splitPreview();
        split->click();
        tick();
        QApplication::processEvents();
        const bool flipped = player_->splitPreview() == !before && appSettings_.liveSplitPreview == !before;
        split->click();
        tick();
        if (!flipped || player_->splitPreview() != before) {
            return QStringLiteral("Live: Der Haken „Vorschau teilen“ schaltet die geteilte Vorschau nicht um");
        }
        if (player_->liveStatus().armed != 0) {
            return QStringLiteral("Live: Umschalten der Vorschau verliert den vorgeladenen Look");
        }
    } else {
        return QStringLiteral("Live: Der Haken „Vorschau teilen“ fehlt");
    }
    if (!livePanel_->go() || player_->liveStatus().current != 0 || player_->liveStatus().fading) {
        return tr("Live: GO mit 0 s schaltet nicht sofort um");
    }
    livePanel_->setUseGo(false);
    if (!livePanel_->trigger(1) || player_->liveStatus().current != 1) {
        return tr("Live: Direktes Umschalten mit 0 s scheitert");
    }
    for (int i = 0; i < 3; ++i) {
        tick();
        QApplication::processEvents();
    }
    if (!problem().isEmpty()) {
        return tr("Live: %1").arg(problem());
    }
    // Flash: Look 1 blitzt, solange gedrückt (Vorrang vor "Mit GO"), Loslassen kehrt zu Look 2 zurück (0 s: sofort)
    if (!livePanel_->setLookTrigger(0, project::LookTrigger::Flash, 0.0) || player_->liveGrid().cells[0].trigger != project::LookTrigger::Flash) {
        return QStringLiteral("Live: Flash lässt sich nicht einstellen");
    }
    if (!livePanel_->setLookFlashIn(0, 0.0) || player_->liveGrid().cells[0].flashInSeconds != 0.0) {
        return QStringLiteral("Live: Die Einblendzeit eines Flash-Looks lässt sich nicht einstellen");
    }
    livePanel_->refresh();
    if (!livePanel_->buttonStyle(0).contains(QStringLiteral("#7a2323"))) {
        return QStringLiteral("Live: ein Flash-Feld ohne gewählte Farbe ist nicht rot");
    }
    if (!livePanel_->setCellColor(0, "blue") || !livePanel_->buttonStyle(0).contains(QStringLiteral("#2f5fc4")) ||
        player_->liveGrid().cells[0].color != "blue") {
        return QStringLiteral("Live: die gewählte Feldfarbe erscheint nicht auf dem Knopf");
    }
    if (livePanel_->setCellColor(0, "gibtesnicht")) {
        return QStringLiteral("Live: eine unbekannte Feldfarbe wurde angenommen");
    }
    (void)livePanel_->setCellColor(0, {});
    if (const std::unique_ptr<QMenu> menu{livePanel_->lookMenu(0)}; menu->actions().size() < 6) {
        return QStringLiteral("Live: das Rechtsklick-Menü eines Looks ist unvollständig");
    }
    livePanel_->setUseGo(true);
    if (!livePanel_->press(0) || player_->liveStatus().current != 0) {
        return QStringLiteral("Live: Flash zeigt den Look beim Drücken nicht");
    }
    livePanel_->release(0);
    if (player_->liveStatus().current != 1) {
        return QStringLiteral("Live: Loslassen eines Flash-Looks kehrt nicht zurück");
    }
    livePanel_->setUseGo(false);
    (void)livePanel_->setLookTrigger(0, project::LookTrigger::Toggle, std::nullopt);
    livePanel_->refresh();
    if (livePanel_->buttonStyle(0).contains(QStringLiteral("#7a2323"))) {
        return QStringLiteral("Live: ein Umschalt-Feld hat die Flash-Farbe");
    }
    if (player_->liveGrid().cells[0].flashInSeconds.has_value()) {
        return QStringLiteral("Live: Umschalten behält die Einblendzeit eines Flash-Looks");
    }
    livePanel_->setSettingsShown(true);  // auch mit offenen Einstellungen muss der Editor die Menüleiste zurückbekommen
    leaveLive();
    if (player_->liveActive() || liveDock_->isVisible()) {
        return tr("Live: Zurück zum Editor scheitert");
    }
    if (previewController_->editAidsHidden()) {
        return QStringLiteral("Live: Nach dem Live-Modus bleiben die Auswahlrahmen ausgeblendet");
    }
    if (!menuBar()->isVisibleTo(this) || livePanel_->settingsShown()) {
        return QStringLiteral("Live: Nach dem Live-Modus fehlt die Menüleiste oder die Einstellungen sind noch offen");
    }
    if (!newAction_->isEnabled() || !openAction_->isEnabled() || runAction_->shortcut().isEmpty() || !editorDock_->isVisible()) {
        return tr("Live: Neu/Öffnen, Leertaste oder Editor kommen nach dem Live-Modus nicht zurück");
    }
    if (!lookPanel_->removeLook(0) || lookPanel_->lookCount() != 1) {
        return tr("Live: Look löschen scheitert");
    }
    for (int i = 0; i < 3; ++i) {
        tick();
        QApplication::processEvents();
    }
    return problem();
}

}  // namespace whitehole::studio
