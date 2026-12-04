// svg_parse.cpp: SVG-Text in Linienzüge mit Ebenen zerlegen (Grundformen, Gruppen, Transformationen).
//
// Warum es diese Datei gibt: Der Node SVG-Form braucht nur die Umrisse. Statt eines vollständigen XML-Parsers wird der Text nach Tags
// durchsucht; das genügt für einfache Formen (Zahnrad, Logo) und bleibt ohne Fremdcode. Pfaddaten übernimmt svg_path.cpp.
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <numbers>
#include <optional>

#include "whitehole/geometry/svg_shape.hpp"

namespace whitehole::geometry {
namespace {

struct Matrix {  // [a c e; b d f]
    float a{1}, b{0}, c{0}, d{1}, e{0}, f{0};
    [[nodiscard]] Matrix then(const Matrix& m) const {  // erst *this, dann außen m
        return {m.a * a + m.c * b, m.b * a + m.d * b, m.a * c + m.c * d, m.b * c + m.d * d, m.a * e + m.c * f + m.e, m.b * e + m.d * f + m.f};
    }
    [[nodiscard]] Point2 apply(Point2 p) const { return {a * p.x + c * p.y + e, b * p.x + d * p.y + f}; }
};

std::optional<std::string> attr(std::string_view tag, std::string_view name) {
    std::size_t from = 0;
    while (true) {
        const std::size_t at = tag.find(name, from);
        if (at == std::string_view::npos) { return std::nullopt; }
        from = at + name.size();
        const bool startOk = at > 0 && std::isspace(static_cast<unsigned char>(tag[at - 1])) != 0;
        std::size_t p = from;
        while (p < tag.size() && std::isspace(static_cast<unsigned char>(tag[p])) != 0) { ++p; }
        if (!startOk || p >= tag.size() || tag[p] != '=') { continue; }
        ++p;
        while (p < tag.size() && std::isspace(static_cast<unsigned char>(tag[p])) != 0) { ++p; }
        if (p >= tag.size() || (tag[p] != '"' && tag[p] != '\'')) { return std::nullopt; }
        const char q = tag[p++];
        const std::size_t end = tag.find(q, p);
        if (end == std::string_view::npos) { return std::nullopt; }
        return std::string{tag.substr(p, end - p)};
    }
}

float number(const std::optional<std::string>& s, float fallback = 0.0F) {
    if (!s) { return fallback; }
    float v = fallback;
    const char* b = s->data();
    while (*b != 0 && std::isspace(static_cast<unsigned char>(*b)) != 0) { ++b; }
    if (*b == '+') { ++b; }
    const auto r = std::from_chars(b, s->data() + s->size(), v);
    return r.ec == std::errc{} && std::isfinite(v) ? v : fallback;
}

std::vector<float> numbers(std::string_view s) {
    std::vector<float> out;
    std::size_t i = 0;
    while (i < s.size()) {
        if (std::isdigit(static_cast<unsigned char>(s[i])) == 0 && s[i] != '-' && s[i] != '.' && s[i] != '+') { ++i; continue; }
        float v = 0.0F;
        const std::size_t b = s[i] == '+' ? i + 1 : i;
        const auto r = std::from_chars(s.data() + b, s.data() + s.size(), v);
        if (r.ec != std::errc{}) { ++i; continue; }
        out.push_back(v);
        i = static_cast<std::size_t>(r.ptr - s.data());
    }
    return out;
}

Matrix parseTransform(const std::optional<std::string>& t) {
    Matrix m;
    if (!t) { return m; }
    std::string_view s = *t;
    std::size_t pos = 0;
    while (true) {
        const std::size_t open = s.find('(', pos);
        if (open == std::string_view::npos) { break; }
        const std::size_t close = s.find(')', open);
        if (close == std::string_view::npos) { break; }
        std::size_t ns = open;
        while (ns > pos && std::isspace(static_cast<unsigned char>(s[ns - 1])) != 0) { --ns; }
        std::size_t nb = ns;
        while (nb > pos && std::isalpha(static_cast<unsigned char>(s[nb - 1])) != 0) { --nb; }
        const std::string_view name = s.substr(nb, ns - nb);
        const std::vector<float> v = numbers(s.substr(open + 1, close - open - 1));
        Matrix step;
        if (name == "translate" && !v.empty()) { step.e = v[0]; step.f = v.size() > 1 ? v[1] : 0.0F; }
        else if (name == "scale" && !v.empty()) { step.a = v[0]; step.d = v.size() > 1 ? v[1] : v[0]; }
        else if (name == "rotate" && !v.empty()) {
            const float r = v[0] * std::numbers::pi_v<float> / 180.0F;
            step.a = std::cos(r); step.b = std::sin(r); step.c = -std::sin(r); step.d = std::cos(r);
            if (v.size() >= 3) {  // Drehung um (cx, cy)
                Matrix to; to.e = -v[1]; to.f = -v[2];
                Matrix back; back.e = v[1]; back.f = v[2];
                step = to.then(step).then(back);
            }
        } else if (name == "matrix" && v.size() >= 6) { step = {v[0], v[1], v[2], v[3], v[4], v[5]}; }
        else if (name == "skewX" && !v.empty()) { step.c = std::tan(v[0] * std::numbers::pi_v<float> / 180.0F); }
        else if (name == "skewY" && !v.empty()) { step.b = std::tan(v[0] * std::numbers::pi_v<float> / 180.0F); }
        m = step.then(m);  // spätere Schritte wirken zuerst auf den Punkt: Liste von links nach rechts = außen nach innen
        pos = close + 1;
    }
    return m;
}

std::vector<Point2> ellipse(float cx, float cy, float rx, float ry) {
    std::vector<Point2> pts;
    constexpr int kSteps = 64;
    for (int i = 0; i < kSteps; ++i) {
        const float a = 2.0F * std::numbers::pi_v<float> * static_cast<float>(i) / kSteps;
        pts.push_back({cx + rx * std::cos(a), cy + ry * std::sin(a)});
    }
    return pts;
}

struct Scope { Matrix m; std::uint8_t group; std::string name; };

}  // namespace

Result<SvgShape> parseSvg(std::string_view text) {
    SvgShape shape;
    shape.groupNames.push_back("");
    std::vector<Scope> stack{{Matrix{}, 0, ""}};
    const auto groupFor = [&](const std::optional<std::string>& id, const Scope& parent) -> std::uint8_t {
        if (!id || id->empty()) { return parent.group; }
        const auto it = std::find(shape.groupNames.begin(), shape.groupNames.end(), *id);
        if (it != shape.groupNames.end()) { return static_cast<std::uint8_t>(it - shape.groupNames.begin()); }
        shape.groupNames.push_back(*id);  // Ebene 0 + bis zu 254 benannte; darüber fallen weitere in die Elterngruppe
        return static_cast<std::uint8_t>(shape.groupNames.size() - 1);
    };
    const auto add = [&](std::vector<Point2> pts, const Matrix& m, std::uint8_t group) {
        if (pts.size() < 3) { return; }
        for (Point2& p : pts) { p = m.apply(p); p.y = -p.y; }
        shape.contours.push_back({std::move(pts), group});
    };
    bool sawSvg = false;
    std::size_t pos = 0;
    while (true) {
        const std::size_t lt = text.find('<', pos);
        if (lt == std::string_view::npos) { break; }
        if (text.compare(lt, 4, "<!--") == 0) {
            const std::size_t e = text.find("-->", lt);
            if (e == std::string_view::npos) { break; }
            pos = e + 3;
            continue;
        }
        const std::size_t gt = text.find('>', lt);
        if (gt == std::string_view::npos) { return Error{ErrorCode::InvalidArgument, "SVG: Tag nicht abgeschlossen (Datei abgeschnitten?)"}; }
        pos = gt + 1;
        std::string_view tag = text.substr(lt + 1, gt - lt - 1);
        if (tag.empty() || tag[0] == '?' || tag[0] == '!') { continue; }
        if (tag[0] == '/') {
            if (stack.size() > 1) { stack.pop_back(); }
            continue;
        }
        const bool selfClosing = tag.back() == '/';
        std::size_t ne = 0;
        while (ne < tag.size() && std::isspace(static_cast<unsigned char>(tag[ne])) == 0 && tag[ne] != '/') { ++ne; }
        const std::string_view name = tag.substr(0, ne);
        const Scope& parent = stack.back();
        const Matrix m = parseTransform(attr(tag, "transform")).then(parent.m);
        const std::uint8_t group = groupFor(attr(tag, "id"), parent);
        if (name == "svg" || name == "g") {
            sawSvg = sawSvg || name == "svg";
            if (!selfClosing) { stack.push_back({m, group, ""}); }
            continue;
        }
        if (name == "path") {
            const auto d = attr(tag, "d");
            if (!d) { continue; }
            auto lines = parseSvgPathData(*d);
            if (!lines.ok()) { return lines.error(); }
            for (auto& l : lines.value()) { add(std::move(l), m, group); }
        } else if (name == "rect") {
            const float x = number(attr(tag, "x")), y = number(attr(tag, "y"));
            const float w = number(attr(tag, "width")), h = number(attr(tag, "height"));
            if (w > 0.0F && h > 0.0F) { add({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, m, group); }
        } else if (name == "circle") {
            const float r = number(attr(tag, "r"));
            if (r > 0.0F) { add(ellipse(number(attr(tag, "cx")), number(attr(tag, "cy")), r, r), m, group); }
        } else if (name == "ellipse") {
            const float rx = number(attr(tag, "rx")), ry = number(attr(tag, "ry"));
            if (rx > 0.0F && ry > 0.0F) { add(ellipse(number(attr(tag, "cx")), number(attr(tag, "cy")), rx, ry), m, group); }
        } else if (name == "polygon" || name == "polyline") {
            const std::vector<float> v = numbers(attr(tag, "points").value_or(""));
            std::vector<Point2> pts;
            for (std::size_t i = 0; i + 1 < v.size(); i += 2) { pts.push_back({v[i], v[i + 1]}); }
            add(std::move(pts), m, group);
        }
    }
    if (!sawSvg) { return Error{ErrorCode::InvalidArgument, "SVG: kein <svg>-Element gefunden"}; }
    if (shape.contours.empty()) { return Error{ErrorCode::InvalidArgument, "SVG: keine Formen gefunden (nur Pfade und Grundformen werden gelesen)"}; }
    shape.boundsMin = shape.boundsMax = shape.contours.front().points.front();
    for (const Contour& c : shape.contours) {
        for (const Point2& p : c.points) {
            if (!std::isfinite(p.x) || !std::isfinite(p.y)) { return Error{ErrorCode::InvalidArgument, "SVG: ungültige Koordinate"}; }
            shape.boundsMin = {std::min(shape.boundsMin.x, p.x), std::min(shape.boundsMin.y, p.y)};
            shape.boundsMax = {std::max(shape.boundsMax.x, p.x), std::max(shape.boundsMax.y, p.y)};
        }
    }
    return shape;
}

}  // namespace whitehole::geometry
