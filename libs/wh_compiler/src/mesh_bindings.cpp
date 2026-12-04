// mesh_bindings.cpp: Umsetzung zu mesh_bindings.hpp. Warum das 3D-Modell in einen Puffer kommt, steht dort.
#include "mesh_bindings.hpp"

#include <algorithm>
#include <bit>
#include <mutex>
#include <string>
#include <variant>

#include "shader_text.hpp"
#include "whitehole/geometry/distance_field.hpp"
#include "whitehole/geometry/mesh_io.hpp"

namespace whitehole::compiler::detail {

namespace {

constexpr int kDefaultResolution = 32;

// Der Graph wird bei jeder Änderung neu übersetzt (auch beim Verstellen eines Reglers): das zuletzt gerechnete Feld merken.
struct Cache {
    std::mutex mutex;
    std::string text;
    int resolution{0};
    std::vector<std::uint32_t> block;
};

Cache& cache() {
    static Cache instance;
    return instance;
}

int resolutionOf(const graph::NodeInstance& node, const graph::NodeDescriptor& descriptor) {
    double value = kDefaultResolution;
    const auto read = [&value](const graph::ParameterValue& v) {
        if (const auto* i = std::get_if<std::int64_t>(&v)) {
            value = static_cast<double>(*i);
        } else if (const auto* d = std::get_if<double>(&v)) {
            value = *d;
        }
    };
    if (const graph::ParameterDescriptor* p = descriptor.findParameter("resolution")) {
        read(p->defaultValue);
    }
    if (const auto it = node.parameters.find("resolution"); it != node.parameters.end()) {
        read(it->second);
    }
    return std::clamp(static_cast<int>(value), 8, 64);
}

}  // namespace

std::uint32_t AssetPool::add(const std::vector<std::uint32_t>& block) {
    if (const auto it = offsets_.find(block); it != offsets_.end()) {
        return it->second;
    }
    const auto offset = static_cast<std::uint32_t>(words.size());
    words.insert(words.end(), block.begin(), block.end());
    offsets_.emplace(block, offset);
    return offset;
}

Result<std::vector<std::uint32_t>> meshAssetBlock(const std::string& text, int resolution) {
    if (text.empty()) {
        return std::vector<std::uint32_t>{};
    }
    Result<geometry::Mesh> mesh = geometry::parseObj(text);
    if (!mesh.ok()) {
        Result<geometry::Mesh> stl = geometry::parseStl(text);
        if (!stl.ok()) {
            return mesh.error();
        }
        mesh = std::move(stl);
    }
    geometry::normalizeMesh(mesh.value());
    const Result<geometry::DistanceField> baked =
        geometry::bakeDistanceField(mesh.value(), {.longestSide = std::clamp(resolution, 8, 64), .padding = 2});
    if (!baked.ok()) {
        return baked.error();
    }
    const geometry::DistanceField& f = baked.value();
    const std::size_t cells = f.distance.size();
    std::vector<std::uint32_t> block;
    block.reserve(8 + cells + (cells + 3) / 4);
    block.push_back(static_cast<std::uint32_t>(f.nx));
    block.push_back(static_cast<std::uint32_t>(f.ny));
    block.push_back(static_cast<std::uint32_t>(f.nz));
    block.push_back(static_cast<std::uint32_t>(8 + cells));
    block.push_back(std::bit_cast<std::uint32_t>(f.origin.x));
    block.push_back(std::bit_cast<std::uint32_t>(f.origin.y));
    block.push_back(std::bit_cast<std::uint32_t>(f.origin.z));
    block.push_back(std::bit_cast<std::uint32_t>(f.voxelSize));
    for (const float d : f.distance) {
        block.push_back(std::bit_cast<std::uint32_t>(d));
    }
    for (std::size_t i = 0; i < cells; i += 4) {
        std::uint32_t packed = 0;
        for (std::size_t k = 0; k < 4 && i + k < cells; ++k) {
            packed |= static_cast<std::uint32_t>(f.group[i + k]) << (8 * k);
        }
        block.push_back(packed);
    }
    return block;
}

void bindMeshPlaceholders(SnippetBindings& bindings, const graph::NodeInstance& node, const graph::NodeDescriptor& descriptor,
                          AssetPool& pool) {
    bindings.mesh = [&node, &descriptor, &pool](std::string_view key) -> Result<std::string> {
        const graph::ParameterDescriptor* parameter = descriptor.findParameter(key);
        if (parameter == nullptr || !std::holds_alternative<std::string>(parameter->defaultValue)) {
            return Error{ErrorCode::InvalidArgument, describeNode(node) + ": @mesh(" + std::string{key} + ") ist kein Textparameter"};
        }
        const auto stored = node.parameters.find(std::string{key});
        const std::string& text = stored != node.parameters.end() && std::holds_alternative<std::string>(stored->second)
                                      ? std::get<std::string>(stored->second)
                                      : std::get<std::string>(parameter->defaultValue);
        const int resolution = resolutionOf(node, descriptor);
        std::vector<std::uint32_t> block;
        {
            Cache& c = cache();
            const std::lock_guard lock{c.mutex};
            if (c.text == text && c.resolution == resolution) {
                block = c.block;
            } else {
                Result<std::vector<std::uint32_t>> made = meshAssetBlock(text, resolution);
                if (!made.ok()) {
                    return Error{ErrorCode::InvalidArgument, describeNode(node) + ": " + made.error().message};
                }
                c.text = text;
                c.resolution = resolution;
                c.block = std::move(made.value());
                block = c.block;
            }
        }
        if (block.empty()) {
            return std::to_string(kNoMesh) + "u";
        }
        return std::to_string(pool.add(block)) + "u";
    };
}

}  // namespace whitehole::compiler::detail
