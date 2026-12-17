// player_undo.cpp: Rückgängig/Wiederholen (Teil des Players, ausgelagert wegen der Dateigröße).
//
// Verfahren: Vor einer Änderung wird eine Kopie des ganzen Projekts auf den Undo-Stapel gelegt.
// Das ist einfach und fehlerarm; ein Projekt ist klein (Fixtures sind Beschreibungen, keine LED-
// Listen). Gleichartige Änderungen in Folge (Regler ziehen) teilen sich eine Kopie.
#include "whitehole/project/output_target.hpp"
#include "whitehole/project/project.hpp"
#include "whitehole/runtime/player.hpp"

#include "whitehole/output/packet_sink.hpp"

namespace whitehole::runtime {

namespace {

constexpr std::size_t kMaxUndo = 200;

class DiscardSink final : public output::IPacketSink {
public:
    Result<void> send(const output::Endpoint&, std::span<const std::uint8_t>) override { return {}; }
};


/// Fixture-Namen vor dem Zurückspringen merken (Id -> Name), damit Looks (gehören nicht zum Verlauf) mitziehen.
std::vector<std::pair<mapping::FixtureId, std::string>> fixtureNames(const project::Project& project) {
    std::vector<std::pair<mapping::FixtureId, std::string>> names;
    for (const mapping::Fixture& fixture : project.layout.fixtures()) {
        names.emplace_back(fixture.id, fixture.name);
    }
    return names;
}

/// Wurde ein Fixture zwischen `before` und dem wiederhergestellten Stand umbenannt, folgen die Ziele der Looks dem Namen.
void followFixtureRenames(project::Project& project, const std::vector<std::pair<mapping::FixtureId, std::string>>& before) {
    for (const auto& [id, oldName] : before) {
        const mapping::Fixture* now = project.layout.find(id);
        if (now != nullptr && now->name != oldName) {
            project::renameFixtureRefs(project, oldName, now->name);
        }
    }
}

/// Hat eine Änderung das Projekt wirklich verändert? Verglichen wird die gespeicherte Form (das, was auch in der Datei
/// landet); lässt sie sich nicht erzeugen, gilt die Änderung vorsichtshalber als echt.
bool modifiedByEdit(const project::Project& before, const project::Project& after) {
    const Result<std::string> a = project::writeProject(before);
    const Result<std::string> b = project::writeProject(after);
    return !a.ok() || !b.ok() || a.value() != b.value();
}

}  // namespace

std::optional<project::Project> Player::beginEdit(const std::string& key) {
    if (!key.empty() && key == lastEditKey_ && !undo_.empty()) {
        return std::nullopt;  // setzt die vorige Änderung fort: der alte Stand ist schon gemerkt
    }
    return *project_;
}

void Player::finishEdit(std::optional<project::Project> before, const std::string& key, bool ok, bool rebuild) {
    if (!ok) {
        return;
    }
    redo_.clear();
    if (before) {
        undo_.push_back(Snapshot{std::move(*before), rebuild});
        if (undo_.size() > kMaxUndo) {
            undo_.erase(undo_.begin());
        }
    } else if (rebuild && !undo_.empty()) {
        undo_.back().rebuild = true;
    }
    lastEditKey_ = key;
}

Result<void> Player::restored(const std::optional<graph::PortRef>& previousTarget, bool rebuild) {
    editorChanged(EditorChange::Graph);
    modified_ = true;
    lastEditKey_.clear();
    // Die Look-Liste gehört nicht zum Verlauf, der strenge Modus (Issue #25) schon: Looks angleichen.
    project::applyStrictInputs(*project_, project_->strictInputs);
    refreshCompleteness();
    if (previousTarget != project_->target) {
        editorChanged(EditorChange::Rebuild);
    }
    if (rebuild) {
        // Layout oder Ausgabe haben sich geändert: Vorschau-Map neu berechnen, Session neu aufbauen.
        DiscardSink discard;
        auto parts = buildOutput(*project_, discard);
        if (!parts.ok()) {
            return parts.error();
        }
        map_ = std::move(parts.value().map);
        rebuildDirty_ = true;  // nur außerhalb des Live-Betriebs (undo/redo sperren solche Schritte im Live-Betrieb)
    }
    return {};
}

Result<void> Player::undo() {
    if (!project_ || undo_.empty()) {
        return Error{ErrorCode::InvalidArgument, "Nichts zum Rückgängigmachen"};
    }
    if (live_ && undo_.back().rebuild) {
        return Error{ErrorCode::InvalidArgument, "Im Live-Betrieb lässt sich nur der Effekt bearbeiten; Stage Config erst danach"};
    }
    const auto previousTarget = project_->target;
    Snapshot top = std::move(undo_.back());
    undo_.pop_back();
    // Look-Liste, Live-Raster und Cues gehören nicht zum Verlauf: Ein Rückgängig im Editor darf auf der Bühne nichts
    // verschieben, und die Cues verweisen per Name auf die Looks (die alten Cues zeigten sonst auf umbenannte/gelöschte Looks).
    auto looks = std::move(project_->looks);
    auto liveGrid = std::move(project_->liveGrid);
    const auto namesBefore = fixtureNames(*project_);
    auto cues = std::move(project_->cues);
    redo_.push_back(Snapshot{std::move(*project_), top.rebuild});
    project_.emplace(std::move(top.project));
    project_->looks = std::move(looks);
    project_->liveGrid = std::move(liveGrid);
    project_->cues = std::move(cues);
    followFixtureRenames(*project_, namesBefore);
    return restored(previousTarget, top.rebuild);
}

Result<void> Player::redo() {
    if (!project_ || redo_.empty()) {
        return Error{ErrorCode::InvalidArgument, "Nichts zum Wiederholen"};
    }
    if (live_ && redo_.back().rebuild) {
        return Error{ErrorCode::InvalidArgument, "Im Live-Betrieb lässt sich nur der Effekt bearbeiten; Stage Config erst danach"};
    }
    const auto previousTarget = project_->target;
    Snapshot top = std::move(redo_.back());
    redo_.pop_back();
    // Look-Liste, Live-Raster und Cues gehören nicht zum Verlauf: Ein Rückgängig im Editor darf auf der Bühne nichts
    // verschieben, und die Cues verweisen per Name auf die Looks (die alten Cues zeigten sonst auf umbenannte/gelöschte Looks).
    auto looks = std::move(project_->looks);
    auto liveGrid = std::move(project_->liveGrid);
    const auto namesBefore = fixtureNames(*project_);
    auto cues = std::move(project_->cues);
    undo_.push_back(Snapshot{std::move(*project_), top.rebuild});
    project_.emplace(std::move(top.project));
    project_->looks = std::move(looks);
    project_->liveGrid = std::move(liveGrid);
    project_->cues = std::move(cues);
    followFixtureRenames(*project_, namesBefore);
    return restored(previousTarget, top.rebuild);
}

Result<void> Player::editProject(const std::string& key,
                                 const std::function<Result<void>(project::Project&)>& edit) {
    if (!project_) {
        return Error{ErrorCode::InvalidArgument, "Es ist kein Projekt geladen"};
    }
    project::Project backup = *project_;
    auto before = beginEdit(key);
    Result<void> r = edit(*project_);
    DiscardSink discard;
    std::optional<mapping::LedMap> map;
    if (r.ok()) {
        auto parts = buildOutput(*project_, discard);
        if (parts.ok()) {
            map = std::move(parts.value().map);
        } else {
            r = parts.error();
        }
    }
    if (!r.ok()) {
        *project_ = std::move(backup);
        return r;
    }
    if (before && !modifiedByEdit(backup, *project_)) {
        return {};  // nichts geändert (gleicher Wert, gleiche Stelle): kein Undo-Schritt, kein "geändert", kein Neuaufbau
    }
    map_ = std::move(*map);
    // Output-Nodes mit Ziel folgen dem Layout (verschobene oder geänderte Fixtures ändern ihr Rechteck).
    (void)project::applyOutputTargets(*project_, map_);
    finishEdit(std::move(before), key, true, true);
    modified_ = true;
    editorChanged(EditorChange::Rebuild);
    // Eine neue LED-Karte (Fixture hinzugefügt, verschoben, umgepatcht) braucht auch im Live-Betrieb eine neue Session:
    // editorChanged merkt sich dort nur die Änderung, und die Farben der alten Session passten dann dauerhaft nicht
    // mehr zur LED-Karte ("Die Zahl der Farben passt nicht zur LED-Karte" in der Vorschau).
    rebuildDirty_ = true;
    return {};
}

}  // namespace whitehole::runtime
