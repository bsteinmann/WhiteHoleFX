// snippet_expander.hpp: ersetzt die Platzhalter eines Snippet-Rumpfs durch WGSL-Ausdrücke.
#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "whitehole/core/result.hpp"

namespace whitehole::compiler {

/// Auflösung der Platzhalter. Der Expander kennt weder Graph noch Nodes; wer
/// ihn aufruft, entscheidet, wohin `@in` und `@param` zeigen.
struct SnippetBindings {
    /// @in(port, koordinate): `coordinate` ist bereits expandiert.
    std::function<Result<std::string>(std::string_view port, std::string_view coordinate)> input;
    /// @param(schluessel)
    std::function<Result<std::string>(std::string_view key)> parameter;
    /// @phase(schluessel) oder @phase(schluessel, kurve): die aufsummierte Phase eines Zahlen-Parameters, also das
    /// Integral seines Werts (nach der Kurve, "" = keine) über die Zeit (siehe phase_tracker.hpp). Statt
    /// `@time * @param(speed)`, damit die Animation beim Verstellen des Reglers nicht springt. Optional: ohne Funktion
    /// ist der Platzhalter ein Fehler.
    std::function<Result<std::string>(std::string_view key, std::string_view curve)> phase;
    /// @spectrum(port, index): ein Band des Spektrums am Eingang `port`; `index` ist bereits
    /// expandiert und ein u32-Ausdruck (0..31). Optional: ohne Funktion ist der Platzhalter ein Fehler.
    std::function<Result<std::string>(std::string_view port, std::string_view index)> spectrum;
    /// @text(schluessel): ein Textparameter als WGSL-Ausdruck `array<u32, N>(...)` mit den Unicode-Codepunkten
    /// (N ist mindestens 1). Optional: ohne Funktion ist der Platzhalter ein Fehler.
    std::function<Result<std::string>(std::string_view key)> text;
    /// @textlen(schluessel): die Zahl der Zeichen des Textparameters als u32-Literal (`5u`).
    std::function<Result<std::string>(std::string_view key)> textLength;
    /// @shape(schluessel): die Umrisse einer SVG (Textparameter mit dem Dateiinhalt) als WGSL-Ausdruck
    /// `array<vec4<f32>, N>(...)`, je Strecke (ax, ay, bx, by), normiert auf -0,5..0,5 (N ist mindestens 1).
    /// Optional: ohne Funktion ist der Platzhalter ein Fehler.
    std::function<Result<std::string>(std::string_view key)> shape;
    /// @shapelen(schluessel): die Zahl der Strecken als u32-Literal; 0, solange keine Datei geladen ist.
    std::function<Result<std::string>(std::string_view key)> shapeLength;
    /// @mesh(schluessel): ein 3D-Modell (Textparameter mit OBJ-Text) als Startadresse seines Distanzfelds im Puffer
    /// `wh_assets` (u32-Literal; 0xFFFFFFFF ohne Modell, siehe mesh_bindings.hpp). Optional: ohne Funktion ein Fehler.
    std::function<Result<std::string>(std::string_view key)> mesh;
    /// @time
    std::string time;
    /// @volume: WGSL-Ausdruck vom Typ bool, wahr bei einer räumlichen LED-Karte (Auto-Einstellung von "Space").
    std::string volume;
    /// @aspect: WGSL-Ausdruck vom Typ f32, echtes Breite/Höhe-Verhältnis der Leinwand (x/y).
    std::string aspect;
    /// @aspectZ: WGSL-Ausdruck vom Typ f32, echtes Breite/Tiefe-Verhältnis der Leinwand (x/z), für Volume-Nodes.
    std::string aspectZ;
    /// @columns/@rows: WGSL-Ausdruck vom Typ f32, echte Zahl der LEDs über Breite/Höhe; 0 = unbekannt.
    std::string columns;
    std::string rows;
};

/// Platzhalter: @in(port, koordinate), @param(schluessel), @phase(schluessel[, kurve]), @spectrum(port, band),
/// @text(schluessel), @textlen(schluessel), @shape(schluessel), @shapelen(schluessel), @mesh(schluessel), @time, @volume, @aspect, @aspectZ, @columns, @rows.
/// - Klammern in `koordinate` dürfen verschachtelt sein, auch weitere Platzhalter.
/// - Alles außerhalb von Platzhaltern bleibt unverändert.
/// Fehler (InvalidArgument): unbekannter Platzhalter, fehlende oder unpassende
/// Klammer, fehlendes Komma in @in, leerer Name; dazu jeder Fehler der Bindings.
[[nodiscard]] Result<std::string> expandSnippet(std::string_view body,
                                                const SnippetBindings& bindings);

}  // namespace whitehole::compiler
