// settings_dialog.cpp: Umsetzung zu settings_dialog.hpp. Das Fenster "Einstellungen" mit den Seiten Netzwerk, DMX-Eingang, Audio und Node-Standardwerte.
#include "settings_dialog.hpp"
#include "stall_watchdog.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "live_controls_page.hpp"
#include "midi_profile_box.hpp"
#include "midi_settings_page.hpp"
#include "network_interfaces.hpp"
#include "node_defaults_page.hpp"
#include "whitehole/audio/audio_input.hpp"

namespace whitehole::studio {

namespace {

QLabel* note(const QString& text, QWidget* parent) {
    auto* label = new QLabel{text, parent};
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    return label;
}

/// Füllt die Auswahl der Netzwerkkarten. Eine gemerkte Adresse, die es nicht mehr gibt (DHCP, Kabel
/// abgezogen), bleibt als eigener Eintrag stehen, damit die Wahl nicht stillschweigend verschwindet.
void fillCards(QComboBox* combo, const QString& current) {
    combo->addItem(QObject::tr("Automatisch (das System wählt)"), QString{});
    for (const NetworkCard& card : networkCards()) {
        combo->addItem(card.label(), card.address);
    }
    int index = combo->findData(current);
    if (index < 0) {
        combo->addItem(QObject::tr("%1 (nicht gefunden)").arg(current), current);
        index = combo->count() - 1;
    }
    combo->setCurrentIndex(index);
}

QString toQ(const std::string& text) { return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())); }

}  // namespace

SettingsDialog::SettingsDialog(const AppSettings& current, const graph::INodeRegistry& registry, QWidget* parent,
                               std::shared_ptr<midi::MidiStore> midiStore, std::shared_ptr<const input::DmxStore> dmxStore)
    : QDialog{parent} {
    setWindowTitle(tr("Einstellungen"));
    auto* tabs = new QTabWidget{this};
    tabs->addTab(buildNetworkPage(current), tr("Netzwerk"));
    tabs->addTab(buildDmxPage(current), tr("DMX-Eingang"));
    tabs->addTab(buildAudioPage(current), tr("Audio"));
    midiPage_ = new MidiSettingsPage{current.midiInput, current.midiOutput, midiStore, this,
                                     current.midiProfile, current.midiProfiles};
    tabs->addTab(midiPage_, tr("MIDI"));
    controlsPage_ = new LiveControlsPage{current, std::move(midiStore), std::move(dmxStore), this};
    tabs->addTab(controlsPage_, tr("Steuerung"));
    // Master über DMX: eine Einstellung, zwei Seiten (DMX-Eingang und Steuerung) - beide Richtungen abgleichen.
    connect(controlsPage_, &LiveControlsPage::masterDmxChanged, this, [this](std::optional<input::DmxAddress> address) {
        masterDmx_->setChecked(address.has_value());
        if (address) {
            masterProtocol_->setCurrentIndex(address->protocol == input::DmxProtocol::Sacn ? 1 : 0);
            masterUniverse_->setValue(static_cast<int>(address->universe));
            masterChannel_->setValue(static_cast<int>(address->channel));
        }
    });
    const auto masterToControls = [this]() {
        controlsPage_->setMasterDmx(masterDmx_->isChecked()
                                        ? std::optional<input::DmxAddress>{input::DmxAddress{
                                              masterProtocol_->currentIndex() == 1 ? input::DmxProtocol::Sacn : input::DmxProtocol::ArtNet,
                                              static_cast<std::uint32_t>(masterUniverse_->value()),
                                              static_cast<std::uint32_t>(masterChannel_->value())}}
                                        : std::nullopt);
    };
    connect(masterDmx_, &QCheckBox::toggled, this, masterToControls);
    connect(masterProtocol_, &QComboBox::currentIndexChanged, this, masterToControls);
    connect(masterUniverse_, &QSpinBox::valueChanged, this, masterToControls);
    connect(masterChannel_, &QSpinBox::valueChanged, this, masterToControls);
    defaultsPage_ = new NodeDefaultsPage{registry, current.nodeDefaults, this};
    tabs->addTab(defaultsPage_, tr("Node-Standardwerte"));
    auto* buttons = new QDialogButtonBox{QDialogButtonBox::Ok | QDialogButtonBox::Apply | QDialogButtonBox::Cancel, this};
    applyButton_ = buttons->button(QDialogButtonBox::Apply);
    applyButton_->setText(tr("Übernehmen"));
    applyButton_->setToolTip(tr("Die Einstellungen sofort anwenden, ohne den Dialog zu schließen"));
    connect(applyButton_, &QPushButton::clicked, this, [this]() { Q_EMIT applyRequested(settings()); });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* box = new QVBoxLayout{this};
    box->addWidget(tabs);
    box->addWidget(buttons);
    resize(680, 460);
}

QWidget* SettingsDialog::buildNetworkPage(const AppSettings& current) {
    auto* page = new QWidget{this};
    auto* form = new QFormLayout{page};
    outputCard_ = new QComboBox{page};
    inputCard_ = new QComboBox{page};
    fillCards(outputCard_, current.outputInterface);
    fillCards(inputCard_, current.inputInterface);
    form->addRow(tr("Karte zum Senden:"), outputCard_);
    form->addRow(note(tr("Art-Net, sACN und DDP gehen über diese Karte hinaus. Bei „Automatisch“ entscheidet die "
                         "Routingtabelle des Systems, bei mehreren Karten oft die falsche. Eine Karte auswählen, wenn "
                         "die Lichtanlage an einem zweiten Netzwerkanschluss hängt."),
                     page));
    form->addRow(tr("Karte zum Empfangen:"), inputCard_);
    form->addRow(note(tr("Über diese Karte tritt der sACN-Empfang den Multicast-Gruppen bei. Art-Net-Broadcast und "
                         "Unicast-Pakete kommen weiterhin von jeder Karte an."),
                     page));
    form->addRow(note(tr("Die Änderung wirkt sofort nach „OK“."), page));
    return page;
}

QWidget* SettingsDialog::buildDmxPage(const AppSettings& current) {
    auto* page = new QWidget{this};
    auto* form = new QFormLayout{page};
    artnet_ = new QCheckBox{tr("Art-Net empfangen"), page};
    sacn_ = new QCheckBox{tr("sACN (E1.31) empfangen"), page};
    artnet_->setChecked(current.artnetIn);
    sacn_->setChecked(current.sacnIn);
    artnetPort_ = new QSpinBox{page};
    sacnPort_ = new QSpinBox{page};
    for (QSpinBox* port : {artnetPort_, sacnPort_}) {
        port->setRange(1, 65535);
    }
    artnetPort_->setValue(current.artnetPort > 0 ? current.artnetPort : 6454);
    sacnPort_->setValue(current.sacnPort > 0 ? current.sacnPort : 5568);
    form->addRow(artnet_);
    form->addRow(tr("Art-Net-Port (UDP):"), artnetPort_);
    form->addRow(sacn_);
    form->addRow(tr("sACN-Port (UDP):"), sacnPort_);
    // Master-Helligkeit über einen Kanal (Issue #17): ein Fader am Pult fährt den Master-Regler.
    masterDmx_ = new QCheckBox{tr("Master-Helligkeit über einen DMX-Kanal steuern"), page};
    masterDmx_->setChecked(current.masterDmx);
    masterProtocol_ = new QComboBox{page};
    masterProtocol_->addItem(tr("Art-Net"));
    masterProtocol_->addItem(tr("sACN"));
    masterProtocol_->setCurrentIndex(std::clamp(current.masterDmxProtocol, 0, 1));
    masterUniverse_ = new QSpinBox{page};
    masterUniverse_->setRange(0, 32767);
    masterUniverse_->setValue(current.masterDmxUniverse);
    masterChannel_ = new QSpinBox{page};
    masterChannel_->setRange(1, 512);
    masterChannel_->setValue(current.masterDmxChannel);
    form->addRow(masterDmx_);
    form->addRow(tr("Master: Protokoll:"), masterProtocol_);
    form->addRow(tr("Master: Universe:"), masterUniverse_);
    form->addRow(tr("Master: Kanal (1 bis 512):"), masterChannel_);
    form->addRow(note(tr("Der Kanalwert 0 bis 255 setzt den Master auf 0 bis 100 %. Solange Pakete kommen, folgt der "
                         "Master-Regler dem Pult; bleibt das Signal weg, hält der Master seinen Wert. Der Empfang oben "
                         "muss für das gewählte Protokoll eingeschaltet sein."),
                     page));
    form->addRow(note(tr("Die DMX-Nodes im Projekt lesen ihre Werte aus dem Empfang. Standard-Ports sind 6454 (Art-Net) "
                         "und 5568 (sACN); nur ändern, wenn ein anderes Programm sie belegt. Nach der Installation ist "
                         "der Empfang aus; unter Windows fragt die Firewall beim ersten Einschalten nach."),
                     page));
    // Look-Auswahl im Live-Betrieb über einen Kanal (DMX-Fernsteuerung für Live-Modus, Teil 1): ein Kanal
    // wählt den Look wie an einem Szenen-Wahl-Kanal, ein zweiter (optional) die Überblendzeit.
    liveDmx_ = new QCheckBox{tr("Look-Auswahl im Live-Betrieb über einen DMX-Kanal steuern"), page};
    liveDmx_->setChecked(current.liveDmx);
    liveProtocol_ = new QComboBox{page};
    liveProtocol_->addItem(tr("Art-Net"));
    liveProtocol_->addItem(tr("sACN"));
    liveProtocol_->setCurrentIndex(std::clamp(current.liveDmxProtocol, 0, 1));
    liveUniverse_ = new QSpinBox{page};
    liveUniverse_->setRange(0, 32767);
    liveUniverse_->setValue(current.liveDmxUniverse);
    liveSelectChannel_ = new QSpinBox{page};
    liveSelectChannel_->setRange(1, 512);
    liveSelectChannel_->setValue(current.liveDmxSelectChannel);
    liveFadeChannel_ = new QSpinBox{page};
    liveFadeChannel_->setRange(0, 512);
    liveFadeChannel_->setSpecialValueText(tr("aus"));
    liveFadeChannel_->setValue(current.liveDmxFadeChannel);
    form->addRow(liveDmx_);
    form->addRow(tr("Live-Look: Protokoll:"), liveProtocol_);
    form->addRow(tr("Live-Look: Universe:"), liveUniverse_);
    form->addRow(tr("Live-Look: Auswahl-Kanal (1 bis 512):"), liveSelectChannel_);
    form->addRow(tr("Live-Look: Überblendzeit-Kanal (0 = aus):"), liveFadeChannel_);
    form->addRow(note(tr("Der Auswahl-Kanal teilt sich in so viele gleich große Stufen, wie das Projekt Looks hat; "
                         "0 heißt kein Wechsel. Ohne Überblendzeit-Kanal (aus) gilt die im Look gespeicherte Zeit, "
                         "sonst setzt der Kanalwert 0 bis 255 die Zeit auf 0 bis 10 Sekunden. Läuft die Cuelist, "
                         "springt derselbe Kanal stattdessen direkt zu einem Cue (Stufen = Zahl der Cues, der Cue "
                         "behält seine eigene Verzögerung und Überblendzeit). Wirkt nur im laufenden "
                         "Live-Betrieb; bleibt das Signal weg, bleibt der zuletzt gezeigte Look stehen."),
                     page));
    return page;
}

QWidget* SettingsDialog::buildAudioPage(const AppSettings& current) {
    auto* page = new QWidget{this};
    auto* box = new QVBoxLayout{page};
    audioOff_ = new QRadioButton{tr("Aus"), page};
    audioDefault_ = new QRadioButton{tr("Standardgerät des Systems"), page};
    audioDevice_ = new QRadioButton{tr("Gerät:"), page};
    audioFile_ = new QRadioButton{tr("WAV-Datei in Schleife:"), page};
    audioDevices_ = new QComboBox{page};
    audioPath_ = new QLineEdit{page};
    auto* browse = new QPushButton{tr("Wählen …"), page};
    connect(browse, &QPushButton::clicked, this, &SettingsDialog::chooseWav);

    const QString wanted = current.audioSource.startsWith(QStringLiteral("device:")) ? current.audioSource.mid(7) : QString{};
    const auto devices = audio::listCaptureDevices();
    if (devices.ok()) {
        for (const audio::AudioDeviceInfo& device : devices.value()) {
            const QString name = toQ(device.name);
            audioDevices_->addItem(device.isDefault ? tr("%1 (Standard)").arg(name) : name, name);
        }
    }
    if (!wanted.isEmpty() && audioDevices_->findData(wanted) < 0) {
        audioDevices_->addItem(tr("%1 (nicht gefunden)").arg(wanted), wanted);
    }
    if (!wanted.isEmpty()) {
        audioDevices_->setCurrentIndex(audioDevices_->findData(wanted));
    }
    audioDevices_->setEnabled(audioDevices_->count() > 0);
    audioDevice_->setEnabled(audioDevices_->count() > 0);

    if (current.audioSource == QStringLiteral("default")) {
        audioDefault_->setChecked(true);
    } else if (!wanted.isEmpty()) {
        audioDevice_->setChecked(true);
    } else if (current.audioSource.startsWith(QStringLiteral("file:"))) {
        audioFile_->setChecked(true);
        audioPath_->setText(current.audioSource.mid(5));
    } else {
        audioOff_->setChecked(true);
    }

    box->addWidget(audioOff_);
    box->addWidget(audioDefault_);
    auto* deviceRow = new QHBoxLayout;
    deviceRow->addWidget(audioDevice_);
    deviceRow->addWidget(audioDevices_, 1);
    box->addLayout(deviceRow);
    auto* fileRow = new QHBoxLayout;
    fileRow->addWidget(audioFile_);
    fileRow->addWidget(audioPath_, 1);
    fileRow->addWidget(browse);
    box->addLayout(fileRow);
    if (!devices.ok()) {
        box->addWidget(note(tr("Aufnahmegeräte lassen sich nicht auflisten: %1").arg(toQ(devices.error().message)), page));
    } else if (devices.value().empty()) {
        box->addWidget(note(tr("Keine Aufnahmegeräte gefunden. Ein Audio-Interface anschließen und das Fenster neu öffnen."), page));
    }
    box->addWidget(note(tr("Die Quelle speist die Audio-Nodes (Pegel, Frequenzband, Beat, Spektrum)."), page));
    box->addStretch(1);
    return page;
}

void SettingsDialog::chooseWav() {
    QString path;
    {
        const StallPause pause;  // siehe stall_watchdog.hpp
        path = QFileDialog::getOpenFileName(this, tr("WAV-Datei wählen"), QString{}, tr("WAV-Dateien (*.wav)"), nullptr,
                                            QFileDialog::DontUseNativeDialog);  // Windows-Dialog: Erweiterungen stürzten ab
    }
    if (!path.isEmpty()) {
        audioPath_->setText(path);
        audioFile_->setChecked(true);
    }
}

AppSettings SettingsDialog::settings() const {
    AppSettings result;
    result.outputInterface = outputCard_->currentData().toString();
    result.inputInterface = inputCard_->currentData().toString();
    result.artnetIn = artnet_->isChecked();
    result.sacnIn = sacn_->isChecked();
    result.artnetPort = artnetPort_->value();
    result.sacnPort = sacnPort_->value();
    result.masterDmx = masterDmx_->isChecked();
    result.masterDmxProtocol = masterProtocol_->currentIndex();
    result.masterDmxUniverse = masterUniverse_->value();
    result.masterDmxChannel = masterChannel_->value();
    result.liveDmx = liveDmx_->isChecked();
    result.liveDmxProtocol = liveProtocol_->currentIndex();
    result.liveDmxUniverse = liveUniverse_->value();
    result.liveDmxSelectChannel = liveSelectChannel_->value();
    result.liveDmxFadeChannel = liveFadeChannel_->value();
    if (audioDefault_->isChecked()) {
        result.audioSource = QStringLiteral("default");
    } else if (audioDevice_->isChecked() && audioDevices_->currentIndex() >= 0) {
        result.audioSource = QStringLiteral("device:") + audioDevices_->currentData().toString();
    } else if (audioFile_->isChecked() && !audioPath_->text().isEmpty()) {
        result.audioSource = QStringLiteral("file:") + audioPath_->text();
    } else {
        result.audioSource = QStringLiteral("off");
    }
    result.midiInput = midiPage_->input();
    result.midiOutput = midiPage_->output();
    result.midiProfile = midiPage_->profiles()->active();
    result.midiProfiles = midiPage_->profiles()->userProfiles();
    result.liveBindings.clear();
    for (const std::string& line : runtime::serializeBindings(controlsPage_->bindings())) {
        result.liveBindings << QString::fromStdString(line);
    }
    result.cueGoKey = controlsPage_->cueKey(runtime::LiveFunction::Go);
    result.cueBackKey = controlsPage_->cueKey(runtime::LiveFunction::Back);
    result.tempoSource = controlsPage_->tempoSource();
    result.tempoFixedBpm = controlsPage_->tempoFixedBpm();
    result.tempoDmxProtocol = controlsPage_->tempoDmxProtocol();
    result.tempoDmxUniverse = controlsPage_->tempoDmxUniverse();
    result.tempoDmxChannel = controlsPage_->tempoDmxChannel();
    result.nodeDefaults = defaultsPage_->defaults();
    return result;
}

}  // namespace whitehole::studio
