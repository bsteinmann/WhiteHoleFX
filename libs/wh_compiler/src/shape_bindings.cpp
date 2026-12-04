// shape_bindings.cpp: Umsetzung zu shape_bindings.hpp. Warum die Formplatzhalter hier liegen, steht dort.
#include "shape_bindings.hpp"

#include <array>
#include <charconv>
#include <mutex>
#include <string>
#include <variant>
#include <vector>

#include "shader_text.hpp"
#include "whitehole/geometry/svg_shape.hpp"

namespace whitehole::compiler::detail {

namespace {

using Segments = std::vector<std::array<float, 4>>;

// Der Graph wird bei jeder Änderung neu übersetzt (auch beim Verstellen eines Reglers); die zuletzt gelesene Form wird
// darum gemerkt, statt die SVG jedes Mal neu zu lesen.
struct Cache {
    std::mutex mutex;
    std::string text;
    Segments segments;
};

Cache& cache() {
    static Cache instance;
    return instance;
}

Result<Segments> segmentsOf(const graph::NodeInstance& node, const graph::NodeDescriptor& descriptor, std::string_view key) {
    const graph::ParameterDescriptor* parameter = descriptor.findParameter(key);
    if (parameter == nullptr || !std::holds_alternative<std::string>(parameter->defaultValue)) {
        return Error{ErrorCode::InvalidArgument, describeNode(node) + ": @shape(" + std::string{key} + ") ist kein Textparameter"};
    }
    const auto stored = node.parameters.find(std::string{key});
    const std::string& text = stored != node.parameters.end() && std::holds_alternative<std::string>(stored->second)
                                  ? std::get<std::string>(stored->second)
                                  : std::get<std::string>(parameter->defaultValue);
    if (text.empty()) {
        return Segments{};  // noch keine Datei geladen: der Node zeichnet nichts
    }
    Cache& c = cache();
    const std::lock_guard lock{c.mutex};
    if (c.text == text) {
        return c.segments;
    }
    Result<geometry::SvgShape> shape = geometry::parseSvg(text);
    if (!shape.ok()) {
        return Error{ErrorCode::InvalidArgument, describeNode(node) + ": " + shape.error().message};
    }
    c.text = text;
    c.segments = geometry::shapeSegments(shape.value(), kMaxShapeSegments);
    return c.segments;
}

void appendFloat(std::string& out, float value) {
    char buffer[32];
    const auto r = std::to_chars(buffer, buffer + sizeof(buffer), value);
    std::string_view text{buffer, static_cast<std::size_t>(r.ptr - buffer)};
    out += text;
    if (text.find_first_of(".e") == std::string_view::npos) {
        out += ".0";  // WGSL: ohne Punkt wäre es eine Ganzzahl
    }
}

}  // namespace

void bindShapePlaceholders(SnippetBindings& bindings, const graph::NodeInstance& node,
                           const graph::NodeDescriptor& descriptor) {
    bindings.shape = [&node, &descriptor](std::string_view key) -> Result<std::string> {
        Result<Segments> segments = segmentsOf(node, descriptor, key);
        if (!segments.ok()) {
            return segments.error();
        }
        Segments list = std::move(segments.value());
        if (list.empty()) {
            list.push_back({0.0F, 0.0F, 0.0F, 0.0F});  // WGSL kennt keine Felder der Länge 0
        }
        std::string text = "array<vec4<f32>, " + std::to_string(list.size()) + ">(";
        for (std::size_t i = 0; i < list.size(); ++i) {
            text += i == 0 ? "vec4<f32>(" : ", vec4<f32>(";
            for (std::size_t k = 0; k < 4; ++k) {
                if (k > 0) {
                    text += ", ";
                }
                appendFloat(text, list[i][k]);
            }
            text += ")";
        }
        return text + ")";
    };
    bindings.shapeLength = [&node, &descriptor](std::string_view key) -> Result<std::string> {
        Result<Segments> segments = segmentsOf(node, descriptor, key);
        if (!segments.ok()) {
            return segments.error();
        }
        return std::to_string(segments.value().size()) + "u";
    };
}

}  // namespace whitehole::compiler::detail
