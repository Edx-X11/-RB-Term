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
    Terminal &terminal() { return *m_terminal; }

    void copySelection();
    void pasteClipboard();
    void clearScrollback();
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

private:
    void updateCellSize();
    void fitToWidget();
    QPoint cellAt(const QPointF &pos) const;   // row (screen row, may be negative into scrollback), col
    bool inSelection(int row, int col) const;
    void sendToSession(std::string_view bytes);
    void onSessionData(const QByteArray &bytes);
    void onSessionClosed(int code);
    void selectWord(int row, int col);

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
};

} // namespace rbterm
