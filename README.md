# RB-Term

A terminal for **Linux**, **Windows** and the **RBI Kernel**, in E_DX Rose.

RB-Term runs your shell (bash, zsh, fish, PowerShell, cmd), the RBIScript REPL, and the
[RBI Kernel](https://github.com/Edx-X11/RBI-OS-)'s serial console, in tabs and splits,
coloured with the [E_DX Rose](https://github.com/Edx-X11/E_DX-Rose) palette. It's the terminal
of [RBiPlaneDE](https://github.com/Edx-X11/RBiPlaneDE) and RBI OS.

- **Tabs and splits:** Ctrl+Shift+T for a tab, Ctrl+Shift+E and Ctrl+Shift+O to split
- **Rose and Rose Dawn:** follows your system's light or dark setting, or keeps one
- **Glass:** a see-through background, blurred by KDE Plasma or Windows 11
- **Drop-down:** `rb-term --dropdown` slides down from the top of the screen; F12 shows and hides it
- **Profiles:** your shell (it can run `gromfetch` or `baafetch` when it opens), RBIScript, the
  RBI Kernel in QEMU, the RBI Kernel on a serial cable, and QEMU over TCP
- **True colour, Unicode, mouse and bracketed paste**, from [libvterm](https://github.com/neovim/libvterm)

**Download:** every push to `main` makes a [release](https://github.com/Edx-X11/-RB-Term/releases)
with a Windows zip, an Arch package and its PKGBUILD. **Guide:** [term.etworks.xyz](https://term.etworks.xyz/)
and the [wiki](https://github.com/Edx-X11/-RB-Term/wiki).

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
Windows: Visual Studio 2022 and Qt 6 from the Qt installer; run `windeployqt rb-term.exe`.

## Licence

MIT. libvterm, in `third_party/libvterm`, is MIT too (Paul Evans).
