// auto_count.cpp: Umsetzung von syncAutoCount (siehe auto_count.hpp).
#include "auto_count.hpp"

#include <algorithm>
#include <charconv>
#include <string_view>
#include <variant>

namespace whitehole::runtime {

namespace {

struct CountRule {
    std::string_view typeId;
    std::string_view prefix;  // Eingänge heißen <prefix><Nummer>, ab 1
};

constexpr CountRule kRules[] = {
    {"wh.value.colorramp", "color"},
    {"wh.modifier.colormap", "color"},
    {"wh.output.dmx", "ch"},
};

/// Nummer hinter dem Präfix ("color3" -> 3), 0 wenn der Schlüssel nicht passt.
std::int64_t indexOf(std::string_view key, std::string_view prefix) {
    if (key.size() <= prefix.size() || key.substr(0, prefix.size()) != prefix) {
        return 0;
    }
    std::int64_t n = 0;
    const std::string_view digits = key.substr(prefix.size());
    const auto [end, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), n);
    return (ec == std::errc{} && end == digits.data() + digits.size() && n >= 1) ? n : 0;
}

}  // namespace

bool syncAutoCount(graph::Graph& graph, NodeId node) {
    const graph::NodeInstance* instance = graph.findNode(node);
    if (instance == nullptr) {
        return false;
    }
    const auto rule = std::find_if(std::begin(kRules), std::end(kRules),
                                   [&](const CountRule& r) { return r.typeId == instance->typeId; });
    if (rule == std::end(kRules)) {
        return false;
    }
    std::int64_t highest = 0;
    for (const graph::Connection& c : graph.connections()) {
        if (c.to.node == node) {
            highest = std::max(highest, indexOf(c.to.portKey, rule->prefix));
        }
    }
    if (highest == 0) {
        return false;
    }
    const auto current = instance->parameters.find("count");
    if (current != instance->parameters.end() && std::holds_alternative<std::int64_t>(current->second) &&
        std::get<std::int64_t>(current->second) == highest) {
        return false;
    }
    return graph.setParameter(node, "count", graph::ParameterValue{highest}).ok();
}

}  // namespace whitehole::runtime
