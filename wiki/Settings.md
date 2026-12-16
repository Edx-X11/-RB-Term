# Settings

Open them with Ctrl+, or from the **+** menu.

| Setting | Meaning |
| --- | --- |
| Colours | **Follow the system** (Rose when your desktop is dark, Rose Dawn when it's light), **Rose** or **Rose Dawn** |
| Background | how see-through the background is; 100% is solid |
| Blur | blur what's behind the window. KDE Plasma (with KWin's blur effect) and Windows 11 do this; elsewhere the background is just see-through. |
| Font | any fixed-width font, and its size |
| Scrollback | how many lines to keep above the screen |
| New tabs open | the default profile |
| Shell runs at start | typed into the Shell profile when it opens, such as `gromfetch` |
| RBI Kernel image | the ISO the RBI Kernel (QEMU) profile boots |

## The settings file

Everything, profiles included, is in one INI file:

- Linux: `~/.config/rb-term/rb-term.ini` (or `$XDG_CONFIG_HOME/rb-term/rb-term.ini`)
- Windows: `%APPDATA%\RB-Term\rb-term.ini`

```ini
[general]
theme=auto
opacity=0.92
blur=true
font=JetBrains Mono
fontSize=11
scrollback=10000
defaultProfile=Shell
dropdownKey=F12
rbiKernelIso=/home/maddie/Downloads/rbi-kernel.iso
```

Edit it while RB-Term is closed. [[Profiles]] explains the profile sections.

## Colours in programs

RB-Term sets `TERM=xterm-256color`, `COLORTERM=truecolor` and `TERM_PROGRAM=RB-Term`, so programs
use 24-bit colour. The 16 basic colours come from E_DX Rose; bold text in the first eight shows in
their bright versions.
