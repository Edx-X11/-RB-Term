// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "hotkey.h"

#include <QAction>
#include <QCoreApplication>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(RBTERM_HAVE_KGLOBALACCEL)
#include <KGlobalAccel>
#endif

namespace rbterm {

static const int kHotkeyId = 0x5242;   // "RB"

GlobalHotkey::GlobalHotkey() = default;

GlobalHotkey::~GlobalHotkey()
{
#if defined(_WIN32)
    if (m_registered) UnregisterHotKey(nullptr, kHotkeyId);
#endif
    if (m_registered) QCoreApplication::instance()->removeNativeEventFilter(this);
}

#if defined(_WIN32)
static UINT virtualKey(int qtKey)
{
    if (qtKey >= Qt::Key_F1 && qtKey <= Qt::Key_F24) return VK_F1 + UINT(qtKey - Qt::Key_F1);
    if (qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z) return UINT('A' + (qtKey - Qt::Key_A));
    if (qtKey >= Qt::Key_0 && qtKey <= Qt::Key_9) return UINT('0' + (qtKey - Qt::Key_0));
    if (qtKey == Qt::Key_QuoteLeft) return VK_OEM_3;
    return 0;
}
#endif

bool GlobalHotkey::registerKey(const QKeySequence &key)
{
    if (key.isEmpty()) return false;
#if defined(_WIN32)
    const QKeyCombination combo = key[0];
    UINT mods = MOD_NOREPEAT;
    if (combo.keyboardModifiers() & Qt::ControlModifier) mods |= MOD_CONTROL;
    if (combo.keyboardModifiers() & Qt::AltModifier) mods |= MOD_ALT;
    if (combo.keyboardModifiers() & Qt::ShiftModifier) mods |= MOD_SHIFT;
    if (combo.keyboardModifiers() & Qt::MetaModifier) mods |= MOD_WIN;
    const UINT vk = virtualKey(combo.key());
    if (!vk || !RegisterHotKey(nullptr, kHotkeyId, mods, vk)) return false;
    QCoreApplication::instance()->installNativeEventFilter(this);
    m_registered = true;
    return true;
#elif defined(RBTERM_HAVE_KGLOBALACCEL)
    m_action = new QAction(tr("Show or hide the drop-down RB-Term"), this);
    m_action->setObjectName(QStringLiteral("toggle-dropdown"));
    m_action->setProperty("componentName", QStringLiteral("rb-term"));
    KGlobalAccel::self()->setDefaultShortcut(m_action, {key});
    KGlobalAccel::self()->setShortcut(m_action, {key});
    connect(m_action, &QAction::triggered, this, &GlobalHotkey::activated);
    return true;
#else
    (void)key;
    return false;
#endif
}

bool GlobalHotkey::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    (void)result;
#if defined(_WIN32)
    if (eventType == "windows_generic_MSG") {
        const MSG *msg = static_cast<MSG *>(message);
        if (msg->message == WM_HOTKEY && msg->wParam == WPARAM(kHotkeyId)) {
            emit activated();
            return true;
        }
    }
#else
    (void)eventType;
    (void)message;
#endif
    return false;
}

} // namespace rbterm
