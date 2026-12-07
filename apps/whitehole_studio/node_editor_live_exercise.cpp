// node_editor_live_exercise.cpp: Rauchtest der Live-Anzeige für die CI (--exercise).
//
// Setzt Werte von Hand an einen Ausgang (ohne laufende Wiedergabe), prüft, dass das Kabel folgt, die Spitze
// stehen bleibt, alle drei Zeichenarten malen und das Aufräumen alles zurücknimmt; danach der Anzeigestreifen
// der Audio-Nodes (exerciseMonitor) und die Zahlen an Aus- und Eingängen (exerciseLiveNumbers).
#include <QFont>
#include <QFontMetrics>
#include <QGraphicsScene>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>

#include <chrono>
#include <cmath>
#include <thread>

#include "node_editor.hpp"

namespace whitehole::studio {

QString NodeEditor::exerciseLive() {
    WireItem* wire = wires_.empty() ? nullptr : wires_.front();
    if (wire == nullptr) {
        return QStringLiteral("Live-Anzeige: kein Kabel zum Prüfen");
    }
    NodeItem* source = nullptr;
    for (const auto& entry : nodes_) {
        if (entry.second == wire->fromNode()) {
            source = entry.second;
        }
    }
    if (source == nullptr) {
        return QStringLiteral("Live-Anzeige: Ursprung des Kabels nicht gefunden");
    }
    const std::string key = wire->fromKey();
    const auto render = [this]() {
        QImage image{480, 320, QImage::Format_ARGB32};
        image.fill(Qt::black);
        QPainter painter{&image};
        scene_.render(&painter, QRectF{0, 0, 480, 320}, scene_.itemsBoundingRect());
        return image;
    };
    clearLive();
    const QImage plain = render();
    if (wire->liveLevel() >= 0.0F || source->liveLevel(key) >= 0.0F) {
        return QStringLiteral("Live-Anzeige: ohne Werte darf nichts leuchten");
    }

    LiveDisplay level;
    level.kind = LiveDisplay::Kind::Level;
    level.level = 0.8F;
    source->setLive(key, level);
    wire->syncLive();
    if (std::abs(wire->liveLevel() - 0.8F) > 0.01F) {
        return QStringLiteral("Live-Anzeige: Kabel folgt dem Pegel nicht (%1)").arg(static_cast<double>(wire->liveLevel()));
    }
    const QImage withBar = render();
    if (withBar == plain) {
        return QStringLiteral("Live-Anzeige: Balken und Kabel ändern das Bild nicht");
    }
    // Spitze bleibt kurz stehen: nach Pegel 0 liegt der Wert noch zwischen 0 und 0,8.
    level.level = 0.0F;
    source->setLive(key, level);
    wire->syncLive();
    if (wire->liveLevel() < 0.5F || wire->liveLevel() > 0.79F) {
        return QStringLiteral("Live-Anzeige: Spitze fällt falsch ab (%1)").arg(static_cast<double>(wire->liveLevel()));
    }

    LiveDisplay bars;
    bars.kind = LiveDisplay::Kind::Bars;
    for (std::size_t i = 0; i < bars.bars.size(); ++i) {
        bars.bars[i] = static_cast<float>(i) / static_cast<float>(bars.bars.size());
    }
    bars.level = 0.97F;
    source->setLive(key, bars);
    wire->syncLive();
    if (wire->liveLevel() < 0.9F) {
        return QStringLiteral("Live-Anzeige: Spektrum färbt das Kabel nicht (%1)").arg(static_cast<double>(wire->liveLevel()));
    }
    LiveDisplay color;
    color.kind = LiveDisplay::Kind::Color;
    color.color = QColor{255, 80, 20};
    color.level = 1.0F;
    source->setLive(key, color);
    wire->syncLive();
    if (render() == plain) {
        return QStringLiteral("Live-Anzeige: Farbe malt nichts");
    }

    refreshLive();  // ohne laufende Wiedergabe (oder mit echten Werten): darf nicht abstürzen
    liveShown_ = true;
    clearLive();
    if (wire->liveLevel() >= 0.0F || source->liveLevel(key) >= 0.0F) {
        return QStringLiteral("Live-Anzeige: Aufräumen lässt Reste stehen");
    }
    if (render() != plain) {
        return QStringLiteral("Live-Anzeige: nach dem Aufräumen sieht das Bild anders aus");
    }
    const QString monitor = exerciseMonitor();
    if (!monitor.isEmpty()) {
        return monitor;
    }
    const QString numbers = exerciseLiveNumbers();
    return numbers.isEmpty() ? exerciseWireFit() : numbers;
}

/// Zahlen neben den Ports: Schreibweise je Typ, Weitergabe des Werts ans Ende des Kabels (Eingang), Aufräumen,
/// gebremste Kommazahlen und tatsächliches Zeichnen (eigene kleine Nodes mit einbuchstabigen Namen: der Platz neben dem
/// Namen hängt von der Schrift ab, und die ist offscreen unter Windows ungewöhnlich breit).
QString NodeEditor::exerciseLiveNumbers() {
    using Style = LiveDisplay::Style;
    const auto fails = [](const QString& what) { return QStringLiteral("Live-Zahlen: ") + what; };
    if (formatLiveNumber(7.0, Style::Integer) != QStringLiteral("7") ||
        formatLiveNumber(7.6, Style::Integer) != QStringLiteral("8") ||
        formatLiveNumber(2.0, Style::Boolean) != QStringLiteral("1") ||
        formatLiveNumber(0.0, Style::Boolean) != QStringLiteral("0") ||
        formatLiveNumber(0.5, Style::Scalar) != QStringLiteral("0.50") ||
        formatLiveNumber(-0.25, Style::Scalar) != QStringLiteral("-0.25") ||
        formatLiveNumber(123.456, Style::Scalar) != QStringLiteral("123.5") ||
        formatLiveNumber(1234.6, Style::Scalar) != QStringLiteral("1235") || !formatLiveNumber(1.0, Style::None).isEmpty()) {
        return fails(QStringLiteral("Schreibweise stimmt nicht"));
    }

    clearLive();
    WireItem* wire = wires_.empty() ? nullptr : wires_.front();
    NodeItem* source = nullptr;
    for (const auto& entry : nodes_) {
        if (wire != nullptr && entry.second == wire->fromNode()) {
            source = entry.second;
        }
    }
    if (wire != nullptr && source != nullptr) {
        NodeItem* target = wire->targetNode();
        const std::string key = wire->fromKey();
        const std::string inKey = wire->toKey();
        LiveDisplay count;
        count.kind = LiveDisplay::Kind::Level;
        count.style = Style::Integer;
        count.number = 42.0;
        count.level = 0.5F;
        source->setLive(key, count);
        feedLiveInputs();
        if (source->liveText(key) != QStringLiteral("42") || target->liveText(inKey) != QStringLiteral("42")) {
            return fails(QStringLiteral("der Wert kommt nicht am Eingang am Ende des Kabels an"));
        }
        source->setLive(key, LiveDisplay{});
        feedLiveInputs();
        if (!target->liveText(inKey).isEmpty() || target->liveLevel(inKey) >= 0.0F) {
            return fails(QStringLiteral("der Eingang behält den Wert, obwohl der Ausgang nichts mehr liefert"));
        }

        // Kommazahlen erneuern sich nur ein paar Mal je Sekunde: ein Wert gleich nach dem ersten bleibt aus, später gilt er.
        LiveDisplay scalar;
        scalar.kind = LiveDisplay::Kind::Level;
        scalar.style = Style::Scalar;
        scalar.number = 0.25;
        source->setLive(key, scalar);
        scalar.number = 0.75;
        source->setLive(key, scalar);
        if (source->liveText(key) != QStringLiteral("0.25")) {
            return fails(QStringLiteral("Kommazahl wird nicht gebremst (") + source->liveText(key) + QLatin1Char(')'));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{150});
        source->setLive(key, scalar);
        if (source->liveText(key) != QStringLiteral("0.75")) {
            return fails(QStringLiteral("Kommazahl erneuert sich nach der Pause nicht (") + source->liveText(key) + QLatin1Char(')'));
        }
        liveShown_ = true;  // von Hand gesetzte Werte: clearLive() räumt nur auf, wenn der Editor Live-Werte zeigt
        clearLive();
        if (!source->liveText(key).isEmpty() || wire->liveLevel() >= 0.0F) {
            return fails(QStringLiteral("Aufräumen lässt Reste stehen"));
        }
    }

    // Zeichnen: ein Node mit kurzen Namen; mit Zahl sieht das Bild anders aus als ohne, am Ein- wie am Ausgang.
    graph::NodeDescriptor desc;
    desc.typeId = "test.live";
    // Einbuchstabige Namen: Die Zahl bleibt weg, wenn neben dem Namen kein Platz ist, und die Ersatzschrift von Qt
    // unter Windows (offscreen, ohne Systemschriften) ist so breit, dass schon "Count" (60 px) keinen Platz mehr lässt.
    desc.ports = {graph::PortDescriptor{"in", "I", graph::PortType::Integer, graph::PortDirection::Input, false},
                  graph::PortDescriptor{"count", "N", graph::PortType::Integer, graph::PortDirection::Output, false}};
    NodeItem item{NodeId{1}, desc, QStringLiteral("Test")};
    const auto render = [&] {
        QImage image{220, 120, QImage::Format_ARGB32};
        image.fill(Qt::black);
        QPainter painter{&image};
        QGraphicsScene scene;
        scene.addItem(&item);
        scene.render(&painter, QRectF{0, 0, 220, 120}, item.sceneBoundingRect());
        scene.removeItem(&item);
        return image;
    };
    const QImage plain = render();
    for (const char* port : {"count", "in"}) {
        LiveDisplay bar;
        bar.kind = LiveDisplay::Kind::Level;
        bar.level = 0.5F;
        item.setLive(port, bar);
        const QImage barOnly = render();
        bar.style = Style::Integer;
        bar.number = 12.0;
        item.setLive(port, bar);
        if (render() == barOnly) {
            // Maße der Schrift mitmelden: Ob die Zahl neben den Namen passt, hängt davon ab (offscreen unter Windows
            // war die Meldung bisher das Einzige, was man von einem Fehlschlag sah).
            const QFont base = QGuiApplication::font();
            QFont small = base;
            small.setPixelSize(9);
            return fails(QStringLiteral("die Zahl am Port \"%1\" wird nicht gezeichnet (Schrift %2 %3 pt, \"N\" %4 px, "
                                        "\"12\" bei 9 px %5 px, Node %6 x %7, Text \"%8\")")
                             .arg(QString::fromLatin1(port), base.family())
                             .arg(base.pointSizeF())
                             .arg(QFontMetrics{base}.horizontalAdvance(QStringLiteral("N")))
                             .arg(QFontMetrics{small}.horizontalAdvance(QStringLiteral("12")))
                             .arg(item.size().width())
                             .arg(item.size().height())
                             .arg(item.liveText(port)));
        }
        item.clearLive();
    }
    return render() == plain ? QString{} : fails(QStringLiteral("nach dem Aufräumen sieht das Bild anders aus"));
}

/// Kabel ziehen: passende Ports bleiben hell, Umwandlungen sind dezenter, unpassende dunkel, Aufräumen nimmt alles zurück.
QString NodeEditor::exerciseWireFit() {
    using graph::PortDescriptor;
    using graph::PortDirection;
    using graph::PortType;
    graph::NodeDescriptor start;
    start.typeId = "test.start";
    start.ports = {PortDescriptor{"flag", "Flag", PortType::Boolean, PortDirection::Output, false}};
    graph::NodeDescriptor other;
    other.typeId = "test.other";
    other.ports = {PortDescriptor{"b", "Bool", PortType::Boolean, PortDirection::Input, false},
                   PortDescriptor{"s", "Scalar", PortType::Scalar, PortDirection::Input, false},
                   PortDescriptor{"t", "Text", PortType::Text, PortDirection::Input, false},
                   PortDescriptor{"o", "Out", PortType::Scalar, PortDirection::Output, false}};
    NodeItem from{NodeId{1}, start, QStringLiteral("Start")};
    NodeItem to{NodeId{2}, other, QStringLiteral("Ziel")};
    const auto render = [&] {
        QImage image{220, 140, QImage::Format_ARGB32};
        image.fill(Qt::black);
        QPainter painter{&image};
        QGraphicsScene scene;
        scene.addItem(&to);
        scene.render(&painter, QRectF{0, 0, 220, 140}, to.sceneBoundingRect());
        scene.removeItem(&to);
        return image;
    };
    const QImage plain = render();
    from.setWireFit(PortType::Boolean, true, true, "flag");
    to.setWireFit(PortType::Boolean, true, false, "flag");
    const auto fitOf = [&](const char* key) { return to.findPort(key)->fit; };
    if (fitOf("b") != WireFit::Exact || fitOf("s") != WireFit::Convert || fitOf("t") != WireFit::No ||
        fitOf("o") != WireFit::No) {
        return QStringLiteral("Kabel ziehen: Passung der Ports stimmt nicht (Bool %1, Scalar %2, Text %3, Ausgang %4)")
            .arg(static_cast<int>(fitOf("b")))
            .arg(static_cast<int>(fitOf("s")))
            .arg(static_cast<int>(fitOf("t")))
            .arg(static_cast<int>(fitOf("o")));
    }
    if (from.findPort("flag")->fit != WireFit::Exact) {
        return QStringLiteral("Kabel ziehen: der Startport ist nicht normal sichtbar");
    }
    const QImage dimmed = render();
    if (dimmed == plain) {
        return QStringLiteral("Kabel ziehen: unpassende Ports werden nicht abgedunkelt");
    }
    to.setWireHover("s");
    if (render() == dimmed) {
        return QStringLiteral("Kabel ziehen: der Ring am passenden Port fehlt");
    }
    // Eingang als Start: nur Ausgänge kommen in Frage, Eingänge sind abgedunkelt
    to.setWireFit(PortType::Scalar, false, false, "x");
    if (fitOf("o") != WireFit::Exact || fitOf("b") != WireFit::No) {
        return QStringLiteral("Kabel ziehen: Eingangs-Start wird falsch beurteilt");
    }
    // Würde das Kabel einen Zyklus schließen, passt an diesem Node nichts, auch kein sonst passender Port
    to.setWireFit(PortType::Boolean, true, false, "flag", true);
    if (fitOf("b") != WireFit::No || fitOf("s") != WireFit::No) {
        return QStringLiteral("Kabel ziehen: Ports an einem Zyklus-Node werden hervorgehoben");
    }
    to.clearWireFit();
    from.clearWireFit();
    if (fitOf("s") != WireFit::Off || render() != plain) {
        return QStringLiteral("Kabel ziehen: Aufräumen lässt Reste stehen");
    }
    return {};
}

/// Anzeigestreifen: der Node wird höher, der Streifen malt, der markierte Bereich ist sichtbar und Aufräumen nimmt alles zurück.
QString NodeEditor::exerciseMonitor() {
    graph::NodeDescriptor plainType;
    plainType.typeId = "test.plain";
    graph::NodeDescriptor stripType = plainType;
    stripType.typeId = "test.strip";
    stripType.liveView = graph::LiveView::Spectrum;
    if (NodeItem::sizeFor(stripType).height() <= NodeItem::sizeFor(plainType).height()) {
        return QStringLiteral("Anzeigestreifen: der Node wird nicht höher");
    }
    const auto render = [](NodeItem& item) {
        QImage image{200, 140, QImage::Format_ARGB32};
        image.fill(Qt::black);
        QPainter painter{&image};
        QGraphicsScene scene;
        scene.addItem(&item);
        scene.render(&painter, QRectF{0, 0, 200, 140}, item.sceneBoundingRect());
        scene.removeItem(&item);
        return image;
    };
    NodeItem item{NodeId{1}, stripType, QStringLiteral("Test")};
    if (!item.hasMonitor()) {
        return QStringLiteral("Anzeigestreifen: der Node kennt seinen Streifen nicht");
    }
    const QImage empty = render(item);
    MonitorDisplay display;
    display.active = true;
    for (std::size_t i = 0; i < display.bars.size(); ++i) {
        display.bars[i] = static_cast<float>(i % 8) / 8.0F;
    }
    item.setMonitor(display);
    const QImage bars = render(item);
    if (bars == empty) {
        return QStringLiteral("Anzeigestreifen: Balken malen nichts");
    }
    display.first = 8;
    display.last = 14;
    item.setMonitor(display);
    if (render(item) == bars) {
        return QStringLiteral("Anzeigestreifen: der markierte Bereich ist nicht zu sehen");
    }
    item.clearLive();
    if (item.monitor().active || render(item) != empty) {
        return QStringLiteral("Anzeigestreifen: Aufräumen lässt Reste stehen");
    }
    stripType.liveView = graph::LiveView::Wave;
    NodeItem wave{NodeId{2}, stripType, QStringLiteral("Welle")};
    const QImage still = render(wave);
    display.first = -1;
    display.last = -1;
    display.bipolar = true;
    for (std::size_t i = 0; i < display.bars.size(); ++i) {
        display.bars[i] = std::sin(static_cast<float>(i) * 0.5F);
    }
    wave.setMonitor(display);
    if (render(wave) == still) {
        return QStringLiteral("Anzeigestreifen: die Wellenform malt nichts");
    }

    // Channels (DMX Out/Color Out): Balken ohne eigenen Ausgang, Kanalnummern statt Frequenzachse.
    stripType.liveView = graph::LiveView::Channels;
    NodeItem channels{NodeId{3}, stripType, QStringLiteral("DMX")};
    const QImage channelsEmpty = render(channels);
    MonitorDisplay channelsDisplay;
    channelsDisplay.active = true;
    channelsDisplay.first = 0;
    channelsDisplay.last = 3;
    for (std::size_t i = 0; i <= 3; ++i) {
        channelsDisplay.bars[i] = static_cast<float>(i + 1) / 4.0F;
    }
    channels.setMonitor(channelsDisplay);
    if (render(channels) == channelsEmpty) {
        return QStringLiteral("Anzeigestreifen: die Kanal-Balken malen nichts");
    }
    channels.clearLive();
    if (channels.monitor().active || render(channels) != channelsEmpty) {
        return QStringLiteral("Anzeigestreifen: Kanal-Balken räumen nicht auf");
    }
    return {};
}

}  // namespace whitehole::studio
