// cue_panel_learn.cpp: die Zeile "Steuerung belegen" der Cuelist (GO, GO −, Fader per MIDI oder DMX anlernen).
//
// Warum eine eigene Datei: cue_panel.cpp und cue_panel_edit.cpp sind schon lang, und das Anlernen ist ein eigener Wunsch des Nutzers:
// Wer eine Cuelist fährt, soll GO, GO − und den Fader direkt hier auf seinen Controller legen können, ohne in die Einstellungen
// oder ins Live-Fenster zu wechseln. Die Knöpfe sind dieselben wie dort (makeLiveLearnButton) und schreiben über das
// Hauptfenster dieselbe Belegung (runtime::LiveBindings); das Panel selbst kennt die Belegung nicht, es zeigt nur, was das
// Hauptfenster ihm als Text gibt.
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

#include <utility>

#include "cue_panel.hpp"

namespace whitehole::studio {

namespace {

constexpr std::array<runtime::LiveFunction, 3> kLearnFunctions{runtime::LiveFunction::Go, runtime::LiveFunction::Back,
                                                              runtime::LiveFunction::Crossfade};

}  // namespace

int CuePanel::learnSlot(runtime::LiveFunction function) noexcept {
    for (std::size_t i = 0; i < kLearnFunctions.size(); ++i) {
        if (kLearnFunctions[i] == function) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void CuePanel::setLearning(std::shared_ptr<midi::MidiStore> midi, std::shared_ptr<const input::DmxStore> dmx, LearnHandler handler) {
    delete learnRow_->layout();
    for (QWidget* child : learnRow_->findChildren<QWidget*>(QString{}, Qt::FindDirectChildrenOnly)) {
        delete child;
    }
    auto* row = new QHBoxLayout{learnRow_};
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(new QLabel{tr("Steuerung belegen:"), learnRow_});
    const std::array<QString, 3> names{tr("GO"), tr("GO −"), tr("Fader")};
    for (std::size_t i = 0; i < kLearnFunctions.size(); ++i) {
        const runtime::LiveFunction function = kLearnFunctions[i];
        learnLabels_[i] = new QLabel{names[i], learnRow_};
        learnButtons_[i] = makeLiveLearnButton(function, midi, dmx,
                                               [handler, function](const LearnedSource& found) {
                                                   if (handler) {
                                                       handler(function, found);
                                                   }
                                               },
                                               learnRow_);
        learnTips_[i] = learnButtons_[i]->toolTip();
        row->addWidget(learnLabels_[i]);
        row->addWidget(learnButtons_[i]);
    }
    row->addStretch(1);
    learnRow_->setVisible(true);
}

void CuePanel::setBindingHints(const QString& go, const QString& back, const QString& fader) {
    const std::array<QString, 3> hints{go, back, fader};
    for (std::size_t i = 0; i < hints.size(); ++i) {
        if (learnLabels_[i] == nullptr || learnButtons_[i] == nullptr) {
            continue;  // vor setLearning
        }
        const QString state = hints[i].isEmpty() ? tr("Noch nicht belegt") : tr("Belegt: %1").arg(hints[i]);
        learnLabels_[i]->setToolTip(state);
        learnButtons_[i]->setToolTip(learnTips_[i] + QLatin1Char('\n') + state);
    }
}

QPushButton* CuePanel::learnButton(runtime::LiveFunction function) const {
    const int slot = learnSlot(function);
    return slot < 0 ? nullptr : learnButtons_[static_cast<std::size_t>(slot)];
}

QString CuePanel::bindingHint(runtime::LiveFunction function) const {
    const int slot = learnSlot(function);
    return slot < 0 || learnLabels_[static_cast<std::size_t>(slot)] == nullptr ? QString{}
                                                                              : learnLabels_[static_cast<std::size_t>(slot)]->toolTip();
}

}  // namespace whitehole::studio
