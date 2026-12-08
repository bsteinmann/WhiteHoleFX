// midi_live.hpp: der Live-Modus auf einem MIDI-Controller (Akai APC mini mk1) - Pads rufen Looks ab, die Pad-LEDs
// zeigen den Zustand, Tasten und Fader bedienen GO, GO − (bei laufender Cuelist), Ende, Master, Überblendzeit und manuelle
// Überblendung (bei laufender Cuelist der Cue-Fader).
//
// Warum es das gibt: Auf der Bühne will man Looks mit echten Tasten abrufen und sehen, was läuft, ohne auf den
// Bildschirm zu schauen. Die Belegung kommt aus einem Profil (midi/live_profile.hpp); die Logik hier ist vom Studio
// getrennt und damit ohne Gerät und ohne Qt testbar: Sie liest die Ereignisse aus dem MidiStore, ruft den Player auf
// (liveDown/liveUp/liveGo/liveManualFade/setMasterBrightness; ein Flash-Look kehrt beim Loslassen des Pads zurück) und schickt nur geänderte LED-Werte an den Ausgang.
//
// Außerhalb des Live-Betriebs bleiben die Pads frei (Ereignisse werden verworfen, die MIDI-Nodes lesen den Zustand,
// nicht die Ereignisse). Nur die Stellung der Fader wird gemerkt, damit Überblendzeit und Mitnahme stimmen.
// "Live beenden" führt der Controller nicht selbst aus, sondern meldet es (das Studio räumt dabei seine Ansicht um).
//
// Die Steuerfunktionen (GO, Ende, Fader) folgen der Belegung (live_bindings.hpp): eigene MIDI-Belegung oder Profil, dazu
// wahlweise ein DMX-Kanal. DMX-Tasten lösen bei einer steigenden Flanke über 127 aus, DMX-Fader wirken bei jeder Änderung;
// der erste gelesene Wert eines Kanals löst nichts aus (ein Pult, das schon oben steht, startet nicht sofort GO).
#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>

#include "whitehole/input/dmx_store.hpp"
#include "whitehole/midi/live_profile.hpp"
#include "whitehole/runtime/live_bindings.hpp"
#include "whitehole/midi/midi_backend.hpp"
#include "whitehole/midi/midi_store.hpp"

namespace whitehole::runtime {

class Player;

struct MidiLiveOptions {
    bool enabled{true};                    // false: wie außerhalb des Live-Betriebs (Studio: nur im Live-Fenster aktiv)
    bool useGo{false};                     // Pad lädt nur vor (wie "Mit GO" im Live-Fenster)
    std::optional<double> fadeOverride;    // Überblendzeit des Live-Fensters; der Fader hat, einmal bewegt, Vorrang
};

struct MidiLiveResult {
    bool leaveRequested{false};  // Taste "Live beenden" gedrückt
    bool masterChanged{false};   // Master-Fader bewegt (die Anzeige im Studio nachziehen)
    std::optional<std::string> error;  // letzter Fehler eines Aufrufs (z. B. GO ohne vorgeladenen Look)
};

class MidiLiveController {
public:
    /// Fader-Wert, bis zu dem die manuelle Überblendung als "unten" gilt (Mitnahme, siehe docs/midi.md).
    static constexpr int kPickupThreshold = 3;
    static constexpr double kMaxFadeSeconds = 10.0;

    MidiLiveController(Player& player, std::shared_ptr<midi::MidiStore> store);

    /// Ausgang für die LEDs; nullptr = keine Rückmeldung. Erzwingt beim nächsten Schritt ein vollständiges Senden.
    void setOutput(midi::IMidiOutput* output);
    void setProfile(midi::LiveProfile profile);
    [[nodiscard]] const midi::LiveProfile& profile() const noexcept { return profile_; }
    void setBindings(LiveBindings bindings);
    [[nodiscard]] const LiveBindings& bindings() const noexcept { return bindings_; }
    /// Quelle für die DMX-Belegungen; nullptr = keine.
    void setDmxStore(std::shared_ptr<const input::DmxStore> store) { dmx_ = std::move(store); }
    /// Höchstes Alter eines DMX-Werts, damit er noch zählt.
    static constexpr double kDmxTimeoutSeconds = 2.0;

    /// Einmal pro Frame (nach Player::step oder davor - beides geht).
    MidiLiveResult step(const MidiLiveOptions& options);
    /// Löscht alle gesetzten LEDs (beim Beenden des Programms).
    void clear();

    /// Überblendzeit vom Fader, sobald er bewegt wurde.
    [[nodiscard]] std::optional<double> fadeFromFader() const noexcept { return fadeFader_; }

private:
    void handle(const midi::MidiMessage& message, const MidiLiveOptions& options, bool live, MidiLiveResult& result);
    void handleCrossfade(int value, MidiLiveResult& result);
    void pollDmx(const MidiLiveOptions& options, bool live, MidiLiveResult& result);
    void act(LiveFunction function, int value, const MidiLiveOptions& options, bool live, MidiLiveResult& result);  // value 0..127
    void syncArmed();
    void updateLeds(bool live);
    /// Feld des Live-Rasters für eine Pad-Note (das Pad-Raster des Profils liegt links oben im Raster); -1 außerhalb.
    [[nodiscard]] int cellForPad(std::uint8_t note) const;
    void report(const Result<void>& result, MidiLiveResult& out);

    Player& player_;
    std::shared_ptr<midi::MidiStore> store_;
    midi::IMidiOutput* output_{nullptr};
    midi::LiveProfile profile_;
    LiveBindings bindings_;
    std::shared_ptr<const input::DmxStore> dmx_;
    std::array<int, kLiveFunctionCount> dmxLast_{};  // zuletzt gelesener DMX-Wert je Funktion; -1 = noch keiner
    std::array<int, 128> sent_{};  // zuletzt gesendete Velocity je Note; -1 = unbekannt
    bool wasLive_{false};
    std::optional<double> fadeFader_;
    int crossfade_{-1};  // letzte Stellung des Überblend-Faders; -1 = unbekannt
    bool crossfadeReady_{false};
    int armedLook_{-1};  // vorgeladen bzw. beim manuellen Überblenden im Kommen
};

}  // namespace whitehole::runtime
