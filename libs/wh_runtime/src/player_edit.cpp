// player_edit.cpp: Graph bearbeiten (Teil des Players, ausgelagert wegen der Dateigröße).
#include "whitehole/runtime/player.hpp"

#include "auto_count.hpp"

#include <variant>
#include <unordered_set>
#include <vector>

namespace whitehole::runtime {

namespace {

Error noProject() { return Error{ErrorCode::InvalidArgument, "Es ist kein Projekt geladen"}; }

/// Der Field-Ausgang, der in `node` hineinläuft (erste Verbindung in Reihenfolge des Graphen).
std::optional<graph::PortRef> upstreamFieldOutput(const graph::Graph& graph, NodeId node) {
    for (const graph::Connection& c : graph.connections()) {
        if (c.to.node != node || c.from.node == node) {
            continue;
        }
        const graph::NodeInstance* source = graph.findNode(c.from.node);
        const graph::NodeDescriptor* descriptor = source ? graph.registry().find(source->typeId) : nullptr;
        const graph::PortDescriptor* port = descriptor ? descriptor->findPort(c.from.portKey) : nullptr;
        if (port != nullptr && port->type == graph::PortType::Field) {
            return c.from;
        }
    }
    return std::nullopt;
}

/// Eine Verbindung, die nach dem Löschen eines Nodes zwischen seinen Nachbarn neu entsteht.
struct Bridge {
    graph::PortRef from;
    graph::PortRef to;
};

/// Was beim Löschen von `node` überbrückt wird: Für jeden Ausgang des Nodes mit Verbindungen sucht sich der Node
/// den ersten Eingang gleichen Typs, der belegt ist (echte Eingänge vor Modulationseingängen von Parametern). Dessen
/// Quelle wird mit allen Zielen des Ausgangs verbunden. So bleibt aus A -> X -> B nach dem Löschen von X ein A -> B.
std::vector<Bridge> bridgesAround(const graph::Graph& graph, NodeId node) {
    std::vector<Bridge> bridges;
    const graph::NodeInstance* instance = graph.findNode(node);
    const graph::NodeDescriptor* descriptor = instance != nullptr ? graph.registry().find(instance->typeId) : nullptr;
    if (descriptor == nullptr) {
        return bridges;
    }
    for (const graph::PortDescriptor& out : descriptor->ports) {
        if (out.direction != graph::PortDirection::Output) {
            continue;
        }
        std::vector<graph::PortRef> targets;
        for (const graph::Connection& c : graph.connections()) {
            if (c.from.node == node && c.from.portKey == out.key && c.to.node != node) {
                targets.push_back(c.to);
            }
        }
        if (targets.empty()) {
            continue;
        }
        const graph::Connection* chosen = nullptr;
        for (const bool modulation : {false, true}) {
            for (const graph::PortDescriptor& in : descriptor->ports) {
                if (chosen != nullptr || in.direction != graph::PortDirection::Input || in.type != out.type ||
                    (descriptor->findParameter(in.key) != nullptr) != modulation) {
                    continue;
                }
                const graph::Connection* incoming = graph.findInputConnection(node, in.key);
                if (incoming != nullptr && incoming->from.node != node) {
                    chosen = incoming;
                }
            }
        }
        if (chosen == nullptr) {
            continue;
        }
        for (const graph::PortRef& target : targets) {
            bridges.push_back(Bridge{chosen->from, target});
        }
    }
    return bridges;
}

}  // namespace

bool Player::targetIncomplete() const {
    if (!project_) {
        return false;
    }
    const graph::Graph& graph = activeGraph();
    const std::optional<graph::PortRef> target = live_ ? std::optional<graph::PortRef>{live_->target()} : project_->target;
    if (!target) {
        return false;
    }
    // Rückwärts vom Ausgang: jeder erreichte Node muss alle Pflicht-Eingänge belegt haben.
    std::vector<NodeId> open{target->node};
    std::unordered_set<std::uint64_t> seen;
    while (!open.empty()) {
        const NodeId id = open.back();
        open.pop_back();
        if (!seen.insert(id.value()).second) {
            continue;
        }
        const graph::NodeInstance* instance = graph.findNode(id);
        const graph::NodeDescriptor* descriptor = instance != nullptr ? graph.registry().find(instance->typeId) : nullptr;
        if (descriptor == nullptr) {
            continue;
        }
        for (const graph::PortDescriptor& port : descriptor->ports) {
            if (port.direction != graph::PortDirection::Input) {
                continue;
            }
            const graph::Connection* connection = graph.findInputConnection(id, port.key);
            if (connection == nullptr) {
                if (graph::isRequiredInput(port, graph.strictInputs())) {
                    return true;
                }
                continue;
            }
            open.push_back(connection->from.node);
        }
    }
    return false;
}

void Player::refreshCompleteness() {
    incomplete_ = targetIncomplete();
    applyOutputLevel();
}

void Player::applyOutputLevel() {
    if (session_) {
        session_->setOutputLevel(master_, blackout_ || incomplete_);
    }
}

Result<NodeId> Player::addNode(std::string_view typeId, Vec2 position) {
    if (!project_) {
        return noProject();
    }
    auto before = beginEdit({});
    const Result<NodeId> id = project_->graph.addNode(typeId, position);
    if (id.ok()) {
        // Eigene Standardwerte: Typ und Bereich prüft der Graph; Unpassendes bleibt beim Bibliothekswert.
        if (const NodeDefaults::Values* own = nodeDefaults_.valuesOf(std::string{typeId})) {
            for (const auto& [key, value] : *own) {
                (void)project_->graph.setParameter(id.value(), key, value);
            }
        }
    }
    if (id.ok() && typeId == "wh.output.canvas") {
        // Ein neuer Ausgangs-Node läuft parallel zu den anderen (Engine fasst alle unsichtbar zusammen, siehe
        // graph::mergeOutputs); es werden keine Kabel gesetzt. Ohne eigenen Effekt bleibt er dunkel.
        // Hing der bisherige Ausgang an keinem Output (altes Projekt), speist er den neuen: so bleibt das Bild erhalten.
        if (project_->target && project_->graph.findNode(project_->target->node)->typeId != "wh.output.canvas") {
            (void)project_->graph.connect(*project_->target, graph::PortRef{id.value(), "source"});
        }
        project_->target = graph::PortRef{id.value(), "out"};
        editorChanged(EditorChange::Rebuild);
    }
    finishEdit(std::move(before), {}, id.ok());
    if (id.ok()) {
        modified_ = true;
        editorChanged(EditorChange::Graph);
    }
    return id;
}

Result<void> Player::removeNode(NodeId node) {
    if (!project_) {
        return noProject();
    }
    // Liefert der Node den Ausgang, rückt der Ausgang auf den Node davor (den ersten Field-Eingang,
    // der belegt ist). Gibt es keinen, bleibt das Projekt ohne Ausgang; das Starten meldet es dann.
    const bool wasTarget = project_->target && project_->target->node == node;
    std::optional<graph::PortRef> upstream;
    if (wasTarget) {
        upstream = upstreamFieldOutput(project_->graph, node);
        if (!upstream && project_->graph.findNode(node)->typeId == "wh.output.canvas") {
            // Ein Output ohne Quelle: Der Ausgang geht auf einen anderen Output (sie laufen ja parallel).
            for (const graph::NodeInstance& other : project_->graph.nodes()) {
                if (other.id != node && other.typeId == "wh.output.canvas") {
                    upstream = graph::PortRef{other.id, "out"};
                }
            }
        }
    }
    // Aus A -> X -> B wird beim Löschen von X ein A -> B (siehe bridgesAround). Fehlschläge (Typ, Zyklus) sind kein Fehler.
    const std::vector<Bridge> bridges = bridgesAround(project_->graph, node);
    // Nodes, die der gelöschte Node gespeist hat: ihr Auto-Count (Color Ramp ...) folgt wie beim Trennen eines Kabels.
    std::vector<NodeId> consumers;
    for (const graph::Connection& c : project_->graph.connections()) {
        if (c.from.node == node) {
            consumers.push_back(c.to.node);
        }
    }
    auto before = beginEdit({});
    const Result<void> r = project_->graph.removeNode(node);
    if (r.ok()) {
        for (const Bridge& bridge : bridges) {
            (void)project_->graph.connect(bridge.from, bridge.to);
        }
        for (const NodeId consumer : consumers) {
            (void)syncAutoCount(project_->graph, consumer);
        }
    }
    if (r.ok() && wasTarget) {
        project_->target = upstream;
    }
    finishEdit(std::move(before), {}, r.ok());
    if (r.ok()) {
        modified_ = true;
        editorChanged(EditorChange::Graph);
        if (wasTarget) {
            editorChanged(EditorChange::Rebuild);  // das Ziel steckt in der Stage
        }
    }
    return r;
}

Result<ConnectionId> Player::connect(const graph::PortRef& from, const graph::PortRef& to) {
    if (!project_) {
        return noProject();
    }
    auto before = beginEdit({});
    graph::Graph& g = project_->graph;
    // Eine belegte Eingabe wird ersetzt. Die alte Verbindung merken wir uns, damit ein
    // Fehlschlag (Typ, Zyklus) nichts zerstört.
    std::optional<graph::Connection> previous;
    if (const graph::Connection* existing = g.findInputConnection(to.node, to.portKey)) {
        previous = *existing;
        (void)g.disconnect(existing->id);
    }
    Result<ConnectionId> id = g.connect(from, to);
    if (!id.ok()) {
        if (previous) {
            (void)g.connect(previous->from, previous->to);
        }
        return id;
    }
    (void)syncAutoCount(g, to.node);
    finishEdit(std::move(before), {}, true);
    modified_ = true;
    editorChanged(EditorChange::Graph);
    return id;
}

Result<void> Player::disconnect(ConnectionId connection) {
    if (!project_) {
        return noProject();
    }
    auto before = beginEdit({});
    const graph::Connection* old = project_->graph.findConnection(connection);
    const NodeId target = old != nullptr ? old->to.node : NodeId{};
    const Result<void> r = project_->graph.disconnect(connection);
    if (r.ok() && target.value() != 0) {
        (void)syncAutoCount(project_->graph, target);
    }
    finishEdit(std::move(before), {}, r.ok());
    if (r.ok()) {
        modified_ = true;
        editorChanged(EditorChange::Graph);
    }
    return r;
}

Result<void> Player::setConnectionScale(ConnectionId connection, double scale, double offset) {
    if (!project_) {
        return noProject();
    }
    auto before = beginEdit("scale:" + std::to_string(connection.value()));
    const Result<void> r = project_->graph.setConnectionScale(connection, scale, offset);
    finishEdit(std::move(before), "scale:" + std::to_string(connection.value()), r.ok());
    if (r.ok()) {
        modified_ = true;
        editorChanged(EditorChange::Graph);
    }
    return r;
}

Result<void> Player::moveNode(NodeId node, Vec2 position) {
    if (!project_) {
        return noProject();
    }
    const std::string editKey = "move:" + std::to_string(node.value());
    auto before = beginEdit(editKey);
    const Result<void> r = project_->graph.setPosition(node, position);
    finishEdit(std::move(before), editKey, r.ok());
    if (r.ok()) {
        modified_ = true;
    }
    return r;
}

Result<void> Player::renameNode(NodeId node, std::string label) {
    if (!project_) {
        return noProject();
    }
    const std::string editKey = "label:" + std::to_string(node.value());
    auto before = beginEdit(editKey);
    const Result<void> r = project_->graph.setLabel(node, std::move(label));
    finishEdit(std::move(before), editKey, r.ok());
    if (r.ok()) {
        modified_ = true;
    }
    return r;
}

namespace {

/// Ein Output hat keine Überbrückung, sondern den Parameter "active": "überbrückt" heißt dort "aus".
bool isBypassed(const graph::NodeInstance& node) {
    if (node.typeId == "wh.output.canvas") {
        const auto it = node.parameters.find("active");
        const auto* flag = it == node.parameters.end() ? nullptr : std::get_if<bool>(&it->second);
        return flag != nullptr && !*flag;
    }
    return node.bypassed;
}

}  // namespace

Result<void> Player::setNodeBypassed(NodeId node, bool bypassed) {
    return setNodesBypassed({node}, bypassed);
}

Result<void> Player::setNodesBypassed(const std::vector<NodeId>& nodes, bool bypassed) {
    if (!project_) {
        return noProject();
    }
    bool changes = false;
    for (const NodeId id : nodes) {
        const graph::NodeInstance* instance = project_->graph.findNode(id);
        if (instance == nullptr) {
            return Error{ErrorCode::NotFound, "Node existiert nicht"};
        }
        changes = changes || isBypassed(*instance) != bypassed;
    }
    if (!changes) {
        return {};
    }
    const project::Project backup = *project_;
    auto before = beginEdit({});
    for (const NodeId id : nodes) {
        const graph::NodeInstance* instance = project_->graph.findNode(id);
        const Result<void> r = instance->typeId == "wh.output.canvas"
                                   ? project_->graph.setParameter(id, "active", !bypassed)
                                   : project_->graph.setBypassed(id, bypassed);
        if (!r.ok()) {
            *project_ = backup;  // alles oder nichts
            return r;
        }
    }
    finishEdit(std::move(before), {}, true);
    modified_ = true;
    editorChanged(EditorChange::Graph);
    return {};
}

Result<void> Player::setTarget(const graph::PortRef& port) {
    if (!project_) {
        return noProject();
    }
    const graph::NodeInstance* instance = project_->graph.findNode(port.node);
    if (instance == nullptr) {
        return Error{ErrorCode::NotFound, "Node existiert nicht"};
    }
    const graph::NodeDescriptor* descriptor = project_->graph.registry().find(instance->typeId);
    const graph::PortDescriptor* found = descriptor ? descriptor->findPort(port.portKey) : nullptr;
    if (found == nullptr) {
        return Error{ErrorCode::NotFound, "Port existiert nicht: " + port.portKey};
    }
    if (found->direction != graph::PortDirection::Output || found->type != graph::PortType::Field) {
        return Error{ErrorCode::IncompatiblePorts, "Als Ausgang taugt nur ein Field-Ausgang"};
    }
    if (project_->target && *project_->target == port) {
        return {};
    }
    auto before = beginEdit({});
    project_->target = port;
    finishEdit(std::move(before), {}, true);
    editorChanged(EditorChange::Rebuild);
    modified_ = true;
    return {};
}

DmxUsage Player::dmxUsage() const { return project_ ? findDmxUsage(project_->graph) : DmxUsage{}; }

AudioUsage Player::audioUsage() const { return project_ ? findAudioUsage(project_->graph) : AudioUsage{}; }

std::optional<DmxOutputOccupant> Player::dmxOutputOccupantAt(output::Protocol protocol, std::uint32_t universe,
                                                               std::uint32_t channel) const {
    if (!project_) {
        return std::nullopt;
    }
    return findDmxOutputOccupant(project_->layout, project_->patches, project_->dmxPatches, protocol, universe, channel);
}

std::optional<DmxInputListener> Player::dmxListenerAt(input::DmxProtocol protocol, std::uint32_t universe,
                                                        std::uint32_t channel) const {
    if (project_) {
        if (auto node = findDmxListenerInGraph(project_->graph, protocol, universe, channel)) {
            return node;
        }
    }
    if (masterDmx_ && masterDmx_->protocol == protocol && masterDmx_->universe == universe && masterDmx_->channel == channel) {
        return DmxInputListener{DmxInputListener::Kind::Master, "Master-Helligkeit", masterDmx_->channel, 1};
    }
    if (liveDmx_ && liveDmx_->protocol == protocol && liveDmx_->universe == universe) {
        if (liveDmx_->selectChannel == channel) {
            return DmxInputListener{DmxInputListener::Kind::LiveSelect, "Live-Look-Auswahl", liveDmx_->selectChannel, 1};
        }
        if (liveDmx_->fadeChannel != 0 && liveDmx_->fadeChannel == channel) {
            return DmxInputListener{DmxInputListener::Kind::LiveFade, "Live-Überblendzeit", liveDmx_->fadeChannel, 1};
        }
    }
    return std::nullopt;
}

std::vector<DmxValueNodeRef> Player::dmxValueNodes() const {
    if (!project_) {
        return {};
    }
    // Zuerst der gerade im Editor offene Graph (lookIndex bleibt nullopt), danach jeder gespeicherte Look -
    // ein Look ist selbst dann ein Treffer, wenn er gerade nicht im Editor geladen ist (siehe Kommentar an
    // DmxValueNodeRef::lookIndex).
    std::vector<DmxValueNodeRef> result = findDmxValueNodes(project_->graph);
    for (std::size_t i = 0; i < project_->looks.size(); ++i) {
        std::vector<DmxValueNodeRef> fromLook = findDmxValueNodes(project_->looks[i].graph);
        for (DmxValueNodeRef& ref : fromLook) {
            ref.lookIndex = i;
            ref.label += " (Look: " + project_->looks[i].name + ")";
        }
        result.insert(result.end(), fromLook.begin(), fromLook.end());
    }
    return result;
}

Result<graph::ParameterValue> Player::setLookNodeParameter(std::size_t lookIndex, NodeId node, const std::string& key,
                                                            graph::ParameterValue value) {
    if (!project_) {
        return noProject();
    }
    if (lookIndex >= project_->looks.size()) {
        return Error{ErrorCode::InvalidArgument, "Kein Look mit diesem Index"};
    }
    graph::Graph& lookGraph = project_->looks[lookIndex].graph;
    const Result<void> set = lookGraph.setParameter(node, key, std::move(value));
    if (!set.ok()) {
        return set.error();
    }
    modified_ = true;
    return lookGraph.findNode(node)->parameters.at(key);
}

std::vector<DmxOutputValueNodeRef> Player::dmxOutputValueNodes() const {
    if (!project_) {
        return {};
    }
    // Dasselbe Muster wie dmxValueNodes(): erst der gerade offene Graph, dann jeder gespeicherte Look.
    std::vector<DmxOutputValueNodeRef> result = findDmxOutputValueNodes(project_->graph);
    for (std::size_t i = 0; i < project_->looks.size(); ++i) {
        std::vector<DmxOutputValueNodeRef> fromLook = findDmxOutputValueNodes(project_->looks[i].graph);
        for (DmxOutputValueNodeRef& ref : fromLook) {
            ref.lookIndex = i;
            ref.label += " (Look: " + project_->looks[i].name + ")";
        }
        result.insert(result.end(), fromLook.begin(), fromLook.end());
    }
    return result;
}

}  // namespace whitehole::runtime
