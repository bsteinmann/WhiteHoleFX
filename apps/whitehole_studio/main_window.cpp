// main_window.cpp: Fenster, Menüs, Takt.
#include "main_window.hpp"

#include <QAction>
#include <QCoreApplication>
#include <QDir>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDoubleSpinBox>
#include <QSlider>
#include <QSpinBox>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QStandardPaths>
#include <QStatusBar>
#include <QToolBar>
#include <QUrl>

#include <algorithm>
#include <cstdio>
#include <chrono>
#include <cmath>
#include <filesystem>

#include "cue_panel.hpp"
#include "dmx_monitor_panel.hpp"
#include "dmx_output_monitor_panel.hpp"
#include "layout_panel.hpp"
#include "live_panel.hpp"
#include "look_panel.hpp"
#include "node_editor.hpp"
#include "parameter_panel.hpp"
#include "preview_controller.hpp"
#include "preview_widget.hpp"
#include "test_panel.hpp"
#include "whitehole/runtime/group_infos.hpp"

namespace whitehole::studio {

namespace {

/// Ersatz-Ziel, falls sich kein UDP-Socket öffnen lässt: Die Vorschau läuft trotzdem.
class DiscardSink final : public output::IPacketSink {
public:
    Result<void> send(const output::Endpoint&, std::span<const std::uint8_t>) override { return {}; }
};

DiscardSink gDiscard;

QString fromStd(const std::string& text) { return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())); }

}  // namespace

MainWindow::MainWindow(gpu::IGpuDevice* device, const QString& deviceNote, QWidget* parent)
    : QMainWindow{parent}, deviceNote_{deviceNote} {
    library_ = nodes::BuiltinLibrary::create().value();
    auto sender = output::UdpSender::create();
    if (sender.ok()) {
        udp_ = std::move(sender).value();
    }
    output::IPacketSink& inner =
        udp_ ? static_cast<output::IPacketSink&>(*udp_) : static_cast<output::IPacketSink&>(gDiscard);
    gate_ = std::make_unique<runtime::GatedPacketSink>(inner);
    player_ = std::make_unique<runtime::Player>(device, *library_, *gate_);

    preview_ = new PreviewWidget{this};
    setCentralWidget(preview_);
    connect(preview_, &PreviewWidget::resized, this, [this](QSize) { refreshImage(); });

    parameters_ = new ParameterPanel{this};
    parameters_->setMidiLearn(std::make_shared<midi::MidiLearn>(library_->midi));
    parameters_->setChangeHandler(
        [this](NodeId node, const std::string& key,
               graph::ParameterValue value) -> std::optional<graph::ParameterValue> {
            // Regler einer zugeklappten Gruppe tragen Node und Parameter im Schlüssel (runtime/group_infos.hpp)
            const auto grouped = runtime::parseGroupParameterKey(key);
            const auto stored = grouped ? player_->setParameter(grouped->first, grouped->second, std::move(value))
                                        : player_->setParameter(node, key, std::move(value));
            if (!stored.ok()) {
                statusBar()->showMessage(fromStd(stored.error().message), 8000);
                return std::nullopt;
            }
            return stored.value();
        });
    parameters_->setScaleHandler([this](ConnectionId connection, double scale, double offset) {
        if (const Result<void> set = player_->setConnectionScale(connection, scale, offset); !set.ok()) {
            statusBar()->showMessage(fromStd(set.error().message), 8000);
        }
    });
    dock_ = new QDockWidget{tr("Parameter"), this};
    dock_->setWidget(parameters_);
    addDockWidget(Qt::RightDockWidgetArea, dock_);

    layoutPanel_ = new LayoutPanel{*player_, this};
    connect(layoutPanel_, &LayoutPanel::edited, this, &MainWindow::onLayoutEdited);
    connect(layoutPanel_, &LayoutPanel::projectNeeded, this, [this]() { newProject(false); });
    connect(layoutPanel_, &LayoutPanel::failed, this,
            [this](const QString& message) { statusBar()->showMessage(message, 8000); });
    previewController_ = new PreviewController{*player_, preview_, layoutPanel_, this};
    connect(previewController_, &PreviewController::edited, this, &MainWindow::onLayoutEdited);
    connect(previewController_, &PreviewController::regionEdited, this, &MainWindow::refreshParameters);
    connect(previewController_, &PreviewController::failed, this,
            [this](const QString& message) { statusBar()->showMessage(message, 8000); });
    testPanel_ = new TestPanel{*player_, this};
    connect(testPanel_, &TestPanel::patternChanged, this, &MainWindow::onTestPatternChanged);
    connect(testPanel_, &TestPanel::failed, this,
            [this](const QString& message) { statusBar()->showMessage(message, 8000); });
    // Layout und Testmodus liegen im eigenen Fenster "Stage Config" (siehe main_window_stage.cpp).

    buildEditorDock();
    buildLive();
    buildDmxMonitor();

    statusLabel_ = new QLabel{this};
    statusBar()->addPermanentWidget(statusLabel_);

    buildActions();
    setAcceptDrops(true);
    setWindowTitle(tr("WhiteHoleFX"));

    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &MainWindow::tick);
    statusTimer_.setInterval(250);
    connect(&statusTimer_, &QTimer::timeout, this, &MainWindow::updateStatus);
    statusTimer_.start();

    preview_->setMessage(tr("Neues Projekt (Strg+N), Projekt öffnen (Strg+O) oder eine .whfx-Datei hierher ziehen.\n\n%1").arg(deviceNote_));
    updateActions();
    updateStatus();
}

MainWindow::~MainWindow() {
    timer_.stop();
    if (midiLive_) {
        midiLive_->clear();  // Pads des Controllers dunkel lassen, nicht im letzten Zustand
    }
    player_->stop();
}

void MainWindow::updateActions() {
    const runtime::PlayerStatus s = player_->status();
    reloadAction_->setEnabled(!s.path.empty());
    saveAction_->setEnabled(s.loaded);
    saveAsAction_->setEnabled(s.loaded);
    runAction_->setEnabled(s.loaded);
    runAction_->setChecked(s.running);
    saveLookAction_->setEnabled(s.loaded && (!liveMode_ || liveInWindow_));  // im Live-Fenster läuft der Editor weiter
    runAction_->setText(s.running ? tr("&Stopp") : tr("&Start"));
    sendAction_->setChecked(gate_->enabled());
    updateUndoActions();
    if (strictAction_ != nullptr) {
        const QSignalBlocker block{strictAction_};
        strictAction_->setChecked(player_->strictInputs());
        strictAction_->setEnabled(s.loaded && !liveMode_);  // im Live-Betrieb ruht der Editor-Graph
    }
}

void MainWindow::updateTitle() {
    const runtime::PlayerStatus s = player_->status();
    if (!s.loaded) {
        setWindowTitle(tr("WhiteHoleFX"));
        return;
    }
    const QString name = s.path.empty() ? tr("unbenannt") : QFileInfo{fromStd(s.path)}.fileName();
    setWindowTitle(tr("WhiteHoleFX – %1%2").arg(name, player_->modified() ? QStringLiteral(" *") : QString{}));
}

void MainWindow::refreshParameters() {
    parameters_->rebuild(player_->project() != nullptr ? runtime::applyGroups(player_->project()->graph, player_->nodes())
                                                        : player_->nodes());
    parameters_->showNode(editor_->selectedNode());
}

void MainWindow::onNodeSelected() {
    const std::optional<NodeId> node = editor_->selectedNode();
    std::optional<NodeId> regionNode;  // ein gewählter Region- oder Ausgangs-Node zeigt sein Rechteck in der Vorschau
    if (node && player_->project() != nullptr) {
        const graph::NodeInstance* instance = player_->project()->graph.findNode(*node);
        if (instance != nullptr && (instance->typeId == "wh.transform.region" || instance->typeId == "wh.output.canvas")) {
            regionNode = node;
        }
    }
    previewController_->setRegionNode(regionNode);
    const bool shown = parameters_->showNode(node);
    if (!shown && node) {
        statusBar()->showMessage(tr("Dieser Node hat keine einstellbaren Parameter."), 4000);
    }
}

void MainWindow::onTestPatternChanged() {
    if (testAction_ != nullptr) {
        testAction_->setChecked(testPanel_->active());  // egal, ob im Testfenster, per Knopf oder beim Laden geschaltet
    }
    updateBanner();
    updateStatus();
    refreshImage();
}

void MainWindow::onGraphEdited(bool structural) {
    if (structural) {
        refreshParameters();
    }
    updateTitle();
    updateActions();
}

bool MainWindow::confirmDiscard() {
    if (!player_->modified()) {
        return true;
    }
    const auto answer = QMessageBox::question(this, tr("Ungespeicherte Änderungen"),
                                              tr("Das Projekt wurde geändert. Änderungen verwerfen?"),
                                              QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
    return answer == QMessageBox::Discard;
}

void MainWindow::updateUndoActions() {
    // Vollbild-Live: der Editor ruht. Im Live-Fenster wirkt Rückgängig auf den Editor (der Player sperrt Schritte an der Bühne).
    undoAction_->setEnabled(player_->canUndo() && (!liveMode_ || liveInWindow_));
    redoAction_->setEnabled(player_->canRedo() && (!liveMode_ || liveInWindow_));
}

void MainWindow::onLayoutEdited() {
    refreshStageViews();
    if (timer_.isActive()) {
        timer_.setInterval(std::max(1, static_cast<int>(std::lround(1000.0 / player_->framesPerSecond()))));
    }
    updateTitle();
    updateActions();
    refreshImage();
}

void MainWindow::afterRestore() {
    layoutPanel_->rebuild();
    editor_->rebuild();
    refreshParameters();
    refreshStageViews();
    updateTitle();
    updateActions();
}

void MainWindow::onUndo() {
    const Result<void> r = player_->undo();
    if (r.ok()) {
        afterRestore();
    }
}

void MainWindow::onRedo() {
    const Result<void> r = player_->redo();
    if (r.ok()) {
        afterRestore();
    }
}

void MainWindow::updateStatus() {
    updateTitle();
    updateUndoActions();
    const runtime::PlayerStatus s = player_->status();
    QString text;
    if (!s.loaded) {
        text = tr("Kein Projekt");
    } else if (!s.running) {
        text = tr("%1 LEDs, angehalten").arg(s.ledCount);
    } else {
        text = tr("%1 LEDs, Frame %2 (verworfen %3), Pakete %4, Sendefehler %5")
                   .arg(s.ledCount)
                   .arg(s.frames)
                   .arg(s.framesDropped)
                   .arg(s.packets)
                   .arg(s.sendErrors);
    }
    if (liveMode_) {
        text = tr("LIVE   |   ") + text;
    }
    if (player_->testPattern() != nullptr) {
        text += tr("   |   TESTMODUS");
    }
    if (player_->blackout()) {
        text += tr("   |   BLACKOUT");
    } else if (player_->masterBrightness() < 1.0F) {
        text += tr("   |   Master %1 %").arg(std::lround(player_->masterBrightness() * 100.0F));
    }
    if (s.running && player_->outputIncomplete()) {
        text += tr("   |   EINGANG FEHLT – LEDs aus");
    }
    syncDmxUniverses();
    text += dmxStatusText();
    text += audioStatusText();
    text += gate_->enabled() ? tr("   |   AUSGABE AN") : tr("   |   Ausgabe aus (%1 Pakete nicht gesendet)").arg(gate_->suppressed());
    statusLabel_->setText(text);
    if (s.lastError) {
        statusBar()->showMessage(fromStd(s.lastError->message));
    }
}

void MainWindow::reportError(const QString& title, const std::string& message, bool interactive) {
    const QString text = fromStd(message);
    statusBar()->showMessage(title + QStringLiteral(": ") + text, 15000);
    if (interactive) {
        QMessageBox::critical(this, title, text);
    }
}

bool MainWindow::startPlayback(bool interactive) {
    const Result<void> r = player_->start();
    if (!r.ok()) {
        reportError(tr("Start"), r.error().message, interactive);
        updateActions();
        return false;
    }
    const int ms = std::max(1, static_cast<int>(std::lround(1000.0 / player_->framesPerSecond())));
    timer_.start(ms);
    updateActions();
    return true;
}

void MainWindow::stopPlayback() {
    timer_.stop();
    player_->stop();
    updateActions();
    refreshImage();
}

void MainWindow::tick() {
    // Fehlersuche (Issue #26): Wer das Studio im Terminal startet, sieht, wenn die Hauptschleife stand oder ein Schritt lange dauerte.
    using Clock = std::chrono::steady_clock;
    static Clock::time_point lastTick{};
    const Clock::time_point begin = Clock::now();
    const auto ms = [](Clock::duration d) { return std::chrono::duration_cast<std::chrono::milliseconds>(d).count(); };
    if (lastTick != Clock::time_point{} && ms(begin - lastTick) > 500) {
        std::fprintf(stderr, "Hauptschleife stand %lld ms (zwischen zwei Frames)\n", static_cast<long long>(ms(begin - lastTick)));
    }
    midiTick();  // vor dem Schritt: ein Pad-Druck wirkt im selben Frame
    const Result<void> r = player_->step();
    const Clock::time_point stepped = Clock::now();
    if (!r.ok()) {
        timer_.stop();
        reportError(tr("Frame"), r.error().message, false);
        updateActions();
    }
    followMasterDmx();
    if (editor_ != nullptr && editorDock_->isVisible()) {
        editor_->refreshLive();
    }
    if (liveMode_) {
        livePanel_->refresh();
    }
    cuePanel_->refresh();
    // isVisible() auf dem jeweiligen Reiter selbst (statt auf dmxMonitorWindow_): QTabWidget versteckt den
    // gerade nicht gewählten Reiter, isVisible() ist also schon "Fenster offen UND dieser Reiter aktiv" -
    // genau die Bedingung, die vorher die beiden einzelnen Docks je für sich lieferten.
    if (dmxMonitorPanel_->isVisible()) {
        dmxMonitorPanel_->refresh();
    }
    if (dmxOutputMonitorPanel_->isVisible()) {
        dmxOutputMonitorPanel_->refresh();
    }
    refreshImage();
    lastTick = Clock::now();
    if (ms(lastTick - begin) > 250) {
        std::fprintf(stderr, "Langsamer Frame: %lld ms (Player %lld ms, Bild und Panels %lld ms)\n",
                     static_cast<long long>(ms(lastTick - begin)), static_cast<long long>(ms(stepped - begin)),
                     static_cast<long long>(ms(lastTick - stepped)));
    }
}

void MainWindow::refreshImage() {
    if (player_->project() == nullptr) {
        return;
    }
    preview::PreviewOptions options;
    options.width = static_cast<std::uint32_t>(std::clamp(preview_->width(), 64, 4096));
    options.height = static_cast<std::uint32_t>(std::clamp(preview_->height(), 64, 4096));
    refreshCueWindowImages();  // im Cuelist-Fenster (falls offen): Ausgabe und nächster Cue
    // Das Hauptfenster teilt seine Vorschau nach dem Haken im Live-Panel; das Cuelist-Fenster kann sie im Player trotzdem brauchen
    if (liveMode_ && !liveInWindow_ && appSettings_.liveSplitPreview && player_->splitPreview()) {
        refreshSplitImage(options);
        return;
    }
    refreshLiveWindowImage();  // im Live-Fenster: dort die Ausgabe, hier der Effekt im Editor (Werkbank)
    if (previewController_ != nullptr) {
        options.frame = previewController_->frozenFrame();  // während des Ziehens bleibt die Ansicht stehen
    }
    const bool bench = liveMode_ && liveInWindow_;
    const auto image = bench ? (preview_->view3d() ? player_->workbenchImage3d(preview_->camera(), options)
                                                   : player_->workbenchImage(options))
                             : (preview_->view3d() ? player_->image3d(preview_->camera(), options) : player_->image(options));
    if (!image.ok()) {
        preview_->setMessage(fromStd(image.error().message));
        if (previewController_ != nullptr) {
            previewController_->imageLost();
        }
        return;
    }
    const preview::Image& img = image.value();
    const QImage view{img.rgba.data(), static_cast<int>(img.width), static_cast<int>(img.height),
                      static_cast<qsizetype>(img.width) * 4, QImage::Format_RGBA8888};
    preview_->setMessage({});  // eine frühere Fehlermeldung nicht stehen lassen, sobald wieder ein Bild da ist
    preview_->setImage(view.copy());  // eigener Speicher: das Bild überlebt den Rückgabewert
    if (previewController_ != nullptr && !preview_->view3d()) {
        previewController_->imageRendered(img.frame);
    }
}

QString MainWindow::problem() const {
    const auto error = player_->status().lastError;
    return error ? fromStd(error->message) : QString{};
}

void MainWindow::onTogglePlayback(bool run) {
    if (run) {
        startPlayback();
    } else {
        stopPlayback();
    }
}

void MainWindow::onToggleSending(bool send) {
    gate_->setEnabled(send);
    updateActions();
    updateStatus();
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent* event) {
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty()) {
        openPath(urls.first().toLocalFile());
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!confirmDiscard()) {
        event->ignore();
        return;
    }
    closeCueWindow();  // die Tabelle zurück ins Dock, bevor dessen Zustand gespeichert wird
    saveWindowLayout();
    stopPlayback();
    event->accept();
}

}  // namespace whitehole::studio
