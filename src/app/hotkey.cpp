// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "hotkey.h"

#include <QAction>
#include <QCoreApplication>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <Carbon/Carbon.h>
#elif defined(RBTERM_HAVE_KGLOBALACCEL)
#include <KGlobalAccel>
#endif

namespace rbterm {

[[maybe_unused]] static const int kHotkeyId = 0x5242;   // "RB"

GlobalHotkey::GlobalHotkey() = default;

GlobalHotkey::~GlobalHotkey()
{
#if defined(_WIN32)
    if (m_registered) UnregisterHotKey(nullptr, kHotkeyId);
#elif defined(__APPLE__)
    if (m_hotkey) UnregisterEventHotKey(static_cast<EventHotKeyRef>(m_hotkey));
    if (m_handler) RemoveEventHandler(static_cast<EventHandlerRef>(m_handler));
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

#if defined(__APPLE__)
// Where a key is on the keyboard, which is how a Mac counts them. -1 if it isn't one we offer.
static int virtualKey(int qtKey)
{
    static const int fkeys[] = {kVK_F1, kVK_F2, kVK_F3, kVK_F4, kVK_F5, kVK_F6, kVK_F7, kVK_F8, kVK_F9, kVK_F10,
                                kVK_F11, kVK_F12, kVK_F13, kVK_F14, kVK_F15, kVK_F16, kVK_F17, kVK_F18, kVK_F19, kVK_F20};
    static const int letters[] = {kVK_ANSI_A, kVK_ANSI_B, kVK_ANSI_C, kVK_ANSI_D, kVK_ANSI_E, kVK_ANSI_F, kVK_ANSI_G,
                                  kVK_ANSI_H, kVK_ANSI_I, kVK_ANSI_J, kVK_ANSI_K, kVK_ANSI_L, kVK_ANSI_M, kVK_ANSI_N,
                                  kVK_ANSI_O, kVK_ANSI_P, kVK_ANSI_Q, kVK_ANSI_R, kVK_ANSI_S, kVK_ANSI_T, kVK_ANSI_U,
                                  kVK_ANSI_V, kVK_ANSI_W, kVK_ANSI_X, kVK_ANSI_Y, kVK_ANSI_Z};
    static const int digits[] = {kVK_ANSI_0, kVK_ANSI_1, kVK_ANSI_2, kVK_ANSI_3, kVK_ANSI_4,
                                 kVK_ANSI_5, kVK_ANSI_6, kVK_ANSI_7, kVK_ANSI_8, kVK_ANSI_9};
    if (qtKey >= Qt::Key_F1 && qtKey <= Qt::Key_F20) return fkeys[qtKey - Qt::Key_F1];
    if (qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z) return letters[qtKey - Qt::Key_A];
    if (qtKey >= Qt::Key_0 && qtKey <= Qt::Key_9) return digits[qtKey - Qt::Key_0];
    if (qtKey == Qt::Key_QuoteLeft) return kVK_ANSI_Grave;
    if (qtKey == Qt::Key_Space) return kVK_Space;
    return -1;
}

static OSStatus hotkeyPressed(EventHandlerCallRef, EventRef, void *self)
{
    emit static_cast<GlobalHotkey *>(self)->activated();
    return noErr;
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
#elif defined(__APPLE__)
    const QKeyCombination combo = key[0];
    UInt32 mods = 0;
    if (combo.keyboardModifiers() & Qt::ControlModifier) mods |= cmdKey;   // Qt's names for these two are
    if (combo.keyboardModifiers() & Qt::MetaModifier) mods |= controlKey;  // swapped on a Mac
    if (combo.keyboardModifiers() & Qt::AltModifier) mods |= optionKey;
    if (combo.keyboardModifiers() & Qt::ShiftModifier) mods |= shiftKey;
    const int vk = virtualKey(combo.key());
    if (vk < 0) return false;
    const EventTypeSpec pressed = {kEventClassKeyboard, kEventHotKeyPressed};
    EventHandlerRef handler = nullptr;
    if (InstallApplicationEventHandler(&hotkeyPressed, 1, &pressed, this, &handler) != noErr) return false;
    m_handler = handler;
    EventHotKeyRef ref = nullptr;
    const EventHotKeyID id = {OSType(0x52425452), UInt32(kHotkeyId)};   // "RBTR"
    if (RegisterEventHotKey(UInt32(vk), mods, id, GetApplicationEventTarget(), 0, &ref) != noErr) return false;
    m_hotkey = ref;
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
