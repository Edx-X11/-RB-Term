// A key that works anywhere on the desktop, for the drop-down terminal.
// Windows: RegisterHotKey. macOS: RegisterEventHotKey. KDE Plasma: KGlobalAccel (when RB-Term is built with it).
// Elsewhere, bind "rb-term --toggle" to a key in your desktop's settings.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#pragma once

#include <QAbstractNativeEventFilter>
#include <QKeySequence>
#include <QObject>

class QAction;

namespace rbterm {

class GlobalHotkey : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
public:
    GlobalHotkey();
    ~GlobalHotkey() override;
    bool registerKey(const QKeySequence &key);
    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

signals:
    void activated();

private:
    bool m_registered = false;
    QAction *m_action = nullptr;
    void *m_hotkey = nullptr, *m_handler = nullptr;   // macOS
};

} // namespace rbterm
