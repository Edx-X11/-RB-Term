# FAQ

**Why is the background see-through but not blurred?**
Blur needs the desktop to do it: KDE Plasma with KWin's blur effect, Windows 11 or macOS. On other
desktops RB-Term is see-through only. Set Background to 100% in Settings for a solid window.

**F12 does nothing.**
The global F12 works on Windows, macOS and KDE Plasma (when RB-Term is built with KGlobalAccel), and
only with `--dropdown`. On a Mac keyboard hold fn as well, or set `dropdownKey` to another key. Elsewhere, bind `rb-term --toggle` to a key yourself.

**Some characters show as boxes.**
Your font doesn't have them. Install a font with wider coverage, such as Noto Sans Mono or a Nerd
Font, and pick it in Settings.

**Does it work on macOS?**
Yes, on macOS 12 and newer, on Apple silicon and Intel: download the `.dmg`. Every change is built and run
on both kinds of Mac.

**My Mac says it can't check RB-Term for malware.**
RB-Term isn't signed with a paid Apple certificate. Open it once, press **Done**, then go to System
Settings → Privacy & Security and press **Open Anyway**. You only do this once.

**Where's the RBI Kernel's own built-in terminal?**
The kernel has its own console on its screen. RB-Term talks to that console over the serial port;
see [[The RBI Kernel]].
