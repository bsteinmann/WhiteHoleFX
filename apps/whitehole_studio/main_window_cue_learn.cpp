// main_window_cue_learn.cpp: Anlernen von GO, GO − und Fader in der Cuelist (Teil von MainWindow) samt Rauchtest.
//
// Warum es das gibt: Die Cuelist-Zeile "Steuerung belegen" (cue_panel_learn.cpp) kennt die Belegung nicht; sie schreibt das
// Hauptfenster über learnLiveControl in dieselben Einstellungen wie Live-Fenster und Reiter "Steuerung" (eine Wahrheit).
// Hier steht der Teil, der der Zeile sagt, worauf die drei Funktionen gerade liegen (MIDI aus eigener Belegung oder Profil,
// DMX aus der eigenen Belegung), und der Rauchtest, der den ganzen Weg prüft: Knopf drücken, am "Controller" (MidiStore)
// eine Taste anschlagen, Belegung und Hinweis kommen an.
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QPushButton>
#include <QStringList>
#include <QThread>

#include <optional>
#include <string>
#include <vector>

#include "cue_panel.hpp"
#include "live_learn.hpp"
#include "main_window.hpp"
#include "midi_profile_box.hpp"
#include "whitehole/midi/midi_message.hpp"
#include "whitehole/runtime/live_bindings.hpp"

namespace whitehole::studio {

void MainWindow::applyCueLearnHints() {
    if (cuePanel_ == nullptr) {
        return;
    }
    std::vector<std::string> lines;
    for (const QString& line : appSettings_.liveBindings) {
        lines.push_back(line.toStdString());
    }
    const runtime::LiveBindings bindings = runtime::parseBindings(lines);
    const midi::LiveProfile profile = findLiveProfile(appSettings_.midiProfiles, appSettings_.midiProfile);
    const auto describe = [&](runtime::LiveFunction function) {
        QStringList parts;
        if (const runtime::MidiBinding note = runtime::effectiveMidi(bindings, profile, function); note.number >= 0) {
            parts << tr("MIDI: %1").arg(describeMidi(note, function));
        }
        if (const std::optional<input::DmxAddress>& dmx = bindings.dmxOf(function)) {
            parts << tr("DMX: %1").arg(describeDmx(*dmx));
        }
        return parts.join(QStringLiteral("; "));
    };
    cuePanel_->setBindingHints(describe(runtime::LiveFunction::Go), describe(runtime::LiveFunction::Back),
                               describe(runtime::LiveFunction::Crossfade));
}

QString MainWindow::exerciseCueLearn() {
    const auto fail = [this](const QString& what) { return QStringLiteral("Cuelist-Anlernen: ") + what + problem(); };
    using runtime::LiveFunction;
    const AppSettings before = appSettings_;
    const auto restore = [&]() { (void)applySettings(before, true); };

    // 1. Die drei Knöpfe stehen da (GO, GO −, Fader), andere Funktionen haben keinen
    for (const LiveFunction function : {LiveFunction::Go, LiveFunction::Back, LiveFunction::Crossfade}) {
        const QPushButton* button = cuePanel_->learnButton(function);
        if (button == nullptr || !button->isEnabled() || button->isChecked()) {
            return fail(QStringLiteral("Lernen-Knopf fehlt oder ist gesperrt: "));
        }
    }
    if (cuePanel_->learnButton(LiveFunction::Stop) != nullptr || cuePanel_->learnButton(LiveFunction::Master) != nullptr) {
        return fail(QStringLiteral("Die Cuelist bietet Lernen für Funktionen an, die nicht zu ihr gehören: "));
    }

    // 2. Eine vorhandene Belegung steht in den Hinweisen (MIDI und DMX getrennt)
    AppSettings bound = before;
    bound.liveBindings = QStringList{QStringLiteral("go midi 2 40"), QStringLiteral("back dmx artnet 1 6"),
                                     QStringLiteral("crossfade midi 0 48")};
    (void)applySettings(bound, true);
    if (!cuePanel_->bindingHint(LiveFunction::Go).contains(describeMidi(runtime::MidiBinding{2, 40}, LiveFunction::Go)) ||
        !cuePanel_->bindingHint(LiveFunction::Back).contains(describeDmx(input::DmxAddress{input::DmxProtocol::ArtNet, 1, 6})) ||
        !cuePanel_->bindingHint(LiveFunction::Crossfade).contains(describeMidi(runtime::MidiBinding{0, 48}, LiveFunction::Crossfade))) {
        restore();
        return fail(QStringLiteral("Die Hinweise zeigen die Belegung nicht: "));
    }

    // 3. Knopf drücken, Taste am Controller anschlagen: die Belegung wird geschrieben und der Hinweis aktualisiert
    QPushButton* goButton = cuePanel_->learnButton(LiveFunction::Go);
    goButton->click();
    if (!goButton->isChecked() || !liveLearnActive()) {
        restore();
        return fail(QStringLiteral("Der Lernen-Knopf wartet nicht: "));
    }
    library_->midi->apply(midi::noteOn(0, 77, 127));
    QElapsedTimer waited;
    waited.start();
    while (goButton->isChecked() && waited.elapsed() < 3000) {  // der Knopf fragt alle 100 ms nach
        QCoreApplication::processEvents();
        QThread::msleep(10);
    }
    const bool learned = !goButton->isChecked() && appSettings_.liveBindings.contains(QStringLiteral("go midi 0 77")) &&
                         cuePanel_->bindingHint(LiveFunction::Go).contains(describeMidi(runtime::MidiBinding{0, 77}, LiveFunction::Go));
    if (!learned || liveLearnActive()) {
        if (goButton->isChecked()) {
            goButton->click();  // Lernen abbrechen, sonst bleibt der Controller gesperrt
        }
        restore();
        return fail(QStringLiteral("Eine angeschlagene Taste wird nicht als GO gelernt: "));
    }

    // 4. Zweiter Klick bricht das Lernen ab, ohne etwas zu ändern
    QPushButton* faderButton = cuePanel_->learnButton(LiveFunction::Crossfade);
    faderButton->click();
    const bool armed = faderButton->isChecked() && liveLearnActive();
    faderButton->click();
    if (!armed || faderButton->isChecked() || liveLearnActive() ||
        !appSettings_.liveBindings.contains(QStringLiteral("crossfade midi 0 48"))) {
        restore();
        return fail(QStringLiteral("Abbrechen des Lernens beim Fader klappt nicht: "));
    }
    restore();
    if (appSettings_.liveBindings != before.liveBindings) {
        return fail(QStringLiteral("Die Belegung wird nicht zurückgesetzt: "));
    }
    return problem();
}

}  // namespace whitehole::studio
