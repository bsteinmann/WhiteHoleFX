// shape_bindings.hpp: die Platzhalter @shape und @shapelen des Feldcompilers (intern).
//
// Warum es diese Datei gibt: Der Node SVG Shape trägt den Inhalt einer SVG-Datei als Textparameter (die Datei wird beim
// Laden ins Projekt übernommen, das Projekt bleibt so ohne Begleitdateien portabel). Wie bei @text wird daraus beim
// Kompilieren eine Konstante im Shader: die Umrisse als Strecken (wh_geometry). Eine neue Datei baut die Pipeline neu.
#pragma once

#include <cstddef>

#include "whitehole/compiler/snippet_expander.hpp"
#include "whitehole/graph/graph_model.hpp"

namespace whitehole::compiler::detail {

/// Höchstzahl der Strecken einer Form im Shader; feinere Formen werden ausgedünnt.
inline constexpr std::size_t kMaxShapeSegments = 384;

/// Setzt `bindings.shape` und `bindings.shapeLength` für die SVG-Parameter von `node`. `node` und `descriptor` müssen
/// so lange leben wie `bindings`.
void bindShapePlaceholders(SnippetBindings& bindings, const graph::NodeInstance& node,
                           const graph::NodeDescriptor& descriptor);

}  // namespace whitehole::compiler::detail
