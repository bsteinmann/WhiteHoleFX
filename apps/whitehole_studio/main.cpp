// main.cpp: Einstieg der Qt-Oberfläche.
//
//   whitehole_studio [projekt.whfx] [--run] [--software]
//   whitehole_studio projekt.whfx --grab fenster.png [--frames 40] [--run]    (für die CI)
//
// --grab öffnet das Fenster (mit QT_QPA_PLATFORM=offscreen auch ohne Bildschirm), lässt optional
// einige Frames laufen, speichert ein Bild des Fensters und beendet sich. Das dient als
// Rauchtest der ganzen Oberfläche.
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QIcon>
#include <QPixmap>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>

#include <chrono>
#include <cstdio>
#include <memory>

#include "app_language.hpp"
#include "main_window.hpp"
#include "crash_notice.hpp"
#include "session_marker.hpp"
#include "stall_event_filter.hpp"
#include "scroll_behavior.hpp"
#include "splash.hpp"
#include "stall_watchdog.hpp"

#ifdef WH_STUDIO_HAVE_GPU
#include "whitehole/gpu_webgpu/webgpu_device.hpp"
#endif

using namespace whitehole;

int main(int argc, char** argv) {
    // Ausgabe sofort schreiben: Stürzt ein Rauchtest ab, soll man sehen, wie weit er kam.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QApplication app{argc, argv};
    QApplication::setApplicationName(QStringLiteral("WhiteHoleFX"));
    QApplication::setApplicationVersion(QStringLiteral(WH_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("whitehole-studio"));  // passt zum Starter (.desktop)
    {   // Fenstersymbol (Taskleiste, Titelleiste, Alt-Tab); unter Windows trägt die .exe es zusätzlich selbst (whitehole_studio.rc)
        QIcon icon;
        for (const char* size : {"256", "64", "32"}) {
            icon.addFile(QStringLiteral(":/icons/app-%1.png").arg(QLatin1String{size}));
        }
        app.setWindowIcon(icon);
    }
    whitehole::studio::installScrollBehavior(app);  // Mausrad ändert keine Werte, deutliche Scrollbalken

    // Issue #26: Bei Freeze (Hauptschleife steht über 2 s) oder Absturz den Aufrufstapel ausgeben, auf stderr und in
    // <Cache>/stack.txt. Den Herzschlag liefert ein Timer im Hauptthread.
    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir{}.mkpath(cacheDir);
    const QByteArray stackFile = QDir{cacheDir}.filePath(QStringLiteral("stack.txt")).toLocal8Bit();
    QTimer heartbeat;
    whitehole::studio::StallEventFilter eventTally;
    whitehole::studio::stallSetInfo(WH_VERSION " (" WH_BUILD_ID ")", nullptr);  // Commit und CI-Lauf: ordnen den Bericht dem Build zu
    if (whitehole::studio::startStallWatchdog(stackFile.constData())) {
        app.installEventFilter(&eventTally);
        heartbeat.setInterval(100);
        QObject::connect(&heartbeat, &QTimer::timeout, &whitehole::studio::stallHeartbeat);
        heartbeat.start();
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("WhiteHoleFX Studio"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("projekt"), QStringLiteral("Projektdatei (.whfx)"), QStringLiteral("[projekt]"));
    const QCommandLineOption runOption{QStringLiteral("run"), QStringLiteral("Wiedergabe sofort starten")};
    const QCommandLineOption softwareOption{QStringLiteral("software"), QStringLiteral("Software-Adapter für die GPU bevorzugen")};
    const QCommandLineOption grabOption{QStringLiteral("grab"), QStringLiteral("Fensterbild speichern und beenden"), QStringLiteral("datei.png")};
    const QCommandLineOption framesOption{QStringLiteral("frames"), QStringLiteral("Frames vor --grab (Standard 30 mit --run)"), QStringLiteral("n"), QStringLiteral("30")};
    const QCommandLineOption exerciseOption{QStringLiteral("exercise"), QStringLiteral("vor --grab alle Regler einmal verstellen (Rauchtest)")};
    const QCommandLineOption langOption{QStringLiteral("lang"), QStringLiteral("Sprache der Oberfläche: de, en, fr oder es"), QStringLiteral("code")};
    const QCommandLineOption ctrlNOption{QStringLiteral("ctrl-n"), QStringLiteral("gleich nach dem Start Strg+N (Neu) auslösen (Prüfung für Issue #26)")};
    const QCommandLineOption hangTestOption{QStringLiteral("hang-test"), QStringLiteral("Selbsttest des Wächters: den Hauptthread 4 s anhalten")};
    const QCommandLineOption noSplashOption{QStringLiteral("no-splash"), QStringLiteral("keinen Startbildschirm zeigen")};
    const QCommandLineOption sessionTestOption{QStringLiteral("session-test"), QStringLiteral("Selbsttest der Sitzungsmarke (unsauberes Ende erkennen)")};
    const QCommandLineOption crashTestOption{QStringLiteral("crash-test"), QStringLiteral("Selbsttest des Absturzberichts: stürzt absichtlich ab")};
    parser.addOptions({runOption, softwareOption, grabOption, framesOption, exerciseOption, langOption, ctrlNOption, hangTestOption, crashTestOption, noSplashOption, sessionTestOption});
    parser.process(app);
    if (parser.isSet(sessionTestOption)) {
        return studio::sessionSelfTest() ? 0 : 1;
    }

    // Sprache vor dem ersten Fenster setzen. Die Rauchtests (--grab) prüfen deutsche Texte und laufen deshalb
    // deutsch, außer --lang sagt etwas anderes.
    const bool grabbing = parser.isSet(grabOption);
    const QString language = studio::initialLanguage(parser.isSet(langOption) ? parser.value(langOption)
                                                     : grabbing                ? QStringLiteral("de")
                                                                               : QString{});
    if (!studio::installLanguage(language)) {
        std::fprintf(stderr, "Sprache %s lässt sich nicht laden, es bleibt bei Deutsch.\n", language.toUtf8().constData());
    }

    // Startbildschirm, solange GPU und Fenster entstehen. Nicht bei den Rauchtests der CI und nicht auf Wunsch.
    std::unique_ptr<studio::StartSplash> splash;
    if (!grabbing && !parser.isSet(crashTestOption) && !parser.isSet(hangTestOption) && !parser.isSet(ctrlNOption) &&
        !parser.isSet(noSplashOption) && !qEnvironmentVariableIsSet("WHITEHOLEFX_NO_SPLASH")) {
        splash = std::make_unique<studio::StartSplash>(QStringLiteral(WH_VERSION));
        splash->show();
        splash->step(QObject::tr("Starte …"));
    }

    std::unique_ptr<gpu::IGpuDevice> device;
    QString note;
    if (splash) {
        splash->step(QObject::tr("GPU wird vorbereitet …"));
    }
#ifdef WH_STUDIO_HAVE_GPU
    gpu::WebGpuOptions gpuOptions;
    gpuOptions.forceFallbackAdapter = parser.isSet(softwareOption);
    auto created = gpu::WebGpuDevice::create(gpuOptions);
    if (!created.ok() && !gpuOptions.forceFallbackAdapter) {
        gpuOptions.forceFallbackAdapter = true;
        created = gpu::WebGpuDevice::create(gpuOptions);
    }
    if (created.ok()) {
        // Issue #13: Bei Fehlern, die nur auf echter Hardware auftreten, zählt, welcher Adapter rechnet.
        const std::string adapter = created.value()->adapterName();
        std::fprintf(stderr, "GPU-Adapter: %s%s\n", adapter.c_str(), gpuOptions.forceFallbackAdapter ? " (Software)" : "");
        app.setProperty("whfxGpuAdapter", QString::fromUtf8(adapter.c_str()));
        whitehole::studio::stallSetInfo(nullptr, adapter.c_str());  // für den Absturzbericht
        device = std::move(created).value();
    } else {
        note = QObject::tr("Kein GPU-Adapter: %1").arg(QString::fromUtf8(created.error().message.c_str()));
    }
#else
    note = QObject::tr("Dieses Programm wurde ohne GPU-Backend gebaut (-DWHITEHOLEFX_WEBGPU=ON); es zeigt nur das Layout.");
#endif

    if (splash) {
        splash->step(QObject::tr("Oberfläche wird aufgebaut …"));
    }
    studio::MainWindow window{device.get(), note};
    window.resize(1100, 680);
    if (!grabbing) {
        window.restoreWindowLayout();  // Issue #27; --grab bleibt unabhängig von gespeicherten Einstellungen
    }
    window.show();
    if (splash) {
        splash->finish(&window);
    }
    if (!grabbing && !parser.isSet(crashTestOption)) {
        // Absturz beim letzten Mal? Mit Bericht (Marke pending.txt) oder, wenn der Handler nichts mehr schreiben konnte, nur
        // an der Sitzungsmarke zu erkennen.
        const bool uncleanEnd = studio::beginSession(cacheDir);
        const QString report = studio::takePendingCrashReport(cacheDir);
        if (!report.isEmpty()) {
            studio::showCrashNotice(&window, report);
        } else if (uncleanEnd) {
            studio::showUncleanNotice(&window, cacheDir);
        }
        window.startupUpdateCheck();  // nur nach Zustimmung des Nutzers (Frage beim ersten Start)
    }

    const QStringList args = parser.positionalArguments();
    const bool grab = parser.isSet(grabOption);
    bool opened = false;
    if (!args.isEmpty()) {
        opened = window.openPath(args.first(), !grab);
        if (!opened && grab) {
            return 1;
        }
    }
    if (parser.isSet(runOption) && opened) {
        if (!window.startPlayback(!grab) && grab) {
            return 1;
        }
    }

    if (parser.isSet(hangTestOption)) {
        QApplication::processEvents();
        whitehole::studio::stallForTest(4000);
        QApplication::processEvents();
    }

    if (parser.isSet(crashTestOption)) {
        QApplication::processEvents();
        whitehole::studio::stallCrashTest();
    }

    if (parser.isSet(ctrlNOption)) {
        window.exerciseCtrlN();
    }

    if (!grab) {
        const int code = QApplication::exec();
        studio::endSession(cacheDir);  // ordentliches Ende: Sitzungsmarke löschen
        return code;
    }

    // Rauchtest: einige Frames im Takt, dann Fensterbild.
    QApplication::processEvents();
    bool ok = true;
    if (parser.isSet(runOption)) {
        const int frames = parser.value(framesOption).toInt();
        for (int i = 0; i < frames; ++i) {
            window.tick();
            QApplication::processEvents();
            QThread::msleep(25);
        }
    }
    if (parser.isSet(exerciseOption)) {
        const int changed = window.exerciseParameters();
        std::printf("Regler verstellt: %d\n", changed);
        for (int i = 0; i < 10; ++i) {
            window.tick();
            QApplication::processEvents();
            QThread::msleep(25);
        }
        const QString editorProblem = window.exerciseEditor();
        std::printf("Node-Editor: %s\n", editorProblem.isEmpty() ? "ok" : "FEHLER");
        if (!editorProblem.isEmpty()) {
            std::fprintf(stderr, "Rauchtest fehlgeschlagen: Node-Editor, %s\n", editorProblem.toUtf8().constData());
            return 1;
        }
        const QString selection = window.exerciseSelection();
        std::printf("Node-Auswahl: %s\n", selection.isEmpty() ? "ok" : "FEHLER");
        const QString created = selection.isEmpty() ? window.exerciseNewProject() : QString{};
        std::printf("Neues Projekt: %s\n", created.isEmpty() ? "ok" : "FEHLER");
        const QString transparency = created.isEmpty() ? window.exerciseTransparency() : QString{};
        std::printf("Transparent: %s\n", transparency.isEmpty() ? "ok" : "FEHLER");
        const QString controls = transparency.isEmpty() ? window.exerciseControls() : QString{};
        std::printf("Master/Blackout: %s\n", controls.isEmpty() ? "ok" : "FEHLER");
        const QString dmx = controls.isEmpty() ? window.exerciseDmx() : QString{};
        std::printf("DMX-Eingang: %s\n", dmx.isEmpty() ? "ok" : "FEHLER");
        const QString audio = dmx.isEmpty() ? window.exerciseAudio() : QString{};
        std::printf("Audio-Eingang: %s\n", audio.isEmpty() ? "ok" : "FEHLER");
        const QString palette = audio.isEmpty() ? window.exercisePalette() : QString{};
        std::printf("Node-Palette: %s\n", palette.isEmpty() ? "ok" : "FEHLER");
        const QString live = palette.isEmpty() ? window.exerciseLive() : QString{};
        std::printf("Looks/Live: %s\n", live.isEmpty() ? "ok" : "FEHLER");
        const QString liveWindow = live.isEmpty() ? window.exerciseLiveWindow() : QString{};
        std::printf("Live-Fenster: %s\n", liveWindow.isEmpty() ? "ok" : "FEHLER");
        const QString settingsResult = liveWindow.isEmpty() ? window.exerciseSettings() : QString{};
        std::printf("Einstellungen: %s\n", settingsResult.isEmpty() ? "ok" : "FEHLER");
        const QString stage = settingsResult.isEmpty() ? window.exerciseStageSetup() : QString{};
        std::printf("Stage Config: %s\n", stage.isEmpty() ? "ok" : "FEHLER");
        const QString view3d = stage.isEmpty() ? window.exerciseView3d() : QString{};
        std::printf("3D-Vorschau: %s\n", view3d.isEmpty() ? "ok" : "FEHLER");
        const QString menus = view3d.isEmpty() ? window.exerciseMenus() : QString{};
        std::printf("Menüleiste: %s\n", menus.isEmpty() ? "ok" : "FEHLER");
        const QString cues = menus.isEmpty() ? window.exerciseCues() : QString{};
        std::printf("Cuelist: %s\n", cues.isEmpty() ? "ok" : "FEHLER");
        const QString cueWindow = cues.isEmpty() ? window.exerciseCueWindow() : QString{};
        std::printf("Cuelist-Fenster: %s\n", cueWindow.isEmpty() ? "ok" : "FEHLER");
        const QString cueTriggers = cueWindow.isEmpty() ? window.exerciseCueTriggers() : QString{};
        std::printf("Cuelist-Auslöser: %s\n", cueTriggers.isEmpty() ? "ok" : "FEHLER");
        const QString cueLearn = cueTriggers.isEmpty() ? window.exerciseCueLearn() : QString{};
        std::printf("Cuelist-Anlernen: %s\n", cueLearn.isEmpty() ? "ok" : "FEHLER");
        const QString dmxMonitor = cueLearn.isEmpty() ? window.exerciseDmxMonitor() : QString{};
        std::printf("DMX-Monitor: %s\n", dmxMonitor.isEmpty() ? "ok" : "FEHLER");
        const QString dmxOutputMonitor = dmxMonitor.isEmpty() ? window.exerciseDmxOutputMonitor() : QString{};
        std::printf("DMX-Ausgangs-Monitor: %s\n", dmxOutputMonitor.isEmpty() ? "ok" : "FEHLER");
        const QString languages = dmxOutputMonitor.isEmpty() ? window.exerciseLanguage() : QString{};
        std::printf("Sprachen/Tutorial: %s\n", languages.isEmpty() ? "ok" : "FEHLER");
        const QString update = languages.isEmpty() ? window.exerciseUpdate() : QString{};
        std::printf("Update-Prüfung: %s\n", update.isEmpty() ? "ok" : "FEHLER");
        const QString paramView = update.isEmpty() ? window.exerciseParameterView() : QString{};
        std::printf("Parameterfenster: %s\n", paramView.isEmpty() ? "ok" : "FEHLER");
        const QString groupParams = paramView.isEmpty() ? window.exerciseGroupParameters() : QString{};
        std::printf("Gruppen-Regler: %s\n", groupParams.isEmpty() ? "ok" : "FEHLER");
        const QString splashResult = groupParams.isEmpty() ? studio::splashProblem() : QString{};
        std::printf("Startbild: %s\n", splashResult.isEmpty() ? "ok" : "FEHLER");
        for (const QString& failure : {selection, created, transparency, controls, dmx, audio, palette, live, settingsResult, stage, view3d, menus, cues, cueWindow, cueTriggers, cueLearn, dmxMonitor, dmxOutputMonitor, languages, update, paramView, groupParams, splashResult}) {
            if (!failure.isEmpty()) {
                std::fprintf(stderr, "Rauchtest fehlgeschlagen: %s\n", failure.toUtf8().constData());
                return 1;
            }
        }
        const QString problem = window.problem();
        if (changed <= 0 || !problem.isEmpty()) {
            const char* reason = changed == 0 ? "kein Regler gefunden"
                                 : changed < 0 ? "Zahlenfeld übernimmt bei jeder Taste (Tastaturverfolgung an)"
                                               : nullptr;
            std::fprintf(stderr, "Rauchtest fehlgeschlagen: %s\n", reason != nullptr ? reason : problem.toUtf8().constData());
            return 1;
        }
    }
    window.refreshImage();
    QApplication::processEvents();
    ok = window.grab().save(parser.value(grabOption), "PNG");
    window.stopPlayback();
    return ok ? 0 : 1;
}
