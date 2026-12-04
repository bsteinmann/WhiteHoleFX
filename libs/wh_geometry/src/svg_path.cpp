// svg_path.cpp: SVG-Pfaddaten (Attribut d) in Linienzüge zerlegen.
//
// Warum es diese Datei gibt: Der Pfad-Mini-Interpreter (M L H V C S Q T A Z, absolut und relativ) ist der größte Teil des SVG-Lesers;
// er steht getrennt von der XML-Seite (svg_parse.cpp), damit beide klein und einzeln testbar bleiben. Kurven werden in feste
// Schrittzahlen zerlegt, das genügt für LED-Auflösungen.
#include <cctype>
#include <algorithm>
#include <charconv>
#include <cstring>
#include <cmath>
#include <numbers>

#include "whitehole/geometry/svg_shape.hpp"

namespace whitehole::geometry {
namespace {

constexpr int kCurveSteps = 16;

struct Scanner {
    std::string_view s;
    std::size_t pos{0};
    void skip() {
        while (pos < s.size() && (std::isspace(static_cast<unsigned char>(s[pos])) != 0 || s[pos] == ',')) { ++pos; }
    }
    bool atCommand() {
        skip();
        return pos < s.size() && std::isalpha(static_cast<unsigned char>(s[pos])) != 0;
    }
    bool number(float& out) {
        skip();
        std::size_t end = pos;
        // from_chars versteht kein führendes '+' und keine Zahlen wie "1.5.5" (zwei Zahlen ohne Trenner): selbst abgrenzen.
        if (end < s.size() && (s[end] == '+' || s[end] == '-')) { ++end; }
        bool dot = false;
        bool digits = false;
        while (end < s.size()) {
            const char c = s[end];
            if (std::isdigit(static_cast<unsigned char>(c)) != 0) { digits = true; }
            else if (c == '.' && !dot) { dot = true; }
            else { break; }
            ++end;
        }
        if (!digits) { return false; }
        if (end < s.size() && (s[end] == 'e' || s[end] == 'E')) {
            std::size_t e = end + 1;
            if (e < s.size() && (s[e] == '+' || s[e] == '-')) { ++e; }
            if (e < s.size() && std::isdigit(static_cast<unsigned char>(s[e])) != 0) {
                while (e < s.size() && std::isdigit(static_cast<unsigned char>(s[e])) != 0) { ++e; }
                end = e;
            }
        }
        std::size_t b = pos;
        if (s[b] == '+') { ++b; }
        float v = 0.0F;
        const auto r = std::from_chars(s.data() + b, s.data() + end, v);
        if (r.ec != std::errc{}) { return false; }
        out = v;
        pos = end;
        return true;
    }
    bool flag(float& out) {  // Bogen-Flags dürfen ohne Trenner stehen ("a1 1 0 01.5 2")
        skip();
        if (pos < s.size() && (s[pos] == '0' || s[pos] == '1')) { out = s[pos] == '1' ? 1.0F : 0.0F; ++pos; return true; }
        return false;
    }
};

Point2 lerp(Point2 a, Point2 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }

void arcTo(std::vector<Point2>& out, Point2 p0, float rx, float ry, float rotDeg, bool large, bool sweep, Point2 p1) {
    if (rx == 0.0F || ry == 0.0F || (p0.x == p1.x && p0.y == p1.y)) { out.push_back(p1); return; }
    rx = std::abs(rx);
    ry = std::abs(ry);
    const float phi = rotDeg * std::numbers::pi_v<float> / 180.0F;
    const float c = std::cos(phi);
    const float sn = std::sin(phi);
    const float dx = (p0.x - p1.x) * 0.5F;
    const float dy = (p0.y - p1.y) * 0.5F;
    const float x1 = c * dx + sn * dy;
    const float y1 = -sn * dx + c * dy;
    const float lam = (x1 * x1) / (rx * rx) + (y1 * y1) / (ry * ry);
    if (lam > 1.0F) { rx *= std::sqrt(lam); ry *= std::sqrt(lam); }
    const float num = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1;
    const float den = rx * rx * y1 * y1 + ry * ry * x1 * x1;
    float k = den == 0.0F ? 0.0F : std::sqrt(std::max(0.0F, num / den));
    if (large == sweep) { k = -k; }
    const float cxp = k * rx * y1 / ry;
    const float cyp = -k * ry * x1 / rx;
    const float cx = c * cxp - sn * cyp + (p0.x + p1.x) * 0.5F;
    const float cy = sn * cxp + c * cyp + (p0.y + p1.y) * 0.5F;
    const float a0 = std::atan2((y1 - cyp) / ry, (x1 - cxp) / rx);
    float da = std::atan2((-y1 - cyp) / ry, (-x1 - cxp) / rx) - a0;
    const float twoPi = 2.0F * std::numbers::pi_v<float>;
    if (!sweep && da > 0.0F) { da -= twoPi; }
    if (sweep && da < 0.0F) { da += twoPi; }
    for (int i = 1; i <= kCurveSteps * 2; ++i) {
        const float a = a0 + da * static_cast<float>(i) / static_cast<float>(kCurveSteps * 2);
        out.push_back({cx + c * rx * std::cos(a) - sn * ry * std::sin(a), cy + sn * rx * std::cos(a) + c * ry * std::sin(a)});
    }
}

}  // namespace

Result<std::vector<std::vector<Point2>>> parseSvgPathData(std::string_view d) {
    std::vector<std::vector<Point2>> result;
    std::vector<Point2> cur;
    Scanner sc{d};
    Point2 pos;
    Point2 start;
    Point2 lastCtrl;  // letzter Kontrollpunkt für S/T
    char cmd = 0;
    char prev = 0;
    const auto fail = [&](const char* what) { return Error{ErrorCode::InvalidArgument, std::string{"SVG-Pfad: "} + what}; };
    const auto flush = [&] {
        if (cur.size() >= 3) { result.push_back(std::move(cur)); }
        cur.clear();
    };
    while (true) {
        if (sc.atCommand()) {
            cmd = d[sc.pos++];
            if (std::strchr("MmLlHhVvCcSsQqTtAaZz", cmd) == nullptr) { return fail("unbekannter Befehl"); }
            if (cmd == 'Z' || cmd == 'z') {
                pos = start;
                flush();
                prev = cmd;
                continue;
            }
        } else {
            sc.skip();
            if (sc.pos >= d.size()) { break; }
            if (cmd == 0 || cmd == 'Z' || cmd == 'z') { return fail("Zahl ohne Befehl"); }
            if (cmd == 'M') { cmd = 'L'; } else if (cmd == 'm') { cmd = 'l'; }
        }
        if (cmd == 0) { break; }
        const bool rel = std::islower(static_cast<unsigned char>(cmd)) != 0;
        const char up = static_cast<char>(std::toupper(static_cast<unsigned char>(cmd)));
        float v[7]{};
        const int count = up == 'H' || up == 'V' ? 1 : up == 'M' || up == 'L' || up == 'T' ? 2 : up == 'S' || up == 'Q' ? 4 : up == 'C' ? 6 : 7;
        for (int i = 0; i < count; ++i) {
            const bool ok = up == 'A' && (i == 3 || i == 4) ? sc.flag(v[i]) : sc.number(v[i]);
            if (!ok) { return fail("fehlende Zahl"); }
        }
        const float ox = rel ? pos.x : 0.0F;
        const float oy = rel ? pos.y : 0.0F;
        Point2 next = pos;
        switch (up) {
            case 'M':
                flush();
                next = {v[0] + ox, v[1] + oy};
                start = next;
                cur.push_back(next);
                break;
            case 'L': next = {v[0] + ox, v[1] + oy}; cur.push_back(next); break;
            case 'H': next = {v[0] + ox, pos.y}; cur.push_back(next); break;
            case 'V': next = {pos.x, v[0] + oy}; cur.push_back(next); break;
            case 'C': case 'S': {
                Point2 c1;
                Point2 c2;
                if (up == 'C') { c1 = {v[0] + ox, v[1] + oy}; c2 = {v[2] + ox, v[3] + oy}; next = {v[4] + ox, v[5] + oy}; }
                else {
                    c1 = (prev == 'C' || prev == 'S') ? Point2{2 * pos.x - lastCtrl.x, 2 * pos.y - lastCtrl.y} : pos;
                    c2 = {v[0] + ox, v[1] + oy};
                    next = {v[2] + ox, v[3] + oy};
                }
                for (int i = 1; i <= kCurveSteps; ++i) {
                    const float t = static_cast<float>(i) / kCurveSteps;
                    const Point2 a = lerp(lerp(pos, c1, t), lerp(c1, c2, t), t);
                    const Point2 b = lerp(lerp(c1, c2, t), lerp(c2, next, t), t);
                    cur.push_back(lerp(a, b, t));
                }
                lastCtrl = c2;
                break;
            }
            case 'Q': case 'T': {
                Point2 c1;
                if (up == 'Q') { c1 = {v[0] + ox, v[1] + oy}; next = {v[2] + ox, v[3] + oy}; }
                else {
                    c1 = (prev == 'Q' || prev == 'T') ? Point2{2 * pos.x - lastCtrl.x, 2 * pos.y - lastCtrl.y} : pos;
                    next = {v[0] + ox, v[1] + oy};
                }
                for (int i = 1; i <= kCurveSteps; ++i) {
                    const float t = static_cast<float>(i) / kCurveSteps;
                    cur.push_back(lerp(lerp(pos, c1, t), lerp(c1, next, t), t));
                }
                lastCtrl = c1;
                break;
            }
            case 'A':
                next = {v[5] + ox, v[6] + oy};
                arcTo(cur, pos, v[0], v[1], v[2], v[3] != 0.0F, v[4] != 0.0F, next);
                break;
            default: break;
        }
        pos = next;
        prev = up;
        if (cur.empty() && up != 'M') { cur.push_back(pos); }
    }
    flush();
    return result;
}

}  // namespace whitehole::geometry
