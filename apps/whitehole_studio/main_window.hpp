// main_window.hpp: das Hauptfenster.
//
// Aufgaben: Projekt öffnen (Menü, Drag & Drop, Kommandozeile), Start/Stopp, Netzwerkausgabe ein-
// und ausschalten, Vorschau im Takt der Projekt-Bildrate aktualisieren, Status anzeigen.
//
// Sicherheit: Die Netzwerkausgabe ist nach dem Start AUS. Ein Projekt läuft und zeigt sich, ohne
// dass ein Paket das Haus verlässt; erst "Ausgabe senden" schaltet das ein.
#pragma once

#include <QKeySequence>
#include <QMainWindow>
#include <QTimer>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "app_settings.hpp"
#include "update_checker.hpp"
#include "whitehole/audio/audio_input.hpp"
#include "whitehole/input/dmx_receiver.hpp"
#include "whitehole/midi/midi_receiver.hpp"
#include "whitehole/runtime/midi_live.hpp"
#include "whitehole/nodes/builtin_library.hpp"
#include "whitehole/output/udp_sender.hpp"
#include "whitehole/runtime/gated_sink.hpp"
#include "whitehole/runtime/node_preset.hpp"
#include "whitehole/runtime/player.hpp"

class QAction;
class QActionGroup;
class QDir;
class QDockWidget;
class QLabel;
class QMenu;
class QSlider;
class QToolButton;
class QToolBar;

namespace whitehole::studio {

struct LearnedSource;

class PortLegend;

class LayoutPanel;
class CuePanel;
class CueWindow;
class DmxMonitorPanel;
class DmxMonitorWindow;
class DmxOutputMonitorPanel;
class LivePanel;
class LiveWindow;
class LookPanel;
class NodeEditor;
class NodePalette;
class ParameterPanel;
class PreviewController;
class PreviewWidget;
class FixtureLibraryPage;
class OutputPage;
class StageSetupWindow;
class StageView;
class TestPanel;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    /// `device` darf nullptr sein (Vorschau des Layouts ohne Rendern); `deviceNote` erklärt dann,
    /// warum es kein Gerät gibt. Das Gerät muss das Fenster überleben.
    MainWindow(gpu::IGpuDevice* device, const QString& deviceNote, QWidget* parent = nullptr);
    ~MainWindow() override;

    /// Lädt ein Projekt. Meldet Fehler in der Statuszeile und, wenn `interactive`, in einem Dialog.
    bool openPath(const QString& path, bool interactive = true);
    /// Legt ein neues Projekt an (Vorlage: Matrix mit Farbverlauf). Fragt bei ungespeicherten
    /// Änderungen nach, wenn `interactive`. Lief die Wiedergabe, läuft sie weiter.
    bool newProject(bool interactive = true);
    bool startPlayback(bool interactive = true);
    void stopPlayback();
    /// Ein Frame samt Vorschau (der Timer ruft das auf; Tests und --grab auch).
    void tick();
    void refreshImage();
    /// Live-Betrieb mit „Vorschau teilen“: links die Ausgabe, rechts der vorgeladene Look (main_window_split_preview.cpp).
    void refreshSplitImage(const preview::PreviewOptions& options);

    /// Rauchtest: stellt jeden aktiven Regler einmal um (wie ein Mensch es täte) und liefert die
    /// Zahl der Änderungen. Für --exercise in der CI.
    int exerciseParameters();
    /// Letzter Fehler des Players als Text, leer wenn alles in Ordnung ist.
    [[nodiscard]] QString problem() const;
    /// Rauchtest des Node-Editors (siehe NodeEditor::exercise) samt Rückgängig/Wiederholen über
    /// alles, was bisher geändert wurde; danach ein paar Frames.
    /// Leer bei Erfolg, sonst die Meldung des gescheiterten Schritts.
    QString exerciseEditor();
    /// Rauchtest: ein Klick auf einen Node muss dessen Gruppe im Parameterfenster hervorheben.
    /// Leer bei Erfolg, sonst die Meldung des gescheiterten Schritts.
    QString exerciseSelection();
    /// Rauchtest: "Neu" legt ein lauffähiges Projekt an. Danach ist das neue Projekt geladen.
    QString exerciseNewProject();
    /// Löst "Neu" (Strg+N) aus wie ein Tastendruck, auch ohne geladenes Projekt (main.cpp: --ctrl-n).
    void exerciseCtrlN();
    /// Fensteranordnung zwischen Sitzungen (main_window_layout.cpp): beim Start laden, beim Beenden speichern.
    void restoreWindowLayout();
    void saveWindowLayout();
    /// Vergisst die gemerkte Anordnung; sie gilt ab dem nächsten Start.
    void resetWindowLayout();
    /// Rauchtest: das Kästchen "Transparent" einer Farbe setzt Alpha auf 0 und wieder auf 1.
    QString exerciseTransparency();
    /// Rauchtest: Master-Regler und Blackout-Schalter erreichen den Player; danach ist alles zurückgesetzt.
    QString exerciseControls();
    /// Rauchtest: Eingang-Schalter startet den Empfang; ein Art-Net-Paket über Loopback kommt im Speicher an.
    QString exerciseDmx();
    /// Rauchtest: eine WAV-Datei als Audioquelle wählen; Frames kommen im Speicher an; ausschalten.
    QString exerciseAudio();
    /// Rauchtest: Node-Palette (Filter, Ablegen, Doppelklick, Rückgängig).
    QString exercisePalette();
    /// Rauchtest: Eine zugeklappte Gruppe erscheint im Parameterfenster als ein Eintrag mit ihren Reglern.
    QString exerciseGroupParameters();
    /// Rauchtest: Looks speichern/ordnen/umbenennen, Live-Modus mit Überblendung, GO und Rückkehr.
    QString exerciseLive();
    QString exerciseLiveGrid();  // Teil von exerciseLive: Raster, Felder belegen und leeren (main_window_live_grid.cpp)
    /// Rauchtest: Live-Panel im eigenen Fenster öffnen, Fenster schließen, zurück ins Dock (main_window_live_window.cpp).
    QString exerciseLiveWindow();
    QString exerciseCues();
    /// Rauchtest: Cuelist im eigenen Fenster (Bilder, Vorladen, Mini-Bilder, Schließen; main_window_cue_window.cpp).
    QString exerciseCueWindow();
    /// Rauchtest: Auslöser-Spalte der Cuelist (Klick öffnet nichts, Rechtsklick wählt; main_window_cue_triggers.cpp).
    QString exerciseCueTriggers();
    QString exerciseCueLearn();  // Anlern-Knöpfe der Cuelist (main_window_cue_learn.cpp)
    /// Rauchtest: Fenster "DMX-Monitor" (main_window_dmx_monitor.cpp) öffnet sich mit den Reitern Eingang/
    /// Ausgang; der Eingangs-Reiter zeigt geschriebene Werte an der richtigen Zelle.
    QString exerciseDmxMonitor();
    /// Rauchtest: der Ausgangs-Reiter zeigt gesendete Werte an der richtigen Zelle.
    QString exerciseDmxOutputMonitor();
    /// Rauchtest: Einstellungsdialog (Rundlauf der Felder), Netzwerkkarte wählen, DMX/Audio anwenden.
    QString exerciseSettings();
    QString exerciseNodeDefaults();  // Teil von exerciseSettings (main_window_settings.cpp)
    /// Rauchtest: Stage Config öffnet als eigenes Fenster, zeigt beide Seiten, schließt im Live-Modus und kommt zurück.
    QString exerciseStageSetup();
    /// Rauchtest: Reihenfolge der Menüs, Hilfe-Menü, Kürzelliste, Tooltips, roter Senden-Knopf.
    QString exerciseMenus();
    QString exerciseLanguage();
    /// Rauchtest: Update-Prüfung ohne Netzwerk (Bewertung einer Antwort, Menüeintrag).
    QString exerciseUpdate();
    /// Rauchtest: Parameterfenster (Ansicht Gewählter Node / Alle, Anheften, Suchfeld).
    QString exerciseParameterView();
    /// Beim Start: ggf. einmal um Erlaubnis fragen, dann nach einer neueren Version suchen (main_window_update.cpp).
    void startupUpdateCheck();
    /// Rauchtest: Umschalter 2D/3D, Orbit mit der Maus, Zoom, feste Ansichten.
    QString exerciseView3d();
    QString exerciseTestButton();  // Teil von exerciseView3d
    /// Live-Modus ein- und ausschalten (F9). Eintritt scheitert ohne Looks.
    /// inWindow: das Live-Panel läuft in einem eigenen Fenster (Strg+F9, main_window_live_window.cpp) statt im Dock.
    bool enterLive(int first = 0, bool inWindow = false);
    void leaveLive();
    /// Auftrittsansicht an/aus: im Live-Modus ohne Menüleiste (Schaltfläche "Einstellungen" im Live-Fenster blendet sie ein).
    void setLiveChrome(bool live);
    [[nodiscard]] bool liveMode() const noexcept { return liveMode_; }

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    void nameLayoutParts();  // Objektnamen der Docks, damit Qt ihren Zustand speichern kann
    void buildActions();
    /// Looks und Live-Betrieb (main_window_live.cpp).
    void buildLive();
    void buildLiveWindow();     // Fenster und Aktion "Live-Fenster" (main_window_live_window.cpp)
    void showLiveSurface(bool inWindow);  // Dock oder eigenes Fenster zeigen
    void restoreLivePanel();              // Panel zurück ins Dock, Fenster zu
    void refreshLiveWindowImage();        // Bild der Ausgabe im Live-Fenster
    void buildCueWindow();                // Fenster und Aktion "Cuelist-Fenster" (main_window_cue_window.cpp)
    void openCueWindow();                 // Tabelle ins Fenster, Vorladen im Player an
    void closeCueWindow();                // Tabelle zurück ins Dock, Vorladen aus
    [[nodiscard]] bool cueWindowShown() const;
    void refreshCueWindowImages();        // Ausgabe und nächster Cue im Cuelist-Fenster
    void refreshCueNext(const preview::PreviewOptions& options);
    void updateSplitPreview();            // geteilte Vorschau und Vorladen im Player: Haken im Live-Panel oder offenes Fenster
    /// Fenster "Stage Config" (main_window_stage.cpp): Menü Stage Config, Layout und Patch = F4.
    void buildStageConfig(QMenu* menu);
    void refreshStageViews();  // beide Bühnenansichten (groß und klein) neu zeichnen, mit der aktuellen Auswahl  // Menü "Stage Config": Fixture hinzufügen, Layout und Patch (F4), Testmodus
    /// Vorschau-Ansicht (main_window_view3d.cpp): 2D zum Bearbeiten oder eine der 3D-Ansichten.
    enum class ViewMode { Edit2d, Free3d, Front, Side, Top };
    void buildView3d(QMenu* menu);
    void buildView3dStyle(QMenu* menu);  // Untermenü "3D-Darstellung": Aus-LEDs und Schein
    [[nodiscard]] preview::Camera3d styled(preview::Camera3d camera) const;  // Darstellungswahl in die Kamera schreiben
    void applyView3dStyle();
    void setViewMode(ViewMode mode);
    void onCameraChanged(const preview::Camera3d& camera);
    void resetLive();
    /// Cuelist (main_window_cues.cpp): Start wechselt in den Live-Modus, Stopp lässt den Live-Modus stehen.
    void startCues();
    void stopCues();
    void hideEditDocks(bool keepEditor = false);  // Live-Modus: Editor-Docks verstecken (im Live-Fenster nicht) ...
    void showEditDocks();  // ... und danach wieder zeigen
    /// Dock "Nodes": Palette und Node-Editor (main_window_editor.cpp).
    void buildEditorDock();
    /// Docks "DMX-Monitor" und "DMX-Ausgangs-Monitor" (main_window_dmx_monitor.cpp): reine Anzeige aller
    /// 512 Kanäle eines Universe, je einmal für Eingang und Ausgang.
    void buildDmxMonitor();
    /// Füllt das Menü "Beispiele" aus den Ordnern neben dem Programm; leer, wenn es keine gibt.
    void fillExamplesMenu(QMenu* menu);
    bool fillExamplesFrom(QMenu* menu, const QDir& dir);  // rekursiv; true, wenn Projekte gefunden wurden
    void updateActions();
    void updateStatus();
    void reportError(const QString& title, const std::string& message, bool interactive);
    void onGraphEdited(bool structural);
    void onLayoutEdited();
    void updateTitle();
    /// Fragt bei ungespeicherten Änderungen nach. Wahr, wenn weitergemacht werden darf.
    bool confirmDiscard();
    void onUndo();
    void onRedo();
    void afterRestore();
    /// Bearbeiten > Strenge Eingänge (main_window_editor.cpp): schaltet den strengen Modus im Player um.
    void onStrictInputs(bool on);
    void updateUndoActions();
    void onNew();
    void onOpen();
    void onReload();
    void onSave();
    void onSaveAs();
    /// Gemeinsamer Rest nach dem Laden oder Anlegen eines Projekts: alle Ansichten neu aufbauen.
    void afterLoad(const QString& message);
    /// Baut das Parameterfenster neu auf und hebt den ausgewählten Node wieder hervor.
    void refreshParameters();
    /// Ein Node im Editor wurde angeklickt: Parameterfenster zeigt seine Parameter.
    void onNodeSelected();
    /// Master-Regler, Blackout-Schalter und die Liste "Zuletzt geöffnet" (main_window_controls.cpp).
    void buildControls(QToolBar* bar);
    void onMaster(int percent);
    void onBlackout(bool on);
    /// Banner oben rechts in der Vorschau: BLACKOUT und/oder TESTMODUS.
    void updateBanner();
    void fillRecentMenu();
    void rememberRecent(const QString& path);
    void forgetRecent(const QString& path);
    /// Ein Testbild wurde ein- oder ausgeschaltet: Banner in der Vorschau und Statuszeile anpassen.
    void onTestPatternChanged();
    /// DMX-Eingang (main_window_dmx.cpp): Empfänger nach appSettings_ starten/stoppen. Liefert den Fehlertext
    /// (leer = in Ordnung); bei einem Fehler sind beide Protokolle in appSettings_ aus.
    QString applyDmxInput();
    QString applyMidi();  // öffnet die gewählten MIDI-Ports; Fehlertext oder leer
    [[nodiscard]] bool midiNeedsApply(const AppSettings& before) const;
    void applyMidiProfile();  // Live-Profil aus appSettings_ an den Controller geben
    void midiTick();          // Controller-Ereignisse im Live-Modus, LED-Rückmeldung (jeden Frame)
    QString exerciseMidiLive();
    /// Gelernte Quelle für eine Live-Funktion übernehmen (Live-Fenster; schreibt AppSettings::liveBindings bzw. Master über DMX).
    void learnLiveControl(runtime::LiveFunction function, const LearnedSource& found);  // Rauchtest: Profilverwaltung und Pad -> Look ohne Gerät (main_window_midi_live.cpp)
    void syncDmxUniverses();
    /// Master über DMX (main_window_dmx.cpp): gibt die Wahl aus appSettings_ an den Player; der Regler folgt dem Pult.
    void applyMasterDmx();
    void applyTempo();  // Quelle, fester Wert und DMX-Kanal der gemeinsamen Tempo-Uhr an den Player (main_window_dmx.cpp)
    void followMasterDmx();
    /// Live-Look über DMX (main_window_dmx.cpp, DMX-Fernsteuerung für Live-Modus): gibt die Wahl aus appSettings_
    /// an den Player; der Kanal wählt den Look, solange der Live-Betrieb läuft.
    void applyLiveDmx();
    void applyCueLearnHints();  // zeigt im Cuelist-Dock, worauf GO, GO − und der Fader belegt sind (main_window_cue_learn.cpp)
    void applyCueKeys();  // Tasten für GO und GO − (AppSettings) an Live-Fenster und Cuelist-Dock (main_window_cues.cpp)
    [[nodiscard]] QString dmxStatusText() const;
    /// Rechtsklick im DMX-Monitor (Eingang), Schritt 3 des DMX-Patch/Monitor-Gitters (siehe CLAUDE.md):
    /// macht den angeklickten Kanal zum Master-Helligkeit- bzw. Live-DMX-Kanal und speichert das wie die
    /// Wahl im Einstellungen-Dialog (main_window_dmx.cpp).
    void assignMasterDmx(input::DmxProtocol protocol, std::uint32_t universe, std::uint32_t channel);
    void assignLiveDmxSelect(input::DmxProtocol protocol, std::uint32_t universe, std::uint32_t channel);
    void assignLiveDmxFade(input::DmxProtocol protocol, std::uint32_t universe, std::uint32_t channel);
    /// Rechtsklick im DMX-Monitor, Untermenü "Node" (bis 15.11. "DMX Out" genannt, siehe CLAUDE.md -
    /// umbenannt wegen der Verwechslung mit dem gleichnamigen Node wh.output.dmx): setzt
    /// Protokoll/Universe/Kanal eines schon vorhandenen wh.value.dmx/wh.value.dmxcolor-Nodes auf diese
    /// Adresse - dieselben drei Parameter ("source", "universe", "channel"), die der Node-Editor auch setzt.
    /// lookIndex (Bugfix, siehe CLAUDE.md): nullopt heißt, der Node steht im gerade offenen Graphen
    /// (player_->setParameter greift); sonst steht er in Player::looks()[*lookIndex], einem gerade nicht
    /// geladenen Look, und player_->setLookNodeParameter() muss den jeweiligen Look-Graphen direkt treffen.
    void patchDmxValueNode(NodeId node, std::optional<std::size_t> lookIndex, input::DmxProtocol protocol,
                            std::uint32_t universe, std::uint32_t channel);
    /// Rechtsklick im DMX-Ausgangs-Monitor, neues Untermenü "Node" (Gegenstück zu patchDmxValueNode, für die
    /// Schreib-Richtung): patcht den Pool-Bereich eines schon vorhandenen wh.output.dmx/wh.output.dmxcolor-
    /// Nodes auf diese Adresse, über Player::patchDmxOutputValueNode (legt einen DmxChannelPatch an oder
    /// aktualisiert den bestehenden - der Node selbst hat keine eigene Adresse, nur einen Pool-Kanal, siehe
    /// dmx_listener.hpp). Anders als bei patchDmxValueNode kein lookIndex nötig: dmxPatches ist
    /// projektweit, nicht Teil eines einzelnen Graphen, also unabhängig davon, ob der Node gerade im
    /// offenen Graphen oder in einem Look steckt.
    void patchDmxOutputValueNode(std::uint16_t poolChannel, std::uint16_t count, output::Protocol protocol,
                                  std::uint32_t universe, std::uint32_t channel);
    /// Audio-Eingang (main_window_audio.cpp). `choice`: "off", "default", "device:<Name>" oder "file:<Pfad>".
    /// Liefert den Fehlertext (leer = in Ordnung; bei einem Fehler bleibt der Eingang aus).
    QString applyAudioChoice(const QString& choice);
    /// Einstellungen (main_window_settings.cpp): Menü, Dialog, Anwenden. `applySettings` setzt Netzwerkkarte,
    /// DMX-Eingang und Audioquelle um und liefert die Fehlertexte (leer = alles angewendet); `persist` speichert
    /// die Wahl beim Nutzer (nicht beim Start: eine nicht mehr vorhandene Karte soll die Wahl nicht löschen).
    void buildSettings(QMenu* editMenu);
    /// Hilfe-Menü und Kürzelliste (main_window_help.cpp).
    void buildHelp(QMenu* help);
    void buildUpdateActions(QMenu* help);
    void checkForUpdates(bool userInitiated);
    void showUpdateResult(const UpdateChecker::Result& result, bool userInitiated);
    UpdateChecker* updateChecker_{nullptr};
    QAction* autoUpdateAction_{nullptr};
    bool updateUserInitiated_{false};
    void buildLanguageMenu(QMenu* help);
    void chooseLanguage(const QString& code);
    void showTutorial();
    [[nodiscard]] std::vector<std::pair<QString, QString>> shortcutList() const;  // (Kürzel, Name), nach Name
    void showShortcuts();
    /// Schwebendes Fenster mit den Farben und Formen der Ports (port_legend.hpp); wird beim ersten Mal angelegt.
    void showPortLegend();
    PortLegend* portLegend_{nullptr};
    void showAbout();
    void addShortcutHints();  // hängt das Kürzel an Tooltips, die keins nennen
    void openSettings();
    QString applySettings(const AppSettings& wanted, bool persist);
    [[nodiscard]] QString audioStatusText() const;
    void onTogglePlayback(bool run);
    void onToggleSending(bool send);

    std::unique_ptr<nodes::BuiltinLibrary> library_;
    std::unique_ptr<output::UdpSender> udp_;
    std::unique_ptr<runtime::GatedPacketSink> gate_;
    std::unique_ptr<runtime::Player> player_;
    std::unique_ptr<runtime::PresetStore> groupLibrary_;  // Ordner mit gespeicherten Gruppen (Bibliothek in der Palette)
    std::unique_ptr<runtime::PresetStore> presets_;  // Ordner mit Node-Presets im Datenordner des Nutzers
    std::unique_ptr<input::DmxReceiver> dmxReceiver_;  // nach library_: liest/schreibt dessen Speicher
    std::shared_ptr<midi::MidiStore> midiStore_;         // letzter MIDI-Zustand (Controller)
    std::unique_ptr<midi::MidiReceiver> midiReceiver_;   // schreibt in midiStore_
    std::unique_ptr<midi::IMidiOutput> midiOutput_;      // LED-Rückmeldung des Controllers
    std::unique_ptr<runtime::MidiLiveController> midiLive_;  // nach midiOutput_ und player_: benutzt beide
    AppSettings appSettings_;                           // was gerade angewendet ist (Netzwerkkarten, DMX, Audio)
    QAction* settingsAction_{nullptr};
    std::unique_ptr<audio::AudioInput> audioInput_;    // nach library_: schreibt in dessen Audio-Speicher
    QString audioChoice_{QStringLiteral("off")};       // gewählte Quelle, siehe applyAudioChoice
    QString deviceNote_;

    PreviewWidget* preview_{nullptr};
    PreviewController* previewController_{nullptr};
    ParameterPanel* parameters_{nullptr};
    NodeEditor* editor_{nullptr};
    NodePalette* palette_{nullptr};
    QDockWidget* dock_{nullptr};
    QDockWidget* editorDock_{nullptr};
    LayoutPanel* layoutPanel_{nullptr};
    TestPanel* testPanel_{nullptr};
    OutputPage* outputPage_{nullptr};        // Seite "Ausgabe" im Stage Config (Ziele und Patch)
    FixtureLibraryPage* fixturePage_{nullptr};  // Seite "Fixtures" im Stage Config (Fixtures anlegen)
    StageView* testView_{nullptr};  // Bühne mit den Farben des Testbilds im Reiter Test
    StageView* stageView_{nullptr};  // Seite "Ansicht" im Stage Config (die kleine Ansicht gehört dem LayoutPanel)
    StageSetupWindow* stageSetup_{nullptr};  // eigenes Fenster mit Layout und Testmodus
    QAction* stageSetupAction_{nullptr};     // "Layout und Patch" (F4)
    QMenu* stageMenu_{nullptr};              // Menü "Stage Config"; im Live-Modus gesperrt
    bool stageWasOpen_{false};               // war es offen, als der Live-Modus begann?
    LookPanel* lookPanel_{nullptr};
    QDockWidget* lookDock_{nullptr};
    LivePanel* livePanel_{nullptr};
    CuePanel* cuePanel_{nullptr};
    QDockWidget* cueDock_{nullptr};
    CueWindow* cueWindow_{nullptr};
    QAction* cueWindowAction_{nullptr};  // "Cuelist-Fenster" (Strg+F10)
    bool cueDockWasVisible_{false};      // stand das Dock offen, bevor die Tabelle ins Fenster zog?
    DmxMonitorPanel* dmxMonitorPanel_{nullptr};
    DmxOutputMonitorPanel* dmxOutputMonitorPanel_{nullptr};
    DmxMonitorWindow* dmxMonitorWindow_{nullptr};  // eigenes Fenster mit beiden Monitoren als Reiter
    QAction* dmxMonitorAction_{nullptr};           // "DMX-Monitor …" (F6)
    QDockWidget* liveDock_{nullptr};
    QAction* liveAction_{nullptr};
    QAction* liveWindowAction_{nullptr};  // "Live-Fenster" (Strg+F9)
    LiveWindow* liveWindow_{nullptr};
    QAction* saveLookAction_{nullptr};
    std::vector<QAction*> liveLockedActions_;  // Datei-Einträge, die im Live-Modus gesperrt sind
    QToolButton* sendButton_{nullptr};  // "Ausgabe senden" in der Leiste: rot, solange wirklich gesendet wird
    QKeySequence runShortcut_;  // Leertaste: im Live-Modus gehört sie dem GO-Knopf
    std::vector<QDockWidget*> hiddenByLive_;  // Docks, die der Live-Modus versteckt hat (kommen danach zurück)
    bool liveMode_{false};
    bool liveInWindow_{false};  // das Live-Panel steckt im eigenen Fenster; die Menüleiste bleibt dann sichtbar
    ViewMode viewMode_{ViewMode::Edit2d};
    QActionGroup* viewGroup_{nullptr};
    std::array<QAction*, 5> viewActions_{};
    QAction* testAction_{nullptr};  // Knopf "Testmodus" in der Ansichtsleiste, spiegelt TestPanel::active()
    preview::Camera3d freeCamera_;  // zuletzt frei gedrehte Kamera: "3D" kehrt dorthin zurück
    preview::OffLeds offLeds3d_{preview::OffLeds::Hidden};  // Darstellung ausgeschalteter LEDs in 3D
    bool glow3d_{false};  // leuchtende LEDs in 3D additiv mit Schein
    QLabel* statusLabel_{nullptr};
    QTimer timer_;
    QTimer statusTimer_;

    QAction* newAction_{nullptr};
    QAction* openAction_{nullptr};
    QAction* saveAction_{nullptr};
    QAction* reloadAction_{nullptr};
    QAction* saveAsAction_{nullptr};
    QAction* undoAction_{nullptr};
    QAction* strictAction_{nullptr};  // Bearbeiten > Strenge Eingänge (Issue #25)
    QAction* redoAction_{nullptr};
    QAction* runAction_{nullptr};
    QAction* sendAction_{nullptr};
    QAction* quitAction_{nullptr};
    QAction* blackoutAction_{nullptr};
    QSlider* masterSlider_{nullptr};
    QLabel* masterLabel_{nullptr};
    QMenu* recentMenu_{nullptr};
};

}  // namespace whitehole::studio
