# Settings

Open them with Ctrl+, (⌘, on a Mac) or from the **+** menu.

| Setting | Meaning |
| --- | --- |
| Colours | **Follow the system** (Rose when your desktop is dark, Rose Dawn when it's light), **Rose** or **Rose Dawn** |
| Background | how see-through the background is; 100% is solid |
| Blur | blur what's behind the window. KDE Plasma (with KWin's blur effect), Windows 11 and macOS do this; elsewhere the background is just see-through. |
| Reopen tabs | on by default: RB-Term opens with last time's tabs and splits, each with its profile, in the folder it was in (see below) |
| Font | any fixed-width font, and its size |
| Scrollback | how many lines to keep above the screen |
| New tabs open | the default profile |
| Shell runs at start | typed into the Shell profile when it opens, such as `gromfetch` |
| RBI Kernel image | the ISO the RBI Kernel (QEMU) profile boots |

## The settings file

Everything, profiles included, is in one INI file:

- Linux and macOS: `~/.config/rb-term/rb-term.ini` (or `$XDG_CONFIG_HOME/rb-term/rb-term.ini`)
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

## Tabs and splits come back

![Two tabs and three splits, reopened by RB-Term in CI](https://raw.githubusercontent.com/Edx-X11/-RB-Term/main/docs/screenshot-session.png)

When you close RB-Term, it writes down its tabs and splits: each terminal's profile, the folder it
was in and which one you were typing in. Next time it opens them again, sizes and all. It doesn't
restart the programs that were running, only the profiles, so a shell opens where you left it.

- **The folder:** on Linux and macOS RB-Term asks the system where each shell is. On Windows it uses
  the folder the shell last reported: PowerShell can tell it on every prompt (OSC 9;9), and shells
  such as fish and zsh send OSC 7 everywhere. A folder that's gone falls back to the profile's own.
- **Only the first window:** a second RB-Term window, **Open RB-Term here**, `rb-term -- htop`,
  `--workdir` and `--profile` all start fresh and leave the saved session alone.
- **Where it's kept:** `session.json` next to `rb-term.ini`. Delete it to start afresh once, or turn
  **Reopen tabs** off (`restore_session=false` in `[general]`).

A PowerShell prompt that reports its folder, for your `$PROFILE`:

```powershell
function prompt {
  $loc = $executionContext.SessionState.Path.CurrentLocation
  $out = ""
  if ($loc.Provider.Name -eq "FileSystem") { $out += "$([char]27)]9;9;`"$($loc.ProviderPath)`"$([char]27)\" }
  $out + "PS $loc$('>' * ($nestedPromptLevel + 1)) "
}
```

Splits do the same: **Ctrl+Shift+E** and **Ctrl+Shift+O** open the new terminal in the folder of the
one you split.
