# Building and Testing

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
./build/rb-term
```

Needs CMake 3.21+, a C++20 compiler and Qt 6.4+ (Widgets, Network). With the KDE Frameworks'
**KWindowSystem** and **KGlobalAccel** installed, RB-Term also blurs on KDE Plasma and registers
F12 for the whole desktop.

| System | Packages |
| --- | --- |
| Arch, CachyOS | `cmake ninja qt6-base qt6-svg kwindowsystem kglobalaccel` |
| Fedora | `cmake qt6-qtbase-devel qt6-qtsvg-devel kf6-kwindowsystem-devel kf6-kglobalaccel-devel` |
| Debian, Ubuntu | `cmake qt6-base-dev libqt6svg6-dev libkf6windowsystem-dev libkf6globalaccel-dev` |
| Windows | Visual Studio 2022 and Qt 6 (MSVC 64-bit); then `windeployqt rb-term.exe` |
| macOS | Xcode's command line tools and `brew install cmake qt`; then `packaging/macos/make-dmg.sh build RB-Term.dmg` for a disk image |

`-DRBTERM_BUILD_APP=OFF` builds only the core and its tests, with no Qt.

## How it fits together

| Part | Files | |
| --- | --- | --- |
| libvterm | `third_party/libvterm` | parses what programs print into a grid of cells (MIT, with our fixes, each marked `RB-Term:`) |
| Terminal | `src/core/terminal.*` | the screen: scrollback, Rose colours, selection, keys to bytes |
| Channels | `src/core/channel_*.cpp` | programs in a pseudo-terminal (forkpty on Linux and macOS, ConPTY on Windows), serial ports, TCP |
| Profiles and settings | `src/core/profile.*` | the INI file and the built-in profiles |
| Window | `src/app/` | Qt: drawing, tabs and splits, drop-down, glass, settings |

The core has no Qt in it, so it is tested on its own.

## Tests

`tests/core_tests.cpp` checks the screen (text, colours in Rose and Dawn, true colour, wide
characters, scrollback, the alternate screen, selection, keys, bracketed paste, resizing, titles)
and the settings, then runs real programs: on Linux and macOS a shell in a pseudo-terminal that's typed into,
resized and exits with a code; on Windows `cmd` in a ConPTY.

CI also builds the window on Linux (Arch) and Windows, starts it with `tests/demo.sh` or
`tests/demo.cmd` printing colours and text, takes a screenshot, and checks it shows the palette's
colours (`tests/check_screenshot.py`). On macOS it makes the disk image, opens the app from it with
`tests/mac_app.sh` and does the same there, on Apple silicon and on Intel. `tests/key_tests.cpp` checks
what each key sends to the program.

`tests/fuzz_terminal.cpp` throws random output, sizes, pastes and searches at the terminal. CI runs 20,000 new
sessions on every change with memory checks on. If it fails, it prints the seed, and `fuzz_terminal SEED 1` plays the
same one again.

## The colours

`src/core/palettes.inc` is made from `palette/edx-rose.json`, a copy of the
[E_DX Rose](https://github.com/Edx-X11/E_DX-Rose) palette, by `tools/gen_palettes.py`. CI fails if
they disagree.
