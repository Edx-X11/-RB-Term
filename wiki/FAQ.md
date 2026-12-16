# FAQ

**Why is the background see-through but not blurred?**
Blur needs the desktop to do it: KDE Plasma with KWin's blur effect, or Windows 11. On other
desktops RB-Term is see-through only. Set Background to 100% in Settings for a solid window.

**F12 does nothing.**
The global F12 works on Windows and on KDE Plasma (when RB-Term is built with KGlobalAccel), and
only with `--dropdown`. Elsewhere, bind `rb-term --toggle` to a key yourself.

**Some characters show as boxes.**
Your font doesn't have them. Install a font with wider coverage, such as Noto Sans Mono or a Nerd
Font, and pick it in Settings.

**Does it work on macOS?**
The core builds there (it uses `forkpty` like Linux), but the window isn't tested on macOS yet.

**Where's the RBI Kernel's own built-in terminal?**
The kernel has its own console on its screen. RB-Term talks to that console over the serial port;
see [[The RBI Kernel]].
