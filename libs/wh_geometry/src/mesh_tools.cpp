// mesh_tools.cpp: OBJ schreiben und ein Netz auf Einheitsgröße bringen.
//
// Warum es diese Datei gibt: Der Node Mesh speichert das Modell als OBJ-Text im Projekt (portabel, ohne Begleitdatei, auch
// für STL-Dateien) und rechnet sein Distanzfeld in einem festen Raum (längste Seite 1, Mitte 0), damit Größe und Lage nur
// noch Parameter des Nodes sind.
#include <algorithm>
#include <charconv>

#include "whitehole/geometry/mesh_io.hpp"

namespace whitehole::geometry {

namespace {

void appendFloat(std::string& out, float value) {
    char buffer[32];
    const auto r = std::to_chars(buffer, buffer + sizeof(buffer), value);
    out.append(buffer, r.ptr);
}

}  // namespace

std::string writeObj(const Mesh& mesh) {
    std::string out = "# WhiteHoleFX\n";
    for (const Vec3& v : mesh.vertices) {
        out += "v ";
        appendFloat(out, v.x);
        out += ' ';
        appendFloat(out, v.y);
        out += ' ';
        appendFloat(out, v.z);
        out += '\n';
    }
    int current = -1;
    for (std::size_t t = 0; t < mesh.triangles.size(); ++t) {
        const int group = t < mesh.triangleGroup.size() ? mesh.triangleGroup[t] : 0;
        if (group != current) {
            current = group;
            const std::string& name = static_cast<std::size_t>(group) < mesh.groupNames.size() ? mesh.groupNames[group] : std::string{};
            out += "g " + (name.empty() ? std::string{"default"} : name) + '\n';
        }
        const auto& tri = mesh.triangles[t];
        out += "f " + std::to_string(tri[0] + 1) + ' ' + std::to_string(tri[1] + 1) + ' ' + std::to_string(tri[2] + 1) + '\n';
    }
    return out;
}

void normalizeMesh(Mesh& mesh) {
    if (mesh.vertices.empty()) {
        return;
    }
    Vec3 lo = mesh.vertices.front();
    Vec3 hi = lo;
    for (const Vec3& v : mesh.vertices) {
        lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
        hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
    }
    const float longest = std::max({hi.x - lo.x, hi.y - lo.y, hi.z - lo.z});
    const float scale = longest > 0.0F ? 1.0F / longest : 1.0F;
    const Vec3 c{(lo.x + hi.x) * 0.5F, (lo.y + hi.y) * 0.5F, (lo.z + hi.z) * 0.5F};
    for (Vec3& v : mesh.vertices) {
        v = {(v.x - c.x) * scale, (v.y - c.y) * scale, (v.z - c.z) * scale};
    }
}

}  // namespace whitehole::geometry
