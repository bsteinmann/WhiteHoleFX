// mesh_obj.cpp: Umsetzung des OBJ-Lesers aus mesh_io.hpp.
//
// Warum es diese Datei gibt: OBJ ist das einfachste verbreitete 3D-Format (Text, ohne Fremdcode), Hauptformat der
// geplanten Mesh-Quelle. Gelesen wird nur, was Geometrie und Gruppen betrifft.
#include <charconv>
#include <cstdlib>
#include <map>

#include "mesh_check.hpp"
#include "whitehole/geometry/mesh_io.hpp"

namespace whitehole::geometry {

namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) {
        s.remove_suffix(1);
    }
    return s;
}

/// Nächstes durch Leerzeichen getrenntes Wort; leer, wenn keins mehr da ist.
std::string_view nextWord(std::string_view& s) {
    s = trim(s);
    const std::size_t end = s.find_first_of(" \t");
    const std::string_view word = s.substr(0, end);
    s = end == std::string_view::npos ? std::string_view{} : s.substr(end);
    return word;
}

bool parseFloat(std::string_view word, float& out) {
    const std::string copy{word};  // strtof braucht ein Nullende; Wörter sind kurz
    char* end = nullptr;
    out = std::strtof(copy.c_str(), &end);
    return !copy.empty() && end == copy.c_str() + copy.size();
}

/// Eckpunktnummer aus "v", "v/vt", "v//vn" oder "v/vt/vn"; OBJ zählt ab 1, negativ von hinten.
bool parseIndex(std::string_view word, std::size_t vertexCount, std::uint32_t& out) {
    word = word.substr(0, word.find('/'));
    long long value = 0;
    const auto [ptr, ec] = std::from_chars(word.data(), word.data() + word.size(), value);
    if (ec != std::errc{} || ptr != word.data() + word.size() || value == 0) {
        return false;
    }
    const long long index = value > 0 ? value - 1 : static_cast<long long>(vertexCount) + value;
    if (index < 0 || index >= static_cast<long long>(vertexCount)) {
        return false;
    }
    out = static_cast<std::uint32_t>(index);
    return true;
}

}  // namespace

Result<Mesh> parseObj(std::string_view text) {
    Mesh mesh;
    std::map<std::string, std::uint8_t> groupOf;
    std::uint8_t currentGroup = 0;
    bool haveGroup = false;

    const auto startGroup = [&](const std::string& name) -> bool {
        const auto it = groupOf.find(name);
        if (it != groupOf.end()) {
            currentGroup = it->second;
        } else {
            if (mesh.groupNames.size() >= kMaxMeshGroups) {
                return false;
            }
            currentGroup = static_cast<std::uint8_t>(mesh.groupNames.size());
            groupOf.emplace(name, currentGroup);
            mesh.groupNames.push_back(name);
        }
        haveGroup = true;
        return true;
    };

    std::size_t lineNumber = 0;
    while (!text.empty()) {
        const std::size_t newline = text.find('\n');
        std::string_view line = text.substr(0, newline);
        text = newline == std::string_view::npos ? std::string_view{} : text.substr(newline + 1);
        ++lineNumber;
        line = trim(line);
        if (line.empty() || line.front() == '#') {
            continue;
        }
        const std::string_view keyword = nextWord(line);
        const std::string where = "OBJ Zeile " + std::to_string(lineNumber) + ": ";
        if (keyword == "v") {
            Vec3 v;
            if (!parseFloat(nextWord(line), v.x) || !parseFloat(nextWord(line), v.y) || !parseFloat(nextWord(line), v.z)) {
                return Error{ErrorCode::InvalidArgument, where + "Eckpunkt ohne drei Zahlen"};
            }
            mesh.vertices.push_back(v);
        } else if (keyword == "g" || keyword == "o" || keyword == "usemtl") {
            const std::string name{trim(line)};
            if (!startGroup(name.empty() ? std::string{"default"} : name)) {
                return Error{ErrorCode::InvalidArgument, where + "mehr als 255 Gruppen"};
            }
        } else if (keyword == "f") {
            std::vector<std::uint32_t> face;
            for (std::string_view word = nextWord(line); !word.empty(); word = nextWord(line)) {
                std::uint32_t index = 0;
                if (!parseIndex(word, mesh.vertices.size(), index)) {
                    return Error{ErrorCode::InvalidArgument, where + "ungültiger Eckpunktverweis \"" + std::string{word} + "\""};
                }
                face.push_back(index);
            }
            if (face.size() < 3) {
                return Error{ErrorCode::InvalidArgument, where + "Fläche mit weniger als drei Ecken"};
            }
            if (!haveGroup && !startGroup("default")) {
                return Error{ErrorCode::InvalidArgument, where + "mehr als 255 Gruppen"};
            }
            for (std::size_t i = 1; i + 1 < face.size(); ++i) {  // Fächer um die erste Ecke
                mesh.triangles.push_back({face[0], face[i], face[i + 1]});
                mesh.triangleGroup.push_back(currentGroup);
            }
        }
    }
    if (auto checked = checkMesh(mesh, "OBJ"); !checked.ok()) {
        return checked.error();
    }
    return mesh;
}

}  // namespace whitehole::geometry
