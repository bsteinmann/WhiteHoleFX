// mesh_bindings.hpp: der Platzhalter @mesh des Feldcompilers und der Datenpuffer wh_assets (intern).
//
// Warum es diese Datei gibt: Das Distanzfeld eines 3D-Modells (zehntausende Werte) passt nicht als Konstante in den Shader wie
// die Umrisse einer SVG (@shape). Es kommt in einen Speicherpuffer, den der Shader immer deklariert (Binding kAssetsBinding,
// `wh_assets: array<u32>`) und der FieldPass füllt (CompiledField::assets). @mesh(schluessel) liest den Textparameter (OBJ-Text),
// rechnet das Distanzfeld (wh_geometry) und liefert die Startadresse des Blocks im Puffer als u32-Literal.
//
// Aufbau eines Blocks (alles u32, Gleitkommazahlen per bitcast): [0..2] nx, ny, nz; [3] Abstand des Gruppenteils vom
// Blockanfang; [4..6] Ursprung des Gitters; [7] Zellgröße; ab [8] die Abstände (x läuft am schnellsten), danach die
// Gruppennummern, vier Bytes je u32. Das Modell ist normiert: Mitte 0, längste Seite 1, Abstände in diesen Einheiten.
// Kein Modell: 0xFFFFFFFF.
#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include "whitehole/compiler/snippet_expander.hpp"
#include "whitehole/graph/graph_model.hpp"

namespace whitehole::compiler::detail {

inline constexpr std::uint32_t kNoMesh = 0xFFFFFFFFU;

/// Sammelt die Datenblöcke aller Nodes eines Shaders; gleiche Blöcke (zwei Nodes mit demselben Modell) stehen nur einmal da.
struct AssetPool {
    std::vector<std::uint32_t> words;
    std::uint32_t add(const std::vector<std::uint32_t>& block);

private:
    std::map<std::vector<std::uint32_t>, std::uint32_t> offsets_;
};

/// Setzt `bindings.mesh`. Die Auflösung des Distanzfelds kommt aus dem Parameter `resolution` des Nodes (Zellen über die
/// längste Seite, 8..64, Standard 32). `node`, `descriptor` und `pool` müssen so lange leben wie `bindings`.
void bindMeshPlaceholders(SnippetBindings& bindings, const graph::NodeInstance& node, const graph::NodeDescriptor& descriptor,
                          AssetPool& pool);

/// Der Datenblock zu einem Modell (OBJ- oder Text-STL); Fehler bei unlesbarem Modell. Leer bei leerem Text. Für Tests offen.
[[nodiscard]] Result<std::vector<std::uint32_t>> meshAssetBlock(const std::string& text, int resolution);

}  // namespace whitehole::compiler::detail
