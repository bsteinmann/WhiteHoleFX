// player_cues.cpp: Cuelist im Player (Issue #21): Cues setzen, starten, auslösen und je Frame weiterschalten.
//
// Warum eine eigene Datei: Player ist nach Themen auf mehrere Quelldateien verteilt (Dateigröße). Die Logik, welcher
// Cue wann dran ist, steht in cue_runner.cpp; hier wird sie an die Live-Decks, den DMX-Speicher und den Audio-Speicher
// gehängt.
#include <cmath>

#include "whitehole/runtime/live_look.hpp"
#include "whitehole/runtime/player.hpp"

namespace whitehole::runtime {

namespace {

Error invalid(std::string message) { return Error{ErrorCode::InvalidArgument, std::move(message)}; }

Result<void> validate(const std::vector<project::Cue>& cues, const std::vector<project::Look>& looks) {
    for (std::size_t i = 0; i < cues.size(); ++i) {
        const project::Cue& cue = cues[i];
        const std::string where = "Cue " + std::to_string(i + 1) + ": ";
        for (const double seconds : {cue.delay, cue.fade, cue.time}) {
            if (!std::isfinite(seconds) || seconds < 0.0 || seconds > project::kMaxCueSeconds) {
                return invalid(where + "Zeiten müssen zwischen 0 und 3600 Sekunden liegen");
            }
        }
        if (!cue.look.empty() && findLook(looks, cue.look) < 0) {
            return Error{ErrorCode::NotFound, where + "Der Look \"" + cue.look + "\" gibt es nicht"};
        }
        if (cue.trigger == project::CueTrigger::Key && cue.key.empty()) {
            return invalid(where + "Dem Tasten-Auslöser fehlt die Taste");
        }
        if (cue.trigger == project::CueTrigger::Dmx &&
            (cue.dmxChannel < 1 || cue.dmxChannel > 512 || cue.dmxThreshold < 1 || cue.dmxThreshold > 255 ||
             cue.dmxUniverse > 32767)) {
            return invalid(where + "DMX-Kanal (1 bis 512), Schwelle (1 bis 255) oder Universe stimmen nicht");
        }
    }
    return {};
}

}  // namespace

const std::vector<project::Cue>& Player::cues() const {
    static const std::vector<project::Cue> kNone;
    return project_ ? project_->cues : kNone;
}

Result<void> Player::setCues(std::vector<project::Cue> cues, const std::vector<int>& origin) {
    if (!project_) {
        return invalid("Es ist kein Projekt geladen");
    }
    if (const Result<void> ok = validate(cues, project_->looks); !ok.ok()) {
        return ok;
    }
    if (cueRunner_.running()) {
        const bool wasManual = cueRunner_.manualIndex() >= 0;
        cueRunner_.replace(cues, origin);  // läuft weiter; aktueller/nächster Cue folgen ihrem Cue
        if (wasManual && cueRunner_.manualIndex() < 0 && live_) {
            (void)live_->setManualProgress(0.0);  // das Ziel der Überblendung von Hand wurde gelöscht
            cueFaderLatched_ = cueFaderPosition_ > 0.0;
            valuesDirty_ = true;
        }
    } else {
        cueRunner_.stop();
    }
    project_->cues = std::move(cues);
    cuePreviewFor_ = -1;  // Reihenfolge oder Look des nächsten Cues können sich geändert haben: neu vorladen
    modified_ = true;
    return {};
}

Result<void> Player::cueSetNext(int index) {
    if (!cueRunner_.running()) {
        return invalid("Die Cuelist läuft nicht");
    }
    if (!cueRunner_.setNext(index)) {
        return Error{ErrorCode::NotFound, "Es gibt keinen Cue Nummer " + std::to_string(index + 1)};
    }
    return {};
}

Result<void> Player::cueBack() {
    if (!cueRunner_.running()) {
        return invalid("Die Cuelist läuft nicht");
    }
    if (!cueRunner_.goBack(liveNow())) {
        return invalid("Es gibt keinen Cue davor");
    }
    return {};
}

Result<void> Player::cuesStart() {
    if (!project_) {
        return invalid("Es ist kein Projekt geladen");
    }
    if (project_->cues.empty()) {
        return invalid("Die Cuelist ist leer");
    }
    if (project_->looks.empty()) {
        return invalid("Es sind noch keine Looks gespeichert");
    }
    if (const Result<void> ok = validate(project_->cues, project_->looks); !ok.ok()) {
        return ok;
    }
    const project::Cue& first = project_->cues.front();
    const int firstLook = first.look.empty() ? 0 : findLook(project_->looks, first.look);
    if (const Result<void> started = startLive(firstLook); !started.ok()) {
        return started;
    }
    cueError_.reset();
    if (first.look.empty()) {
        // Der erste Cue ist Schwarz: sofort ausblenden
        (void)live_->armBlank();
        (void)live_->go(0.0);
    }
    cueBeats_ = 0;
    if (library_.audio) {
        if (const auto snapshot = library_.audio->read()) {
            cueBeats_ = snapshot->frame.beat.count;
        }
    }
    cuePreviewFor_ = -1;
    cueRunner_.load(project_->cues);
    cueRunner_.start(liveNow());
    cueFaderLatched_ = cueFaderPosition_ > 0.0;  // ein schon hochgeschobener Fader springt nicht sofort in Cue 2
    return {};
}

void Player::cuesStop() {
    cueRunner_.stop();
    cuePreviewFor_ = -1;
}

Result<void> Player::cueFire(int index) {
    if (!cueRunner_.running()) {
        return invalid("Die Cuelist läuft nicht");
    }
    if (!cueRunner_.fire(index, liveNow())) {
        return Error{ErrorCode::NotFound, "Es gibt keinen Cue Nummer " + std::to_string(index + 1)};
    }
    return {};
}

Result<void> Player::armCue(int index) {
    const project::Cue& cue = project_->cues[static_cast<std::size_t>(index)];
    if (cue.look.empty()) {
        return live_->armBlank();
    }
    const int look = findLook(project_->looks, cue.look);
    if (look < 0) {
        return Error{ErrorCode::NotFound, "Der Look \"" + cue.look + "\" gibt es nicht"};
    }
    return live_->arm(project_->looks[static_cast<std::size_t>(look)], look);
}

Result<void> Player::executeCue(int index) {
    const project::Cue& cue = project_->cues[static_cast<std::size_t>(index)];
    clearFlash();  // ein Cue schaltet um: ein gehaltenes Flash kehrt danach nicht mehr zurück
    if (live_->status().manual) {
        // Ein anderer Auslöser beendet die Überblendung von Hand: zurück auf "nur vorgeladen" statt zum Ziel zu springen.
        (void)live_->setManualProgress(0.0);
    }
    if (cueFaderPosition_ > 0.0) {
        cueFaderLatched_ = true;  // ein hochgeschobener Fader blendet erst nach dem Weg zurück auf 0 wieder
    }
    // Hat die Vorschau den Look schon ins verdeckte Deck geladen, löst GO ohne neues Laden aus.
    const int look = cue.look.empty() ? -1 : findLook(project_->looks, cue.look);
    const LiveStatus status = live_->status();
    const bool preloaded = cuePreview_ && cuePreviewFor_ == index && look >= 0 && !status.fading && status.armed == look;
    cuePreviewFor_ = -1;
    if (!preloaded) {
        if (const Result<void> armed = armCue(index); !armed.ok()) {
            return armed;
        }
    }
    const Result<void> go = live_->go(cue.fade);
    if (go.ok()) {
        liveLast_.reset();  // die Überblendung beginnt mit dem nächsten Frame
    }
    return go;
}

void Player::advanceCues() {
    if (!cueRunner_.running()) {
        return;
    }
    if (!live_ || !project_) {
        cueRunner_.stop();
        return;
    }
    CueEvents events;
    events.go = cueGo_;
    cueGo_ = false;
    if (events.go && cueRunner_.manualIndex() >= 0) {
        takeOverCueFader();
        events.go = false;
    }
    events.keys = std::move(cueKeys_);
    cueKeys_.clear();
    if (library_.audio) {
        if (const auto snapshot = library_.audio->read()) {
            const std::uint64_t beats = snapshot->frame.beat.count;
            events.beat = beats > cueBeats_;
            cueBeats_ = beats;
        }
    }
    events.dmx = [this](const project::Cue& cue) -> std::optional<int> {
        if (!library_.dmx) {
            return std::nullopt;
        }
        const input::DmxProtocol protocol =
            cue.dmxProtocol == project::CueDmxProtocol::Sacn ? input::DmxProtocol::Sacn : input::DmxProtocol::ArtNet;
        const auto sample = library_.dmx->read(protocol, cue.dmxUniverse, cue.dmxChannel, 1);
        if (!sample || sample->ageSeconds > kMasterDmxTimeoutSeconds) {
            return std::nullopt;
        }
        return static_cast<int>(sample->values[0]);
    };
    if (const std::optional<int> due = cueRunner_.update(liveNow(), events)) {
        if (const Result<void> executed = executeCue(*due); !executed.ok()) {
            cueError_ = executed.error();
        }
    }
    previewNextCue();
}

}  // namespace whitehole::runtime
