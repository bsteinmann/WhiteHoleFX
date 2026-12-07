// main_window_file.cpp: Datei-Menü des Hauptfensters (Neu, Öffnen, Neu laden, Speichern).
//
// Eigene Datei, damit main_window.cpp übersichtlich bleibt: Hier steht alles, was ein Projekt
// als Ganzes lädt oder schreibt. Die Bedienelemente selbst baut MainWindow::buildActions.
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QStatusBar>

#include "main_window.hpp"
#include "node_editor.hpp"
#include "stall_watchdog.hpp"
#include "layout_panel.hpp"
#include "parameter_panel.hpp"
#include "preview_widget.hpp"
#include "test_panel.hpp"
#include "user_library.hpp"

namespace whitehole::studio {

namespace {

QString toQString(const std::string& text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

// Ausgangspunkt für ein neues Projekt: eine 16x8-Matrix mit Art-Net auf den eigenen Rechner
// (127.0.0.1, also ungefährlich) und ein Farbverlauf als Effekt. Die Matrix ist als Fixture (fixturetype) angelegt,
// damit sie im Reiter Fixtures steht und sich dort ändern oder im Reiter Layout noch einmal auf die Bühne patchen
// lässt. Sonst wie examples/einstieg/wand.whfx ohne Strip und Dreher (Ziel-IP und Universen unter "Layout").
constexpr const char* kNewProject = R"(whitehole-project 1
settings fps 40

destination 0 127.0.0.1

fixturetype "Matrix 16x8"
  matrix 16 8 pitch 1 1 start top-left first rows serpentine
end

fixture Matrix type "Matrix 16x8"
  patch artnet destination 0 universe 0 channel 1 order RGB gamma 2.2 brightness 1
end

node verlauf wh.generator.gradient
  set colorA 0 0.2 1 1
  set colorB 1 0.3 0 1
  at 0 0
end

node ausgang wh.output.canvas
  at 300 0
end
connect verlauf.out -> ausgang.source
output ausgang.out
)";

}  // namespace

void MainWindow::afterLoad(const QString& message) {
    preview_->setMessage({});
    editor_->reset();  // zuerst: setzt die Auswahl zurück, die refreshParameters abfragt
    refreshParameters();
    layoutPanel_->rebuild();
    refreshStageViews();
    testPanel_->reset();  // der Player hat das Testbild beim Laden schon verworfen
    resetLive();          // Look-Liste neu, Live-Modus (falls aktiv) beendet
    updateTitle();
    statusBar()->showMessage(message, 5000);
    updateActions();
    refreshImage();
}

bool MainWindow::openPath(const QString& path, bool interactive) {
    if (interactive && !confirmDiscard()) {
        return false;
    }
    timer_.stop();
    const Result<void> r = player_->load(path.toUtf8().toStdString());
    if (!r.ok()) {
        reportError(tr("Projekt laden"), r.error().message, interactive);
        if (!QFileInfo::exists(path)) {
            forgetRecent(path);  // die Datei gibt es nicht mehr: nicht weiter anbieten
        }
        updateActions();
        return false;
    }
    rememberRecent(path);
    afterLoad(tr("Geladen: %1").arg(path));
    if (!player_->loadNotes().empty()) {
        // Alte Datei mit entfernten/zusammengelegten Nodes: zeigen, was beim Laden angepasst wurde.
        QStringList lines;
        for (const std::string& note : player_->loadNotes()) {
            lines << QStringLiteral("• ") + QString::fromStdString(note);
        }
        statusBar()->showMessage(tr("Geladen: %1 (alte Datei angepasst)").arg(path), 15000);
        if (interactive) {
            QMessageBox::information(this, tr("Alte Datei angepasst"),
                                     tr("Diese Datei stammt aus einer älteren Version. Beim Laden wurde angepasst:\n\n%1\n\n"
                                        "Gespeichert wird die angepasste Fassung.")
                                         .arg(lines.join(QLatin1Char('\n'))));
        }
    }
    return true;
}

bool MainWindow::newProject(bool interactive) {
    if (interactive && !confirmDiscard()) {
        return false;
    }
    const bool wasRunning = player_->status().running;
    timer_.stop();
    // Ein neues Projekt hat keine eigenen Fixtures; gespeicherte aus der Bibliothek erscheinen dort trotzdem in der
    // gemeinsamen Liste und werden erst beim Bearbeiten oder Patchen in diese Show übernommen.
    const Result<void> r = player_->loadText(kNewProject);
    if (!r.ok()) {
        reportError(tr("Neues Projekt"), r.error().message, interactive);
        updateActions();
        return false;
    }
    afterLoad(tr("Neues Projekt. Mit Strg+S speichern."));
    if (wasRunning) {
        startPlayback(interactive);
    }
    return true;
}

void MainWindow::onNew() { newProject(true); }

void MainWindow::onOpen() {
    const QString start = player_->status().path.empty() ? QString{} : toQString(player_->status().path);
    QString path;
    {
        // Qt-eigener Dialog wie bei "Speichern unter": Der Windows-Dialog lud Erweiterungen von Fremdprogrammen und
        // beendete das Studio sofort beim Klick auf "Öffnen", ohne Absturzbericht (nur die Sitzungsmarke blieb übrig).
        const StallPause pause;  // siehe stall_watchdog.hpp
        path = QFileDialog::getOpenFileName(this, tr("Projekt öffnen"), start,
                                            tr("WhiteHoleFX-Projekte (*.whfx);;Alle Dateien (*)"), nullptr,
                                            QFileDialog::DontUseNativeDialog);
    }
    if (!path.isEmpty()) {
        openPath(path);
    }
}

void MainWindow::onReload() {
    const std::string path = player_->status().path;
    if (path.empty()) {
        return;
    }
    const bool wasRunning = player_->status().running;
    if (openPath(toQString(path)) && wasRunning) {
        startPlayback();
    }
}

void MainWindow::onSave() {
    const std::string path = player_->status().path;
    if (path.empty()) {
        onSaveAs();  // noch ohne Datei: nach dem Namen fragen
        return;
    }
    const Result<void> r = player_->save(path);
    if (!r.ok()) {
        reportError(tr("Speichern"), r.error().message, true);
        return;
    }
    updateTitle();
    statusBar()->showMessage(tr("Gespeichert: %1").arg(toQString(path)), 5000);
    updateActions();
}

void MainWindow::onSaveAs() {
    const QString start = player_->status().path.empty() ? QString{} : toQString(player_->status().path);
    QString path;
    {
        // Qt-eigener Dialog statt des Windows-Dialogs: Dessen Erweiterungen von Fremdprogrammen (Cloud-Ordner, Shell-
        // Erweiterungen) lösten auf einem Rechner einen Absturz ohne Bericht aus. Der Qt-Dialog läuft in unserer
        // eigenen Ereignisschleife; die Pause schadet trotzdem nicht.
        const StallPause pause;
        path = QFileDialog::getSaveFileName(this, tr("Projekt speichern unter"), start,
                                            tr("WhiteHoleFX-Projekte (*.whfx)"), nullptr, QFileDialog::DontUseNativeDialog);
    }
    if (path.isEmpty()) {
        return;
    }
    if (QFileInfo{path}.suffix().isEmpty()) {
        path += QStringLiteral(".whfx");
    }
    const Result<void> r = player_->save(path.toUtf8().toStdString());
    if (!r.ok()) {
        reportError(tr("Speichern"), r.error().message, true);
        return;
    }
    rememberRecent(path);
    updateTitle();
    statusBar()->showMessage(tr("Gespeichert: %1").arg(path), 5000);
    updateActions();
}

}  // namespace whitehole::studio
