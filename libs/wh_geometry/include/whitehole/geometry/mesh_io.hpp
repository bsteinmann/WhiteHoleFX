// mesh_io.hpp: OBJ und STL (Text und Binär) aus dem Speicher einlesen.
//
// Warum es diese Datei gibt: Das Einlesen arbeitet auf Text bzw. Bytes statt auf Dateien, damit es ohne Dateisystem
// testbar ist; das Laden der Datei selbst übernimmt der Aufrufer. Fehler kommen als Error mit verständlichem Text zurück
// (nie ein Absturz bei kaputten Dateien: die Daten kommen von außen).
#pragma once

#include <string>
#include <string_view>

#include "whitehole/core/result.hpp"
#include "whitehole/geometry/mesh.hpp"

namespace whitehole::geometry {

/// Wavefront OBJ: v, f (Dreiecke, Vierecke und größere Flächen werden in einen Fächer zerlegt, auch mit Texturkoordinaten,
/// Normalen und negativen Indizes), g/o/usemtl beginnen eine neue Gruppe. Alles andere wird überlesen.
[[nodiscard]] Result<Mesh> parseObj(std::string_view text);

/// STL, automatisch erkannt: Binär (Größe passt zu 80 + 4 + 50 * Anzahl) oder Text ("solid" mit "facet"). Eine einzige Gruppe.
[[nodiscard]] Result<Mesh> parseStl(std::string_view bytes);

/// Schreibt ein Netz als OBJ-Text (v, g, f). Das Studio speichert jedes geladene Modell so im Projekt, auch eine binäre
/// STL-Datei: Die Projektdatei bleibt Text, und parseObj liest es mit allen Gruppen wieder ein.
[[nodiscard]] std::string writeObj(const Mesh& mesh);

/// Verschiebt und skaliert das Netz so, dass seine Hülle (Bounding Box) um 0 liegt und die längste Seite 1 lang ist.
void normalizeMesh(Mesh& mesh);

}  // namespace whitehole::geometry
