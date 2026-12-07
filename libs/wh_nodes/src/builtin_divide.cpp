// Divide: gibt von einer Folge von Triggern nur jeden N-ten weiter.
//
// Warum es diese Datei gibt: "Bei jedem vierten Schlag wechseln", "jeden zweiten Kick blitzen" ging bisher nur über
// einen Umweg (Shot mit `countUntil`, dahinter ein Compare auf den Zählerstand). Der Node macht daraus einen
// Baustein, der für alles passt, was einen Trigger oder Schalter annimmt (Sequencer, Shot, Envelope, Farb-Nodes ...).
//
// Verhalten:
//   - Jede steigende Flanke an `trigger` ist ein Treffer. Der N-te Treffer (`every`) löst `out` einen Frame lang aus,
//     danach beginnt das Zählen von vorn: N, 2N, 3N ...
//   - `offset` verschiebt, welcher Treffer im Zyklus auslöst: Bei every 4 und offset 1 feuert der 3., 7., 11. Treffer
//     (der Zyklus ist um einen Treffer vorgezogen, der erste Zyklus also um einen kürzer).
//   - `position` zeigt, der wievielte Treffer im Zyklus gerade gilt (1 .. N, vor dem ersten Treffer 0), z. B. für einen
//     Compare ("nur beim dritten von vier Schlägen") oder zum Anzeigen.
//   - `reset` (jede steigende Flanke) setzt den Zähler zurück; ein Trigger im selben Frame zählt dann nicht mit.
//   - Liegt der Trigger schon im allerersten Frame an, zählt das als Treffer (wie bei Shot und Envelope).
// Keine Uhr, kein Zufall: gerechnet wird nur mit den Frames, damit Tests und Offline-Rendering genau stimmen.
#include <algorithm>

#include "builtin_internal.hpp"

namespace whitehole::nodes::detail {

namespace {

using values::KernelContext;
using values::KernelOutputs;

constexpr std::int64_t kMaxEvery = 1000;

class DivideKernel final : public values::ICpuKernel {
public:
    void evaluate(const KernelContext& context, KernelOutputs& outputs) override {
        const auto& in = context.inputs;
        triggerEdge_.update(in.boolean("trigger", false));
        resetEdge_.update(in.boolean("reset", false));
        const std::int64_t every = std::clamp<std::int64_t>(in.integer("every", 2), 1, kMaxEvery);
        const std::int64_t offset = std::max<std::int64_t>(in.integer("offset", 0), 0) % every;

        bool fired = false;
        if (resetEdge_.rose()) {
            hits_ = 0;
        } else if (triggerEdge_.rose()) {
            ++hits_;
            fired = (hits_ + offset) % every == 0;
        }
        const std::int64_t position = hits_ == 0 ? 0 : (hits_ + offset - 1) % every + 1;
        outputs.set("out", fired);
        outputs.set("position", position);
    }

private:
    EdgeDetector triggerEdge_{true};  // ein beim Start schon anliegender Trigger zählt als Treffer
    EdgeDetector resetEdge_;
    std::int64_t hits_{0};
};

}  // namespace

std::vector<values::CpuNodeDefinition> divideNodes() {
    using graph::PortType;
    std::vector<values::CpuNodeDefinition> nodes;
    nodes.push_back(cpuNode(
        "wh.value.divide", "Divide", "Value",
        {valueOutput("out", "Out", PortType::Trigger), valueOutput("position", "Position", PortType::Integer)},
        {toggle("trigger", "Trigger (each switch on counts as a hit)", false),
         integer("every", "Every N hits", 2, 1.0, static_cast<double>(kMaxEvery)),
         integer("offset", "Offset (hits)", 0, 0.0, static_cast<double>(kMaxEvery - 1)),
         toggle("reset", "Reset (each switch on restarts counting)", false)},
        kernelFactory<DivideKernel>()));
    return nodes;
}

}  // namespace whitehole::nodes::detail
