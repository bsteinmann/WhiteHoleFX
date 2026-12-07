// auto_count.hpp: Der Parameter "count" folgt den verbundenen Eingängen (Color Ramp, Color Map, DMX Out).
//
// Warum es das gibt: Wer an "Color 3" oder "ch5" etwas anschließt, will auch, dass der Node diesen Eingang
// benutzt - ohne zusätzlich noch den Count von Hand nachzuziehen. Der Player ruft das nach jedem Verbinden
// und Trennen auf; von Hand gesetzte Werte bleiben stehen, bis sich wieder eine Verbindung ändert.
#pragma once

#include "whitehole/graph/graph_model.hpp"

namespace whitehole::runtime {

/// Setzt "count" von `node` auf den höchsten verbundenen Eingang (mindestens 1). Tut nichts, wenn der Node-Typ
/// keinen Count hat oder gar kein Eingang verbunden ist. Liefert true, wenn sich der Wert geändert hat.
bool syncAutoCount(graph::Graph& graph, NodeId node);

}  // namespace whitehole::runtime
