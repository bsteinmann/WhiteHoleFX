// triangle_bvh.cpp: Umsetzung zu triangle_bvh.hpp.
//
// Warum es diese Datei gibt: siehe Header. Der Baum teilt die Dreiecke am Mittelwert ihrer Schwerpunkte entlang der längsten
// Achse; die Suche geht zuerst in das nähere Kind und überspringt Knoten, deren Kasten weiter weg liegt als der beste Treffer.
#include "triangle_bvh.hpp"

#include <algorithm>
#include <limits>

namespace whitehole::geometry {

namespace {

constexpr std::uint32_t kLeafSize = 4;

struct V {
    double x, y, z;
};
V sub(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V toV(const Vec3& v) { return {v.x, v.y, v.z}; }

float boxDistanceSquared(const Vec3& lo, const Vec3& hi, const Vec3& p) {
    const float dx = std::max({lo.x - p.x, 0.0F, p.x - hi.x});
    const float dy = std::max({lo.y - p.y, 0.0F, p.y - hi.y});
    const float dz = std::max({lo.z - p.z, 0.0F, p.z - hi.z});
    return dx * dx + dy * dy + dz * dz;
}

}  // namespace

float pointTriangleDistanceSquared(const Vec3& pf, const Vec3& af, const Vec3& bf, const Vec3& cf) {
    // Nächster Punkt auf einem Dreieck nach Ericson, "Real-Time Collision Detection": Bereiche nach Ecken, Kanten, Fläche.
    const V p = toV(pf), a = toV(af), b = toV(bf), c = toV(cf);
    const V ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
    const double d1 = dot(ab, ap), d2 = dot(ac, ap);
    V q{};
    const auto at = [&](V base, V dir, double t) { return V{base.x + dir.x * t, base.y + dir.y * t, base.z + dir.z * t}; };
    if (d1 <= 0.0 && d2 <= 0.0) {
        q = a;
    } else {
        const V bp = sub(p, b);
        const double d3 = dot(ab, bp), d4 = dot(ac, bp);
        if (d3 >= 0.0 && d4 <= d3) {
            q = b;
        } else {
            const double vc = d1 * d4 - d3 * d2;
            if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0) {
                q = at(a, ab, d1 / (d1 - d3));
            } else {
                const V cp = sub(p, c);
                const double d5 = dot(ab, cp), d6 = dot(ac, cp);
                if (d6 >= 0.0 && d5 <= d6) {
                    q = c;
                } else {
                    const double vb = d5 * d2 - d1 * d6;
                    if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0) {
                        q = at(a, ac, d2 / (d2 - d6));
                    } else {
                        const double va = d3 * d6 - d5 * d4;
                        if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0) {
                            const V bc = sub(c, b);
                            q = at(b, bc, (d4 - d3) / ((d4 - d3) + (d5 - d6)));
                        } else {
                            const double denom = 1.0 / (va + vb + vc);
                            const V abPart = at(a, ab, vb * denom);
                            q = at(abPart, ac, vc * denom);
                        }
                    }
                }
            }
        }
    }
    const V d = sub(p, q);
    return static_cast<float>(dot(d, d));
}

TriangleBvh::TriangleBvh(const Mesh& mesh) : mesh_{mesh}, order_(mesh.triangles.size()) {
    for (std::uint32_t i = 0; i < order_.size(); ++i) {
        order_[i] = i;
    }
    nodes_.reserve(mesh.triangles.size() / 2 + 1);
    build(0, static_cast<std::uint32_t>(order_.size()));
}

std::uint32_t TriangleBvh::build(std::uint32_t first, std::uint32_t last) {
    const std::uint32_t self = static_cast<std::uint32_t>(nodes_.size());
    nodes_.emplace_back();
    constexpr float inf = std::numeric_limits<float>::infinity();
    Vec3 lo{inf, inf, inf};
    Vec3 hi{-inf, -inf, -inf};
    Vec3 centroidLo = lo;
    Vec3 centroidHi = hi;
    for (std::uint32_t i = first; i < last; ++i) {
        const auto& tri = mesh_.triangles[order_[i]];
        Vec3 c{0.0F, 0.0F, 0.0F};
        for (const std::uint32_t corner : tri) {
            const Vec3& v = mesh_.vertices[corner];
            lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
            hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
            c = {c.x + v.x / 3.0F, c.y + v.y / 3.0F, c.z + v.z / 3.0F};
        }
        centroidLo = {std::min(centroidLo.x, c.x), std::min(centroidLo.y, c.y), std::min(centroidLo.z, c.z)};
        centroidHi = {std::max(centroidHi.x, c.x), std::max(centroidHi.y, c.y), std::max(centroidHi.z, c.z)};
    }
    nodes_[self].lo = lo;
    nodes_[self].hi = hi;
    if (last - first <= kLeafSize) {
        nodes_[self].left = first;
        nodes_[self].count = last - first;
        return self;
    }
    const float ex = centroidHi.x - centroidLo.x, ey = centroidHi.y - centroidLo.y, ez = centroidHi.z - centroidLo.z;
    const int axis = (ex >= ey && ex >= ez) ? 0 : (ey >= ez ? 1 : 2);
    const auto key = [&](std::uint32_t t) {
        float sum = 0.0F;
        for (const std::uint32_t corner : mesh_.triangles[t]) {
            const Vec3& v = mesh_.vertices[corner];
            sum += axis == 0 ? v.x : (axis == 1 ? v.y : v.z);
        }
        return sum;
    };
    const std::uint32_t mid = first + (last - first) / 2;  // Mitte nach Anzahl: garantiert Fortschritt auch bei gleichen Schwerpunkten
    std::nth_element(order_.begin() + first, order_.begin() + mid, order_.begin() + last,
                     [&](std::uint32_t a, std::uint32_t b) { return key(a) < key(b); });
    const std::uint32_t left = build(first, mid);
    const std::uint32_t right = build(mid, last);
    nodes_[self].left = left;  // nach den Aufrufen zuweisen: build() legt Knoten an, `nodes_` kann dabei umziehen
    nodes_[self].right = right;
    nodes_[self].count = 0;
    return self;
}

ClosestHit TriangleBvh::closest(const Vec3& p) const {
    ClosestHit best{std::numeric_limits<float>::infinity(), 0};
    visit(0, p, best);
    return best;
}

void TriangleBvh::visit(std::uint32_t node, const Vec3& p, ClosestHit& best) const {
    const Node& n = nodes_[node];
    if (boxDistanceSquared(n.lo, n.hi, p) >= best.distanceSquared) {
        return;
    }
    if (n.count > 0) {
        for (std::uint32_t i = n.left; i < n.left + n.count; ++i) {
            const auto& tri = mesh_.triangles[order_[i]];
            const float d = pointTriangleDistanceSquared(p, mesh_.vertices[tri[0]], mesh_.vertices[tri[1]], mesh_.vertices[tri[2]]);
            if (d < best.distanceSquared) {
                best = {d, order_[i]};
            }
        }
        return;
    }
    visit(n.left, p, best);
    visit(n.right, p, best);
}

}  // namespace whitehole::geometry
