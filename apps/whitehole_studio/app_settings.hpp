// app_settings.hpp: die Einstellungen des Programms (nicht des Projekts), gespeichert beim Nutzer.
//
// Warum es das gibt: Welche Netzwerkkarte sendet, ob DMX empfangen wird und welches Audiogerät läuft,
// hängt vom Rechner und vom Auftritt ab, nicht vom Projekt. Dieselben Werte lagen bisher verstreut in
// Menüs und QSettings-Schlüsseln. Hier steht alles an einer Stelle: ein einfacher Wertetyp, den das
// Dialogfenster bearbeitet und das Hauptfenster anwendet.
//
// Schlüssel in QSettings (Organisation und Anwendung "WhiteHoleFX"): dmx/artnet, dmx/sacn, audio/source
// wie bisher, neu dmx/artnetPort, dmx/sacnPort, dmx/masterEnabled, dmx/masterProtocol, dmx/masterUniverse, dmx/masterChannel,
// dmx/liveEnabled, dmx/liveProtocol, dmx/liveUniverse, dmx/liveSelectChannel, dmx/liveFadeChannel, network/outInterface, network/inInterface, midi/input, midi/output, midi/profile, midi/profiles, midi/liveBindings, cues/goKey, cues/backKey, tempo/source, tempo/fixedBpm, tempo/dmxProtocol, tempo/dmxUniverse, tempo/dmxChannel,
// nodeDefaults/<Typ-ID>/<Parameter> (Wert als Text, siehe encodeParameterValue).
#pragma once

#include <QString>
#include <QStringList>

#include "whitehole/runtime/node_defaults.hpp"

namespace whitehole::studio {

struct AppSettings {
    bool artnetIn{false};   // Art-Net empfangen
    bool sacnIn{false};     // sACN empfangen
    int artnetPort{6454};
    int sacnPort{5568};
    /// Master-Helligkeit über einen DMX-Kanal (Issue #17). Protokoll: 0 = Art-Net, 1 = sACN.
    bool masterDmx{false};
    int masterDmxProtocol{0};
    int masterDmxUniverse{0};
    int masterDmxChannel{1};
    /// Look-Auswahl im Live-Betrieb über einen DMX-Kanal (DMX-Fernsteuerung für Live-Modus, Teil 1, siehe
    /// live_dmx.hpp). Protokoll: 0 = Art-Net, 1 = sACN. liveDmxFadeChannel 0 = aus (der Look behält seine
    /// eigene Überblendzeit).
    bool liveDmx{false};
    int liveDmxProtocol{0};
    int liveDmxUniverse{0};
    int liveDmxSelectChannel{1};
    int liveDmxFadeChannel{0};
    /// IPv4-Adresse der Netzwerkkarte zum Senden bzw. Empfangen; leer = das System wählt.
    QString outputInterface;
    QString inputInterface;
    /// MIDI-Ports (Name wie vom System gemeldet, leer = aus). Gehört zum Auftritt, nicht zum Projekt.
    QString midiInput;
    QString midiOutput;
    /// Live-Profil für den Controller (Name; leer = das erste vorgefertigte) und die eigenen Profile als Textzeilen
    /// (midi::serializeProfile).
    QString midiProfile;
    QStringList midiProfiles;
    /// Spalten des Look-Rasters im Live-Fenster (1 bis 16).
    int liveColumns{4};
    /// Zeilen des Look-Rasters im Live-Fenster (1 bis 16); mehr Looks hängen weitere Zeilen an.
    int liveRows{4};
    bool liveSplitPreview{true};  // Live-Fenster: Vorschau teilen (links Ausgabe, rechts vorgeladener Look)
    /// Belegung der Live-Steuerung (runtime::serializeBindings), Reiter "Steuerung" und Live-Fenster.
    QStringList liveBindings;
    /// Tasten des Rechners für GO (Live-Fenster und Cuelist) und GO − (nur bei laufender Cuelist), als Tastenkürzel im
    /// QKeySequence::PortableText ("Space", "F5", "Ctrl+Left"); leer = keine Taste. Gelernt im Reiter "Steuerung".
    QString cueGoKey{QStringLiteral("Space")};
    QString cueBackKey;
    /// Gemeinsame Tempo-Uhr (values::TempoClock): Quelle 0 = Tap, 1 = fester Wert, 2 = Audio-Beat, 3 = DMX-Kanal (Wert = BPM),
    /// 4 = MIDI-Clock;
    /// der feste Wert in BPM; der DMX-Kanal (Protokoll 0 = Art-Net, 1 = sACN).
    int tempoSource{0};
    double tempoFixedBpm{120.0};
    int tempoDmxProtocol{0};
    int tempoDmxUniverse{0};
    int tempoDmxChannel{1};
    /// "off", "default", "device:<Name>" oder "file:<Pfad>".
    QString audioSource{QStringLiteral("off")};
    /// Eigene Standardwerte für neue Nodes (Seite "Node-Standardwerte").
    runtime::NodeDefaults nodeDefaults;

    bool operator==(const AppSettings&) const = default;
};

[[nodiscard]] AppSettings loadAppSettings();
void saveAppSettings(const AppSettings& settings);

}  // namespace whitehole::studio
