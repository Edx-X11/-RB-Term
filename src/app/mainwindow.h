// RB-Term's window: tabs, each holding one or more terminals split side by side or
// one above another, a profile menu, the drop-down mode and glass.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#pragma once

#include "palette.h"
#include "profile.h"

#include <QMainWindow>
#include <QPointer>

class QTabWidget;
class QToolButton;
class QMenu;
class QSplitter;
class QPropertyAnimation;

namespace rbterm {

class TerminalView;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(Settings &settings, bool dropdown, QWidget *parent = nullptr);

    TerminalView *newTab(const QString &profileName = {}, const QString &command = {}, const QString &workingDirectory = {});
    void splitCurrent(Qt::Orientation orientation);
    void toggleDropdown();
    void applyTheme();
    TerminalView *currentView() const;
    int tabCount() const;

protected:
    void closeEvent(QCloseEvent *) override;
    void changeEvent(QEvent *) override;
    bool event(QEvent *) override;

private:
    void buildMenus();
    void closeView(TerminalView *view);
    void updateTabTitle(TerminalView *view);
    void openSettings();
    void about();
    const Palette &currentPalette() const;
    TerminalView *makeView(const Profile &profile, const QString &command, const QString &workingDirectory = {});
    QWidget *tabFor(QWidget *w) const;

    Settings &m_settings;
    bool m_dropdown;
    QTabWidget *m_tabs = nullptr;
    QToolButton *m_newTab = nullptr;
    QMenu *m_profileMenu = nullptr;
    QPointer<TerminalView> m_lastFocused;
    QPropertyAnimation *m_slide = nullptr;
};

} // namespace rbterm
