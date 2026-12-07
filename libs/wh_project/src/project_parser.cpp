// project_parser.cpp: liest die Projektdatei Zeile für Zeile.
//
// Aufbau: Eine Zustandsmaschine mit drei Zuständen (außerhalb, im fixture-Block, im node-Block).
// Jede Zeile wird von einer eigenen kleinen Funktion gelesen; Fehler tragen die Zeilennummer.
// Prüfungen, die nur mit einem Gerät möglich sind (Shader übersetzen, Texturgröße), gehören
// nicht hierher; sie meldet später der Runner.
#include <type_traits>
#include <unordered_map>
#include <variant>

#include "project_cue.hpp"
#include "project_legacy.hpp"
#include "project_livegrid.hpp"
#include "project_destinations.hpp"
#include "project_stage.hpp"
#include "project_fixture_parser.hpp"
#include "project_names.hpp"
#include "project_nodegroup.hpp"
#include "project_thumbnail.hpp"
#include "whitehole/project/project.hpp"

namespace whitehole::project {

namespace {

using detail::FixtureDraft;
using detail::Line;
using detail::Reader;

Error withLine(std::size_t line, const Error& e) {
    return Error{e.code, "Zeile " + std::to_string(line) + ": " + e.message};
}

class Parser {
public:
    explicit Parser(std::shared_ptr<const graph::INodeRegistry> registry)
        : registry_{registry}, project_{std::move(registry)}, graph_{&project_.graph}, target_{&project_.target} {}

    std::optional<Error> handle(const Line& line);
    Result<Project> finish();

private:
    enum class State { Outside, Fixture, Node, NodeGroup };

    std::optional<Error> handleOutside(const Line& line);
    std::optional<Error> handleNode(const Line& line);
    std::optional<Error> handleNodeGroup(const Line& line);
    std::optional<Error> settings(Reader& r);
    void destination(Reader& r);
    void dmxpatch(Reader& r);
    std::optional<Error> beginNode(Reader& r);
    std::optional<Error> setParameter(Reader& r);
    std::optional<Error> connect(Reader& r);
    std::optional<Error> output(Reader& r);
    std::optional<graph::PortRef> portRef(Reader& r, const char* what);
    std::optional<Error> beginLook(Reader& r, std::size_t lineNumber);
    std::optional<Error> endLook(Reader& r);

    std::shared_ptr<const graph::INodeRegistry> registry_;
    Project project_;
    // Wohin node/connect/output gerade schreiben: ins Projekt oder in den look-Block.
    graph::Graph* graph_;
    std::optional<graph::PortRef>* target_;
    std::optional<Look> look_;
    std::optional<graph::PortRef> lookTarget_;
    std::vector<bool> explicitProtocol_;  // je Ziel: steht "protocol" in der Datei? (sonst aus den Patches abgeleitet)
    std::unordered_map<std::string, NodeId> mainNodes_;  // Nodenamen des Projekts, solange ein look-Block läuft
    State state_{State::Outside};
    bool headerSeen_{false};
    std::size_t blockStart_{0};
    FixtureDraft fixture_;
    NodeId node_;
    detail::NodeGroupDraft nodeGroup_;
    std::unordered_map<std::string, NodeId> nodes_;
};

std::optional<Error> Parser::handle(const Line& line) {
    Reader r{line, 0};
    if (!headerSeen_) {
        if (line.words[0] != "whitehole-project") {
            return withLine(line.number, Error{ErrorCode::InvalidArgument,
                                                 "Die Datei muss mit \"whitehole-project 1\" beginnen"});
        }
        (void)r.word("Schlüsselwort");
        const auto version = r.whole("Versionsnummer", 1000000);
        r.expectEnd();
        if (!r.ok()) {
            return r.error();
        }
        if (version != kFormatVersion) {
            return withLine(line.number,
                            Error{ErrorCode::Unsupported,
                                  "Formatversion " + std::to_string(version) + " wird nicht unterstützt"});
        }
        headerSeen_ = true;
        return std::nullopt;
    }

    if (state_ == State::Fixture) {
        (void)r.word("Schlüsselwort");
        if (line.words[0] == "end") {
            r.expectEnd();
            if (!r.ok()) {
                return r.error();
            }
            state_ = State::Outside;
            return detail::finishFixture(fixture_, project_);
        }
        detail::fixtureStatement(line.words[0], r, fixture_);
        return r.ok() ? std::nullopt : std::optional<Error>{r.error()};
    }
    if (state_ == State::Node) {
        return handleNode(line);
    }
    if (state_ == State::NodeGroup) {
        return handleNodeGroup(line);
    }
    return handleOutside(line);
}

std::optional<Error> Parser::handleOutside(const Line& line) {
    Reader r{line, 0};
    const std::string key = r.word("Schlüsselwort");
    std::optional<Error> error;
    if (look_ && (key == "settings" || key == "destination" || key == "dmxpatch" || key == "fixture" ||
                  key == "fixturetype" || key == "cue" || key == "livegrid" || key == "cell" || key == "group" || key == "region")) {
        r.fail("\"" + key + "\" gehört nicht in einen look-Block");
    } else if (key == "settings") {
        error = settings(r);
    } else if (key == "destination") {
        destination(r);
    } else if (key == "dmxpatch") {
        dmxpatch(r);
    } else if (key == "fixture" || key == "fixturetype") {
        fixture_ = detail::beginFixture(r, key == "fixturetype");
        blockStart_ = line.number;
        if (r.ok()) {
            state_ = State::Fixture;
        }
    } else if (key == "node") {
        error = beginNode(r);
        blockStart_ = line.number;
    } else if (key == "nodegroup") {
        nodeGroup_ = detail::beginNodeGroup(r);
        blockStart_ = line.number;
        if (r.ok()) {
            state_ = State::NodeGroup;
        }
    } else if (key == "connect") {
        error = connect(r);
    } else if (key == "output") {
        error = output(r);
    } else if (key == "cue") {
        project_.cues.push_back(detail::parseCue(r));
    } else if (key == "livegrid") {
        if (LiveGrid grid = detail::parseLiveGridHeader(r, project_.liveGrid); r.ok()) {
            project_.liveGrid = std::move(grid);
        }
    } else if (key == "cell") {
        detail::parseLiveCell(r, project_.liveGrid);
    } else if (key == "group") {
        FixtureGroup group = detail::parseGroup(r);
        for (const FixtureGroup& other : project_.groups) {
            if (r.ok() && other.name == group.name) {
                r.fail("Gruppe \"" + group.name + "\" gibt es schon", ErrorCode::AlreadyExists);
            }
        }
        project_.groups.push_back(std::move(group));
    } else if (key == "region") {
        StageRegion region = detail::parseRegion(r);
        for (const StageRegion& other : project_.regions) {
            if (r.ok() && other.name == region.name) {
                r.fail("Region \"" + region.name + "\" gibt es schon", ErrorCode::AlreadyExists);
            }
        }
        project_.regions.push_back(std::move(region));
    } else if (key == "look") {
        error = beginLook(r, line.number);
    } else if (key == "thumb") {
        if (!look_) {
            r.fail("\"thumb\" gehört in einen look-Block");
        } else {
            LookThumbnail thumbnail = detail::parseThumbnail(r);
            if (r.ok()) {
                look_->thumbnail = std::move(thumbnail);
            }
        }
    } else if (key == "endlook") {
        error = endLook(r);
    } else {
        r.fail("Unbekannte Anweisung \"" + key + "\"");
    }
    if (error) {
        return error;
    }
    return r.ok() ? std::nullopt : std::optional<Error>{r.error()};
}

std::optional<Error> Parser::settings(Reader& r) {
    while (r.ok() && !r.atEnd()) {
        const std::string key = r.word("Einstellung");
        if (key == "fps") {
            const double fps = r.numberD("Bildrate");
            if (r.ok() && !(fps > 0.0 && fps <= 1000.0)) {
                r.fail("fps muss größer 0 und höchstens 1000 sein");
            }
            project_.framesPerSecond = fps;
        } else if (key == "normalize") {
            project_.normalize = detail::readName(r, detail::kNormalizeModes, "Normalisierung");
        } else if (key == "sacn-priority") {
            project_.sacnPriority = static_cast<std::uint8_t>(r.whole("Priorität", 200));
        } else if (key == "source-name") {
            project_.sourceName = r.word("Quellname");
        } else if (key == "strict-inputs") {
            const std::string value = r.word("on oder off");
            if (r.ok() && value != "on" && value != "off") {
                r.fail("strict-inputs muss on oder off sein, nicht \"" + value + "\"");
            }
            project_.strictInputs = value == "on";
        } else if (r.ok()) {
            r.fail("Unbekannte Einstellung \"" + key + "\"");
        }
    }
    return std::nullopt;
}

void Parser::destination(Reader& r) {
    const std::uint32_t number = r.whole("Zielnummer", 65535);
    if (r.ok() && number != project_.destinations.size()) {
        r.fail("Ziele müssen der Reihe nach von 0 an stehen; erwartet " +
               std::to_string(project_.destinations.size()));
    }
    const std::string address = r.word("Adresse");
    output::Destination d;
    if (r.ok() && address != "multicast") {
        if (!output::isIpv4(address)) {
            r.fail("\"" + address + "\" ist keine IPv4-Adresse (oder \"multicast\")");
        }
        d.address = address;
    }
    // Der Port steht als Zahl gleich hinter der Adresse (wie schon immer); danach folgen Schlüsselwörter.
    const std::string_view next = r.peek();
    if (r.ok() && !next.empty() && next.find_first_not_of("0123456789") == std::string_view::npos) {
        d.port = static_cast<std::uint16_t>(r.whole("Port", 65535));
    }
    bool explicitProtocol = false;
    while (r.ok() && !r.atEnd()) {
        const std::string key = r.word("Option");
        if (key == "protocol") {
            d.protocol = detail::readName(r, detail::kProtocols, "Protokoll");
            explicitProtocol = true;
        } else if (key == "name") {
            d.name = r.word("Name");
        } else if (r.ok()) {
            r.fail("Unbekannte Option \"" + key + "\" bei destination");
        }
    }
    if (r.ok()) {
        project_.destinations.push_back(std::move(d));
        explicitProtocol_.push_back(explicitProtocol);
    }
}

// Patcht einen Bereich des internen DMX-Kanal-Pools (ChannelWrite::poolChannel, siehe channel_write.hpp) auf einen
// echten Controller/Universe/Kanal. Nicht an ein Fixture gebunden, darum top-level statt im fixture-Block.
//   dmxpatch <interner Kanal> <Anzahl> <Protokoll> destination <Nummer> universe <Universe> channel <Kanal>
void Parser::dmxpatch(Reader& r) {
    output::DmxChannelPatch p;
    p.poolChannel = static_cast<std::uint16_t>(r.whole("interner Kanal", 65535));
    p.count = static_cast<std::uint16_t>(r.whole("Anzahl", 65535));
    p.protocol = detail::readName(r, detail::kProtocols, "Protokoll");
    bool haveDestination = false;
    while (r.ok() && !r.atEnd()) {
        const std::string key = r.word("Option");
        if (key == "destination") {
            p.destination = r.whole("Ziel", 65535);
            haveDestination = true;
        } else if (key == "universe") {
            p.universe = static_cast<std::uint16_t>(r.whole("Universe", 65535));
        } else if (key == "channel") {
            p.channel = static_cast<std::uint16_t>(r.whole("Kanal", 65535));
        } else if (r.ok()) {
            r.fail("Unbekannte Option \"" + key + "\" bei dmxpatch");
        }
    }
    if (r.ok() && !haveDestination) {
        r.fail("dmxpatch braucht \"destination <Nummer>\"");
    }
    if (r.ok()) {
        project_.dmxPatches.push_back(p);
    }
}

std::optional<Error> Parser::beginNode(Reader& r) {
    const std::string name = r.word("Nodename");
    const std::string type = r.word("Node-Typ");
    r.expectEnd();
    if (!r.ok()) {
        return r.error();
    }
    if (name.find('.') != std::string::npos) {
        return withLine(r.line(), Error{ErrorCode::InvalidArgument, "Nodename darf keinen Punkt enthalten"});
    }
    if (nodes_.contains(name)) {
        return withLine(r.line(), Error{ErrorCode::AlreadyExists, "Nodename \"" + name + "\" ist schon vergeben"});
    }
    const auto id = graph_->addNode(type, Vec2{});
    if (!id.ok()) {
        return withLine(r.line(), id.error());
    }
    nodes_.emplace(name, id.value());
    node_ = id.value();
    state_ = State::Node;
    return std::nullopt;
}

std::optional<Error> Parser::handleNodeGroup(const Line& line) {
    Reader r{line, 0};
    const std::string key = r.word("Schlüsselwort");
    if (key == "end") {
        r.expectEnd();
        if (!r.ok()) {
            return r.error();
        }
        state_ = State::Outside;
        if (const auto result = detail::finishNodeGroup(nodeGroup_, nodes_, *graph_); !result.ok()) {
            return withLine(blockStart_, result.error());
        }
        return std::nullopt;
    }
    detail::nodeGroupStatement(key, r, nodeGroup_);
    return r.ok() ? std::nullopt : std::optional<Error>{r.error()};
}

std::optional<Error> Parser::handleNode(const Line& line) {
    Reader r{line, 0};
    const std::string key = r.word("Schlüsselwort");
    std::optional<Error> error;
    if (key == "end") {
        state_ = State::Outside;
    } else if (key == "set") {
        error = setParameter(r);
    } else if (key == "at") {
        const Vec2 position = r.vec2("Position");
        r.expectEnd();
        if (!r.ok()) {
            return r.error();
        }
        const auto result = graph_->setPosition(node_, position);
        if (!result.ok()) {
            return withLine(r.line(), result.error());
        }
    } else if (key == "target") {
        std::string entry = detail::parseTarget(r);
        if (!r.ok()) {
            return r.error();
        }
        const graph::NodeInstance* node = graph_->findNode(node_);
        std::vector<std::string> targets = node != nullptr ? node->targets : std::vector<std::string>{};
        targets.push_back(std::move(entry));
        const auto result = graph_->setTargets(node_, std::move(targets));
        if (!result.ok()) {
            return withLine(r.line(), result.error());
        }
    } else if (key == "bypass") {
        r.expectEnd();
        if (!r.ok()) {
            return r.error();
        }
        // Ältere Dateien: ein überbrückter Output ist jetzt ein ausgeschalteter (Parameter "active").
        const graph::NodeInstance* current = graph_->findNode(node_);
        const bool isOutput = current != nullptr && current->typeId == "wh.output.canvas";
        const auto result = isOutput ? graph_->setParameter(node_, "active", false) : graph_->setBypassed(node_, true);
        if (!result.ok()) {
            return withLine(r.line(), result.error());
        }
    } else if (key == "label") {
        const std::string label = r.word("Name");
        if (!r.ok()) {
            return r.error();
        }
        const auto result = graph_->setLabel(node_, label);
        if (!result.ok()) {
            return withLine(r.line(), result.error());
        }
    } else {
        r.fail("Unbekannte Anweisung \"" + key + "\" im node-Block");
    }
    if (error) {
        return error;
    }
    r.expectEnd();
    return r.ok() ? std::nullopt : std::optional<Error>{r.error()};
}

std::optional<Error> Parser::setParameter(Reader& r) {
    const std::string key = r.word("Parametername");
    if (!r.ok()) {
        return r.error();
    }
    const graph::NodeInstance* instance = graph_->findNode(node_);
    const graph::NodeDescriptor* descriptor = graph_->registry().find(instance->typeId);
    const graph::ParameterDescriptor* parameter = descriptor ? descriptor->findParameter(key) : nullptr;
    if (parameter == nullptr) {
        return withLine(r.line(), Error{ErrorCode::NotFound, "Node-Typ \"" + instance->typeId +
                                                                 "\" hat keinen Parameter \"" + key + "\""});
    }
    const graph::ParameterValue value = std::visit(
        [&](const auto& shape) -> graph::ParameterValue {
            using T = std::decay_t<decltype(shape)>;
            if constexpr (std::is_same_v<T, bool>) {
                return r.boolean(key);
            } else if constexpr (std::is_same_v<T, std::int64_t>) {
                return r.integer(key);
            } else if constexpr (std::is_same_v<T, double>) {
                return r.numberD(key);
            } else if constexpr (std::is_same_v<T, Vec2>) {
                return r.vec2(key);
            } else if constexpr (std::is_same_v<T, Vec3>) {
                return r.vec3(key);
            } else if constexpr (std::is_same_v<T, ColorRgba>) {
                return r.color(key);
            } else {
                return r.word(key);
            }
        },
        parameter->defaultValue);
    r.expectEnd();
    if (!r.ok()) {
        return r.error();
    }
    const auto result = graph_->setParameter(node_, key, value);
    return result.ok() ? std::nullopt : std::optional<Error>{withLine(r.line(), result.error())};
}

std::optional<graph::PortRef> Parser::portRef(Reader& r, const char* what) {
    const std::string text = r.word(what);
    if (!r.ok()) {
        return std::nullopt;
    }
    const std::size_t dot = text.find('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 == text.size()) {
        r.fail(std::string{what} + ": erwartet <node>.<port>, gefunden \"" + text + "\"");
        return std::nullopt;
    }
    const auto it = nodes_.find(text.substr(0, dot));
    if (it == nodes_.end()) {
        r.fail("Unbekannter Node \"" + text.substr(0, dot) + "\"", ErrorCode::NotFound);
        return std::nullopt;
    }
    return graph::PortRef{it->second, text.substr(dot + 1)};
}

std::optional<Error> Parser::connect(Reader& r) {
    const auto from = portRef(r, "Ausgang");
    if (r.ok() && r.word("->") != "->" && r.ok()) {
        r.fail("Erwartet \"->\"");
    }
    const auto to = portRef(r, "Eingang");
    double scale = 1.0;
    double offset = 0.0;
    while (r.ok() && !r.atEnd()) {
        const std::string option = r.word("Option");
        if (option == "scale") {
            scale = r.numberD("Faktor");
        } else if (option == "offset") {
            offset = r.numberD("Offset");
        } else if (r.ok()) {
            r.fail("Unbekannte Option \"" + option + "\" (erlaubt: scale, offset)");
        }
    }
    r.expectEnd();
    if (!r.ok()) {
        return r.error();
    }
    const auto result = graph_->connect(*from, *to);
    if (!result.ok()) {
        return withLine(r.line(), result.error());
    }
    if (scale != 1.0 || offset != 0.0) {
        if (const auto set = graph_->setConnectionScale(result.value(), scale, offset); !set.ok()) {
            return withLine(r.line(), set.error());
        }
    }
    return std::nullopt;
}

std::optional<Error> Parser::output(Reader& r) {
    const auto port = portRef(r, "Ausgang");
    r.expectEnd();
    if (!r.ok()) {
        return r.error();
    }
    if (*target_) {
        return withLine(r.line(), Error{ErrorCode::AlreadyExists, "output ist schon gesetzt"});
    }
    const graph::NodeInstance* instance = graph_->findNode(port->node);
    const graph::NodeDescriptor* descriptor = graph_->registry().find(instance->typeId);
    const graph::PortDescriptor* found = descriptor ? descriptor->findPort(port->portKey) : nullptr;
    if (found == nullptr || found->direction != graph::PortDirection::Output) {
        return withLine(r.line(), Error{ErrorCode::NotFound, "\"" + port->portKey + "\" ist kein Ausgang von " +
                                                                 instance->typeId});
    }
    *target_ = *port;
    return std::nullopt;
}

std::optional<Error> Parser::beginLook(Reader& r, std::size_t lineNumber) {
    if (look_) {
        r.fail("look-Blöcke lassen sich nicht schachteln");
        return std::nullopt;
    }
    const std::string name = r.word("Lookname");
    double fade = 2.0;
    LookTrigger trigger = LookTrigger::Toggle;
    std::optional<double> flashIn;
    std::optional<double> back;
    const auto inRange = [&r](double seconds, const char* what) {
        if (r.ok() && !(seconds >= 0.0 && seconds <= kMaxFadeSeconds)) {
            r.fail(std::string{what} + " muss zwischen 0 und " + std::to_string(static_cast<int>(kMaxFadeSeconds)) + " Sekunden liegen");
        }
    };
    while (r.ok() && !r.atEnd()) {
        const std::string key = r.word("Einstellung");
        if (key == "fade") {
            fade = r.numberD("Überblendzeit");
            inRange(fade, "fade");
        } else if (key == "trigger") {
            const std::string mode = r.word("Auslösen");
            if (mode == "flash") {
                trigger = LookTrigger::Flash;
            } else if (mode == "toggle") {
                trigger = LookTrigger::Toggle;
            } else if (r.ok()) {
                r.fail("trigger muss toggle oder flash sein");
            }
        } else if (key == "in") {
            flashIn = r.numberD("Zeit zum Einblenden");
            inRange(*flashIn, "in");
        } else if (key == "return") {
            back = r.numberD("Zeit zum Zurückblenden");
            inRange(*back, "return");
        } else if (r.ok()) {
            r.fail("Unbekannte Einstellung \"" + key + "\"");
        }
    }
    if (!r.ok()) {
        return r.error();
    }
    if (name.empty()) {
        return withLine(lineNumber, Error{ErrorCode::InvalidArgument, "Der Look braucht einen Namen"});
    }
    for (const Look& existing : project_.looks) {
        if (existing.name == name) {
            return withLine(lineNumber, Error{ErrorCode::AlreadyExists, "Look \"" + name + "\" ist schon vergeben"});
        }
    }
    look_.emplace(registry_);
    look_->name = name;
    look_->fadeSeconds = fade;
    look_->trigger = trigger;
    look_->flashInSeconds = flashIn;
    look_->returnSeconds = back;
    lookTarget_.reset();
    mainNodes_ = std::move(nodes_);
    nodes_.clear();
    graph_ = &look_->graph;
    target_ = &lookTarget_;
    blockStart_ = lineNumber;
    return std::nullopt;
}

std::optional<Error> Parser::endLook(Reader& r) {
    r.expectEnd();
    if (!r.ok()) {
        return r.error();
    }
    if (!look_) {
        r.fail("endlook ohne look");
        return r.error();
    }
    if (!lookTarget_) {
        return withLine(r.line(), Error{ErrorCode::InvalidArgument,
                                        "Der Look \"" + look_->name + "\" hat keine output-Zeile"});
    }
    look_->target = *lookTarget_;
    project_.looks.push_back(std::move(*look_));
    look_.reset();
    nodes_ = std::move(mainNodes_);
    mainNodes_.clear();
    graph_ = &project_.graph;
    target_ = &project_.target;
    return std::nullopt;
}

Result<Project> Parser::finish() {
    if (!headerSeen_) {
        return Error{ErrorCode::InvalidArgument, "Die Datei ist leer"};
    }
    if (look_) {
        return Error{ErrorCode::InvalidArgument,
                     "Zeile " + std::to_string(blockStart_) + ": look-Block ist nicht mit \"endlook\" beendet"};
    }
    if (state_ != State::Outside) {
        return Error{ErrorCode::InvalidArgument,
                     "Zeile " + std::to_string(blockStart_) + ": Block ist nicht mit \"end\" beendet"};
    }
    if (const Result<void> cues = detail::checkCues(project_.cues, project_.looks); !cues.ok()) {
        return cues.error();
    }
    if (const Result<void> grid = detail::checkLiveGrid(project_.liveGrid, project_.looks); !grid.ok()) {
        return grid.error();
    }
    if (const Result<void> resolved = detail::resolveDestinationProtocols(project_, explicitProtocol_); !resolved.ok()) {
        return resolved.error();
    }
    applyStrictInputs(project_, project_.strictInputs);
    return std::move(project_);
}

}  // namespace

void applyStrictInputs(Project& project, bool strict) {
    project.strictInputs = strict;
    project.graph.setStrictInputs(strict);
    for (Look& look : project.looks) {
        look.graph.setStrictInputs(strict);
    }
}

Result<Project> parseProject(std::string_view text, std::shared_ptr<const graph::INodeRegistry> registry) {
    // Windows-Editoren (Notepad) speichern UTF-8 gern mit Byte-Order-Mark; "whitehole-project" muss aber ganz vorn stehen.
    if (text.substr(0, 3) == "\xEF\xBB\xBF") {
        text.remove_prefix(3);
    }
    auto lines = detail::splitLines(text);
    if (!lines.ok()) {
        return lines.error();
    }
    // Alte Dateien (entfernte oder zusammengelegte Nodes) zuerst auf den heutigen Node-Satz bringen.
    std::vector<std::string> notes = detail::upgradeLegacyNodes(lines.value(), *registry);
    Parser parser{std::move(registry)};
    for (const Line& line : lines.value()) {
        if (const auto error = parser.handle(line)) {
            return *error;
        }
    }
    auto project = parser.finish();
    if (project.ok()) {
        project.value().loadNotes = std::move(notes);
    }
    return project;
}

}  // namespace whitehole::project
