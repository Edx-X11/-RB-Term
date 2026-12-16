// RB-Term colours. Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#pragma once

#include <cstdint>
#include <string>

namespace rbterm {

struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
    bool operator==(const Rgb &o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!=(const Rgb &o) const { return !(*this == o); }
};

struct Palette {
    const char *name;
    bool dark;
    Rgb ansi[16];
    Rgb foreground, background, cursor, cursorText, selection, selectionText;
    // window colours around the terminal
    Rgb surface, raised, frame, border, accent, accentStrong, textMuted, textBright;
};

#include "palettes.inc"

// "rose", "dawn" or "auto"; auto is decided by the caller from the system's light or dark setting.
inline const Palette &paletteByName(const std::string &name, bool systemDark = true)
{
    if (name == "dawn" || name == "Rose Dawn")
        return kRoseDawn;
    if (name == "rose" || name == "Rose")
        return kRose;
    return systemDark ? kRose : kRoseDawn;
}

} // namespace rbterm
