// One terminal on screen: draws a Terminal, takes keys and the mouse, and runs a Channel.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#pragma once

#include "channel.h"
#include "profile.h"
#include "terminal.h"

#include <QElapsedTimer>
#include <QFont>
#include <QPoint>
#include <QTimer>
#include <QWidget>

#include <memory>

class QLabel;
class QLineEdit;

namespace rbterm {

class TerminalView : public QWidget {
    Q_OBJECT
public:
    TerminalView(const Profile &profile, const Settings &settings, const Palette &palette, QWidget *parent = nullptr);
    ~TerminalView() override;

    // Starts the profile's program (or opens its port). Call once the view has its size.
    void startSession(const QString &commandOverride = {});
    void setPalette(const Palette &palette);
    void setTerminalFont(const QFont &font);
    void setBackgroundOpacity(double opacity);
    void zoom(int steps);

    QString title() const;
    bool sessionRunning() const;
    const Profile &profile() const { return m_profile; }
    // Where the program is now: the shell's own folder (Linux, macOS), else the last folder it
    // reported (OSC 7 or OSC 9;9, as on Windows), else the folder it started in.
    QString currentDirectory() const;
    Terminal &terminal() { return *m_terminal; }

    void copySelection();
    void pasteClipboard();
    void clearScrollback();

    // Ctrl+Shift+F: a find bar over the top of the terminal; Enter goes to older matches,
    // Shift+Enter to newer ones, Esc closes it.
    void openSearch();
    void findNext(bool older);
    QSize cellSize() const { return {m_cellW, m_cellH}; }

signals:
    void titleChanged(const QString &title);
    void sessionEnded(int exitCode);
    void closeRequested();
    void bell();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void inputMethodEvent(QInputMethodEvent *) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery) const override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void focusInEvent(QFocusEvent *) override;
    void focusOutEvent(QFocusEvent *) override;
    bool focusNextPrevChild(bool) override { return false; }   // Tab goes to the terminal
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void updateCellSize();
    void fitToWidget();
    QPoint cellAt(const QPointF &pos) const;   // row (screen row, may be negative into scrollback), col
    bool inSelection(int row, int col) const;
    void sendToSession(std::string_view bytes);
    void onSessionData(const QByteArray &bytes);
    void onSessionClosed(int code);
    void selectWord(int row, int col);
    void runSearch(bool keepPlace);
    void showMatch();
    void closeSearch();
    void styleSearchBar();
    void placeSearchBar();

    Profile m_profile;
    const Settings &m_settings;
    std::unique_ptr<Terminal> m_terminal;
    std::unique_ptr<Channel> m_channel;
    QFont m_font;
    int m_cellW = 8, m_cellH = 16, m_ascent = 12;
    double m_opacity = 1.0;
    int m_scrollOffset = 0;   // lines scrolled up into the scrollback
    bool m_hasSelection = false, m_selecting = false;
    QPoint m_selStart, m_selEnd;   // (col, row) as x, y
    bool m_ended = false;
    bool m_cursorOn = true;
    QTimer m_blink;
    QTimer m_repaint;
    QString m_preedit;

    QWidget *m_searchBar = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QLabel *m_searchCount = nullptr;
    std::vector<Terminal::Match> m_matches;
    int m_matchIndex = -1;
    QTimer m_searchTimer;   // searches again, shortly after new output, while the bar is open

    struct HoverLink { int row = 0, col = 0, length = 0; } m_link;   // Ctrl held over a link
};

} // namespace rbterm
