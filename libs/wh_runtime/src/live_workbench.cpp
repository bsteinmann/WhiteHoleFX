// live_workbench.cpp: die Werkbank der Live-Decks (Teil von LiveDecks, siehe live_decks.hpp).
//
// Warum es diese Datei gibt: Im Live-Fenster soll der Editor seinen Effekt sehen, während die Ausgabe den Live-Look
// zeigt (docs/entwurf-live-fenster.md, Stufe 3). Die Session rechnet aber genau einen Graphen. Darum liegt eine Kopie des
// Editor-Graphen mit im Live-Graphen, ohne Kabel zum Mischer; der Shader rechnet sie als Zusatzausgang, die Vorschau des
// Editors liest ihn zurück. Ausgelagert, weil live_decks.cpp an der Größengrenze liegt.
#include <algorithm>
#include <limits>
#include <string_view>

#include "whitehole/graph/output_merge.hpp"
#include "whitehole/runtime/live_decks.hpp"
#include "whitehole/runtime/node_clipboard.hpp"

namespace whitehole::runtime {

namespace {

/// Nodes, die nach außen wirken statt etwas zu zeigen: in der Werkbank sendeten sie mit der Ausgabe um die Wette.
bool sendsOutside(std::string_view typeId) noexcept { return typeId == "wh.output.dmx" || typeId == "wh.output.dmxcolor"; }

/// Rechts neben die Decks, damit sich niemand wundert, falls der Live-Graph einmal angezeigt wird.
constexpr Vec2 kBenchOffset{4000.0F, 0.0F};

}  // namespace

void LiveDecks::removeStray() {
    std::vector<NodeId> known{mixer_};
    for (const Slot* s : {&a_, &b_}) {
        known.insert(known.end(), s->nodes.begin(), s->nodes.end());
    }
    known.insert(known.end(), bench_.nodes.begin(), bench_.nodes.end());
    std::vector<NodeId> stray;
    for (const graph::NodeInstance& node : graph_.nodes()) {
        if (std::ranges::find(known, node.id) == known.end()) {
            stray.push_back(node.id);
        }
    }
    for (const NodeId id : stray) {
        (void)graph_.removeNode(id);
    }
}

void LiveDecks::clearWorkbench() {
    if (bench_.nodes.empty() && !bench_.output) {
        return;
    }
    for (const NodeId id : bench_.nodes) {
        (void)graph_.removeNode(id);
    }
    bench_ = Bench{};
    structureChanged_ = true;
}

Result<void> LiveDecks::setWorkbench(const graph::Graph& editor, const std::optional<graph::PortRef>& target) {
    clearWorkbench();
    if (!target || editor.findNode(target->node) == nullptr) {
        return {};  // nichts zu zeigen: die Vorschau des Editors bleibt leer
    }
    // Wie im Editor: mehrere Output-Nodes laufen über unsichtbare Adder zusammen (output_merge.hpp). Die Kopie bekommt
    // diese Adder gleich mit, denn im Live-Graphen ist der Mischer das Ziel und fasst nichts zusammen.
    const std::optional<graph::MergedOutputs> merged = graph::mergeOutputs(editor, *target);
    const graph::Graph& source = merged ? merged->graph : editor;
    const graph::PortRef output = merged ? merged->target : *target;

    std::vector<NodeId> selection;
    std::size_t targetIndex = std::numeric_limits<std::size_t>::max();
    for (const graph::NodeInstance& node : source.nodes()) {
        if (sendsOutside(node.typeId)) {
            continue;
        }
        if (node.id == output.node) {
            targetIndex = selection.size();
        }
        selection.push_back(node.id);
    }
    if (targetIndex == std::numeric_limits<std::size_t>::max()) {
        return {};
    }
    auto ids = applyClipboard(graph_, copyNodes(source, selection), kBenchOffset);
    if (!ids.ok()) {
        removeStray();
        structureChanged_ = true;
        return ids.error();
    }
    bench_.nodes = std::move(ids).value();
    for (std::size_t i = 0; i < selection.size(); ++i) {
        // Die Adder aus mergeOutputs gibt es im Editor nicht (die Kopie vergibt ihnen neue Nummern): nicht zuordnen
        if (editor.findNode(selection[i]) != nullptr) {
            bench_.editor.emplace_back(selection[i], bench_.nodes[i]);
        }
    }
    bench_.output = graph::PortRef{bench_.nodes[targetIndex], output.portKey};
    structureChanged_ = true;
    return {};
}

void LiveDecks::syncWorkbenchParameters(const graph::Graph& editor) {
    for (const auto& [from, to] : bench_.editor) {
        const graph::NodeInstance* node = editor.findNode(from);
        if (node == nullptr) {
            continue;  // inzwischen gelöscht; der Aufbau folgt mit dem nächsten setWorkbench
        }
        for (const auto& [key, value] : node->parameters) {
            (void)graph_.setParameter(to, key, value);
        }
    }
}

std::optional<NodeId> LiveDecks::editorNodeOf(NodeId liveNode) const {
    for (const auto& [from, to] : bench_.editor) {
        if (to == liveNode) {
            return from;
        }
    }
    return std::nullopt;
}

}  // namespace whitehole::runtime
