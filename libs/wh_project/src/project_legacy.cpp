// project_legacy.cpp: Umsetzung zu project_legacy.hpp.
#include "project_legacy.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string_view>

namespace whitehole::project::detail {

namespace {

/// Ein entfernter Node-Typ und was aus ihm geworden ist.
struct Upgrade {
    std::string_view oldType;
    std::string_view newType;
    std::string_view oldName;  // Anzeigename des alten Nodes (für die Meldung)
    std::string_view newName;
    std::vector<std::string_view> startLines;                       // "set"-Zeilen, die der neue Node zuerst braucht
    std::vector<std::pair<std::string_view, std::string_view>> parameters;  // alter -> neuer Parametername
    std::vector<std::pair<std::string_view, std::string_view>> ports;       // alter -> neuer Anschlussname
};

/// Stand der Audio-Zusammenlegung (zwei Nodes) und der früheren Sound-Aufräumung (Beat, Tap Tempo).
const std::vector<Upgrade>& upgrades() {
    static const std::vector<Upgrade> table{
        {"wh.value.audioband", "wh.value.audiolevel", "Audio Band", "Audio Analyzer", {"measure 1", "release 0.2"}, {}, {{"value", "level"}}},
        {"wh.value.audiowave", "wh.value.audiospectrum", "Audio Waveform", "Audio Signal", {}, {{"gain", "waveGain"}}, {}},
        {"wh.value.onset", "wh.value.audiolevel", "Audio Trigger", "Audio Analyzer", {}, {}, {}},
        {"wh.value.beat", "wh.value.audiolevel", "Beat", "Audio Analyzer", {"band 4"}, {}, {}},
    };
    return table;
}

const Upgrade* findUpgrade(const std::string& type) {
    for (const Upgrade& upgrade : upgrades()) {
        if (upgrade.oldType == type) {
            return &upgrade;
        }
    }
    return nullptr;
}

using Key = std::pair<int, std::string>;  // Bereich (0 = Hauptgraph, sonst Nummer des look-Blocks), Nodename

struct State {
    std::map<Key, const Upgrade*> renamed;
    std::map<Key, std::string> droppedType;
    std::map<Key, int> droppedCables;
    std::vector<std::string> looks{"Hauptgraph"};  // Name je Bereich, für die Meldungen
};

std::vector<std::string> splitWords(const std::string& text) {
    std::vector<std::string> words;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find(' ', start);
        words.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return words;
}

/// Sucht den Node zuerst im aktuellen Bereich, dann im Hauptgraphen (look-Blöcke dürfen auf ihn zeigen).
template <typename Map>
const typename Map::mapped_type* lookup(const Map& map, int scope, const std::string& name) {
    if (const auto it = map.find({scope, name}); it != map.end()) {
        return &it->second;
    }
    if (scope != 0) {
        if (const auto it = map.find({0, name}); it != map.end()) {
            return &it->second;
        }
    }
    return nullptr;
}

/// "knoten.anschluss" -> Teile; false, wenn kein Punkt drin ist.
bool splitRef(const std::string& word, std::string& node, std::string& port) {
    const std::size_t dot = word.find('.');
    if (dot == std::string::npos) {
        return false;
    }
    node = word.substr(0, dot);
    port = word.substr(dot + 1);
    return true;
}

/// Bearbeitet einen Verweis "knoten.anschluss". Liefert true, wenn der Node entfernt wurde (dann soll die Zeile entfallen).
bool rewriteRef(std::string& word, int scope, State& state) {
    std::string node;
    std::string port;
    if (!splitRef(word, node, port)) {
        return false;
    }
    if (lookup(state.droppedType, scope, node) != nullptr) {
        const Key key = state.droppedType.contains({scope, node}) ? Key{scope, node} : Key{0, node};
        ++state.droppedCables[key];
        return true;
    }
    if (const Upgrade* const* upgrade = lookup(state.renamed, scope, node)) {
        for (const auto& [from, to] : (*upgrade)->ports) {
            if (port == from) {
                word = node + "." + std::string{to};
            }
        }
    }
    return false;
}

}  // namespace

std::vector<std::string> upgradeLegacyNodes(std::vector<Line>& lines, const graph::INodeRegistry& registry) {
    State state;
    std::vector<std::string> notes;
    std::vector<Line> out;
    out.reserve(lines.size());
    int scope = 0;
    bool inNode = false;
    bool skipping = false;
    const Upgrade* current = nullptr;
    bool inGroup = false;

    for (Line& line : lines) {
        if (line.words.empty()) {
            out.push_back(std::move(line));
            continue;
        }
        const std::string key = line.words[0];
        if (skipping) {  // Inhalt eines weggelassenen Nodes
            if (key == "end") {
                skipping = false;
                inNode = false;
            }
            continue;
        }
        if (inNode) {
            if (key == "end") {
                inNode = false;
                current = nullptr;
            } else if (key == "set" && current != nullptr && line.words.size() >= 2) {
                for (const auto& [from, to] : current->parameters) {
                    if (line.words[1] == from) {
                        line.words[1] = std::string{to};
                    }
                }
            }
            out.push_back(std::move(line));
            continue;
        }
        if (key == "look") {
            ++scope;
            state.looks.push_back(line.words.size() > 1 ? line.words[1] : std::string{});
        } else if (key == "endlook") {
            scope = 0;
        } else if (key == "nodegroup") {
            inGroup = true;
        } else if (key == "end") {
            inGroup = false;
        } else if (key == "node" && line.words.size() == 3) {
            const std::string& name = line.words[1];
            const std::string& type = line.words[2];
            const std::string where = scope == 0 ? std::string{} : " (Look \"" + state.looks.back() + "\")";
            if (registry.find(type) != nullptr) {
                inNode = true;
                current = nullptr;
                out.push_back(std::move(line));
            } else if (const Upgrade* upgrade = findUpgrade(type)) {
                state.renamed[{scope, name}] = upgrade;
                notes.push_back("Node \"" + name + "\"" + where + ": " + std::string{upgrade->oldName} + " heißt jetzt " +
                                std::string{upgrade->newName} + " und wurde umgewandelt.");
                line.words[2] = std::string{upgrade->newType};
                const std::size_t number = line.number;
                out.push_back(std::move(line));
                for (const std::string_view start : upgrade->startLines) {
                    out.push_back(Line{number, splitWords("set " + std::string{start})});
                }
                inNode = true;
                current = upgrade;
            } else {
                state.droppedType[{scope, name}] = type;
                notes.push_back("Node \"" + name + "\"" + where + " (Typ " + type + ") gibt es nicht mehr und wurde weggelassen.");
                skipping = true;
                inNode = true;
            }
            continue;
        } else if (key == "connect" && line.words.size() >= 4) {
            const bool gone = rewriteRef(line.words[1], scope, state) | rewriteRef(line.words[3], scope, state);
            if (gone) {
                continue;
            }
        } else if (key == "output" && line.words.size() == 2) {
            (void)rewriteRef(line.words[1], scope, state);
        } else if (inGroup && key == "member") {
            std::vector<std::string> kept{"member"};
            for (std::size_t i = 1; i < line.words.size(); ++i) {
                if (lookup(state.droppedType, scope, line.words[i]) == nullptr) {
                    kept.push_back(line.words[i]);
                }
            }
            if (kept.size() == 1) {
                continue;
            }
            line.words = std::move(kept);
        } else if (inGroup && (key == "port" || key == "param")) {
            bool gone = false;
            for (std::size_t i = 1; i < line.words.size(); ++i) {
                gone = rewriteRef(line.words[i], scope, state) || gone;
            }
            if (gone) {
                continue;
            }
        }
        out.push_back(std::move(line));
    }
    for (const auto& [node, count] : state.droppedCables) {
        if (count > 0) {
            notes.push_back("Weggelassen: " + std::to_string(count) + " Verweis(e) auf den entfernten Node \"" + node.second + "\".");
        }
    }
    lines = std::move(out);
    return notes;
}

}  // namespace whitehole::project::detail
