// main_window_cue_triggers.cpp: Rauchtest für die Auslöser-Spalte der Cuelist (Klick tut nichts, Rechtsklick wählt).
//
// Warum eine eigene Datei: exerciseCues (main_window_cues.cpp) und exerciseCueWindow sind schon lang. Dieser Test sichert zwei
// Wünsche des Nutzers: Ein Klick auf den Auslöser eines Cues öffnet nicht mehr den Dialog, und das Kontextmenü der Spalte
// zeigt die Auslöser direkt zur Auswahl. Ein Klick, der den modalen Dialog doch öffnet, würde den Test sonst für immer
// anhalten; ein Zeitgeber schließt ihn deshalb und meldet den Fehler.
#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QTimer>

#include "cue_panel.hpp"
#include "look_panel.hpp"
#include "main_window.hpp"

namespace whitehole::studio {

QString MainWindow::exerciseCueTriggers() {
    const auto fail = [this](const QString& what) { return QStringLiteral("Cuelist-Auslöser: ") + what + problem(); };
    constexpr int kTriggerColumn = CueCellDelegate::kTriggerColumn;
    if (!newProject(false) || !startPlayback(false)) {
        return fail(QStringLiteral("Vorlage oder Start scheitert: "));
    }
    if (!lookPanel_->saveLookAs(QStringLiteral("AuslöserA")) || !cuePanel_->addCue() || !cuePanel_->addCue()) {
        return fail(QStringLiteral("Cues lassen sich nicht anlegen: "));
    }
    // Ein Klick auf den Auslöser öffnet keinen Dialog (täte er es, schließt der Zeitgeber ihn und merkt es sich)
    bool dialogOpened = false;
    QTimer closer;
    closer.setSingleShot(true);
    connect(&closer, &QTimer::timeout, this, [&dialogOpened]() {
        if (QWidget* modal = QApplication::activeModalWidget()) {
            dialogOpened = true;
            modal->close();
        }
    });
    closer.start(300);
    cuePanel_->clickCell(0, kTriggerColumn);
    closer.stop();
    if (dialogOpened) {
        return fail(QStringLiteral("Ein Klick auf den Auslöser öffnet den Dialog: "));
    }
    // Rechtsklick auf den Auslöser: die fünf Auslöser stehen zur Auswahl, der aktuelle (GO) ist angehakt
    QMenu* menu = cuePanel_->buildContextMenu(1, kTriggerColumn);
    if (menu == nullptr) {
        return fail(QStringLiteral("Kein Kontextmenü auf dem Auslöser: "));
    }
    QList<QAction*> choices;
    for (QAction* action : menu->actions()) {
        if (action->isCheckable()) {
            choices.push_back(action);
        }
    }
    if (choices.size() != 5 || !choices[0]->isChecked() || choices[1]->isChecked()) {
        menu->deleteLater();
        return fail(QStringLiteral("Das Auslöser-Menü zeigt nicht die fünf Auslöser mit dem aktuellen angehakt: "));
    }
    choices[1]->trigger();  // Zeit
    menu->deleteLater();
    if (player_->cues()[1].trigger != project::CueTrigger::Time) {
        return fail(QStringLiteral("Die Wahl im Menü setzt den Auslöser nicht: "));
    }
    // Der Rest ohne Menü; Wartezeit, DMX-Werte und Name bleiben, wie sie waren
    const project::Cue before = player_->cues()[1];
    if (!cuePanel_->setTrigger(1, project::CueTrigger::Dmx) || !cuePanel_->setTrigger(1, project::CueTrigger::Audio) ||
        player_->cues()[1].trigger != project::CueTrigger::Audio || player_->cues()[1].time != before.time ||
        player_->cues()[1].dmxChannel != before.dmxChannel || player_->cues()[1].name != before.name) {
        return fail(QStringLiteral("DMX- und Audio-Auslöser lassen sich nicht wählen: "));
    }
    // Taste: mit gespeicherter Taste sofort; ohne Taste käme der Dialog (hier nicht auszuführen), nur der Weg dahin wird geprüft
    project::Cue withKey = player_->cues()[1];
    withKey.key = "F5";
    if (!cuePanel_->applyCue(1, withKey) || !cuePanel_->setTrigger(1, project::CueTrigger::Key) ||
        player_->cues()[1].trigger != project::CueTrigger::Key || player_->cues()[1].key != "F5") {
        return fail(QStringLiteral("Tasten-Auslöser mit Taste lässt sich nicht wählen: "));
    }
    if (!cuePanel_->setTrigger(1, project::CueTrigger::Go) || player_->cues()[1].trigger != project::CueTrigger::Go) {
        return fail(QStringLiteral("GO lässt sich nicht wieder wählen: "));
    }
    // Rechtsklick auf ein anderes Feld: kein Auslöser-Menü
    QMenu* other = cuePanel_->buildContextMenu(1, 1);
    bool anyCheckable = false;
    for (const QAction* action : other->actions()) {
        anyCheckable = anyCheckable || action->isCheckable();
    }
    other->deleteLater();
    if (anyCheckable) {
        return fail(QStringLiteral("Das Menü außerhalb der Auslöser-Spalte bietet Auslöser an: "));
    }
    return problem();
}

}  // namespace whitehole::studio
