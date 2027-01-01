// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "mainwindow.h"

#include "settingsdialog.h"
#include "terminalview.h"
#include "windoweffects.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QGuiApplication>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPropertyAnimation>
#include <QScreen>
#include <QShortcut>
#include <QSplitter>
#include <algorithm>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QStyleHints>
#include <QHBoxLayout>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>

#ifndef RBTERM_VERSION
#define RBTERM_VERSION "dev"
#endif

namespace rbterm {

// On a Mac, "Ctrl" in these means Command, and Control is left to the program in the terminal.
#ifdef Q_OS_MACOS
static constexpr const char *kNewTab = "Ctrl+T";
#else
static constexpr const char *kNewTab = "Ctrl+Shift+T";
#endif

static QString rgbCss(Rgb c, double a = 1.0)
{
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.r).arg(c.g).arg(c.b).arg(a);
}

static bool systemIsDark()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const auto scheme = QGuiApplication::styleHints()->colorScheme();
    if (scheme == Qt::ColorScheme::Light) return false;
    if (scheme == Qt::ColorScheme::Dark) return true;
#endif
    return QGuiApplication::palette().window().color().lightness() < 128;
}

MainWindow::MainWindow(Settings &settings, bool dropdown, QWidget *parent)
    : QMainWindow(parent), m_settings(settings), m_dropdown(dropdown)
{
    setWindowTitle(QStringLiteral("RB-Term"));
    setWindowIcon(QIcon(QStringLiteral(":/rb-term.svg")));
    setAttribute(Qt::WA_TranslucentBackground, settings.opacity < 1.0);
    if (dropdown) {
        setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
        setAttribute(Qt::WA_MacAlwaysShowToolWindow);   // a Mac would hide it whenever another app is in front
    }

    m_tabs = new QTabWidget(this);
    m_tabs->setDocumentMode(true);
    m_tabs->setTabsClosable(true);
    m_tabs->setMovable(true);
    m_tabs->tabBar()->setExpanding(false);
    m_tabs->tabBar()->setAutoHide(false);
    m_tabs->tabBar()->setDrawBase(false);   // no light line under the tabs from the platform style
    setCentralWidget(m_tabs);

    m_newTab = new QToolButton(this);
    m_newTab->setText(QStringLiteral("+"));
    m_newTab->setToolTip(tr("New tab (%1). Hold for profiles.").arg(QKeySequence(QString::fromLatin1(kNewTab)).toString(QKeySequence::NativeText)));
    m_newTab->setAutoRaise(true);
    m_newTab->setMinimumWidth(44);
    m_profileMenu = new QMenu(this);
    m_newTab->setMenu(m_profileMenu);
    m_newTab->setPopupMode(QToolButton::MenuButtonPopup);
    connect(m_newTab, &QToolButton::clicked, this, [this] { newTab(); });
    // in a box of its own: QTabWidget places a corner by the size it asks for, and a box asks for the button's minimum too
    auto *corner = new QWidget(this);
    auto *cornerRow = new QHBoxLayout(corner);
    cornerRow->setContentsMargins(0, 0, 4, 0);
    cornerRow->addWidget(m_newTab);
    m_tabs->setCornerWidget(corner, Qt::TopRightCorner);

    connect(m_tabs, &QTabWidget::tabCloseRequested, this, [this](int i) {
        const auto views = m_tabs->widget(i)->findChildren<TerminalView *>();
        for (auto *v : views) closeView(v);
    });
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int) {
        if (auto *v = currentView()) {
            v->setFocus();
            updateTabTitle(v);
        }
    });
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) {
        if (auto *v = qobject_cast<TerminalView *>(now)) m_lastFocused = v;
    });
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] { applyTheme(); });
#endif

    buildMenus();
    applyTheme();

    if (dropdown) {
        const QRect screen = QGuiApplication::primaryScreen()->availableGeometry();
        setGeometry(screen.x(), screen.y(), screen.width(), screen.height() * 45 / 100);
    } else {
        resize(980, 620);
    }
}

const Palette &MainWindow::currentPalette() const
{
    return paletteByName(m_settings.theme, systemIsDark());
}

void MainWindow::applyTheme()
{
    const Palette &p = currentPalette();
    const double a = m_settings.opacity;
    setStyleSheet(QStringLiteral(
        "QMainWindow { background: %1; }"
        "QTabWidget::pane { border: 0; }"
        "QTabBar { background: transparent; }"
        "QTabBar::tab { background: transparent; color: %2; padding: 6px 14px; border: 0; margin: 4px 2px 0 2px;"
        "  border-top-left-radius: 8px; border-top-right-radius: 8px; }"
        "QTabBar::tab:selected { background: %3; color: %4; border-bottom: 2px solid %5; }"
        "QTabBar::tab:hover:!selected { background: %6; }"
        "QToolButton { color: %4; background: transparent; border: 0; border-radius: 6px; padding: 4px 8px; font-weight: bold; }"
        "QToolButton:hover { background: %6; }"
        "QToolButton::menu-button { background: transparent; border: 0; width: 14px; }"
        "QToolButton::menu-button:hover { background: %6; border-radius: 6px; }"
        "QTabBar::close-button { image: url(:/close.svg); subcontrol-position: right; margin: 2px; }"
        "QTabBar::close-button:hover { background: %6; border-radius: 4px; }"
        "QSplitter::handle { background: %7; }"
        "QMenu { background: %8; color: %4; border: 1px solid %7; padding: 4px; }"
        "QMenu::item { padding: 6px 18px; border-radius: 6px; }"
        "QMenu::item:selected { background: %3; }")
        .arg(rgbCss(p.frame, a), rgbCss(p.textMuted), rgbCss(p.raised, a), rgbCss(p.textBright), rgbCss(p.accent),
             rgbCss(p.surface, a), rgbCss(p.border), rgbCss(p.surface)));
    for (auto *v : findChildren<TerminalView *>()) {
        v->setPalette(p);
        v->setBackgroundOpacity(a);
    }
    WindowEffects::apply(this, m_settings.blur && a < 1.0, p.dark);
}

TerminalView *MainWindow::makeView(const Profile &profile, const QString &command, const QString &workingDirectory)
{
    Profile p = profile;
    if (!workingDirectory.isEmpty()) p.workingDirectory = workingDirectory.toStdString();
    auto *view = new TerminalView(p, m_settings, currentPalette());
    view->setBackgroundOpacity(m_settings.opacity);
    connect(view, &TerminalView::titleChanged, this, [this, view] { updateTabTitle(view); });
    connect(view, &TerminalView::closeRequested, this, [this, view] { closeView(view); });
    connect(view, &TerminalView::bell, this, [this] { QApplication::alert(this); });
    QTimer::singleShot(0, view, [view, command] { view->startSession(command); });
    return view;
}

TerminalView *MainWindow::newTab(const QString &profileName, const QString &command, const QString &workingDirectory)
{
    const std::string name = profileName.isEmpty() ? m_settings.defaultProfile : profileName.toStdString();
    const Profile *profile = m_settings.profile(name);
    if (!profile) return nullptr;
    auto *view = makeView(*profile, command, workingDirectory);
    auto *holder = new QSplitter(Qt::Horizontal);
    holder->setChildrenCollapsible(false);
    holder->addWidget(view);
    const int i = m_tabs->addTab(holder, QString::fromStdString(profile->name));
    m_tabs->setCurrentIndex(i);
    view->setFocus();
    return view;
}

QWidget *MainWindow::tabFor(QWidget *w) const
{
    while (w && m_tabs->indexOf(w) < 0) w = w->parentWidget();
    return w;
}

TerminalView *MainWindow::currentView() const
{
    if (m_lastFocused && tabFor(m_lastFocused) == m_tabs->currentWidget()) return m_lastFocused;
    if (auto *tab = m_tabs->currentWidget()) {
        const auto views = tab->findChildren<TerminalView *>();
        if (!views.isEmpty()) return views.first();
    }
    return nullptr;
}

int MainWindow::tabCount() const
{
    return m_tabs->count();
}

void MainWindow::splitCurrent(Qt::Orientation orientation)
{
    TerminalView *current = currentView();
    if (!current) {
        newTab();
        return;
    }
    auto *parent = qobject_cast<QSplitter *>(current->parentWidget());
    if (!parent) return;
    auto *view = makeView(current->profile(), {}, current->currentDirectory());   // the new one starts where you are
    if (parent->orientation() == orientation || parent->count() == 1) {
        parent->setOrientation(orientation);
        parent->insertWidget(parent->indexOf(current) + 1, view);
    } else {
        // put the current view and the new one in a splitter of their own
        const int index = parent->indexOf(current);
        auto *inner = new QSplitter(orientation);
        inner->setChildrenCollapsible(false);
        parent->insertWidget(index, inner);
        inner->addWidget(current);
        inner->addWidget(view);
    }
    view->setFocus();
}

void MainWindow::closeView(TerminalView *view)
{
    QWidget *tab = tabFor(view);
    auto *parent = qobject_cast<QSplitter *>(view->parentWidget());
    view->hide();
    view->deleteLater();
    view->setParent(nullptr);
    // tidy splitters left with one child or none
    while (parent && parent != tab && parent->count() <= 1) {
        auto *grand = qobject_cast<QSplitter *>(parent->parentWidget());
        if (parent->count() == 1 && grand) grand->insertWidget(grand->indexOf(parent), parent->widget(0));
        parent->deleteLater();
        parent->setParent(nullptr);
        parent = grand;
    }
    if (tab && tab->findChildren<TerminalView *>().isEmpty()) {
        m_tabs->removeTab(m_tabs->indexOf(tab));
        tab->deleteLater();
    } else if (tab) {
        if (auto *next = tab->findChild<TerminalView *>()) next->setFocus();
    }
    if (m_tabs->count() == 0) {
        if (m_dropdown) {
            hide();
            newTab();
        } else {
            close();
        }
    }
}

void MainWindow::updateTabTitle(TerminalView *view)
{
    QWidget *tab = tabFor(view);
    const int i = m_tabs->indexOf(tab);
    if (i < 0) return;
    QString title = view->title();
    if (title.size() > 40) title = title.left(38) + QStringLiteral("…");
    m_tabs->setTabText(i, title);
    m_tabs->setTabToolTip(i, view->title());
    if (tab == m_tabs->currentWidget()) setWindowTitle(view->title() + QStringLiteral(" — RB-Term"));
}

void MainWindow::buildMenus()
{
    m_profileMenu->clear();
    for (const auto &p : m_settings.profiles) {
        auto *a = m_profileMenu->addAction(QString::fromStdString(p.name), this, [this, name = p.name] { newTab(QString::fromStdString(name)); });
        a->setToolTip(QString::fromStdString(p.about));
        a->setStatusTip(QString::fromStdString(p.about));
    }
    m_profileMenu->addSeparator();
    m_profileMenu->addAction(tr("Split side by side"), this, [this] { splitCurrent(Qt::Horizontal); });
    m_profileMenu->addAction(tr("Split one above another"), this, [this] { splitCurrent(Qt::Vertical); });
    m_profileMenu->addSeparator();
    m_profileMenu->addAction(tr("Settings…"), this, &MainWindow::openSettings);
    m_profileMenu->addAction(tr("About RB-Term"), this, &MainWindow::about);

    // Settings builds these again. Two of the same would cancel each other out, so the old ones go first.
    qDeleteAll(findChildren<QShortcut *>(Qt::FindDirectChildrenOnly));

    auto view = [this](void (TerminalView::*f)()) { return [this, f] { if (auto *v = currentView()) (v->*f)(); }; };
    auto step = [this](int by) { return [this, by] { const int n = std::max(1, m_tabs->count()); m_tabs->setCurrentIndex((m_tabs->currentIndex() + n + by) % n); }; };
    auto zoom = [this](int by) { return [this, by] { if (auto *v = currentView()) v->zoom(by); }; };
    auto closeCurrent = [this] { if (auto *v = currentView()) closeView(v); };
#ifdef Q_OS_MACOS
    // A Mac keeps these in the menu bar, with Command
    menuBar()->clear();
    auto add = [this](QMenu *menu, const QString &text, std::initializer_list<const char *> keys, std::function<void()> act, QAction::MenuRole role = QAction::NoRole) {
        QList<QKeySequence> all;
        for (const char *k : keys) all << QKeySequence(QString::fromLatin1(k));
        QAction *a = menu->addAction(text, this, std::move(act));
        a->setShortcuts(all);
        a->setMenuRole(role);
    };
    QMenu *shell = menuBar()->addMenu(tr("Shell"));
    add(shell, tr("New Tab"), {kNewTab}, [this] { newTab(); });
    QMenu *with = shell->addMenu(tr("New Tab With Profile"));
    for (const auto &p : m_settings.profiles) add(with, QString::fromStdString(p.name), {}, [this, name = p.name] { newTab(QString::fromStdString(name)); });
    shell->addSeparator();
    add(shell, tr("Split Side by Side"), {"Ctrl+D"}, [this] { splitCurrent(Qt::Horizontal); });
    add(shell, tr("Split One Above Another"), {"Ctrl+Shift+D"}, [this] { splitCurrent(Qt::Vertical); });
    shell->addSeparator();
    add(shell, tr("Close"), {"Ctrl+W"}, closeCurrent);
    add(shell, tr("Settings…"), {"Ctrl+,"}, [this] { openSettings(); }, QAction::PreferencesRole);
    add(shell, tr("About RB-Term"), {}, [this] { about(); }, QAction::AboutRole);
    QMenu *edit = menuBar()->addMenu(tr("Edit"));
    add(edit, tr("Copy"), {"Ctrl+C"}, view(&TerminalView::copySelection));
    add(edit, tr("Paste"), {"Ctrl+V"}, view(&TerminalView::pasteClipboard));
    edit->addSeparator();
    add(edit, tr("Find…"), {"Ctrl+F"}, view(&TerminalView::openSearch));
    add(edit, tr("Clear Scrollback"), {"Ctrl+K"}, view(&TerminalView::clearScrollback));
    QMenu *look = menuBar()->addMenu(tr("View"));
    add(look, tr("Bigger Text"), {"Ctrl+=", "Ctrl++"}, zoom(1));
    add(look, tr("Smaller Text"), {"Ctrl+-"}, zoom(-1));
    look->addSeparator();
    add(look, tr("Next Tab"), {"Ctrl+Shift+]", "Ctrl+}"}, step(1));
    add(look, tr("Previous Tab"), {"Ctrl+Shift+[", "Ctrl+{"}, step(-1));
#else
    struct Short { const char *keys; std::function<void()> act; };
    const std::vector<Short> shortcuts = {
        {kNewTab, [this] { newTab(); }},
        {"Ctrl+Shift+W", closeCurrent},
        {"Ctrl+Shift+C", view(&TerminalView::copySelection)},
        {"Ctrl+Shift+V", view(&TerminalView::pasteClipboard)},
        {"Shift+Insert", view(&TerminalView::pasteClipboard)},
        {"Ctrl+Shift+E", [this] { splitCurrent(Qt::Horizontal); }},
        {"Ctrl+Shift+O", [this] { splitCurrent(Qt::Vertical); }},
        {"Ctrl+Shift+K", view(&TerminalView::clearScrollback)},
        {"Ctrl+Shift+F", view(&TerminalView::openSearch)},
        {"Ctrl+PgDown", step(1)},
        {"Ctrl+PgUp", step(-1)},
        {"Ctrl+=", zoom(1)},
        {"Ctrl++", zoom(1)},
        {"Ctrl+-", zoom(-1)},
        {"Ctrl+,", [this] { openSettings(); }},
    };
    for (const auto &s : shortcuts) {
        auto *sc = new QShortcut(QKeySequence(QString::fromLatin1(s.keys)), this);
        sc->setContext(Qt::WindowShortcut);
        connect(sc, &QShortcut::activated, this, s.act);
    }
#endif
    if (m_dropdown) {
        auto *sc = new QShortcut(QKeySequence(QString::fromStdString(m_settings.dropdownKey)), this);
        connect(sc, &QShortcut::activated, this, &MainWindow::toggleDropdown);
    }
}

void MainWindow::openSettings()
{
    SettingsDialog dialog(m_settings, this);
    if (dialog.exec() == QDialog::Accepted) {
        m_settings.save();
        setAttribute(Qt::WA_TranslucentBackground, m_settings.opacity < 1.0);
        buildMenus();
        applyTheme();
    }
}

void MainWindow::about()
{
    QMessageBox::about(this, tr("About RB-Term"),
        tr("<h3>RB-Term %1</h3><p>A terminal for Linux, macOS, Windows and the RBI Kernel, in E_DX Rose.</p>"
           "<p>Made by Maddie/Matta (E_DX) for RBIndustries. MIT licence.<br>"
           "The screen is drawn with libvterm by Paul Evans (MIT).</p>"
           "<p><a href=\"https://github.com/Edx-X11/-RB-Term\">github.com/Edx-X11/-RB-Term</a></p>"
           "<p>Settings: %2</p>").arg(QStringLiteral(RBTERM_VERSION), QString::fromStdString(Settings::configPath()).toHtmlEscaped()));
}

void MainWindow::toggleDropdown()
{
    const QRect screen = QGuiApplication::primaryScreen()->availableGeometry();
    const int h = screen.height() * 45 / 100;
    if (!m_slide) {
        m_slide = new QPropertyAnimation(this, "pos", this);
        m_slide->setDuration(160);
        m_slide->setEasingCurve(QEasingCurve::OutCubic);
    }
    m_slide->stop();
    if (isVisible() && isActiveWindow()) {
        m_slide->setStartValue(QPoint(screen.x(), screen.y()));
        m_slide->setEndValue(QPoint(screen.x(), screen.y() - h));
        connect(m_slide, &QPropertyAnimation::finished, this, &QWidget::hide, Qt::SingleShotConnection);
        m_slide->start();
    } else {
        setGeometry(screen.x(), screen.y() - h, screen.width(), h);
        show();
        raise();
        activateWindow();
        m_slide->setStartValue(QPoint(screen.x(), screen.y() - h));
        m_slide->setEndValue(QPoint(screen.x(), screen.y()));
        m_slide->start();
        if (auto *v = currentView()) v->setFocus();
    }
}

QString MainWindow::sessionPath()
{
    return QFileInfo(QString::fromStdString(Settings::configPath())).absoluteDir().filePath(QStringLiteral("session.json"));
}

static QJsonObject nodeToJson(QWidget *w)
{
    QJsonObject o;
    if (auto *view = qobject_cast<TerminalView *>(w)) {
        o[QStringLiteral("profile")] = QString::fromStdString(view->profile().name);
        const QString dir = view->currentDirectory();
        if (!dir.isEmpty()) o[QStringLiteral("folder")] = dir;
        if (view->hasFocus()) o[QStringLiteral("focus")] = true;
    } else if (auto *split = qobject_cast<QSplitter *>(w)) {
        o[QStringLiteral("split")] = split->orientation() == Qt::Horizontal ? QStringLiteral("side-by-side") : QStringLiteral("stacked");
        QJsonArray children, sizes;
        for (int i = 0; i < split->count(); ++i) {
            const QJsonObject child = nodeToJson(split->widget(i));
            if (child.isEmpty()) continue;
            children.append(child);
            sizes.append(split->sizes().value(i));
        }
        o[QStringLiteral("children")] = children;
        o[QStringLiteral("sizes")] = sizes;
    }
    return o;
}

void MainWindow::saveSession() const
{
    QJsonArray tabs;
    for (int i = 0; i < m_tabs->count(); ++i) {
        const QJsonObject tab = nodeToJson(m_tabs->widget(i));
        if (!tab.value(QStringLiteral("children")).toArray().isEmpty()) tabs.append(tab);
    }
    const QString path = sessionPath();
    if (tabs.isEmpty()) {
        QFile::remove(path);
        return;
    }
    QJsonObject root;
    root[QStringLiteral("rb-term-session")] = 1;
    root[QStringLiteral("current")] = m_tabs->currentIndex();
    root[QStringLiteral("tabs")] = tabs;
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        f.commit();
    }
}

QWidget *MainWindow::buildFromJson(const QJsonObject &node, int depth, TerminalView **focus)
{
    if (depth > 8) return nullptr;   // a damaged file shouldn't take the window down with it
    if (node.contains(QStringLiteral("profile"))) {
        const Profile *profile = m_settings.profile(node.value(QStringLiteral("profile")).toString().toStdString());
        if (!profile) profile = m_settings.profile(m_settings.defaultProfile);
        if (!profile) return nullptr;
        QString folder = node.value(QStringLiteral("folder")).toString();
        if (!folder.isEmpty() && !QFileInfo(folder).isDir()) folder.clear();   // it's gone: the profile's own folder
        auto *view = makeView(*profile, {}, folder);
        if (node.value(QStringLiteral("focus")).toBool()) *focus = view;
        return view;
    }
    const QJsonArray children = node.value(QStringLiteral("children")).toArray();
    auto *split = new QSplitter(node.value(QStringLiteral("split")).toString() == QLatin1String("stacked") ? Qt::Vertical : Qt::Horizontal);
    split->setChildrenCollapsible(false);
    for (const QJsonValue &c : children) {
        if (split->count() >= 8) break;
        if (QWidget *w = buildFromJson(c.toObject(), depth + 1, focus)) split->addWidget(w);
    }
    if (split->count() == 0) {
        delete split;
        return nullptr;
    }
    QList<int> sizes;
    for (const QJsonValue &v : node.value(QStringLiteral("sizes")).toArray()) sizes << std::max(1, v.toInt());
    if (sizes.size() == split->count()) split->setSizes(sizes);
    return split;
}

bool MainWindow::restoreSession()
{
    QFile f(sessionPath());
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonObject root = QJsonDocument::fromJson(f.read(4 * 1024 * 1024)).object();
    if (root.value(QStringLiteral("rb-term-session")).toInt() != 1) return false;
    TerminalView *focus = nullptr;
    for (const QJsonValue &t : root.value(QStringLiteral("tabs")).toArray()) {
        if (m_tabs->count() >= 30) break;
        QWidget *w = buildFromJson(t.toObject(), 0, &focus);
        if (!w) continue;
        auto *holder = qobject_cast<QSplitter *>(w);
        if (!holder) {   // a lone view: give it the splitter every tab has
            holder = new QSplitter(Qt::Horizontal);
            holder->setChildrenCollapsible(false);
            holder->addWidget(w);
        }
        auto *first = holder->findChild<TerminalView *>();
        m_tabs->addTab(holder, first ? QString::fromStdString(first->profile().name) : QStringLiteral("RB-Term"));
    }
    if (m_tabs->count() == 0) return false;
    m_tabs->setCurrentIndex(std::clamp(root.value(QStringLiteral("current")).toInt(), 0, m_tabs->count() - 1));
    TerminalView *target = focus && tabFor(focus) == m_tabs->currentWidget() ? focus : currentView();
    if (target) QTimer::singleShot(0, target, [target] { target->setFocus(); });
    return true;
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    int running = 0;
    for (auto *v : findChildren<TerminalView *>()) running += v->sessionRunning() ? 1 : 0;
    if (running > 1 && !m_dropdown) {
        const auto answer = QMessageBox::question(this, tr("Close RB-Term?"),
            tr("%1 programs are still running in RB-Term. Close them all?").arg(running));
        if (answer != QMessageBox::Yes) {
            e->ignore();
            return;
        }
    }
    if (m_sessionOwner) saveSession();
    e->accept();
}

void MainWindow::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::ActivationChange && m_dropdown && !isActiveWindow() && isVisible()) {
        // the drop-down tucks itself away when you click elsewhere
        QTimer::singleShot(150, this, [this] { if (!isActiveWindow() && isVisible()) toggleDropdown(); });
    }
    QMainWindow::changeEvent(e);
}

bool MainWindow::event(QEvent *e)
{
    if (e->type() == QEvent::WinIdChange || e->type() == QEvent::Show)
        QTimer::singleShot(0, this, [this] { WindowEffects::apply(this, m_settings.blur && m_settings.opacity < 1.0, currentPalette().dark); });
    return QMainWindow::event(e);
}

} // namespace rbterm
