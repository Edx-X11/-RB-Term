// RB-Term: a terminal for Linux, macOS, Windows and the RBI Kernel, in E_DX Rose.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "hotkey.h"
#include "mainwindow.h"
#include "terminalview.h"

#include <QApplication>
#include <QProxyStyle>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QLocalServer>
#include <QLockFile>
#include <QLocalSocket>
#include <QScreen>
#include <QTimer>

#include <cstdio>

#ifndef RBTERM_VERSION
#define RBTERM_VERSION "dev"
#endif

using namespace rbterm;

static QString serverName()
{
    return QStringLiteral("rb-term-dropdown-") + qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME"));
}

#ifdef Q_OS_MACOS
// Opened from the Dock, an app is only told about the system's own folders, so gromfetch, rbis and QEMU
// wouldn't be found. Add where people and Homebrew put them.
static void findEverything()
{
    QStringList path = qEnvironmentVariable("PATH").split(QLatin1Char(':'), Qt::SkipEmptyParts);
    for (const QString &d : {QDir::homePath() + QStringLiteral("/.local/bin"), QStringLiteral("/opt/homebrew/bin"), QStringLiteral("/usr/local/bin")})
        if (!path.contains(d) && QFileInfo(d).isDir()) path << d;
    qputenv("PATH", path.join(QLatin1Char(':')).toLocal8Bit());
}
#endif

#ifdef Q_OS_MACOS
/** Fusion without the line it draws along the tabs, which shows above the + button. */
class PlainTabs : public QProxyStyle {
public:
    PlainTabs() : QProxyStyle(QStringLiteral("Fusion")) {}
    void drawPrimitive(PrimitiveElement e, const QStyleOption *o, QPainter *p, const QWidget *w) const override
    {
        if (e != PE_FrameTabBarBase) QProxyStyle::drawPrimitive(e, o, p, w);
    }
};
#endif

int main(int argc, char **argv)
{
#ifdef Q_OS_MACOS
    findEverything();
#endif
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("RB-Term"));
    QApplication::setApplicationVersion(QStringLiteral(RBTERM_VERSION));
    QApplication::setOrganizationName(QStringLiteral("RBIndustries"));
    QApplication::setDesktopFileName(QStringLiteral("rb-term"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("RB-Term: a terminal for Linux, macOS, Windows and the RBI Kernel, in E_DX Rose."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption profileOpt({QStringLiteral("p"), QStringLiteral("profile")}, QStringLiteral("Open this profile."), QStringLiteral("name"));
    QCommandLineOption dropdownOpt(QStringLiteral("dropdown"), QStringLiteral("Run as a drop-down terminal from the top of the screen (F12 shows and hides it)."));
    QCommandLineOption toggleOpt(QStringLiteral("toggle"), QStringLiteral("Show or hide a running drop-down RB-Term (bind this to a key)."));
    QCommandLineOption themeOpt(QStringLiteral("theme"), QStringLiteral("rose, dawn or auto."), QStringLiteral("theme"));
    QCommandLineOption listOpt(QStringLiteral("list-profiles"), QStringLiteral("List the profiles and exit."));
    QCommandLineOption shotOpt(QStringLiteral("screenshot"), QStringLiteral("Save a picture of the window and exit (for tests)."), QStringLiteral("file"));
    QCommandLineOption shotAfterOpt(QStringLiteral("screenshot-after"), QStringLiteral("Milliseconds to wait before --screenshot."), QStringLiteral("ms"), QStringLiteral("1500"));
    QCommandLineOption sizeOpt(QStringLiteral("size"), QStringLiteral("Window size, such as 900x560."), QStringLiteral("WxH"));
    QCommandLineOption workdirOpt({QStringLiteral("d"), QStringLiteral("workdir")}, QStringLiteral("Start the first tab in this folder (RB-Files' \"Open RB-Term here\" uses this)."), QStringLiteral("folder"));
    parser.addOptions({profileOpt, dropdownOpt, toggleOpt, themeOpt, listOpt, shotOpt, shotAfterOpt, sizeOpt, workdirOpt});
    parser.addPositionalArgument(QStringLiteral("command"), QStringLiteral("Run this instead of the profile's program: rb-term -- htop"), QStringLiteral("[-- command...]"));
    parser.process(app);

    Settings settings = Settings::load();
    if (parser.isSet(themeOpt)) settings.theme = parser.value(themeOpt).toStdString();

    if (parser.isSet(listOpt)) {
        for (const auto &p : settings.profiles) std::printf("%-28s %s\n", p.name.c_str(), p.about.c_str());
        return 0;
    }

    const bool dropdown = parser.isSet(dropdownOpt) || parser.isSet(toggleOpt);
    if (dropdown) {
        // one drop-down terminal: a second start just shows or hides the first
        QLocalSocket probe;
        probe.connectToServer(serverName());
        if (probe.waitForConnected(300)) {
            probe.write("toggle\n");
            probe.waitForBytesWritten(300);
            return 0;
        }
        if (parser.isSet(toggleOpt) && !parser.isSet(dropdownOpt)) {
            // nothing running yet: start one
        }
    }

    QString command;
    const QStringList rest = parser.positionalArguments();
    if (!rest.isEmpty()) {
        QStringList quoted;
        for (const QString &a : rest) quoted << (a.contains(QLatin1Char(' ')) ? QLatin1Char('"') + a + QLatin1Char('"') : a);
        command = quoted.join(QLatin1Char(' '));
    }

#ifdef Q_OS_MACOS
    // The Mac style paints its own grey strip behind tabs. This one leaves the Rose look alone.
    QApplication::setStyle(new PlainTabs);
#endif
    MainWindow window(settings, dropdown);
    if (parser.isSet(sizeOpt)) {
        const QStringList wh = parser.value(sizeOpt).split(QLatin1Char('x'));
        if (wh.size() == 2) window.resize(wh[0].toInt(), wh[1].toInt());
    }
    // a command given here runs where RB-Term was started, as in other terminals; --workdir says where
    QString workdir = command.isEmpty() ? QString() : QDir::currentPath();
    if (parser.isSet(workdirOpt) && QFileInfo(parser.value(workdirOpt)).isDir()) workdir = QDir::cleanPath(QFileInfo(parser.value(workdirOpt)).absoluteFilePath());

    // The first plain RB-Term window owns the session: it reopens last time's tabs and saves them
    // when it closes. Others (a second window, "Open RB-Term here", a command) leave it alone.
    QLockFile sessionLock(MainWindow::sessionPath() + QStringLiteral(".lock"));
    QDir().mkpath(QFileInfo(MainWindow::sessionPath()).absolutePath());
    const bool plain = !dropdown && command.isEmpty() && !parser.isSet(workdirOpt) && !parser.isSet(profileOpt);
    const bool owner = plain && settings.restoreSession && sessionLock.tryLock(0);
    window.setSessionOwner(owner);
    if (!(owner && window.restoreSession())) window.newTab(parser.value(profileOpt), command, workdir);

    QLocalServer server;
    GlobalHotkey hotkey;
    if (dropdown) {
        QLocalServer::removeServer(serverName());
        server.listen(serverName());
        QObject::connect(&server, &QLocalServer::newConnection, &window, [&] {
            while (QLocalSocket *s = server.nextPendingConnection()) {
                QObject::connect(s, &QLocalSocket::readyRead, &window, [&window, s] {
                    if (s->readAll().contains("toggle")) window.toggleDropdown();
                    s->deleteLater();
                });
            }
        });
        if (hotkey.registerKey(QKeySequence(QString::fromStdString(settings.dropdownKey))))
            QObject::connect(&hotkey, &GlobalHotkey::activated, &window, &MainWindow::toggleDropdown);
        window.toggleDropdown();
    } else {
        window.show();
    }

    if (parser.isSet(shotOpt)) {
        const QString file = parser.value(shotOpt);
        QTimer::singleShot(parser.value(shotAfterOpt).toInt(), &window, [&window, file, owner] {
            const bool ok = window.grab().save(file);
            std::printf("%s %s\n", ok ? "saved" : "could not save", qPrintable(file));
            if (owner) window.saveSession();   // as closing would, so tests can check what's kept
            QApplication::exit(ok ? 0 : 1);
        });
    }
    return app.exec();
}
