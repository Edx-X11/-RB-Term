<p align="center"><img src="docs/rb-term-icon.png" alt="RB-Term icon" width="96"></p>

<h1 align="center">RB-Term</h1>

<p align="center">A terminal for Linux, Windows, macOS and the <a href="https://os.etworks.xyz/">RBI Kernel</a>, themed with <a href="https://github.com/Edx-X11/E_DX-Rose">E_DX Rose</a>.<br>
Your shell, the RBIScript REPL and the RBI Kernel's serial console in tabs and splits, with glass, a drop-down mode and true colour.</p>

<p align="center">
<a href="https://github.com/Edx-X11/-RB-Term/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/Edx-X11/-RB-Term?style=for-the-badge&labelColor=160c12&color=e7a3ad&label=download"></a>
<a href="https://github.com/Edx-X11/-RB-Term/actions/workflows/ci.yml"><img alt="Build" src="https://img.shields.io/github/actions/workflow/status/Edx-X11/-RB-Term/ci.yml?branch=main&style=for-the-badge&labelColor=160c12&color=8fd6a5&label=build"></a>
<a href="https://term.etworks.xyz/"><img alt="Website" src="https://img.shields.io/badge/website-term.etworks.xyz-e7a3ad?style=for-the-badge&labelColor=160c12"></a>
<a href="https://github.com/Edx-X11/-RB-Term/wiki"><img alt="Wiki" src="https://img.shields.io/badge/wiki-read%20me-f3c1c9?style=for-the-badge&labelColor=160c12"></a>
<a href="LICENSE"><img alt="Licence" src="https://img.shields.io/badge/licence-MIT-b9a0f0?style=for-the-badge&labelColor=160c12"></a>
</p>

<p align="center"><b><a href="https://term.etworks.xyz/">term.etworks.xyz</a></b></p>

![RB-Term in Rose, showing the 16 terminal colours, true-colour bars and text](docs/screenshot-rose.png)

<p align="center"><img src="docs/screenshot-dawn.png" alt="RB-Term in Rose Dawn" width="49%"> <img src="docs/screenshot-windows.png" alt="RB-Term on Windows, running cmd" width="49%"></p>

<p align="center"><img src="docs/screenshot-mac.png" alt="RB-Term on a Mac, with the Mac's own window buttons" width="70%"></p>

<sub>Screenshots from CI, taken on every change: Arch Linux in Rose and Rose Dawn, Windows, and macOS. The see-through parts show black here; on a desktop they show what's behind, blurred.</sub>

## Download

Get the newest version from **[Releases](https://github.com/Edx-X11/-RB-Term/releases/latest)**. Every push to `main` that passes its tests makes one.

| System | File | How |
|---|---|---|
| Windows 10 (1809 or newer) and 11 | `rb-term-…-windows-x64-setup.exe` | Installs for you alone (no admin needed) or for everyone. Adds RB-Term to the Start menu and Win+R, and if you tick it, **Open RB-Term here** to Explorer's right-click menu. Uninstall from Settings → Apps. |
| Windows, without installing | `rb-term-…-windows-x64.zip` | Unzip anywhere and run `rb-term.exe`. Qt is included. |
| macOS 12 or newer, Apple silicon and Intel | `rb-term-…-mac.dmg` | Open it and drag RB-Term to Applications. The first time: System Settings → Privacy & Security → **Open Anyway**. |
| Arch Linux and CachyOS | from the [RBI packages](https://packages.etworks.xyz/) | Add the repo once, then `sudo pacman -S rb-term`. |
| Arch Linux and CachyOS, by hand | `rb-term-…-x86_64.pkg.tar.zst` | `sudo pacman -U rb-term-…-x86_64.pkg.tar.zst` |
| Any Linux | `rb-term-…-source.tar.gz` | [Build it](#build) with CMake and Qt 6. |

Every release lists a `SHA256SUMS` file to check downloads with. Windows and macOS ask once before opening an app that isn't signed with a paid certificate.

## What it does

- **Tabs and splits**: Ctrl+Shift+T for a tab, Ctrl+Shift+E and Ctrl+Shift+O to split side by side or stacked (⌘T, ⌘D and ⇧⌘D on a Mac); a split opens in the folder you're in. Next time RB-Term opens, your tabs and splits come back, each in its folder.
- **Rose and Rose Dawn**: follows your system's light or dark setting, or keeps one. 24-bit colour; the 16 basic colours come from E_DX Rose.
- **Glass**: a see-through background, blurred by KDE Plasma (with KWin's blur), Windows 11 and macOS.
- **Drop-down**: `rb-term --dropdown` slides a terminal down from the top of the screen; F12 shows and hides it from anywhere on Windows, macOS and KDE Plasma.
- **Profiles**: your shell (bash, zsh, fish, PowerShell or cmd, which can run `gromfetch` or `baafetch` when it opens), the [RBIScript](https://script.etworks.xyz/) REPL, the RBI Kernel in QEMU, the RBI Kernel on a serial cable, and QEMU over TCP. Add your own in the settings file.
- **Made for the RBI Kernel**: the kernel sends its colours as terminal codes and reads keys from its serial port, so its `rbi>` prompt looks and works the same in a tab as on its own screen.
- **A proper screen**: [libvterm](https://github.com/neovim/libvterm), the engine behind Neovim's terminal, draws it, so vim, htop, less and tmux behave. Unicode and wide characters, mouse reporting, bracketed paste, 10,000 lines of scrollback.
- **Find and links**: Ctrl+Shift+F finds text anywhere in the scrollback and highlights every match; Ctrl+click opens web addresses.
- **`--workdir FOLDER`** starts it in a folder; [RB-Files](https://github.com/Edx-X11/RB-Files) uses it for **Open RB-Term here**.

The [wiki](https://github.com/Edx-X11/-RB-Term/wiki) has the full guide: [profiles](https://github.com/Edx-X11/-RB-Term/wiki/Profiles), [the RBI Kernel](https://github.com/Edx-X11/-RB-Term/wiki/The-RBI-Kernel), [shortcuts](https://github.com/Edx-X11/-RB-Term/wiki/Keyboard-Shortcuts) and [settings](https://github.com/Edx-X11/-RB-Term/wiki/Settings).

## Build

Needs CMake 3.21, a C++20 compiler and Qt 6.4 or newer. On KDE Plasma it also uses KF6
WindowSystem (blur) and KF6 GlobalAccel (F12 anywhere) if they're installed.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
./build/rb-term
```

Arch Linux and CachyOS: `sudo pacman -S cmake qt6-base qt6-svg kwindowsystem kglobalaccel`.
Windows: Visual Studio 2022 and Qt 6 from the Qt installer; run `windeployqt rb-term.exe`. `packaging/windows/rb-term.iss` makes the installer with Inno Setup 6.
macOS: `brew install cmake qt`; `packaging/macos/make-dmg.sh build RB-Term.dmg` makes the disk image.

The terminal core (`src/core`) has no Qt in it: the screen, profiles and the channels to programs (forkpty, ConPTY), serial ports and TCP. Its tests type into a real shell on Linux and macOS and into `cmd` through ConPTY on Windows. CI builds the window on Arch Linux, Windows and macOS, runs a colour demo and checks a screenshot for the palette's colours, and installs, starts and uninstalls the Windows installer.

## Part of RBI OS

RB-Term is the terminal of [RBiPlaneDE](https://github.com/Edx-X11/RBiPlaneDE) and [RBI OS](https://github.com/Edx-X11/RBI-OS-), alongside [RB-Files](https://github.com/Edx-X11/RB-Files). Everything installs together from the [RBI packages](https://packages.etworks.xyz/) with `sudo pacman -S rbi-desktop`.

## Licence

MIT. libvterm, in `third_party/libvterm`, is MIT too (Paul Evans). Made by [Maddie/Matta (E_DX)](https://maddie.etworks.xyz/) for RBIndustries.
