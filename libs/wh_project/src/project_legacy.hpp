// project_legacy.hpp (privat): alte Projektdateien auf den heutigen Node-Satz bringen, bevor der Parser sie liest.
//
// Warum eine eigene Datei: Wenn ein Node-Typ entfernt oder zusammengelegt wird (zuletzt die Audio-Nodes), brach das Laden
// alter Shows bisher mit "Unbekannter Node-Typ" ab. Hier werden bekannte Vorgänger in ihren Nachfolger umgeschrieben (Typ,
// Parameternamen, Ausgangsnamen) und Nodes ohne Nachfolger samt ihren Kabeln weggelassen. Alles, was dabei geschieht, steht
// als Satz in der Meldungsliste, damit das Studio es nach dem Laden zeigen kann. Arbeitet auf den schon zerlegten Zeilen.
#pragma once

#include <string>
#include <vector>

#include "project_text.hpp"
#include "whitehole/graph/node_registry.hpp"

namespace whitehole::project::detail {

/// Schreibt `lines` um und gibt die Meldungen (deutsch, ein Satz je Änderung) zurück. Ein Projekt ohne alte Nodes bleibt
/// unverändert und liefert eine leere Liste.
[[nodiscard]] std::vector<std::string> upgradeLegacyNodes(std::vector<Line>& lines, const graph::INodeRegistry& registry);

}  // namespace whitehole::project::detail
