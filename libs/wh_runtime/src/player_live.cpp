// player_live.cpp: Look-Liste und Live-Betrieb (Teil des Players, ausgelagert wegen der Dateigröße).
#include <cmath>

#include "whitehole/runtime/live_look.hpp"
#include "whitehole/runtime/look_thumbnail.hpp"
#include "whitehole/runtime/player.hpp"

namespace whitehole::runtime {

namespace {

Error noProject() { return Error{ErrorCode::InvalidArgument, "Es ist kein Projekt geladen"}; }

Error noSuchLook(int index) { return Error{ErrorCode::NotFound, "Es gibt keinen Look Nummer " + std::to_string(index + 1)}; }

bool inRange(int index, std::size_t size) { return index >= 0 && static_cast<std::size_t>(index) < size; }

}  // namespace

const std::vector<project::Look>& Player::looks() const {
    static const std::vector<project::Look> kNone;
    return project_ ? project_->looks : kNone;
}

Result<int> Player::saveLook(const std::string& name, std::optional<double> fadeSeconds) {
    if (!project_) {
        return noProject();
    }
    if (!project_->target) {
        return Error{ErrorCode::InvalidArgument, "Es gibt keinen Ausgang, aus dem ein Look entstehen könnte"};
    }
    const int existing = findLook(project_->looks, name);
    const double fade = fadeSeconds.value_or(existing >= 0 ? project_->looks[static_cast<std::size_t>(existing)].fadeSeconds : 2.0);
    auto look = captureLook(project_->graph, *project_->target, name, fade);
    if (!look.ok()) {
        return look.error();
    }
    modified_ = true;
    // Standbild der aktuellen Ausgabe für den Look-Knopf; gelingt es nicht, bleibt ein altes erhalten. Im Live-Betrieb
    // zeigt die Ausgabe den Live-Look: dann das Bild der Werkbank (gibt es keines oder ist es veraltet, kein neues Standbild).
    {
        preview::PreviewOptions options;
        options.width = kThumbnailWidth * 4;
        options.height = kThumbnailHeight * 4;
        options.margin = 4;
        Result<preview::Image> shot = Error{ErrorCode::NotFound, "kein Standbild"};
        if (!live_) {
            shot = image(options);
        } else if (!editorPending_) {
            shot = workbenchImage(options);
        }
        if (shot.ok()) {
            look.value().thumbnail = makeLookThumbnail(shot.value());
        }
    }
    if (existing >= 0) {
        project::Look& old = project_->looks[static_cast<std::size_t>(existing)];
        look.value().trigger = old.trigger;  // Auslösen bleibt beim Überschreiben erhalten
        look.value().flashInSeconds = old.flashInSeconds;
        look.value().returnSeconds = old.returnSeconds;
        if (!look.value().thumbnail) {
            look.value().thumbnail = old.thumbnail;
        }
        old = std::move(look).value();
        return existing;
    }
    project_->looks.push_back(std::move(look).value());
    // Neuer Look: ins erste freie Feld des Rasters (Umschalten), falls ein Raster da ist und eines frei ist
    if (const int free = project::firstFreeLiveCell(project_->liveGrid); free >= 0) {
        project_->liveGrid.cells[static_cast<std::size_t>(free)].look = project_->looks.back().name;
    }
    return static_cast<int>(project_->looks.size()) - 1;
}

Result<void> Player::removeLook(int index) {
    if (!project_) {
        return noProject();
    }
    if (!inRange(index, project_->looks.size())) {
        return noSuchLook(index);
    }
    if (live_) {
        return Error{ErrorCode::InvalidArgument, "Im Live-Betrieb lassen sich Looks nicht löschen"};
    }
    const std::string removed = project_->looks[static_cast<std::size_t>(index)].name;
    project::clearLookInLiveGrid(project_->liveGrid, removed);
    for (project::Cue& cue : project_->cues) {
        if (cue.look == removed) {
            cue.look.clear();  // der Cue blendet dann nach Schwarz, statt dass die Datei nicht mehr lesbar ist
        }
    }
    project_->looks.erase(project_->looks.begin() + index);
    modified_ = true;
    return {};
}

Result<void> Player::renameLook(int index, const std::string& name) {
    if (!project_) {
        return noProject();
    }
    if (!inRange(index, project_->looks.size())) {
        return noSuchLook(index);
    }
    if (!isValidLookName(name)) {
        return Error{ErrorCode::InvalidArgument, "Der Name ist leer, zu lang oder enthält Steuerzeichen"};
    }
    const int other = findLook(project_->looks, name);
    if (other >= 0 && other != index) {
        return Error{ErrorCode::AlreadyExists, "Es gibt schon einen Look mit diesem Namen"};
    }
    const std::string oldName = project_->looks[static_cast<std::size_t>(index)].name;
    for (project::Cue& cue : project_->cues) {
        if (cue.look == oldName) {
            cue.look = name;
        }
    }
    project::renameLookInLiveGrid(project_->liveGrid, oldName, name);
    project_->looks[static_cast<std::size_t>(index)].name = name;
    modified_ = true;
    return {};
}

bool Player::strictInputs() const { return project_ && project_->strictInputs; }

Result<void> Player::setStrictInputs(bool strict) {
    if (!project_) {
        return noProject();
    }
    if (live_) {
        return Error{ErrorCode::InvalidArgument, "Im Live-Betrieb lässt sich der strenge Modus nicht ändern"};
    }
    if (project_->strictInputs == strict) {
        return {};
    }
    std::optional<project::Project> before = beginEdit({});
    project::applyStrictInputs(*project_, strict);
    finishEdit(std::move(before), {}, true);
    modified_ = true;
    graphDirty_ = true;
    refreshCompleteness();
    return {};
}

Result<void> Player::setLookFade(int index, double seconds) {
    if (!project_) {
        return noProject();
    }
    if (!inRange(index, project_->looks.size())) {
        return noSuchLook(index);
    }
    if (!std::isfinite(seconds) || seconds < 0.0 || seconds > project::kMaxFadeSeconds) {
        return Error{ErrorCode::InvalidArgument, "Die Überblendzeit muss zwischen 0 und 600 Sekunden liegen"};
    }
    project_->looks[static_cast<std::size_t>(index)].fadeSeconds = seconds;
    modified_ = true;
    return {};
}

Result<void> Player::moveLook(int from, int to) {
    if (!project_) {
        return noProject();
    }
    const std::size_t size = project_->looks.size();
    if (!inRange(from, size)) {
        return noSuchLook(from);
    }
    if (!inRange(to, size)) {
        return noSuchLook(to);
    }
    if (live_) {
        return Error{ErrorCode::InvalidArgument, "Im Live-Betrieb lässt sich die Reihenfolge nicht ändern"};
    }
    project::Look moved = std::move(project_->looks[static_cast<std::size_t>(from)]);
    project_->looks.erase(project_->looks.begin() + from);
    project_->looks.insert(project_->looks.begin() + to, std::move(moved));
    modified_ = true;
    return {};
}

Result<void> Player::loadLookIntoEditor(int index) {
    if (!project_) {
        return noProject();
    }
    if (!inRange(index, project_->looks.size())) {
        return noSuchLook(index);
    }
    auto before = beginEdit({});
    const project::Project backup = *project_;
    std::vector<NodeId> old;
    for (const graph::NodeInstance& node : project_->graph.nodes()) {
        old.push_back(node.id);
    }
    for (const NodeId id : old) {
        (void)project_->graph.removeNode(id);
    }
    auto placed = placeLook(project_->graph, project_->looks[static_cast<std::size_t>(index)], Vec2{});
    if (!placed.ok()) {
        *project_ = backup;
        return placed.error();
    }
    project_->target = placed.value().output;
    finishEdit(std::move(before), {}, true);
    modified_ = true;
    editorChanged(EditorChange::Rebuild);  // das Ziel hat sich geändert
    return {};
}

Result<void> Player::startLiveLook(int index) {
    live_.emplace(project_->graph.registryPtr());
    liveLast_.reset();
    // Das Startbild gehört zum ersten Feld, das den Look trägt (damit nicht alle Felder mit ihm aufleuchten)
    int cell = -1;
    for (std::size_t i = 0; i < project_->liveGrid.cells.size(); ++i) {
        if (project_->liveGrid.cells[i].look == project_->looks[static_cast<std::size_t>(index)].name) {
            cell = static_cast<int>(i);
            break;
        }
    }
    if (const Result<void> started = live_->start(project_->looks[static_cast<std::size_t>(index)], index, cell); !started.ok()) {
        live_.reset();
        return started;
    }
    if (workbench_) {
        (void)live_->setWorkbench(project_->graph, project_->target);  // ein Fehler zeigt sich als leere Vorschau
    }
    benchDirty_ = false;
    return {};
}

Result<void> Player::startLive(int first) {
    if (!project_) {
        return noProject();
    }
    if (project_->looks.empty()) {
        return Error{ErrorCode::InvalidArgument, "Es sind noch keine Looks gespeichert"};
    }
    if (!inRange(first, project_->looks.size())) {
        return noSuchLook(first);
    }
    if (const Result<void> started = startLiveLook(first); !started.ok()) {
        return started;
    }
    if (session_) {
        rebuildDirty_ = true;  // die Session rechnet jetzt den Graphen der Decks
    }
    return {};
}

void Player::stopLive() {
    if (!live_) {
        return;
    }
    live_.reset();
    liveLast_.reset();
    editorPending_ = false;  // der Neuaufbau unten übernimmt den Editor-Graphen samt allen Änderungen
    liveDmxLastIndex_.reset();  // der nächste Live-Betrieb soll sich wieder frisch auf den Kanal einstellen
    clearFlash();
    cueRunner_.stop();
    if (session_) {
        rebuildDirty_ = true;
    }
}

Result<void> Player::liveArm(int index) {
    clearFlash();
    return armLook(index);
}

Result<void> Player::armLook(int index, int cell) {
    if (!project_) {
        return noProject();
    }
    if (!live_) {
        return Error{ErrorCode::InvalidArgument, "Der Live-Betrieb ist nicht gestartet"};
    }
    if (!inRange(index, project_->looks.size())) {
        return noSuchLook(index);
    }
    return live_->arm(project_->looks[static_cast<std::size_t>(index)], index, cell);
}

Result<void> Player::liveGo(std::optional<double> fadeSeconds) {
    clearFlash();
    return goLook(fadeSeconds);
}

Result<void> Player::goLook(std::optional<double> fadeSeconds) {
    if (!live_) {
        return Error{ErrorCode::InvalidArgument, "Der Live-Betrieb ist nicht gestartet"};
    }
    double seconds = 0.0;
    if (fadeSeconds) {
        seconds = *fadeSeconds;
    } else if (const int armed = live_->status().armed; inRange(armed, project_->looks.size())) {
        seconds = project_->looks[static_cast<std::size_t>(armed)].fadeSeconds;
    }
    const Result<void> go = live_->go(seconds);
    if (go.ok()) {
        liveLast_.reset();  // der Fade beginnt mit dem nächsten Frame
    }
    return go;
}

Result<void> Player::liveTrigger(int index, std::optional<double> fadeSeconds) {
    clearFlash();
    if (const Result<void> armed = armLook(index); !armed.ok()) {
        return armed;
    }
    return goLook(fadeSeconds);
}

Result<void> Player::liveManualFade(double progress) {
    if (!live_) {
        return Error{ErrorCode::InvalidArgument, "Der Live-Betrieb ist nicht gestartet"};
    }
    if (live_->setManualProgress(progress)) {
        valuesDirty_ = true;
        liveLast_.reset();  // übergibt go() später an die Uhr, zählt die Zeit ab dem nächsten Frame
    }
    return {};
}

LiveStatus Player::liveStatus() const noexcept { return live_ ? live_->status() : LiveStatus{}; }

}  // namespace whitehole::runtime
