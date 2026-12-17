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
class QJsonObject;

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

    // Last time's tabs and splits, each with its profile and folder (not the programs that were
    // running in them). False if there was nothing to restore.
    bool restoreSession();
    void saveSession() const;
    void setSessionOwner(bool owner) { m_sessionOwner = owner; }
    static QString sessionPath();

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
    QWidget *buildFromJson(const QJsonObject &node, int depth, TerminalView **focus);

    Settings &m_settings;
    bool m_dropdown;
    bool m_sessionOwner = false;
    QTabWidget *m_tabs = nullptr;
    QToolButton *m_newTab = nullptr;
    QMenu *m_profileMenu = nullptr;
    QPointer<TerminalView> m_lastFocused;
    QPropertyAnimation *m_slide = nullptr;
};

} // namespace rbterm
