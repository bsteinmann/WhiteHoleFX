// cue_panel_edit.cpp: Bearbeiten der Cuelist im Panel (hinzufügen, löschen, umsortieren, Felder ändern, Auslöser wählen,
// Kontextmenü, vormerken, zurück).
//
// Warum eine eigene Datei: cue_panel.cpp (Aufbau, Anzeige, Tastenkürzel) wuchs mit dem Bearbeiten im laufenden Betrieb
// über die Dateigröße hinaus. Alle Änderungen laufen über commit(): Sie geben dem Player die neue Liste mit der Herkunft
// jedes Cues (alter Index oder -1), damit aktueller und nächster Cue ihrem Cue folgen.
#include "cue_panel.hpp"

#include <QAction>
#include <QActionGroup>
#include <QMenu>
#include <QPoint>
#include <QTableWidget>
#include <QVariant>

#include <algorithm>
#include <string>
#include <utility>

#include "cue_dialog.hpp"
#include "cue_table.hpp"

namespace whitehole::studio {

namespace {

QString fromStd(const std::string& text) { return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())); }

}  // namespace

namespace {

std::vector<int> identity(std::size_t count) {
    std::vector<int> origin(count);
    for (std::size_t i = 0; i < count; ++i) {
        origin[i] = static_cast<int>(i);
    }
    return origin;
}

}  // namespace

bool CuePanel::commit(std::vector<project::Cue> cues, std::vector<int> origin, int selectRow) {
    if (const Result<void> r = player_.setCues(std::move(cues), origin); !r.ok()) {
        Q_EMIT failed(fromStd(r.error().message));
        return false;
    }
    rebuild();
    if (selectRow >= 0 && selectRow < table_->rowCount()) {
        table_->selectRow(selectRow);
    }
    Q_EMIT changed();
    return true;
}

bool CuePanel::addCue() {
    std::vector<project::Cue> cues = player_.cues();
    std::vector<int> origin = identity(cues.size());
    project::Cue cue;
    const std::vector<project::Look>& looks = player_.looks();
    if (!looks.empty()) {
        cue.look = looks.front().name;
        cue.fade = looks.front().fadeSeconds;
    }
    cues.push_back(cue);
    origin.push_back(-1);
    const int last = static_cast<int>(cues.size()) - 1;
    return commit(std::move(cues), std::move(origin), last);
}

bool CuePanel::removeSelected() {
    const int row = selectedRow();
    std::vector<project::Cue> cues = player_.cues();
    if (row < 0 || row >= static_cast<int>(cues.size())) {
        return false;
    }
    std::vector<int> origin = identity(cues.size());
    cues.erase(cues.begin() + row);
    origin.erase(origin.begin() + row);
    const int select = std::min(row, static_cast<int>(cues.size()) - 1);
    return commit(std::move(cues), std::move(origin), select);
}

bool CuePanel::moveRow(int from, int to) {
    std::vector<project::Cue> cues = player_.cues();
    const int count = static_cast<int>(cues.size());
    if (from < 0 || from >= count || to < 0 || to >= count || from == to) {
        return false;
    }
    std::vector<int> origin = identity(cues.size());
    const auto shift = [from, to](auto& list) {
        auto value = std::move(list[static_cast<std::size_t>(from)]);
        list.erase(list.begin() + from);
        list.insert(list.begin() + to, std::move(value));
    };
    shift(cues);
    shift(origin);
    return commit(std::move(cues), std::move(origin), to);
}

bool CuePanel::moveSelected(int delta) {
    const int row = selectedRow();
    return row >= 0 && moveRow(row, row + delta);
}

bool CuePanel::editCell(int row, int column, const QVariant& value) {
    std::vector<project::Cue> cues = player_.cues();
    if (row < 0 || row >= static_cast<int>(cues.size())) {
        return false;
    }
    project::Cue& cue = cues[static_cast<std::size_t>(row)];
    const project::Cue before = cue;
    switch (column) {
        case 1: cue.name = value.toString().toStdString(); break;
        case CueCellDelegate::kLookColumn: {
            const QString text = value.toString();
            cue.look = text == tr("(Schwarz)") ? std::string{} : text.toStdString();
            break;
        }
        case CueCellDelegate::kDelayColumn: cue.delay = value.toDouble(); break;
        case CueCellDelegate::kFadeColumn: cue.fade = value.toDouble(); break;
        case 6: cue.note = value.toString().toStdString(); break;
        default: return false;
    }
    if (cue == before) {
        return true;  // nichts geändert (etwa der zweite Teil eines Zahlenfelds)
    }
    std::vector<int> origin = identity(cues.size());
    return commit(std::move(cues), std::move(origin), row);
}

bool CuePanel::setNextSelected() {
    const int row = selectedRow();
    if (row < 0) {
        return false;
    }
    if (const Result<void> r = player_.cueSetNext(row); !r.ok()) {
        Q_EMIT failed(fromStd(r.error().message));
        return false;
    }
    refresh();
    return true;
}

bool CuePanel::goBack() {
    if (const Result<void> r = player_.cueBack(); !r.ok()) {
        Q_EMIT failed(fromStd(r.error().message));
        return false;
    }
    return true;
}

bool CuePanel::applyCue(int row, const project::Cue& cue) {
    std::vector<project::Cue> cues = player_.cues();
    if (row < 0 || row >= static_cast<int>(cues.size())) {
        return false;
    }
    cues[static_cast<std::size_t>(row)] = cue;
    std::vector<int> origin = identity(cues.size());
    return commit(std::move(cues), std::move(origin), row);
}

bool CuePanel::editRow(int row) {
    const std::vector<project::Cue>& cues = player_.cues();
    if (row < 0 || row >= static_cast<int>(cues.size())) {
        return false;
    }
    CueDialog dialog{cues[static_cast<std::size_t>(row)], player_.looks(), this};
    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }
    return applyCue(row, dialog.cue());
}

bool CuePanel::setTrigger(int row, project::CueTrigger trigger) {
    const std::vector<project::Cue>& cues = player_.cues();
    if (row < 0 || row >= static_cast<int>(cues.size())) {
        return false;
    }
    project::Cue cue = cues[static_cast<std::size_t>(row)];
    if (cue.trigger == trigger) {
        return true;
    }
    cue.trigger = trigger;
    if (trigger == project::CueTrigger::Key && cue.key.empty()) {
        // Ohne Taste wäre der Auslöser ungültig (Player::setCues lehnt ihn ab): der Dialog fragt sie ab, der Auslöser steht schon.
        CueDialog dialog{cue, player_.looks(), this};
        if (dialog.exec() != QDialog::Accepted) {
            return false;
        }
        cue = dialog.cue();
    }
    return applyCue(row, cue);
}

void CuePanel::clickCell(int row, int column) {
    if (column == 0 || column == CueCellDelegate::kTriggerColumn) {
        return;  // Nummer = Ziehgriff, Auslöser = Rechtsklick (buildContextMenu); der Dialog steht unter "Bearbeiten …"
    }
    if (QTableWidgetItem* cell = table_->item(row, column)) {
        table_->editItem(cell);  // ein Klick genügt
    }
}

QMenu* CuePanel::buildContextMenu(int row, int column) {
    const std::vector<project::Cue>& cues = player_.cues();
    if (row < 0 || row >= static_cast<int>(cues.size())) {
        return nullptr;
    }
    table_->selectRow(row);
    auto* menu = new QMenu{this};
    if (column == CueCellDelegate::kTriggerColumn) {
        // Die Auslöser stehen direkt zur Auswahl; der aktuelle ist angehakt, und ein Klick darauf ändert nichts.
        struct Choice {
            project::CueTrigger trigger;
            QString text;
        };
        const Choice choices[] = {{project::CueTrigger::Go, tr("GO (von Hand)")},
                                  {project::CueTrigger::Time, tr("Zeit")},
                                  {project::CueTrigger::Key, tr("Taste")},
                                  {project::CueTrigger::Dmx, tr("DMX-Kanal")},
                                  {project::CueTrigger::Audio, tr("Audio-Beat")}};
        auto* group = new QActionGroup{menu};
        for (const Choice& choice : choices) {
            QAction* action = menu->addAction(choice.text);
            action->setCheckable(true);
            action->setChecked(cues[static_cast<std::size_t>(row)].trigger == choice.trigger);
            group->addAction(action);
            connect(action, &QAction::triggered, this, [this, row, trigger = choice.trigger]() { setTrigger(row, trigger); });
        }
        menu->addSeparator();
    }
    QAction* next = menu->addAction(tr("Als nächsten Cue setzen"));
    next->setEnabled(player_.cuesRunning());
    connect(next, &QAction::triggered, this, [this]() { setNextSelected(); });
    QAction* edit = menu->addAction(tr("Auslöser bearbeiten …"));
    connect(edit, &QAction::triggered, this, [this]() { editRow(selectedRow()); });
    return menu;
}

void CuePanel::showContextMenu(const QPoint& at) {
    QMenu* menu = buildContextMenu(table_->rowAt(at.y()), table_->columnAt(at.x()));
    if (menu == nullptr) {
        return;
    }
    menu->exec(table_->viewport()->mapToGlobal(at));
    menu->deleteLater();
}

}  // namespace whitehole::studio
