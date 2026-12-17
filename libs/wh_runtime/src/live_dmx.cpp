// live_dmx.cpp: Umsetzung zu live_dmx.hpp.
#include <algorithm>

#include "whitehole/runtime/live_dmx.hpp"

namespace whitehole::runtime {

std::optional<int> lookIndexFromDmxValue(std::uint8_t value, std::size_t lookCount) noexcept {
    if (value == 0 || lookCount == 0) {
        return std::nullopt;
    }
    // Die Werte 1..255 proportional auf lookCount Stufen verteilt: Stufe = (Wert - 1) * Anzahl / 255. Eine feste, aufgerundete
    // Stufenbreite ließ bei manchen Anzahlen (30, 40, 50, 100 ...) die letzten Einträge unerreichbar (letzter Wert 255 landete
    // schon vorher in der Begrenzung). So erreicht jeder Eintrag bis 255 Stück mindestens einen Wert, 255 trifft den letzten.
    const std::size_t index = (static_cast<std::size_t>(value) - 1) * lookCount / 255;
    return static_cast<int>(index);
}

}  // namespace whitehole::runtime
