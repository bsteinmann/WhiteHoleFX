// field_pass_assets.cpp: der Speicherpuffer wh_assets des FieldPass (Daten der 3D-Modelle, siehe CompiledField::assets).
//
// Warum es diese Datei gibt: Jeder Feldshader deklariert wh_assets (Binding kAssetsBinding), also muss immer ein Puffer gebunden
// sein, auch ohne Mesh-Node (dann 16 leere Byte). Die Daten ändern sich nur mit der Struktur; sie werden darum beim Einsetzen
// einer Struktur vorgemerkt und erst im nächsten record() hochgeladen, unabhängig davon, auf welchem Weg (sofort, im
// Hintergrund, aus dem Zwischenspeicher) die Pipeline kam. Eigene Datei, weil field_pass.cpp sonst über 400 Zeilen wüchse.
#include <algorithm>
#include <span>

#include "whitehole/executor/field_pass.hpp"

namespace whitehole::executor {

void FieldPass::setAssets(const std::vector<std::uint32_t>& assets) {
    if (assets != assets_ || !assetBuffer_.has_value()) {
        assets_ = assets;
        assetsDirty_ = true;
    }
}

Result<void> FieldPass::uploadAssets() {
    if (!assetsDirty_ && assetBuffer_.has_value()) {
        return {};
    }
    const std::uint64_t needed = std::max<std::uint64_t>(16, assets_.size() * sizeof(std::uint32_t));
    if (!assetBuffer_.has_value() || assetBufferBytes_ < needed) {
        gpu::BufferDesc desc;
        desc.sizeBytes = needed;
        desc.usage = gpu::Usage::Storage | gpu::Usage::CopyDestination;
        desc.label = label_ + ".assets";
        const Result<gpu::BufferHandle> buffer = device_.createBuffer(desc);
        if (!buffer.ok()) {
            return buffer.error();
        }
        if (assetBuffer_.has_value()) {
            device_.destroy(*assetBuffer_);  // das Backend hält ihn, bis ein laufender Frame fertig ist
        }
        assetBuffer_ = buffer.value();
        assetBufferBytes_ = needed;
    }
    if (!assets_.empty()) {
        if (const Result<void> written = device_.writeBuffer(*assetBuffer_, 0, std::as_bytes(std::span{assets_})); !written.ok()) {
            return written;
        }
    }
    assetsDirty_ = false;
    return {};
}

}  // namespace whitehole::executor
