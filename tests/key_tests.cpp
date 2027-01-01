// What each key sends to the program, tried in a real terminal view. Needs no screen.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "terminalview.h"

#include <QApplication>
#include <QKeyEvent>

#include <cstdio>

using namespace rbterm;

#ifdef Q_OS_MACOS
static constexpr Qt::KeyboardModifier Control = Qt::MetaModifier, Command = Qt::ControlModifier;
#else
static constexpr Qt::KeyboardModifier Control = Qt::ControlModifier;
#endif

static std::string sent;
static int failed = 0;

static void press(TerminalView &v, int key, Qt::KeyboardModifiers mods, const QString &text, const std::string &want, const char *what)
{
    sent.clear();
    QKeyEvent e(QEvent::KeyPress, key, mods, text);
    QApplication::sendEvent(&v, &e);
    const bool ok = sent == want;
    failed += !ok;
    std::printf("%s %s", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        std::printf(": sent");
        for (unsigned char c : sent) std::printf(" %02x", c);
    }
    std::printf("\n");
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    Settings settings;
    Profile profile;
    TerminalView v(profile, settings, paletteByName("rose", true));
    v.resize(600, 300);
    v.terminal().onOutput = [](std::string_view b) { sent.append(b); };

    press(v, Qt::Key_A, Qt::NoModifier, "a", "a", "a letter");
    press(v, Qt::Key_A, Qt::ShiftModifier, "A", "A", "a capital");
    press(v, Qt::Key_Return, Qt::NoModifier, "\r", "\r", "Enter");
    press(v, Qt::Key_Up, Qt::NoModifier, {}, "\x1b[A", "an arrow");
    press(v, Qt::Key_C, Control, "\x03", "\x03", "Control+C stops a program");
    press(v, Qt::Key_D, Control, "\x04", "\x04", "Control+D ends one");
#ifdef Q_OS_MACOS
    press(v, Qt::Key_C, Command, "c", "", "Command+C isn't sent to the program");
    press(v, Qt::Key_NumberSign, Qt::AltModifier, "#", "#", "Option+3 is # on a British keyboard");
    press(v, Qt::Key_Eacute, Qt::AltModifier, QStringLiteral("\u00e9"), "\xc3\xa9", "Option makes accents");
#else
    press(v, Qt::Key_B, Qt::AltModifier, "b", "\x1b" "b", "Alt+B goes back a word");
#endif
    return failed ? 1 : 0;
}
