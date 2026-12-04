// snippet_expander.cpp: Umsetzung zu snippet_expander.hpp. Ersetzt die Platzhalter eines Snippet-Rumpfs durch WGSL-Ausdrücke.
#include "whitehole/compiler/snippet_expander.hpp"

#include <cctype>
#include <cstddef>

namespace whitehole::compiler {

namespace {

Error invalid(const std::string& message) {
    return Error{ErrorCode::InvalidArgument, "Snippet: " + message};
}

std::string_view trim(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0) {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
        text.remove_suffix(1);
    }
    return text;
}

/// Position der schließenden Klammer zu der öffnenden an `open`, oder npos.
std::size_t findClosingParen(std::string_view text, std::size_t open) {
    int depth = 0;
    for (std::size_t i = open; i < text.size(); ++i) {
        if (text[i] == '(') {
            ++depth;
        } else if (text[i] == ')' && --depth == 0) {
            return i;
        }
    }
    return std::string_view::npos;
}

/// Position des ersten Kommas auf Klammertiefe 0, oder npos.
std::size_t findTopLevelComma(std::string_view text) {
    int depth = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '(') {
            ++depth;
        } else if (text[i] == ')') {
            --depth;
        } else if (text[i] == ',' && depth == 0) {
            return i;
        }
    }
    return std::string_view::npos;
}

}  // namespace

Result<std::string> expandSnippet(std::string_view body, const SnippetBindings& bindings) {
    std::string result;
    result.reserve(body.size());

    std::size_t i = 0;
    while (i < body.size()) {
        if (body[i] != '@') {
            result.push_back(body[i++]);
            continue;
        }

        std::size_t nameEnd = i + 1;
        while (nameEnd < body.size() &&
               (std::isalpha(static_cast<unsigned char>(body[nameEnd])) != 0 || body[nameEnd] == '_')) {
            ++nameEnd;
        }
        const std::string_view name = body.substr(i + 1, nameEnd - i - 1);

        if (name == "time") {
            result += bindings.time;
            i = nameEnd;
            continue;
        }
        if (name == "volume") {
            result += bindings.volume;
            i = nameEnd;
            continue;
        }
        if (name == "aspect") {
            result += bindings.aspect;
            i = nameEnd;
            continue;
        }
        if (name == "aspectZ") {
            result += bindings.aspectZ;
            i = nameEnd;
            continue;
        }
        if (name == "columns") {
            result += bindings.columns;
            i = nameEnd;
            continue;
        }
        if (name == "rows") {
            result += bindings.rows;
            i = nameEnd;
            continue;
        }
        if (name != "in" && name != "param" && name != "phase" && name != "spectrum" && name != "text" &&
            name != "textlen" && name != "shape" && name != "shapelen" && name != "mesh") {
            return invalid("unbekannter Platzhalter '@" + std::string{name} + "'");
        }
        if (nameEnd >= body.size() || body[nameEnd] != '(') {
            return invalid("nach '@" + std::string{name} + "' fehlt '('");
        }
        const std::size_t close = findClosingParen(body, nameEnd);
        if (close == std::string_view::npos) {
            return invalid("'@" + std::string{name} + "(' wird nicht geschlossen");
        }
        const std::string_view args = body.substr(nameEnd + 1, close - nameEnd - 1);

        if (name == "phase") {
            const std::size_t comma = findTopLevelComma(args);
            const std::string_view key = trim(comma == std::string_view::npos ? args : args.substr(0, comma));
            const std::string_view curve = comma == std::string_view::npos ? std::string_view{} : trim(args.substr(comma + 1));
            if (key.empty()) {
                return invalid("@phase ohne Schlüssel");
            }
            if (!bindings.phase) {
                return invalid("@phase wird hier nicht unterstützt");
            }
            Result<std::string> value = bindings.phase(key, curve);
            if (!value.ok()) {
                return value;
            }
            result += value.value();
        } else if (name == "param" || name == "text" || name == "textlen" || name == "shape" || name == "shapelen" ||
                   name == "mesh") {
            const std::string_view key = trim(args);
            if (key.empty()) {
                return invalid("@" + std::string{name} + " ohne Schlüssel");
            }
            const auto& resolve = name == "param"      ? bindings.parameter
                                 : name == "text"     ? bindings.text
                                 : name == "textlen"  ? bindings.textLength
                                 : name == "shape"    ? bindings.shape
                                 : name == "mesh"     ? bindings.mesh
                                                      : bindings.shapeLength;
            if (!resolve) {
                return invalid("@" + std::string{name} + " wird hier nicht unterstützt");
            }
            Result<std::string> value = resolve(key);
            if (!value.ok()) {
                return value;
            }
            result += value.value();
        } else if (name == "spectrum") {
            const std::size_t comma = findTopLevelComma(args);
            if (comma == std::string_view::npos) {
                return invalid("@spectrum braucht Port und Bandnummer, getrennt durch ein Komma");
            }
            const std::string_view port = trim(args.substr(0, comma));
            if (port.empty()) {
                return invalid("@spectrum ohne Port");
            }
            if (!bindings.spectrum) {
                return invalid("@spectrum wird hier nicht unterstützt");
            }
            Result<std::string> index = expandSnippet(trim(args.substr(comma + 1)), bindings);
            if (!index.ok()) {
                return index;
            }
            Result<std::string> band = bindings.spectrum(port, index.value());
            if (!band.ok()) {
                return band;
            }
            result += band.value();
        } else {
            const std::size_t comma = findTopLevelComma(args);
            if (comma == std::string_view::npos) {
                return invalid("@in braucht Port und Koordinate, getrennt durch ein Komma");
            }
            const std::string_view port = trim(args.substr(0, comma));
            if (port.empty()) {
                return invalid("@in ohne Port");
            }
            Result<std::string> coordinate = expandSnippet(trim(args.substr(comma + 1)), bindings);
            if (!coordinate.ok()) {
                return coordinate;
            }
            Result<std::string> call = bindings.input(port, coordinate.value());
            if (!call.ok()) {
                return call;
            }
            result += call.value();
        }
        i = close + 1;
    }
    return result;
}

}  // namespace whitehole::compiler
