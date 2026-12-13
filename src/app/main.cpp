#include <QApplication>
#include <QCommandLineParser>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QScreen>
#include <QTextStream>
#include <QTimer>
#include <clocale>
#include <windows.h>

#include "app/Shots.h"
#include "app/SingleInstance.h"
#include "app/Theme.h"
#include "app/Ui.h"
#include "app/VideoWindow.h"
#include "core/AppCore.h"
#include "core/Engine.h"
#include "core/FileTypes.h"
#include "core/Lang.h"
#include "core/Thumbnailer.h"
#include "media/MpvPlayer.h"
#include "render/RenderThread.h"

namespace {

// Measurements for the tests (--log).
void writeLog(const QString& path, qint64 ms, const FrameStats& s, MpvPlayer* current, std::array<MpvPlayer*, 2> players) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return;
    QTextStream out(&f);
    out << "ran=" << ms << "ms hwdec=" << current->property("hwdec-current") << " codec=" << current->property("video-format")
        << " size=" << current->videoWidth() << 'x' << current->videoHeight() << " fps=" << current->property("container-fps")
        << "\n";
    out << "shown=" << s.shown << " switches=" << s.switches << " maxGapMs=" << s.maxGapMs
        << " maxSwitchGapMs=" << s.maxSwitchGapMs << " videoMs=" << s.videoMs << " presentMs=" << s.presentMs << "\n";
    for (MpvPlayer* m : players)
        out << "drops: decoder=" << m->property("decoder-frame-drop-count") << " output=" << m->property("frame-drop-count")
            << " delayed=" << m->property("vo-delayed-frame-count") << "\n";
}

}  // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("WallPlayer"));
    app.setStyle(QStringLiteral("Fusion"));
    app.setStyleSheet(Theme::styleSheet());
    app.setQuitOnLastWindowClosed(false);
    std::setlocale(LC_NUMERIC, "C");  // required by libmpv

    QCommandLineParser cli;
    cli.addHelpOption();
    cli.addPositionalArgument("files", "Videos, pictures, folders or playlists to play.");
    const QCommandLineOption screenOpt("screen", "Output screen number.", "n");
    const QCommandLineOption langOpt("lang", "Interface language: en, pl, de, es, it, fr.", "code");
    const QCommandLineOption secondsOpt("seconds", "Quit after this time.", "s", "0");
    const QCommandLineOption logOpt("log", "Write measurements to this file.", "file");
    const QCommandLineOption hwdecOpt("hwdec", "mpv hwdec mode.", "mode", "auto-safe");
    const QCommandLineOption muteOpt("mute", "No sound.");
    const QCommandLineOption mpvOpt("mpv", "Extra mpv option, can be repeated.", "name=value");
    const QCommandLineOption shotsOpt("shots", "Save pictures of the interface into this folder and quit.", "dir");
    const QCommandLineOption registerOpt("register", "Offer WallPlayer as a video player in Windows and quit.");
    const QCommandLineOption unregisterOpt("unregister", "Remove that registration and quit.");
    const QCommandLineOption simulateOpt("simulate", "Pretend the monitor has this size, e.g. 1080x1920.", "WxH");
    cli.addOptions({simulateOpt, screenOpt, langOpt, secondsOpt, logOpt, hwdecOpt, muteOpt, mpvOpt, shotsOpt, registerOpt,
                    unregisterOpt});
    cli.process(app);

    if (cli.isSet(registerOpt)) {
        FileTypes::registerPlayer(QApplication::applicationFilePath());
        return 0;
    }
    if (cli.isSet(unregisterOpt)) {
        // Also what the uninstaller calls: a registration of another copy stays.
        if (!FileTypes::registeredElsewhere(QApplication::applicationFilePath())) FileTypes::unregisterPlayer();
        return 0;
    }

    // Absolute paths: the running program has another working folder.
    QStringList arguments;
    for (const QString& a : cli.positionalArguments()) arguments << QFileInfo(a).absoluteFilePath();
    // A simulation runs beside the player and must not touch its settings.
    const QStringList wanted = cli.value(simulateOpt).split('x');
    const QSize simulated(wanted.value(0).toInt(), wanted.value(1).toInt());
    if (!simulated.isEmpty() && !qEnvironmentVariableIsSet("WALLPLAYER_PROFILE"))
        qputenv("WALLPLAYER_PROFILE", (Settings::profileDir() + "/simulate").toUtf8());
    SingleInstance instance(Settings::profileDir());
    if (!instance.primary() && !cli.isSet(shotsOpt)) return instance.send(arguments) ? 0 : 1;

    MpvPlayer playerA(cli.value(hwdecOpt), cli.values(mpvOpt)), playerB(cli.value(hwdecOpt), cli.values(mpvOpt));
    VideoWindow video;
    const QList<QScreen*> screens = app.screens();
    video.setScreen(app.primaryScreen());
    video.setGeometry(app.primaryScreen()->geometry());
    // Screenshot and measurement runs must not take the keyboard from the person at the computer.
    if (cli.isSet(shotsOpt) || cli.isSet(logOpt)) video.setFlag(Qt::WindowDoesNotAcceptFocus);
    video.create();

    RenderThread renderer(reinterpret_cast<HWND>(video.winId()), {&playerA, &playerB});
    Engine engine({&playerA, &playerB}, &renderer);
    AppCore core(&engine, &renderer);
    // The language must be set before any widget is created.
    if (cli.isSet(langOpt)) Lang::set(cli.value(langOpt));
    if (cli.isSet(muteOpt)) engine.setMuted(true);
    Thumbnailer thumbs;
    Ui ui(&video);
    ui.setOffscreen(cli.isSet(shotsOpt));
    ui.setSimulated(simulated);
    ui.attach(&core, &thumbs);

    // The computer must not sleep or start the screen saver during a show.
    SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);

    QObject::connect(&renderer, &RenderThread::failed, &app, [](const QString& message) {
        qCritical("%s", qPrintable(message));
        qApp->exit(1);
    });
    bool ready = false;
    QScreen* offer = nullptr;  // a second screen the person is asked about
    // Another start of the program: its files are played here.
    QObject::connect(&instance, &SingleInstance::received, &app, [&](const QStringList& files) {
        if (!ready)
            arguments = files;
        else
            core.open(files);
        video.requestActivate();
    });
    QObject::connect(&renderer, &RenderThread::ready, &app, [&] {
        ready = true;
        if (!arguments.isEmpty()) {
            core.open(arguments);
        } else if (!core.files().isEmpty()) {
            core.start();
        } else {
            ui.showBar(true);  // nothing to play: do not leave a black screen without a way out
            ui.showPlaylist(true);
        }
        // Not when a file was opened, when another question is up, or in test runs.
        if (arguments.isEmpty() && !offer && !cli.isSet(shotsOpt) && !cli.isSet(logOpt) && simulated.isEmpty())
            QTimer::singleShot(1500, &ui, [&ui] { ui.askDefaultPlayer(); });
    });

    // Which screen gets the picture.
    QScreen* output = app.primaryScreen();
    if (cli.isSet(screenOpt)) {
        output = screens.value(cli.value(screenOpt).toInt(), output);
    } else if (screens.size() > 1 && !cli.isSet(shotsOpt) && simulated.isEmpty()) {
        // A file opened on its own is shown at once, without the question.
        const Settings& s = core.settings();
        QScreen* remembered = nullptr;
        QScreen* other = nullptr;
        for (QScreen* screen : screens) {
            if (screen->name() == s.outputScreen) remembered = screen;
            if (screen != app.primaryScreen() && !other) other = screen;
        }
        if (s.secondScreen == Settings::SecondScreen::Always)
            output = remembered ? remembered : other;
        else if (s.secondScreen == Settings::SecondScreen::Ask && arguments.size() != 1)
            offer = remembered && remembered != app.primaryScreen() ? remembered : other;
    }
    ui.setOutput(output);
    renderer.start(QThread::HighPriority);
    if (offer) ui.askSecondScreen(offer);

    if (cli.isSet(shotsOpt)) takeShots(cli.value(shotsOpt), ui, core, video);
    const double seconds = cli.value(secondsOpt).toDouble();
    if (seconds > 0) QTimer::singleShot(int(seconds * 1000), &app, &QApplication::quit);

    QElapsedTimer running;
    running.start();
    const int code = app.exec();
    if (cli.isSet(logOpt))
        writeLog(cli.value(logOpt), running.elapsed(), renderer.takeStats(), engine.current(), {&playerA, &playerB});
    core.saveNow();
    renderer.shutdown();
    return code;
}
