#if !defined(__APPLE__)   // the Mac one is in windoweffects_mac.mm
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "windoweffects.h"

#include <QWidget>
#include <QWindow>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")
#elif defined(RBTERM_HAVE_KWINDOWSYSTEM)
#include <KWindowEffects>
#endif

namespace rbterm::WindowEffects {

void apply(QWidget *window, bool blur, bool dark)
{
    if (!window || !window->windowHandle()) return;
#if defined(_WIN32)
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    const BOOL useDark = dark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &useDark, sizeof useDark);
    // Windows 11: acrylic behind the whole window. Windows 10 ignores this attribute.
    const int backdrop = blur ? 3 /* DWMSBT_TRANSIENTWINDOW */ : 1 /* DWMSBT_NONE */;
    const HRESULT hr = DwmSetWindowAttribute(hwnd, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &backdrop, sizeof backdrop);
    if (blur) {
        const MARGINS margins = {-1, -1, -1, -1};
        DwmExtendFrameIntoClientArea(hwnd, &margins);
    }
    if (FAILED(hr)) {
        DWM_BLURBEHIND bb{};
        bb.dwFlags = DWM_BB_ENABLE;
        bb.fEnable = blur;
        DwmEnableBlurBehindWindow(hwnd, &bb);
    }
#elif defined(RBTERM_HAVE_KWINDOWSYSTEM)
    (void)dark;
    KWindowEffects::enableBlurBehind(window->windowHandle(), blur);
#else
    (void)blur;
    (void)dark;
#endif
}

} // namespace rbterm::WindowEffects
#endif
