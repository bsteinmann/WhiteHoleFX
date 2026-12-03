// player_paste.cpp: Nodes aus der Zwischenablage einfügen (Teil des Players).
#include "whitehole/runtime/player.hpp"

namespace whitehole::runtime {

namespace {

/// Der letzte eingefügte Ausgangs-Node, dessen Ausgang noch nirgends hinführt (die Spitze einer eingefügten Kette).
std::optional<NodeId> pastedOutput(const graph::Graph& graph, const std::vector<NodeId>& ids) {
    std::optional<NodeId> found;
    for (const NodeId id : ids) {
        const graph::NodeInstance* node = graph.findNode(id);
        if (node == nullptr || node->typeId != "wh.output.canvas") {
            continue;
        }
        bool used = false;
        for (const graph::Connection& wire : graph.connections()) {
            used = used || wire.from.node == id;
        }
        if (!used) {
            found = id;
        }
    }
    return found;
}

}  // namespace

Result<std::vector<NodeId>> Player::pasteNodes(const NodeClipboard& clipboard, Vec2 offset) {
    if (!project_) {
        return Error{ErrorCode::InvalidArgument, "Es ist kein Projekt geladen"};
    }
    if (clipboard.empty()) {
        return Error{ErrorCode::InvalidArgument, "Die Zwischenablage ist leer"};
    }
    // Alles oder nichts: Scheitert ein Schritt, kehrt das Projekt zum alten Stand zurück.
    auto before = beginEdit({});
    const project::Project backup = *project_;
    auto ids = applyClipboard(project_->graph, clipboard, offset);
    if (!ids.ok()) {
        *project_ = backup;  // alles oder nichts
        return ids.error();
    }
    // Ein eingefügter Ausgangs-Node (Preset, Kopie) soll das Projekt nicht ohne Ausgang lassen: Gibt es noch keinen
    // Ausgang, wird er zum Ausgang. Hing der bisherige Ausgang an keinem Output (altes Projekt), speist er den
    // neuen, und der neue löst ihn ab. Ist der bisherige Ausgang schon ein Output, bleibt er es: Alle Outputs mit
    // Effekt laufen ohnehin parallel (graph::mergeOutputs), und eine Kopie ohne eigene Quelle würde sonst zum Ausgang
    // und das Bild dunkel werden (Duplizieren eines Outputs, ABSTUERZE_TODO.md Punkt 9).
    if (const std::optional<NodeId> output = pastedOutput(project_->graph, ids.value())) {
        const graph::NodeInstance* current = project_->target ? project_->graph.findNode(project_->target->node) : nullptr;
        if (current == nullptr) {
            project_->target = graph::PortRef{*output, "out"};
            editorChanged(EditorChange::Rebuild);
        } else if (current->typeId != "wh.output.canvas") {
            if (project_->graph.findInputConnection(*output, "source") == nullptr) {
                (void)project_->graph.connect(*project_->target, graph::PortRef{*output, "source"});
            }
            project_->target = graph::PortRef{*output, "out"};
            editorChanged(EditorChange::Rebuild);
        }
    }
    finishEdit(std::move(before), {}, true);
    modified_ = true;
    editorChanged(EditorChange::Graph);
    return ids;
}

}  // namespace whitehole::runtime
