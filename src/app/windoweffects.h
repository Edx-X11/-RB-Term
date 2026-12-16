// Glass behind the window: KWin's blur on KDE Plasma, acrylic on Windows 11, blur on Windows 10.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#pragma once

class QWidget;

namespace rbterm::WindowEffects {

// Turns the desktop's blur behind the window on or off, and tells it whether the window is dark.
void apply(QWidget *window, bool blur, bool dark);

} // namespace rbterm::WindowEffects
