// node_editor_edit.cpp: Änderungen am Graphen aus dem Node-Editor (Node anlegen, verbinden, löschen,
// verschieben) und das Ziehen von Kabeln.
//
// Warum eine eigene Datei: node_editor.cpp ist sonst über die 400-Zeilen-Grenze. Hier steht alles,
// was den Player ändert; Szene, Maus und Tastatur bleiben in node_editor.cpp.
#include "node_editor.hpp"

#include <QInputDialog>
#include <QLineEdit>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>
#include <vector>

#include "whitehole/graph/graph_model.hpp"
#include "whitehole/graph/graph_topology.hpp"

namespace whitehole::studio {

// --- Änderungen am Graphen ----------------------------------------------------------------------

std::optional<NodeId> NodeEditor::addNodeAt(const std::string& typeId, const QPointF& scenePos, const graph::DockPlan* plan,
                                         const std::vector<graph::NodeMove>* moves) {
    const Vec2 position{static_cast<float>(scenePos.x()), static_cast<float>(scenePos.y())};
    const auto id = plan != nullptr ? player_.addNodeDocked(typeId, position, *plan, moves != nullptr ? *moves : std::vector<graph::NodeMove>{}) : player_.addNode(typeId, position);
    if (!id.ok()) {
        fail(id.error().message);
        return std::nullopt;
    }
    // Issue #29: Nur der neue Node soll ausgewählt sein. Sonst blieben die bisherigen gewählt, und der nächste
    // Zug mit der Maus verschöbe sie alle mit. rebuild() merkt sich die Auswahl, also vorher leeren.
    scene_.clearSelection();
    rebuild();
    if (NodeItem* item = itemOf(id.value())) {
        item->setSelected(true);
    }
    Q_EMIT edited(true);
    return id.value();
}

bool NodeEditor::toggleBypass(NodeId id) {
    NodeItem* item = itemOf(id);
    if (item == nullptr || !item->canBypass()) {
        return false;
    }
    const auto r = player_.setNodeBypassed(id, !item->bypassed());
    if (!r.ok()) {
        fail(r.error().message);
        return false;
    }
    rebuild();
    Q_EMIT edited(true);
    return true;
}

bool NodeEditor::toggleBypassOfSelection() {
    std::vector<NodeId> ids;
    bool anyActive = false;
    for (QGraphicsItem* graphic : scene_.selectedItems()) {
        if (const auto* node = dynamic_cast<NodeItem*>(graphic); node != nullptr && node->canBypass()) {
            ids.push_back(node->nodeId());
            anyActive = anyActive || !node->bypassed();
        }
    }
    if (ids.empty()) {
        return false;
    }
    // Ist irgendeiner noch aktiv, werden alle überbrückt; sind alle überbrückt, werden alle eingeschaltet.
    const auto r = player_.setNodesBypassed(ids, anyActive);
    if (!r.ok()) {
        fail(r.error().message);
        return false;
    }
    rebuild();
    Q_EMIT edited(true);
    return true;
}

bool NodeEditor::renameNodeInteractive(NodeId id) {
    if (player_.project() == nullptr) {
        return false;
    }
    // Vorbefüllt mit dem eigenen Namen allein (nicht runtime::nodeDisplayName): die zeigt jetzt
    // "Automatikname (Eigener Name)" - das unverändert übernommen würde den Automatiknamen Stück für
    // Stück in den eigenen Namen hineinschreiben.
    const graph::NodeInstance* node = player_.project()->graph.findNode(id);
    const std::string& currentStd = node != nullptr ? node->label : std::string{};
    const QString current = QString::fromUtf8(currentStd.data(), static_cast<qsizetype>(currentStd.size()));
    bool accepted = false;
    const QString name =
        QInputDialog::getText(this, tr("Node umbenennen"), tr("Eigener Name (leer für den Standardnamen):"),
                              QLineEdit::Normal, current, &accepted)
            .trimmed();
    if (!accepted) {
        return false;
    }
    const auto r = player_.renameNode(id, name.toStdString());
    if (!r.ok()) {
        fail(r.error().message);
        return false;
    }
    rebuild();
    Q_EMIT edited(true);
    return true;
}

bool NodeEditor::connectPorts(const graph::PortRef& from, const graph::PortRef& to) {
    const auto id = player_.connect(from, to);
    if (!id.ok()) {
        fail(id.error().message);
        return false;
    }
    rebuild();
    Q_EMIT edited(true);
    return true;
}

bool NodeEditor::setTarget(const graph::PortRef& port) {
    const auto r = player_.setTarget(port);
    if (!r.ok()) {
        fail(r.error().message);
        return false;
    }
    rebuild();
    Q_EMIT edited(true);
    return true;
}

void NodeEditor::removeSelected() {
    std::vector<ConnectionId> connections;
    std::vector<NodeId> nodes;
    for (QGraphicsItem* item : scene_.selectedItems()) {
        if (auto* wire = dynamic_cast<WireItem*>(item)) {
            connections.push_back(wire->connectionId());
        } else if (auto* node = dynamic_cast<NodeItem*>(item)) {
            if (node->isGroupTile()) {  // Entf auf einer Kachel löscht die Gruppe samt ihren Nodes (Rückgängig holt sie zurück)
                const std::vector<NodeId> members = groupMembersOf(*node);
                nodes.insert(nodes.end(), members.begin(), members.end());
            } else {
                nodes.push_back(node->nodeId());
            }
        }
    }
    bool changed = false;
    std::string error;
    const auto targetBefore = player_.project()->target;
    for (const ConnectionId id : connections) {
        changed = player_.disconnect(id).ok() || changed;
    }
    for (const NodeId id : nodes) {
        const auto r = player_.removeNode(id);
        if (r.ok()) {
            changed = true;
        } else {
            error = r.error().message;
        }
    }
    if (changed) {
        rebuild();
        Q_EMIT edited(true);
        if (player_.project()->target != targetBefore) {
            Q_EMIT notice(player_.project()->target
                              ? QStringLiteral("Der gelöschte Node lieferte den Ausgang; der Ausgang sitzt jetzt am Node davor.")
                              : QStringLiteral("Kein Ausgang mehr: Rechtsklick auf einen Field-Ausgang, \"Als Ausgang setzen\"."));
        }
    }
    if (!error.empty()) {
        fail(error);
    }
}

void NodeEditor::commitMoves() {
    bool moved = false;
    for (const auto& [id, item] : nodes_) {
        if (item->takeMoved()) {
            const Vec2 position{static_cast<float>(item->pos().x()), static_cast<float>(item->pos().y())};
            moved = (item->isGroupTile() ? moveGroupTile(*item, position) : player_.moveNode(item->nodeId(), position).ok()) || moved;
        }
    }
    if (moved) {
        Q_EMIT edited(false);
    }
}

// --- Kabel ziehen -------------------------------------------------------------------------------

bool NodeEditor::beginWire(const QPointF& scenePos) {
    const Hit hit = portAt(scenePos);
    if (hit.node == nullptr) {
        return false;
    }
    wireNode_ = hit.node;
    wireSlot_ = *hit.port;
    tempWire_ = scene_.addPath(QPainterPath{}, QPen{portColor(wireSlot_.type), 2.5, Qt::DashLine});
    tempWire_->setZValue(10.0);
    moveWire(scenePos);
    // Nodes, zu denen ein Kabel einen Zyklus schließen würde, bleiben unmarkiert (Gruppenkacheln lassen wir aus,
    // der Graph lehnt ein solches Kabel beim Loslassen ohnehin ab).
    const std::vector<graph::Connection> noWires;
    const std::vector<graph::Connection>& wires = player_.project() != nullptr ? player_.project()->graph.connections() : noWires;
    const bool startable = !wireNode_->isGroupTile();
    for (QGraphicsItem* item : scene_.items()) {
        if (auto* node = dynamic_cast<NodeItem*>(item)) {
            const bool cyclic = startable && node != wireNode_ && !node->isGroupTile() &&
                                (wireSlot_.output ? graph::isReachable(wires, node->nodeId(), wireNode_->nodeId())
                                                  : graph::isReachable(wires, wireNode_->nodeId(), node->nodeId()));
            node->setWireFit(wireSlot_.type, wireSlot_.output, node == wireNode_, wireSlot_.key, cyclic);
        }
    }
    Q_EMIT wireDragBegan(static_cast<int>(wireSlot_.type), wireSlot_.output);
    return true;
}

void NodeEditor::moveWire(const QPointF& scenePos) {
    if (tempWire_ == nullptr || wireNode_ == nullptr) {
        return;
    }
    // Ring um den Port, der das Kabel hier annähme
    const Hit under = portAt(scenePos);
    NodeItem* hovered = under.node != nullptr && under.port->fit != WireFit::No && under.port->fit != WireFit::Off ? under.node : nullptr;
    if (wireHover_ != nullptr && wireHover_ != hovered) {
        wireHover_->setWireHover({});
    }
    if (hovered != nullptr) {
        hovered->setWireHover(under.port->key);
    }
    wireHover_ = hovered;
    const QPointF anchor = wireNode_->anchorScene(wireSlot_);
    tempWire_->setPath(wireSlot_.output ? WireItem::curve(anchor, scenePos) : WireItem::curve(scenePos, anchor));
}

void NodeEditor::cancelWire() {
    const bool dragged = tempWire_ != nullptr;
    if (tempWire_ != nullptr) {
        scene_.removeItem(tempWire_);
        delete tempWire_;
        tempWire_ = nullptr;
    }
    wireNode_ = nullptr;
    wireHover_ = nullptr;
    if (dragged) {
        for (QGraphicsItem* item : scene_.items()) {
            if (auto* node = dynamic_cast<NodeItem*>(item)) {
                node->clearWireFit();
            }
        }
        Q_EMIT wireDragEnded();
    }
}

bool NodeEditor::endWire(const QPointF& scenePos) {
    if (wireNode_ == nullptr) {
        return false;
    }
    NodeItem* startNode = wireNode_;
    const PortSlot start = wireSlot_;
    cancelWire();

    const Hit hit = portAt(scenePos);
    if (hit.node == nullptr || hit.node == startNode || hit.port->output == start.output) {
        return false;  // ins Leere oder auf einen unpassenden Port: abgebrochen, keine Meldung
    }
    const graph::PortRef a = startNode->portRef(start);
    const graph::PortRef b = hit.node->portRef(*hit.port);
    return start.output ? connectPorts(a, b) : connectPorts(b, a);
}

}  // namespace whitehole::studio
