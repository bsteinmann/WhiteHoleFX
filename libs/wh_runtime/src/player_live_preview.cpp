// player_live_preview.cpp: geteilte Vorschau im Live-Betrieb (Teil des Players).
//
// Warum es diese Datei gibt: Neben der Ausgabe soll die Oberfläche den vorgeladenen Look laufen lassen. Der steckt schon
// im Live-Graphen (verdecktes Deck, siehe live_decks.hpp) und wird vom Crossfade ohnehin mitgerechnet; hier wird er
// zusätzlich einzeln abgetastet (Zusatzausgang der Session, siehe session.hpp) und als zweites Bild geliefert. Ausgelagert
// wegen der Dateigröße von player.cpp.
#include "whitehole/runtime/player.hpp"

namespace whitehole::runtime {

void Player::setSplitPreview(bool on) {
    if (splitPreview_ == on) {
        return;
    }
    splitPreview_ = on;
    if (live_ && session_) {
        rebuildDirty_ = true;  // der Platz für das zweite Bild steckt im Farbpuffer der Session
    }
}

std::vector<graph::PortRef> Player::previewTargets() const { return live_ ? extrasOf(*live_) : std::vector<graph::PortRef>{}; }

void Player::selectPreview(bool reloaded) {
    if (!session_) {
        return;
    }
    // Die Werkbank geht vor: Im Live-Fenster zeigt das Hauptfenster den Editor, nicht das verdeckte Deck. Sie steht in
    // den Zusatzausgängen hinter den beiden Decks (extrasOf).
    std::optional<std::uint32_t> deck = live_ && splitPreview_ ? live_->previewDeck() : std::nullopt;
    if (live_ && workbench_ && live_->workbenchOutput()) {
        deck = splitPreview_ ? 2U : 0U;
    }
    // Nach dem Laden eines Looks (neuer Shader) gilt auch beim selben Deck eine neue Kennung: ältere Readbacks
    // zeigen sonst noch kurz den vorherigen Look.
    if (!reloaded && previewSelected_ && *previewSelected_ == deck) {
        return;
    }
    if (const Result<void> selected = session_->selectSecondary(deck); selected.ok()) {
        previewSelected_ = deck;
    }
}

std::optional<int> Player::previewLook() const noexcept {
    if (!live_ || !splitPreview_ || !live_->previewDeck() || (workbench_ && live_->workbenchOutput())) {
        return std::nullopt;  // ohne Platz im Zusatzausgang (die Werkbank belegt ihn) keine geteilte Vorschau
    }
    const LiveStatus status = live_->status();
    return status.fading ? status.incoming : status.armed;
}

Result<preview::Image> Player::previewImage(const preview::PreviewOptions& given) const {
    if (!project_) {
        return Error{ErrorCode::InvalidArgument, "Es ist kein Projekt geladen"};
    }
    std::vector<ColorRgba> colors = session_ && previewLook() ? session_->latestSecondaryColors() : std::vector<ColorRgba>{};
    if (colors.empty()) {
        return Error{ErrorCode::NotFound, "Kein Look vorgeladen"};
    }
    preview::PreviewOptions options = given;
    previewGamma(options);
    return preview::renderPreview(map_, colors, options);
}

Result<preview::Image> Player::previewImage3d(const preview::Camera3d& camera, const preview::PreviewOptions& given) const {
    if (!project_) {
        return Error{ErrorCode::InvalidArgument, "Es ist kein Projekt geladen"};
    }
    std::vector<ColorRgba> colors = session_ && previewLook() ? session_->latestSecondaryColors() : std::vector<ColorRgba>{};
    if (colors.empty()) {
        return Error{ErrorCode::NotFound, "Kein Look vorgeladen"};
    }
    preview::PreviewOptions options = given;
    previewGamma(options);
    return preview::renderPreview3d(map_, colors, camera, options);
}

Result<preview::Image> Player::workbenchImage(const preview::PreviewOptions& given) const {
    if (!project_) {
        return Error{ErrorCode::InvalidArgument, "Es ist kein Projekt geladen"};
    }
    const bool shown = session_ && live_ && workbench_ && live_->workbenchOutput();
    std::vector<ColorRgba> colors = shown ? session_->latestSecondaryColors() : std::vector<ColorRgba>{};
    if (colors.empty()) {
        return Error{ErrorCode::NotFound, "Der Editor zeigt im Live-Betrieb noch nichts"};
    }
    preview::PreviewOptions options = given;
    previewGamma(options);
    return preview::renderPreview(map_, colors, options);
}

Result<preview::Image> Player::workbenchImage3d(const preview::Camera3d& camera, const preview::PreviewOptions& given) const {
    if (!project_) {
        return Error{ErrorCode::InvalidArgument, "Es ist kein Projekt geladen"};
    }
    const bool shown = session_ && live_ && workbench_ && live_->workbenchOutput();
    std::vector<ColorRgba> colors = shown ? session_->latestSecondaryColors() : std::vector<ColorRgba>{};
    if (colors.empty()) {
        return Error{ErrorCode::NotFound, "Der Editor zeigt im Live-Betrieb noch nichts"};
    }
    preview::PreviewOptions options = given;
    previewGamma(options);
    return preview::renderPreview3d(map_, colors, camera, options);
}

}  // namespace whitehole::runtime
