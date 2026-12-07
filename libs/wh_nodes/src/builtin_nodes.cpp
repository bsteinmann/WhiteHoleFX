// builtin_nodes.cpp: Umsetzung zu builtin_nodes.hpp. Die eingebauten Nodes (Field-Nodes und Werte-Nodes).
#include "whitehole/nodes/builtin_nodes.hpp"

#include <iterator>
#include <utility>

#include "builtin_internal.hpp"

namespace whitehole::nodes {

std::vector<compiler::NodeDefinition> builtinNodeDefinitions() {
    std::vector<compiler::NodeDefinition> all;
    const auto append = [&all](std::vector<compiler::NodeDefinition> group) {
        all.insert(all.end(), std::make_move_iterator(group.begin()),
                   std::make_move_iterator(group.end()));
    };
    append(detail::generatorNodes());
    append(detail::generators1dNodes());
    append(detail::shapeNodes());
    append(detail::expandingNodes());
    append(detail::sparkNodes());
    append(detail::mazeNodes());
    append(detail::textNodes());
    append(detail::svgShapeNodes());
    append(detail::meshNodes());
    append(detail::transformNodes());
    append(detail::warpNodes());
    append(detail::volumeNodes());
    append(detail::blendNodes());
    append(detail::modifierNodes());
    append(detail::audioFieldNodes());
    append(detail::pongFieldNodes());
    return all;
}

std::vector<values::CpuNodeDefinition> builtinCpuDefinitions(std::shared_ptr<input::DmxStore> dmx,
                                                                  std::shared_ptr<audio::AudioStore> audio,
                                                                  std::shared_ptr<midi::MidiStore> midi,
                                                                  std::shared_ptr<values::TempoClock> tempo) {
    if (!tempo) {
        tempo = std::make_shared<values::TempoClock>();  // ohne Programm-Uhr (Tests): eine gemeinsame für alle Nodes, die nie weiterläuft
    }
    std::vector<values::CpuNodeDefinition> all = detail::valueNodes();
    std::vector<values::CpuNodeDefinition> inputs = detail::dmxNodes(std::move(dmx));
    all.insert(all.end(), std::make_move_iterator(inputs.begin()), std::make_move_iterator(inputs.end()));
    for (std::vector<values::CpuNodeDefinition> extra : {detail::sequenceNodes(tempo), detail::shotNodes(tempo)}) {
        all.insert(all.end(), std::make_move_iterator(extra.begin()), std::make_move_iterator(extra.end()));
    }
    for (auto* group : {&detail::mathNodes, &detail::divideNodes, &detail::pongNodes, &detail::dmxOutNodes}) {
        std::vector<values::CpuNodeDefinition> extra = group();
        all.insert(all.end(), std::make_move_iterator(extra.begin()), std::make_move_iterator(extra.end()));
    }
    std::vector<values::CpuNodeDefinition> midiInputs = detail::midiNodes(std::move(midi));
    all.insert(all.end(), std::make_move_iterator(midiInputs.begin()), std::make_move_iterator(midiInputs.end()));
    std::vector<values::CpuNodeDefinition> tempoValues = detail::tempoNodes(tempo);
    all.insert(all.end(), std::make_move_iterator(tempoValues.begin()), std::make_move_iterator(tempoValues.end()));
    std::vector<values::CpuNodeDefinition> audioInputs = detail::audioNodes(audio);
    all.insert(all.end(), std::make_move_iterator(audioInputs.begin()), std::make_move_iterator(audioInputs.end()));
    std::vector<values::CpuNodeDefinition> audioTriggers = detail::audioTriggerNodes(audio, tempo);
    all.insert(all.end(), std::make_move_iterator(audioTriggers.begin()), std::make_move_iterator(audioTriggers.end()));
    std::vector<values::CpuNodeDefinition> audioWaves = detail::audioWaveNodes(audio);
    all.insert(all.end(), std::make_move_iterator(audioWaves.begin()), std::make_move_iterator(audioWaves.end()));
    return all;
}

Result<void> registerBuiltinNodes(graph::INodeRegistrar& registrar, compiler::SnippetLibrary& snippets,
                                  values::CpuKernelLibrary& kernels, std::shared_ptr<input::DmxStore> dmx,
                                  std::shared_ptr<audio::AudioStore> audio, std::shared_ptr<midi::MidiStore> midi,
                                  std::shared_ptr<values::TempoClock> tempo) {
    const std::vector<compiler::NodeDefinition> fieldNodes = builtinNodeDefinitions();
    if (Result<void> registered = compiler::registerDefinitions(fieldNodes, registrar, snippets);
        !registered.ok()) {
        return registered;
    }
    const std::vector<values::CpuNodeDefinition> cpuNodes = builtinCpuDefinitions(std::move(dmx), std::move(audio), std::move(midi), std::move(tempo));
    return values::registerCpuDefinitions(cpuNodes, registrar, kernels);
}

}  // namespace whitehole::nodes
