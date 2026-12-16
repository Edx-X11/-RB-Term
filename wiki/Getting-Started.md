# Getting Started

## Install

Every push to `main` makes a [release](https://github.com/Edx-X11/-RB-Term/releases).

**Windows 10 (1809 or newer) and 11:** download `rb-term-<version>-windows-x64.zip`, unzip it
anywhere and run `rb-term.exe`. It opens PowerShell 7 if you have it, then Windows PowerShell,
then cmd.

**Arch Linux and CachyOS:** add the [RBI package repository](https://packages.etworks.xyz/), then

```sh
sudo pacman -S rb-term
```

Or install the release's package by hand (`sudo pacman -U rb-term-<version>-1-x86_64.pkg.tar.zst`),
or build it from the release's `PKGBUILD` with `makepkg -si`.

**Other Linux:** build it from source; see [[Building and Testing]].

## Find your way round

- **New tab:** Ctrl+Shift+T, or the **+** button. Hold **+** (or click its arrow) for the other
  profiles, splitting, settings and About.
- **Split:** Ctrl+Shift+E puts a new terminal beside this one, Ctrl+Shift+O one below.
- **Copy and paste:** Ctrl+Shift+C and Ctrl+Shift+V. Selecting text with the mouse copies it to
  the selection clipboard on Linux; the middle button pastes it.
- **Scroll back:** the mouse wheel, or Shift+Page Up and Shift+Page Down. Typing jumps back down.
- **Find:** Ctrl+Shift+F searches everything in the scrollback; Enter goes to older matches.
- **Links:** hold Ctrl over a web address to underline it, and Ctrl+click to open it.
- **Close:** Ctrl+Shift+W, or `exit` in the shell; then Enter closes the finished tab.

## The drop-down terminal

```sh
rb-term --dropdown
```

slides a terminal down from the top of the screen. **F12** shows and hides it:

- on **Windows** RB-Term registers F12 for the whole desktop itself
- on **KDE Plasma** it registers F12 through Plasma's global shortcuts (change it in System
  Settings > Keyboard > Shortcuts > RB-Term)
- elsewhere, bind `rb-term --toggle` to a key in your desktop's keyboard settings

It tucks itself away when you click outside it.

## Running one program

```sh
rb-term -- htop
rb-term --profile RBIScript
```

Everything after `--` runs in the first tab instead of your shell, in the folder you started
RB-Term from. `--workdir FOLDER` (or `-d`) starts the first tab in that folder instead; RB-Files'
**Open RB-Term here** uses it.
