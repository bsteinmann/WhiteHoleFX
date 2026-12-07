// builtin_internal.hpp: Hilfen, damit die Node-Definitionen kurz und lesbar bleiben.
// Nur für wh_nodes selbst gedacht, kein öffentlicher Header.
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "whitehole/compiler/node_definition.hpp"
#include "whitehole/graph/parameter_resolve.hpp"
#include "whitehole/audio/audio_store.hpp"
#include "whitehole/input/dmx_store.hpp"
#include "whitehole/midi/midi_store.hpp"
#include "whitehole/values/tempo_clock.hpp"
#include "whitehole/values/cpu_kernel.hpp"

namespace whitehole::nodes::detail {

inline graph::PortDescriptor fieldOutput() {
    return graph::PortDescriptor{"out", "Out", graph::PortType::Field, graph::PortDirection::Output,
                                 false};
}

inline graph::PortDescriptor fieldInput(std::string key, std::string displayName) {
    return graph::PortDescriptor{std::move(key), std::move(displayName), graph::PortType::Field,
                                 graph::PortDirection::Input, true};
}

/// Eingang eines Nodes mit mehreren Eingängen (Issue #25): unverbunden gilt er als durchsichtiges Schwarz,
/// außer das Projekt ist im strengen Modus.
inline graph::PortDescriptor blendInput(std::string key, std::string displayName) {
    graph::PortDescriptor port = fieldInput(std::move(key), std::move(displayName));
    port.optionalWhenLenient = true;
    return port;
}

// SplitMix64-artiger Hash auf [0,1): plattformunabhängig und ohne <random>.
inline double hashToUnit(std::int64_t index, std::int64_t seed) {
    std::uint64_t x = static_cast<std::uint64_t>(index) * 0x9E3779B97F4A7C15ULL +
                      static_cast<std::uint64_t>(seed) * 0xBF58476D1CE4E5B9ULL + 0x94D049BB133111EBULL;
    x ^= x >> 30U;
    x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27U;
    x *= 0x94D049BB133111EBULL;
    x ^= x >> 31U;
    return static_cast<double>(x >> 11U) * (1.0 / 9007199254740992.0);  // 2^53
}

/// Merkt sich den letzten Zustand eines Schalters (Boolean oder Trigger) und meldet Flanken.
/// Der erste Aufruf zählt normalerweise nie als Flanke, nur als Ausgangszustand (ein beim Laden schon
/// eingeschalteter Schalter soll nichts auslösen). Mit `startsLow` gilt dagegen "vorher war aus": ein
/// schon anliegendes Signal ist dann eine steigende Flanke (so soll sich ein Gate verhalten).
class EdgeDetector {
public:
    explicit EdgeDetector(bool startsLow = false) noexcept : initialized_(startsLow) {}

    /// Neuer Zustand; danach sagen rose() und fell(), ob gerade eine Flanke passiert ist.
    void update(bool now) noexcept {
        rose_ = initialized_ && now && !previous_;
        fell_ = initialized_ && !now && previous_;
        previous_ = now;
        initialized_ = true;
    }
    [[nodiscard]] bool rose() const noexcept { return rose_; }
    [[nodiscard]] bool fell() const noexcept { return fell_; }

private:
    bool initialized_;
    bool previous_{false};
    bool rose_{false};
    bool fell_{false};
};

/// Der aktuelle Audio-Frame, wenn Signal da ist (nichts geschrieben oder älter als eine halbe Sekunde
/// zählt als "kein Signal"). Gemeinsam für alle Nodes, die aus dem AudioStore lesen.
inline std::optional<audio::AudioFrame> freshAudioFrame(const audio::AudioStore& store) {
    constexpr double kSignalTimeout = 0.5;  // Sekunden
    const auto snapshot = store.read();
    if (!snapshot || snapshot->ageSeconds > kSignalTimeout) {
        return std::nullopt;
    }
    return snapshot->frame;
}

/// Hilfsfunktionen für Farben mit Transparenz (Alpha). Alle Farben im Field sind "gerade"
/// RGBA (Alpha getrennt von RGB). Beim Überblenden und Addieren wird mit vormultiplizierten
/// Werten gerechnet, sonst färbt ein transparenter Rand (RGB schwarz, Alpha 0) die Mischung dunkel.
/// Bei deckenden Farben (Alpha 1) kommt dasselbe heraus wie ein einfaches mix() oder clamp(a + b).
/// Der Ausgabe-Pass multipliziert zuletzt mit Alpha: Transparent heißt "LED aus".
/// Alle Nodes, die diese Funktionen brauchen, geben dieses Prelude an; gleiche Preludes werden
/// vom Compiler zusammengelegt.
inline constexpr const char* kColorPrelude = R"wgsl(fn wh_mix_color(a: vec4<f32>, b: vec4<f32>, t: f32) -> vec4<f32> {
    let pa = vec4<f32>(a.rgb * a.a, a.a);
    let pb = vec4<f32>(b.rgb * b.a, b.a);
    let m = mix(pa, pb, t);
    return vec4<f32>(m.rgb / max(m.a, 0.000001), m.a);
}

fn wh_add_color(a: vec4<f32>, b: vec4<f32>) -> vec4<f32> {
    let alpha = clamp(a.a + b.a, 0.0, 1.0);
    let light = clamp(a.rgb * a.a + b.rgb * b.a, vec3<f32>(0.0, 0.0, 0.0), vec3<f32>(1.0, 1.0, 1.0));
    return vec4<f32>(min(light / max(alpha, 0.000001), vec3<f32>(1.0, 1.0, 1.0)), alpha);
}
)wgsl";

/// Zahl mit Standardwert und optionalem Bereich (Werte werden darauf begrenzt).
inline graph::ParameterDescriptor number(std::string key, std::string displayName, double value,
                                         std::optional<double> minValue = std::nullopt,
                                         std::optional<double> maxValue = std::nullopt) {
    return graph::ParameterDescriptor{std::move(key), std::move(displayName), value, minValue,
                                      maxValue};
}

/// Ganzzahl (zum Beispiel Auswahl einer Wellenform) mit optionalem Bereich.
inline graph::ParameterDescriptor integer(std::string key, std::string displayName, std::int64_t value,
                                          std::optional<double> minValue = std::nullopt,
                                          std::optional<double> maxValue = std::nullopt) {
    return graph::ParameterDescriptor{std::move(key), std::move(displayName), value, minValue,
                                      maxValue};
}

/// Auswahl aus benannten Möglichkeiten (Dropdown); gespeichert wird der Index als Ganzzahl.
inline graph::ParameterDescriptor choice(std::string key, std::string displayName,
                                         std::vector<std::string> labels, std::int64_t value = 0) {
    graph::ParameterDescriptor descriptor{std::move(key), std::move(displayName), value, 0.0,
                                          static_cast<double>(labels.empty() ? 0 : labels.size() - 1)};
    descriptor.choices = std::move(labels);
    return descriptor;
}

inline graph::ParameterDescriptor toggle(std::string key, std::string displayName, bool value) {
    return graph::ParameterDescriptor{std::move(key), std::move(displayName), value, std::nullopt,
                                      std::nullopt};
}

inline graph::ParameterDescriptor color(std::string key, std::string displayName, ColorRgba value) {
    return graph::ParameterDescriptor{std::move(key), std::move(displayName), value, std::nullopt,
                                      std::nullopt};
}

inline graph::PortDescriptor valueOutput(std::string key, std::string displayName,
                                         graph::PortType type) {
    return graph::PortDescriptor{std::move(key), std::move(displayName), type,
                                 graph::PortDirection::Output, false};
}

/// Ein Field-Node mit Beschreibung und Snippet. Jeder modulierbare Parameter
/// bekommt automatisch einen Eingang gleichen Schlüssels (siehe parameter_resolve.hpp).
inline compiler::NodeDefinition fieldNode(std::string typeId, std::string displayName,
                                          std::string category,
                                          std::vector<graph::PortDescriptor> ports,
                                          std::vector<graph::ParameterDescriptor> parameters,
                                          std::string body, std::string prelude = {}) {
    compiler::NodeDefinition definition;
    definition.descriptor.typeId = std::move(typeId);
    definition.descriptor.displayName = std::move(displayName);
    definition.descriptor.category = std::move(category);
    definition.descriptor.domain = graph::NodeDomain::Field;
    definition.descriptor.ports = std::move(ports);
    definition.descriptor.parameters = std::move(parameters);
    graph::addModulationPorts(definition.descriptor);
    definition.snippet.body = std::move(body);
    definition.snippet.prelude = std::move(prelude);
    return definition;
}

/// Ein CPU-Node mit Beschreibung und Kernel; ebenfalls mit Modulations-Eingängen.
inline values::CpuNodeDefinition cpuNode(std::string typeId, std::string displayName,
                                         std::string category,
                                         std::vector<graph::PortDescriptor> ports,
                                         std::vector<graph::ParameterDescriptor> parameters,
                                         values::KernelFactory factory) {
    values::CpuNodeDefinition definition;
    definition.descriptor.typeId = std::move(typeId);
    definition.descriptor.displayName = std::move(displayName);
    definition.descriptor.category = std::move(category);
    definition.descriptor.domain = graph::NodeDomain::Cpu;
    definition.descriptor.ports = std::move(ports);
    definition.descriptor.parameters = std::move(parameters);
    graph::addModulationPorts(definition.descriptor);
    definition.factory = std::move(factory);
    return definition;
}

/// Fabrik für einen Kernel-Typ ohne Konstruktorargumente.
template <typename Kernel>
values::KernelFactory kernelFactory() {
    return [] { return std::make_unique<Kernel>(); };
}

std::vector<compiler::NodeDefinition> generatorNodes();
std::vector<compiler::NodeDefinition> generators1dNodes();
std::vector<compiler::NodeDefinition> shapeNodes();  // Metaballs, Starfield, Fading Pixels, Sine Lines
std::vector<compiler::NodeDefinition> expandingNodes();  // Expanding Shapes
std::vector<compiler::NodeDefinition> sparkNodes();  // Lightning, Particles
std::vector<compiler::NodeDefinition> mazeNodes();   // Labyrinth
std::vector<compiler::NodeDefinition> textNodes();   // Text / Laufschrift
std::vector<compiler::NodeDefinition> svgShapeNodes();  // SVG Shape
std::vector<compiler::NodeDefinition> meshNodes();      // Mesh (3D-Modell)
std::vector<compiler::NodeDefinition> transformNodes();
std::vector<compiler::NodeDefinition> warpNodes();  // Kaleidoscope, Tunnel, Vortex
std::vector<compiler::NodeDefinition> volumeNodes();  // Box, Helix, Position Test, Twist (3D)
std::vector<compiler::NodeDefinition> blendNodes();
std::vector<compiler::NodeDefinition> modifierNodes();  // Modifier und Ausgang
std::vector<values::CpuNodeDefinition> valueNodes();
std::vector<values::CpuNodeDefinition> mathNodes();      // Math, Compare
/// Envelope, Sequencer, Clock; Clock mit "Globales Tempo" liest `tempo` (die gemeinsame Tempo-Uhr).
std::vector<values::CpuNodeDefinition> sequenceNodes(std::shared_ptr<values::TempoClock> tempo);
/// Shot: Durchlauf 0..1 pro Trigger; mit "Globales Tempo" kommt die Schlaglänge aus `tempo`.
std::vector<values::CpuNodeDefinition> shotNodes(std::shared_ptr<values::TempoClock> tempo);
/// Divide: jeden N-ten Trigger weitergeben.
std::vector<values::CpuNodeDefinition> divideNodes();
std::vector<values::CpuNodeDefinition> dmxOutNodes();    // DMX Out, DMX Color Out (Senken)
/// Pegel, Band, Spektrum.
std::vector<values::CpuNodeDefinition> audioNodes(std::shared_ptr<audio::AudioStore> store);
/// Audio Trigger (Beat, Kick, Snare, Hi-Hat, eigener Bereich); mit "Globales Tempo" liest er `tempo`.
std::vector<values::CpuNodeDefinition> audioTriggerNodes(std::shared_ptr<audio::AudioStore> store, std::shared_ptr<values::TempoClock> tempo);
/// Die Spektrumbänder [erstes, letztes], die den Bereich [from, to] Hz berühren (der Editor hebt sie hervor).
std::pair<std::size_t, std::size_t> audioBandRange(double from, double to);
std::vector<values::CpuNodeDefinition> audioWaveNodes(std::shared_ptr<audio::AudioStore> store);  // Audio Waveform
std::vector<compiler::NodeDefinition> pongFieldNodes();   // Pong Display
std::vector<values::CpuNodeDefinition> pongNodes();       // Pong (Spiel)
std::vector<compiler::NodeDefinition> audioFieldNodes();  // Audio Bars
/// DMX-Eingang (Art-Net/sACN): die Kernel lesen aus `store`; null = ein leerer Speicher (nie ein Signal).
std::vector<values::CpuNodeDefinition> dmxNodes(std::shared_ptr<input::DmxStore> store);
/// MIDI-Eingang (wh.value.midicc, wh.value.midinote): die Kernel lesen aus `store`; null = ein leerer Speicher (nie ein Signal).
std::vector<values::CpuNodeDefinition> midiNodes(std::shared_ptr<midi::MidiStore> store);
/// Tempo (wh.value.tempo): liest die gemeinsame Tempo-Uhr; null = eine eigene, die nie weiterläuft.
std::vector<values::CpuNodeDefinition> tempoNodes(std::shared_ptr<values::TempoClock> clock);

/// Farbton (in Umläufen, 0..1 wiederholt sich), Sättigung und Helligkeit einer Farbe ändern; bei
/// 0 / 1 / 1 kommt die Farbe unverändert zurück. Alpha bleibt.
ColorRgba adjustColor(const ColorRgba& color, double hueShift, double saturation, double brightness);
/// Der Node "Color Ramp" (wh.value.colorramp): überblendet zwischen 2 bis 4 Farben.
values::CpuNodeDefinition colorRampNode();

/// Parameter "Count until" für Nodes mit Ausgang "Count" (Clock, Tempo, Shot): 0 = unbegrenzt zählen (wie bisher, ab 0),
/// N > 0 = der Zähler läuft 1 .. N und beginnt dann wieder bei 1. Ohne das wächst der Zähler ewig und ist ab einer gewissen
/// Größe zum Schalten nicht mehr brauchbar (z. B. "der wievielte Beat im Takt", "welcher von vier Zuständen").
inline graph::ParameterDescriptor countUntil() {
    return integer("countUntil", "Count until (0 = no limit; otherwise counts 1 ... N, then starts over)", 0, 0.0, 100000.0);
}

/// Zählerstand eines Nodes, der eine laufende Position zählt (Clock, Tempo: Stand 0 = der erste Takt/Beat läuft gerade):
/// mit `until` > 0 ist das der wievielte von `until` (1 .. until), sonst der unveränderte Wert. Nur für den Ausgang; interne
/// Zähler laufen unverändert weiter.
[[nodiscard]] inline std::int64_t wrapCount(std::int64_t position, std::int64_t until) {
    if (until <= 0) {
        return position;
    }
    const std::int64_t wrapped = position % until;
    return (wrapped < 0 ? wrapped + until : wrapped) + 1;
}

/// Wie wrapCount, aber für eine Strichliste (Shot: Zahl der Auslösungen): 0 bleibt 0 ("noch keine"), danach 1 .. until.
[[nodiscard]] inline std::int64_t wrapTally(std::int64_t tally, std::int64_t until) {
    return until > 0 && tally > 0 ? wrapCount(tally - 1, until) : tally;
}

}  // namespace whitehole::nodes::detail
