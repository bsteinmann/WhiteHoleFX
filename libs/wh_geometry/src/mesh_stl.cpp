// mesh_stl.cpp: Umsetzung des STL-Lesers aus mesh_io.hpp.
//
// Warum es diese Datei gibt: STL (Binär und Text) ist das Austauschformat des 3D-Drucks und liefert nur lose Dreiecke ohne
// Gruppen; der Leser macht daraus ein Netz mit einer einzigen Gruppe. Gleiche Eckpunkte werden nicht verschmolzen, das
// Distanzfeld braucht es nicht (eine spätere Flächenerkennung würde es selbst tun).
#include <cstdlib>
#include <cstring>
#include <string>

#include "mesh_check.hpp"
#include "whitehole/geometry/mesh_io.hpp"

namespace whitehole::geometry {

namespace {

constexpr std::size_t kBinaryHeader = 80;
constexpr std::size_t kBinaryTriangle = 50;  // Normale + drei Ecken (12 Floats) + 2 Byte Attribut

float readFloat(const char* p) {
    float value = 0.0F;
    std::memcpy(&value, p, sizeof value);  // Little Endian, wie auf allen unseren Zielsystemen
    return value;
}

std::uint32_t readU32(const char* p) {
    std::uint32_t value = 0;
    std::memcpy(&value, p, sizeof value);
    return value;
}

bool isBinary(std::string_view bytes) {
    if (bytes.size() < kBinaryHeader + 4) {
        return false;
    }
    const std::uint64_t count = readU32(bytes.data() + kBinaryHeader);
    return bytes.size() == kBinaryHeader + 4 + count * kBinaryTriangle;  // fängt auch Binärdateien ab, die mit "solid" beginnen
}

Result<Mesh> parseBinary(std::string_view bytes) {
    const std::uint32_t count = readU32(bytes.data() + kBinaryHeader);
    Mesh mesh;
    mesh.vertices.reserve(static_cast<std::size_t>(count) * 3);
    mesh.triangles.reserve(count);
    const char* p = bytes.data() + kBinaryHeader + 4;
    for (std::uint32_t i = 0; i < count; ++i, p += kBinaryTriangle) {
        const std::uint32_t base = static_cast<std::uint32_t>(mesh.vertices.size());
        for (int corner = 0; corner < 3; ++corner) {
            const char* v = p + 12 + corner * 12;  // die ersten 12 Byte sind die Normale
            mesh.vertices.push_back({readFloat(v), readFloat(v + 4), readFloat(v + 8)});
        }
        mesh.triangles.push_back({base, base + 1, base + 2});
        mesh.triangleGroup.push_back(0);
    }
    mesh.groupNames.push_back("default");
    if (auto checked = checkMesh(mesh, "STL"); !checked.ok()) {
        return checked.error();
    }
    return mesh;
}

Result<Mesh> parseAscii(std::string_view text) {
    Mesh mesh;
    std::size_t pos = 0;
    int cornersInFacet = 0;
    while (pos < text.size()) {
        const std::size_t newline = text.find('\n', pos);
        std::string_view line = text.substr(pos, newline == std::string_view::npos ? std::string_view::npos : newline - pos);
        pos = newline == std::string_view::npos ? text.size() : newline + 1;
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) {
            line.remove_prefix(1);
        }
        if (line.rfind("vertex", 0) == 0) {
            const std::string copy{line.substr(6)};
            char* end = nullptr;
            Vec3 v;
            v.x = std::strtof(copy.c_str(), &end);
            const char* next = end;
            v.y = std::strtof(next, &end);
            next = end;
            v.z = std::strtof(next, &end);
            if (end == next) {
                return Error{ErrorCode::InvalidArgument, "STL: Eckpunkt ohne drei Zahlen"};
            }
            mesh.vertices.push_back(v);
            if (++cornersInFacet == 3) {
                const auto base = static_cast<std::uint32_t>(mesh.vertices.size() - 3);
                mesh.triangles.push_back({base, base + 1, base + 2});
                mesh.triangleGroup.push_back(0);
                cornersInFacet = 0;
            }
        } else if (line.rfind("endfacet", 0) == 0 && cornersInFacet != 0) {
            return Error{ErrorCode::InvalidArgument, "STL: ein Dreieck hat nicht genau drei Ecken"};
        }
    }
    if (cornersInFacet != 0) {
        return Error{ErrorCode::InvalidArgument, "STL: die Datei endet mitten in einem Dreieck"};
    }
    mesh.groupNames.push_back("default");
    if (auto checked = checkMesh(mesh, "STL"); !checked.ok()) {
        return checked.error();
    }
    return mesh;
}

}  // namespace

Result<Mesh> parseStl(std::string_view bytes) {
    if (isBinary(bytes)) {
        return parseBinary(bytes);
    }
    if (bytes.rfind("solid", 0) == 0 && bytes.find("facet") != std::string_view::npos) {
        return parseAscii(bytes);
    }
    return Error{ErrorCode::InvalidArgument, "STL: weder Binär- noch Textformat erkannt (Datei abgeschnitten?)"};
}

}  // namespace whitehole::geometry
