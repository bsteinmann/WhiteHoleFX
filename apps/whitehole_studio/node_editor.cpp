// node_editor.cpp: Szene aufbauen, Maus und Tastatur.
#include "node_editor.hpp"

#include <variant>
#include <QCursor>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMouseEvent>
#include <QScrollBar>
#include <QToolTip>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

#include "node_info.hpp"
#include "whitehole/runtime/node_display_name.hpp"

namespace whitehole::studio {

namespace {

QString fromStd(const std::string& text) { return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())); }

}  // namespace

NodeEditor::NodeEditor(runtime::Player& player, QWidget* parent) : QGraphicsView{parent}, player_{player} {
    loadLiveSetting();
    setScene(&scene_);
    setRenderHint(QPainter::Antialiasing);
    setBackgroundBrush(QColor{30, 31, 36});
    setDragMode(QGraphicsView::RubberBandDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setFocusPolicy(Qt::StrongFocus);
    setAcceptDrops(true);  // Node-Typen aus der Palette
    connect(&scene_, &QGraphicsScene::selectionChanged, this, [this]() {
        if (!rebuilding_) {
            Q_EMIT selectionChanged();
        }
    });
}

NodeEditor::~NodeEditor() {
    // Die Szene löscht ihre Items beim Abbau und meldet dabei eine geänderte Auswahl. Dann darf
    // niemand mehr nachfragen (die Zeiger in nodes_ hängen sonst im Leeren).
    scene_.disconnect(this);
    nodes_.clear();
    wires_.clear();
}

void NodeEditor::reset() {
    // Neues Projekt: nichts ist ausgewählt (gleiche Node-Nummern wären sonst ein Zufallstreffer).
    // Beim Neuaufbau ändert sich der Szenenbereich (Rand um die Nodes). Damit der Sichtbereich dabei nicht wandert (unter
    // Windows verschwanden nach dem Ablegen aus der Palette alle Nodes aus dem Bild), merken wir uns die Mitte und
    // stellen sie danach wieder ein.
    const QPointF viewCenter = mapToScene(viewport()->rect().center());
    rebuilding_ = true;
    buildScene();
    centerOn(viewCenter);
    rebuilding_ = false;
    fitPending_ = true;
    showAll();
}

void NodeEditor::rebuild() {
    // Die Szene entsteht bei jeder Änderung neu; die Auswahl soll das überleben, ohne dass die
    // Oberfläche dabei ein Auswahlsignal sieht.
    std::vector<std::uint64_t> selected;
    for (const auto& [id, item] : nodes_) {
        if (item->isSelected()) {
            selected.push_back(id);
        }
    }
    // Die Ansicht bleibt: Der Szenenbereich ändert sich mit den Nodes, und das darf den Sichtbereich nicht verschieben.
    const QPointF viewCenter = mapToScene(viewport()->rect().center());
    rebuilding_ = true;
    buildScene();
    for (const std::uint64_t id : selected) {
        if (const auto it = nodes_.find(id); it != nodes_.end()) {
            it->second->setSelected(true);
        }
    }
    centerOn(viewCenter);
    rebuilding_ = false;
}

std::optional<NodeId> NodeEditor::selectedNode() const {
    std::optional<NodeId> found;
    for (const auto& [id, item] : nodes_) {
        if (item->isSelected()) {
            if (found) {
                return std::nullopt;
            }
            found = item->nodeId();
        }
    }
    return found;
}

bool NodeEditor::selectNode(NodeId id) {
    NodeItem* target = itemOf(id);
    if (target == nullptr) {
        return false;
    }
    scene_.clearSelection();
    target->setSelected(true);
    return true;
}

void NodeEditor::buildScene() {
    // Erst die Zeiger vergessen, dann die Szene leeren: clear() löscht alle Items.
    wires_.clear();
    nodes_.clear();
    tiles_.clear();
    frames_.clear();
    tileCount_ = 0;
    tempWire_ = nullptr;
    wireNode_ = nullptr;
    wireHover_ = nullptr;
    dockWire_ = nullptr;
    dockNode_ = nullptr;
    dockLines_.clear();
    scene_.clear();

    const project::Project* project = player_.project();
    if (project == nullptr) {
        return;
    }
    const graph::Graph& g = project->graph;

    // Eigener Name oder Typ+Nummer, dieselbe Berechnung wie im Dock "Parameter" (Player::nodes).
    const auto names = runtime::nodeDisplayNames(g);
    for (const graph::NodeInstance& node : g.nodes()) {
        const graph::NodeDescriptor* descriptor = g.registry().find(node.typeId);
        if (descriptor == nullptr) {
            continue;
        }
        if (const graph::NodeGroup* group = g.groupOf(node.id); group != nullptr && group->collapsed) {
            continue;  // zugeklappt: die Kachel steht für den Node (buildGroupItems)
        }
        const auto nameIt = names.find(node.id.value());
        const QString title = fromStd(nameIt != names.end() ? nameIt->second : descriptor->displayName);
        auto* item = new NodeItem{node.id, *descriptor, title};
        const auto active = node.parameters.find("active");
        const bool isOff = item->isPowerSwitch() && active != node.parameters.end() &&
                           std::holds_alternative<bool>(active->second) && !std::get<bool>(active->second);
        item->setBypassed(node.bypassed || isOff);
        item->setInfo(nodeInfoText(node.typeId));
        item->setPos(static_cast<qreal>(node.position.x), static_cast<qreal>(node.position.y));
        scene_.addItem(item);
        item->setMoveCallback([this](NodeItem& moved) { onItemMoved(moved); });
        nodes_.emplace(node.id.value(), item);
    }
    buildGroupItems();
    if (project->target) {
        if (NodeItem* item = itemOf(project->target->node)) {
            item->setTargetKey(project->target->portKey);
        }
    }
    for (const graph::Connection& c : g.connections()) {
        const Endpoint source = endpointOf(c.from);
        const Endpoint sink = endpointOf(c.to);
        const PortSlot* port = source.item != nullptr ? source.item->findPort(source.key) : nullptr;
        if (source.item == nullptr || sink.item == nullptr || source.item == sink.item || port == nullptr) {
            continue;  // Kabel im Inneren einer zugeklappten Gruppe zeigt das Bild nicht
        }
        auto* wire = new WireItem{c.id, source.item, source.key, sink.item, sink.key, port->type};
        scene_.addItem(wire);
        wires_.push_back(wire);
    }
    const QRectF content = scene_.itemsBoundingRect();
    scene_.setSceneRect(content.adjusted(-1500, -1500, 1500, 1500));
}

void NodeEditor::showAll() {
    // Während des Umbaus von Fenstern kann die Fläche kurz fast leer sein; ein Einpassen darauf ergäbe Maßstab null.
    if (viewport()->width() < 40 || viewport()->height() < 40) {
        return;
    }
    QRectF content;
    for (const auto& [id, item] : nodes_) {
        content = content.united(item->sceneBoundingRect());
    }
    fitArea_ = maximumViewportSize();
    ++fitCount_;
    resetTransform();
    if (content.isNull()) {
        return;
    }
    content.adjust(-40, -40, 40, 40);
    fitInView(content, Qt::KeepAspectRatio);
    if (transform().m11() > 1.0) {
        resetTransform();
        centerOn(content.center());
    }
}

NodeItem* NodeEditor::itemOf(NodeId id) const {
    if (const auto tile = tiles_.find(id.value()); tile != tiles_.end()) {
        return tile->second;  // Mitglied einer zugeklappten Gruppe: im Bild steht die Kachel
    }
    const auto it = nodes_.find(id.value());
    return it == nodes_.end() ? nullptr : it->second;
}

NodeEditor::Hit NodeEditor::portAt(const QPointF& scenePos) const {
    for (QGraphicsItem* item : scene_.items(scenePos)) {
        if (auto* node = dynamic_cast<NodeItem*>(item)) {
            if (const PortSlot* port = node->portAt(scenePos)) {
                return {node, port};
            }
        }
    }
    return {};
}

NodeItem* NodeEditor::nodeAt(const QPointF& scenePos) const {
    for (QGraphicsItem* item : scene_.items(scenePos)) {
        if (auto* node = dynamic_cast<NodeItem*>(item)) {
            return node;
        }
    }
    return nullptr;
}

WireItem* NodeEditor::wireAt(const QPointF& scenePos) const {
    for (QGraphicsItem* item : scene_.items(scenePos)) {
        if (auto* wire = dynamic_cast<WireItem*>(item)) {
            return wire;
        }
    }
    return nullptr;
}

void NodeEditor::fail(const std::string& message) { Q_EMIT failed(fromStd(message)); }

// --- Maus, Tastatur -----------------------------------------------------------------------------

void NodeEditor::mousePressEvent(QMouseEvent* event) {
    fitPending_ = false;
    if (event->button() == Qt::MiddleButton) {
        panning_ = true;
        panLast_ = event->position().toPoint();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton) {
        // Schalter im Kopf eines Field-Nodes: überbrücken statt ziehen
        NodeItem* node = nodeAt(mapToScene(event->position().toPoint()));
        if (node != nullptr && node->infoButtonAt(mapToScene(event->position().toPoint()))) {
            // Info-Zeichen: den Tooltip gleich zeigen, statt zu warten
            QToolTip::showText(event->globalPosition().toPoint(), node->title() + QStringLiteral("\n\n") + node->info(), this);
            event->accept();
            return;
        }
        if (node != nullptr && node->bypassButtonAt(mapToScene(event->position().toPoint()))) {
            toggleBypass(node->nodeId());
            event->accept();
            return;
        }
    }
    if (event->button() == Qt::LeftButton && beginWire(mapToScene(event->position().toPoint()))) {
        event->accept();
        return;
    }
    nodeDragging_ = event->button() == Qt::LeftButton && nodeAt(mapToScene(event->position().toPoint())) != nullptr;
    QGraphicsView::mousePressEvent(event);
}

void NodeEditor::mouseMoveEvent(QMouseEvent* event) {
    if (panning_) {
        const QPoint now = event->position().toPoint();
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - (now.x() - panLast_.x()));
        verticalScrollBar()->setValue(verticalScrollBar()->value() - (now.y() - panLast_.y()));
        panLast_ = now;
        event->accept();
        return;
    }
    if (wireNode_ != nullptr) {
        moveWire(mapToScene(event->position().toPoint()));
        event->accept();
        return;
    }
    QGraphicsView::mouseMoveEvent(event);
    if (nodeDragging_ && (event->buttons() & Qt::LeftButton) != 0) {
        const bool over = overDeleteZone(event->globalPosition().toPoint());
        if (over != overZone_) {
            overZone_ = over;
            Q_EMIT deleteZoneHover(over);
        }
    }
}

void NodeEditor::mouseReleaseEvent(QMouseEvent* event) {
    if (panning_ && event->button() == Qt::MiddleButton) {
        panning_ = false;
        unsetCursor();
        event->accept();
        return;
    }
    if (wireNode_ != nullptr && event->button() == Qt::LeftButton) {
        endWire(mapToScene(event->position().toPoint()));
        event->accept();
        return;
    }
    const bool dropOnZone = nodeDragging_ && event->button() == Qt::LeftButton && overDeleteZone(event->globalPosition().toPoint());
    if (event->button() == Qt::LeftButton) {
        nodeDragging_ = false;
        if (overZone_) {
            overZone_ = false;
            Q_EMIT deleteZoneHover(false);
        }
    }
    QGraphicsView::mouseReleaseEvent(event);
    if (dropOnZone && !scene_.selectedItems().isEmpty()) {
        removeSelected();  // wie Entf; mit Strg+Z zurückzuholen
        return;
    }
    commitMoves();
}

void NodeEditor::wheelEvent(QWheelEvent* event) {
    fitPending_ = false;
    zoomBy(std::pow(1.0015, event->angleDelta().y()));
    event->accept();
}

void NodeEditor::zoomBy(double factor) {
    // Früher wurde der Schritt ganz verworfen, wenn das Ergebnis außerhalb von 0,25..3 lag. Stand die Ansicht
    // schon außerhalb (Fit bei vielen Nodes ergibt unter 0,25), ging dadurch weder rein noch raus.
    const double current = transform().m11();
    const double target = std::clamp(current * factor, std::min(0.25, current), std::max(3.0, current));
    if (target != current && current > 0.0) {
        scale(target / current, target / current);
    }
}

void NodeEditor::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        removeSelected();
        event->accept();
        return;
    }
    if (event->matches(QKeySequence::Copy)) {
        copySelection();
        event->accept();
        return;
    }
    if (event->matches(QKeySequence::Paste)) {
        paste();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Space && event->modifiers() == Qt::ControlModifier) {
        const QPoint local = viewport()->mapFromGlobal(QCursor::pos());
        showSearch(mapToScene(viewport()->rect().contains(local) ? local : viewport()->rect().center()));
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_G && event->modifiers() == Qt::ControlModifier) {
        groupSelection();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_D && event->modifiers() == Qt::ControlModifier) {
        duplicateSelection();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_B && event->modifiers() == Qt::NoModifier) {
        toggleBypassOfSelection();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_F && event->modifiers() == Qt::NoModifier) {
        showAll();
        event->accept();
        return;
    }
    QGraphicsView::keyPressEvent(event);
}

void NodeEditor::resizeEvent(QResizeEvent* event) {
    QGraphicsView::resizeEvent(event);
    // Solange niemand die Ansicht angefasst hat, folgt sie der Fenstergröße - aber nur, wenn sich die verfügbare Fläche
    // ändert. Blendet Qt nach dem Einpassen einen Scrollbalken ein oder aus, ändert das nur den Viewport, nicht
    // maximumViewportSize(). Sonst schaukeln sich Einpassen und Scrollbalken gegenseitig auf und der Hauptthread kommt
    // aus der Ereigniswarteschlange nicht mehr heraus (Stillstand 24.11., Beispiel techno, bei einer bestimmten Fenstergröße).
    if (fitPending_ && maximumViewportSize() != fitArea_) {
        showAll();
    }
}

}  // namespace whitehole::studio
