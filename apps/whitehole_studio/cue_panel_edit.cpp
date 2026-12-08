// cue_panel_edit.cpp: Bearbeiten der Cuelist im Panel (hinzufügen, löschen, umsortieren, Felder ändern, vormerken, zurück).
//
// Warum eine eigene Datei: cue_panel.cpp (Aufbau, Anzeige, Tastenkürzel) wuchs mit dem Bearbeiten im laufenden Betrieb
// über die Dateigröße hinaus. Alle Änderungen laufen über commit(): Sie geben dem Player die neue Liste mit der Herkunft
// jedes Cues (alter Index oder -1), damit aktueller und nächster Cue ihrem Cue folgen.
#include "cue_panel.hpp"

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

}  // namespace whitehole::studio
