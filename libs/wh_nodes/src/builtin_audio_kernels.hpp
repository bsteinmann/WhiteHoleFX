// Die Audio-Kernel als Bausteine: jeder rechnet einen Teil (Pegel, Frequenzband, Trigger, Spektrum, Wellenform).
//
// Warum es diese Datei gibt: Die Audio-Nodes sind auf zwei zusammengefasst (Audio Analyzer, Audio Signal). Beide setzen
// sich aus den schon vorhandenen Kerneln zusammen, die in verschiedenen Dateien liegen. Dieser Header macht sie
// über Factory-Funktionen erreichbar, ohne ihre Klassen offenzulegen.
#pragma once

#include <memory>

#include "whitehole/audio/audio_store.hpp"
#include "whitehole/values/cpu_kernel.hpp"
#include "whitehole/values/tempo_clock.hpp"

namespace whitehole::nodes::detail {

std::unique_ptr<values::ICpuKernel> makeAudioLevelKernel(std::shared_ptr<audio::AudioStore> store);     // level, peak, present
std::unique_ptr<values::ICpuKernel> makeAudioBandKernel(std::shared_ptr<audio::AudioStore> store);      // value, present
std::unique_ptr<values::ICpuKernel> makeAudioSpectrumKernel(std::shared_ptr<audio::AudioStore> store);  // spectrum, present
std::unique_ptr<values::ICpuKernel> makeAudioWaveKernel(std::shared_ptr<audio::AudioStore> store);      // wave, present
std::unique_ptr<values::ICpuKernel> makeAudioTriggerKernel(std::shared_ptr<audio::AudioStore> store,
                                                           std::shared_ptr<values::TempoClock> tempo);  // beat, pulse, ...

}  // namespace whitehole::nodes::detail
