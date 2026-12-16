// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "terminalview.h"

#include <QApplication>
#include <QClipboard>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QWheelEvent>

#include <algorithm>

namespace rbterm {

static QColor qcolor(Rgb c, int alpha = 255)
{
    return QColor(c.r, c.g, c.b, alpha);
}

static unsigned modsOf(Qt::KeyboardModifiers m)
{
    unsigned out = NoMods;
    if (m & Qt::ShiftModifier) out |= Shift;
    if (m & Qt::AltModifier) out |= Alt;
    if (m & Qt::ControlModifier) out |= Ctrl;
    return out;
}

TerminalView::TerminalView(const Profile &profile, const Settings &settings, const Palette &palette, QWidget *parent)
    : QWidget(parent), m_profile(profile), m_settings(settings)
{
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_InputMethodEnabled);
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setMouseTracking(true);
    setCursor(Qt::IBeamCursor);
    setMinimumSize(120, 60);

    m_terminal = std::make_unique<Terminal>(24, 80, palette);
    m_terminal->setScrollbackLimit(size_t(std::max(0, settings.scrollback)));
    m_opacity = settings.opacity;

    QFont font = settings.font.empty() ? QFontDatabase::systemFont(QFontDatabase::FixedFont) : QFont(QString::fromStdString(settings.font));
    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);
    font.setPointSize(settings.fontSize);
    font.setKerning(false);
    m_font = font;
    updateCellSize();

    // Draw at most about 120 times a second, however fast output arrives.
    m_repaint.setSingleShot(true);
    m_repaint.setInterval(8);
    connect(&m_repaint, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_terminal->onDamage = [this] {
        if (!m_repaint.isActive()) m_repaint.start();
    };
    m_terminal->onOutput = [this](std::string_view bytes) { sendToSession(bytes); };
    m_terminal->onTitle = [this](const std::string &t) { emit titleChanged(QString::fromStdString(t)); };
    m_terminal->onBell = [this] { emit bell(); };

    m_blink.setInterval(530);
    connect(&m_blink, &QTimer::timeout, this, [this] {
        m_cursorOn = !m_cursorOn;
        update();
    });
}

TerminalView::~TerminalView()
{
    if (m_channel) m_channel->close();
}

void TerminalView::updateCellSize()
{
    const QFontMetricsF fm(m_font);
    m_cellW = std::max(1, int(std::ceil(fm.horizontalAdvance(QLatin1Char('M')))));
    m_cellH = std::max(1, int(std::ceil(fm.height())));
    m_ascent = int(std::round(fm.ascent()));
}

void TerminalView::setTerminalFont(const QFont &font)
{
    m_font = font;
    updateCellSize();
    fitToWidget();
    update();
}

void TerminalView::zoom(int steps)
{
    QFont f = m_font;
    f.setPointSizeF(std::clamp(f.pointSizeF() + steps, 6.0, 48.0));
    setTerminalFont(f);
}

void TerminalView::setPalette(const Palette &palette)
{
    m_terminal->setPalette(palette);
    update();
}

void TerminalView::setBackgroundOpacity(double opacity)
{
    m_opacity = std::clamp(opacity, 0.0, 1.0);
    update();
}

QString TerminalView::title() const
{
    if (!m_terminal->title().empty()) return QString::fromStdString(m_terminal->title());
    return QString::fromStdString(m_profile.name);
}

bool TerminalView::sessionRunning() const
{
    return m_channel && m_channel->running();
}

void TerminalView::fitToWidget()
{
    const int cols = std::max(2, (width() - 8) / m_cellW);
    const int rows = std::max(1, (height() - 4) / m_cellH);
    if (cols == m_terminal->cols() && rows == m_terminal->rows()) return;
    m_terminal->resize(rows, cols);
    if (m_channel) m_channel->resize(rows, cols);
}

void TerminalView::resizeEvent(QResizeEvent *)
{
    fitToWidget();
}

void TerminalView::startSession(const QString &commandOverride)
{
    fitToWidget();
    Profile p = m_profile;
    if (!commandOverride.isEmpty()) {
        p.type = ProfileType::Program;
        p.command = commandOverride.toStdString();
        p.runOnStart.clear();
    }
    std::string error;
    m_channel = p.open(m_terminal->rows(), m_terminal->cols(), &error);
    if (!m_channel) {
        const std::string msg = "\x1b[31mRB-Term couldn't start \"" + m_profile.name + "\": " + error + "\x1b[0m\r\n"
                                "\x1b[2mCheck the profile in Settings, or the file " + Settings::configPath() + "\x1b[0m\r\n";
        m_terminal->feed(msg);
        m_ended = true;
        emit sessionEnded(-1);
        return;
    }
    QPointer<TerminalView> self(this);
    m_channel->start(
        [self](std::string_view bytes) {
            const QByteArray copy(bytes.data(), qsizetype(bytes.size()));
            QMetaObject::invokeMethod(qApp, [self, copy] { if (self) self->onSessionData(copy); }, Qt::QueuedConnection);
        },
        [self](int code) {
            QMetaObject::invokeMethod(qApp, [self, code] { if (self) self->onSessionClosed(code); }, Qt::QueuedConnection);
        });
    if (!p.runOnStart.empty()) {
        const std::string cmd = p.runOnStart + "\r";
        QTimer::singleShot(350, this, [this, cmd] { sendToSession(cmd); });
    }
    if (hasFocus()) m_blink.start();
}

void TerminalView::sendToSession(std::string_view bytes)
{
    if (m_channel && m_channel->running()) m_channel->write(bytes);
}

void TerminalView::onSessionData(const QByteArray &bytes)
{
    m_terminal->feed(std::string_view(bytes.constData(), size_t(bytes.size())));
    if (m_scrollOffset) m_scrollOffset = std::min(m_scrollOffset, m_terminal->scrollbackLines());
}

void TerminalView::onSessionClosed(int code)
{
    m_ended = true;
    const std::string msg = "\r\n\x1b[2m[" + m_channel->describe() + (code ? " ended with code " + std::to_string(code) : std::string(" ended"))
                            + ". Press Enter to close.]\x1b[0m";
    m_terminal->feed(msg);
    emit sessionEnded(code);
}

QPoint TerminalView::cellAt(const QPointF &pos) const
{
    const int col = std::clamp(int((pos.x() - 4) / m_cellW), 0, m_terminal->cols() - 1);
    const int row = std::clamp(int((pos.y() - 2) / m_cellH), 0, m_terminal->rows() - 1) - m_scrollOffset;
    return {col, row};
}

bool TerminalView::inSelection(int row, int col) const
{
    if (!m_hasSelection) return false;
    QPoint a = m_selStart, b = m_selEnd;
    if (b.y() < a.y() || (b.y() == a.y() && b.x() < a.x())) std::swap(a, b);
    if (row < a.y() || row > b.y()) return false;
    if (row == a.y() && col < a.x()) return false;
    if (row == b.y() && col > b.x()) return false;
    return true;
}

void TerminalView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const Palette &pal = m_terminal->palette();
    const int bgAlpha = int(std::round(m_opacity * 255));
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(rect(), qcolor(pal.background, bgAlpha));
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);

    const int rows = m_terminal->rows(), cols = m_terminal->cols();
    const bool focused = hasFocus();
    QFont bold = m_font, italic = m_font, boldItalic = m_font;
    bold.setBold(true);
    italic.setItalic(true);
    boldItalic.setBold(true);
    boldItalic.setItalic(true);

    const int cursorRow = m_terminal->cursorRow(), cursorCol = m_terminal->cursorCol();
    const bool drawCursor = m_terminal->cursorVisible() && m_scrollOffset == 0 && !m_ended;

    for (int y = 0; y < rows; ++y) {
        const int row = y - m_scrollOffset;
        const int top = 2 + y * m_cellH;
        // backgrounds first, in runs of one colour
        for (int x = 0; x < cols;) {
            Cell c = m_terminal->cell(row, x);
            const bool sel = inSelection(row, x);
            int run = 1;
            while (x + run < cols) {
                Cell n = m_terminal->cell(row, x + run);
                if (n.defaultBg != c.defaultBg || n.bg != c.bg || inSelection(row, x + run) != sel) break;
                ++run;
            }
            if (sel) p.fillRect(4 + x * m_cellW, top, run * m_cellW, m_cellH, qcolor(pal.selection));
            else if (!c.defaultBg) p.fillRect(4 + x * m_cellW, top, run * m_cellW, m_cellH, qcolor(c.bg));
            x += run;
        }
        // then the text
        for (int x = 0; x < cols; ++x) {
            Cell c = m_terminal->cell(row, x);
            if (!c.chars[0] || c.chars[0] == U' ' || c.width == 0) continue;
            QString text;
            for (int k = 0; k < 6 && c.chars[k]; ++k) text += QString::fromUcs4(&c.chars[k], 1);
            QColor fg = inSelection(row, x) ? qcolor(pal.selectionText) : qcolor(c.fg);
            if (drawCursor && focused && m_cursorOn && row == cursorRow && x == cursorCol && m_terminal->cursorShape() == CursorShape::Block)
                fg = qcolor(pal.cursorText);
            p.setPen(fg);
            p.setFont(c.bold && c.italic ? boldItalic : c.bold ? bold : c.italic ? italic : m_font);
            const QRect cellRect(4 + x * m_cellW, top, m_cellW * std::max(1, c.width), m_cellH);
            if (drawCursor && focused && m_cursorOn && row == cursorRow && x == cursorCol && m_terminal->cursorShape() == CursorShape::Block)
                p.fillRect(cellRect, qcolor(pal.cursor));
            p.drawText(QPointF(cellRect.x(), top + m_ascent), text);
            if (c.underline) p.drawLine(cellRect.left(), top + m_cellH - 2, cellRect.right(), top + m_cellH - 2);
            if (c.strike) p.drawLine(cellRect.left(), top + m_cellH / 2, cellRect.right(), top + m_cellH / 2);
        }
    }

    if (drawCursor) {
        const QRect r(4 + cursorCol * m_cellW, 2 + (cursorRow + m_scrollOffset) * m_cellH, m_cellW, m_cellH);
        const Cell under = m_terminal->cell(cursorRow, cursorCol);
        if (!focused) {
            p.setPen(qcolor(pal.cursor));
            p.drawRect(r.adjusted(0, 0, -1, -1));
        } else if (m_cursorOn || !m_terminal->cursorBlink()) {
            switch (m_terminal->cursorShape()) {
            case CursorShape::Bar: p.fillRect(r.x(), r.y(), 2, r.height(), qcolor(pal.cursor)); break;
            case CursorShape::Underline: p.fillRect(r.x(), r.bottom() - 1, r.width(), 2, qcolor(pal.cursor)); break;
            case CursorShape::Block:
                if (!under.chars[0] || under.chars[0] == U' ') p.fillRect(r, qcolor(pal.cursor));
                break;
            }
        }
    }

    if (!m_preedit.isEmpty()) {
        const QRect r(4 + cursorCol * m_cellW, 2 + cursorRow * m_cellH, m_cellW * int(m_preedit.size()), m_cellH);
        p.fillRect(r, qcolor(pal.selection));
        p.setPen(qcolor(pal.foreground));
        p.setFont(m_font);
        p.drawText(QPointF(r.x(), r.y() + m_ascent), m_preedit);
    }

    if (m_scrollOffset > 0) {
        // a small marker: how far up we are
        const QString label = QStringLiteral("↑ %1").arg(m_scrollOffset);
        QFont f = m_font;
        f.setPointSizeF(std::max(7.0, f.pointSizeF() - 2));
        p.setFont(f);
        const QRect box(width() - 90, 6, 80, m_cellH + 4);
        p.setPen(Qt::NoPen);
        p.setBrush(qcolor(pal.raised, 220));
        p.drawRoundedRect(box, 6, 6);
        p.setPen(qcolor(pal.textMuted));
        p.drawText(box, Qt::AlignCenter, label);
    }
}

void TerminalView::keyPressEvent(QKeyEvent *e)
{
    if (m_ended) {
        if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) emit closeRequested();
        return;
    }
    const unsigned mods = modsOf(e->modifiers());
    // Shift+Page Up/Down scroll the view instead of going to the program
    if ((e->modifiers() & Qt::ShiftModifier) && (e->key() == Qt::Key_PageUp || e->key() == Qt::Key_PageDown)) {
        const int step = std::max(1, m_terminal->rows() - 2) * (e->key() == Qt::Key_PageUp ? 1 : -1);
        m_scrollOffset = std::clamp(m_scrollOffset + step, 0, m_terminal->scrollbackLines());
        update();
        return;
    }
    if (m_scrollOffset) {
        m_scrollOffset = 0;
        update();
    }
    m_cursorOn = true;
    m_hasSelection = false;

    switch (e->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter: m_terminal->typeKey(Key::Enter, mods); return;
    case Qt::Key_Tab: m_terminal->typeKey(Key::Tab, mods); return;
    case Qt::Key_Backtab: m_terminal->typeKey(Key::Tab, mods | Shift); return;
    case Qt::Key_Backspace: m_terminal->typeKey(Key::Backspace, mods); return;
    case Qt::Key_Escape: m_terminal->typeKey(Key::Escape, mods); return;
    case Qt::Key_Up: m_terminal->typeKey(Key::Up, mods); return;
    case Qt::Key_Down: m_terminal->typeKey(Key::Down, mods); return;
    case Qt::Key_Left: m_terminal->typeKey(Key::Left, mods); return;
    case Qt::Key_Right: m_terminal->typeKey(Key::Right, mods); return;
    case Qt::Key_Insert: m_terminal->typeKey(Key::Insert, mods); return;
    case Qt::Key_Delete: m_terminal->typeKey(Key::Delete, mods); return;
    case Qt::Key_Home: m_terminal->typeKey(Key::Home, mods); return;
    case Qt::Key_End: m_terminal->typeKey(Key::End, mods); return;
    case Qt::Key_PageUp: m_terminal->typeKey(Key::PageUp, mods); return;
    case Qt::Key_PageDown: m_terminal->typeKey(Key::PageDown, mods); return;
    default: break;
    }
    if (e->key() >= Qt::Key_F1 && e->key() <= Qt::Key_F12) {
        m_terminal->typeKey(Key(int(Key::F1) + (e->key() - Qt::Key_F1)), mods);
        return;
    }
    // Ctrl+letter and friends: send the control character for the key itself
    if ((e->modifiers() & Qt::ControlModifier) && e->key() >= Qt::Key_A && e->key() <= Qt::Key_Z) {
        m_terminal->typeChar(char32_t(U'a' + (e->key() - Qt::Key_A)), mods);
        return;
    }
    const QString text = e->text();
    if (text.isEmpty()) return;
    for (char32_t c : text.toUcs4()) {
        if (c < 0x20 && !(e->modifiers() & Qt::ControlModifier)) continue;
        // the character already carries Shift; Alt and Ctrl go along
        m_terminal->typeChar(c, mods & ~Shift);
    }
}

void TerminalView::inputMethodEvent(QInputMethodEvent *e)
{
    if (!e->commitString().isEmpty())
        for (char32_t c : e->commitString().toUcs4()) m_terminal->typeChar(c);
    m_preedit = e->preeditString();
    update();
}

QVariant TerminalView::inputMethodQuery(Qt::InputMethodQuery q) const
{
    if (q == Qt::ImCursorRectangle)
        return QRect(4 + m_terminal->cursorCol() * m_cellW, 2 + m_terminal->cursorRow() * m_cellH, m_cellW, m_cellH);
    return QWidget::inputMethodQuery(q);
}

void TerminalView::mousePressEvent(QMouseEvent *e)
{
    setFocus();
    const QPoint cell = cellAt(e->position());
    if (m_terminal->mouseReporting() && !(e->modifiers() & Qt::ShiftModifier) && m_scrollOffset == 0) {
        m_terminal->mouseMove(cell.y(), cell.x(), modsOf(e->modifiers()));
        const int button = e->button() == Qt::LeftButton ? 1 : e->button() == Qt::MiddleButton ? 2 : 3;
        m_terminal->mouseButton(button, true, modsOf(e->modifiers()));
        return;
    }
    if (e->button() == Qt::LeftButton) {
        m_selecting = true;
        m_hasSelection = false;
        m_selStart = m_selEnd = cell;
        update();
    } else if (e->button() == Qt::MiddleButton) {
        // X11-style: paste the last selection
        const QString text = QGuiApplication::clipboard()->text(QClipboard::Selection);
        if (!text.isEmpty()) m_terminal->paste(text.toStdString());
    }
}

void TerminalView::mouseMoveEvent(QMouseEvent *e)
{
    const QPoint cell = cellAt(e->position());
    if (m_terminal->mouseReporting() && !(e->modifiers() & Qt::ShiftModifier) && m_scrollOffset == 0) {
        m_terminal->mouseMove(cell.y(), cell.x(), modsOf(e->modifiers()));
        return;
    }
    if (m_selecting && (e->buttons() & Qt::LeftButton)) {
        m_selEnd = cell;
        m_hasSelection = m_selEnd != m_selStart;
        update();
    }
}

void TerminalView::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_terminal->mouseReporting() && !(e->modifiers() & Qt::ShiftModifier) && m_scrollOffset == 0) {
        const int button = e->button() == Qt::LeftButton ? 1 : e->button() == Qt::MiddleButton ? 2 : 3;
        m_terminal->mouseButton(button, false, modsOf(e->modifiers()));
        return;
    }
    if (m_selecting) {
        m_selecting = false;
        if (m_hasSelection && QGuiApplication::clipboard()->supportsSelection())
            QGuiApplication::clipboard()->setText(QString::fromStdString(m_terminal->text(m_selStart.y(), m_selStart.x(), m_selEnd.y(), m_selEnd.x())),
                                                  QClipboard::Selection);
    }
}

void TerminalView::selectWord(int row, int col)
{
    auto isWord = [&](int c) {
        const Cell cell = m_terminal->cell(row, c);
        const char32_t ch = cell.chars[0];
        return ch && ch != U' ' && std::u32string_view(U"\"'`()[]{}<>|;,").find(ch) == std::u32string_view::npos;
    };
    if (!isWord(col)) return;
    int a = col, b = col;
    while (a > 0 && isWord(a - 1)) --a;
    while (b < m_terminal->cols() - 1 && isWord(b + 1)) ++b;
    m_selStart = {a, row};
    m_selEnd = {b, row};
    m_hasSelection = true;
    update();
}

void TerminalView::mouseDoubleClickEvent(QMouseEvent *e)
{
    const QPoint cell = cellAt(e->position());
    selectWord(cell.y(), cell.x());
}

void TerminalView::wheelEvent(QWheelEvent *e)
{
    const int lines = e->angleDelta().y() / 40;
    if (!lines) return;
    if (m_terminal->altScreen() && m_scrollOffset == 0) {
        // full-screen programs (less, vim) get arrow keys
        for (int i = 0; i < std::abs(lines); ++i) m_terminal->typeKey(lines > 0 ? Key::Up : Key::Down);
        return;
    }
    m_scrollOffset = std::clamp(m_scrollOffset + lines, 0, m_terminal->scrollbackLines());
    update();
}

void TerminalView::focusInEvent(QFocusEvent *)
{
    m_cursorOn = true;
    m_blink.start();
    update();
}

void TerminalView::focusOutEvent(QFocusEvent *)
{
    m_blink.stop();
    m_cursorOn = true;
    update();
}

void TerminalView::copySelection()
{
    if (!m_hasSelection) return;
    QGuiApplication::clipboard()->setText(QString::fromStdString(m_terminal->text(m_selStart.y(), m_selStart.x(), m_selEnd.y(), m_selEnd.x())));
}

void TerminalView::pasteClipboard()
{
    const QString text = QGuiApplication::clipboard()->text();
    if (!text.isEmpty()) m_terminal->paste(text.toStdString());
}

void TerminalView::clearScrollback()
{
    m_terminal->clearScrollback();
    m_scrollOffset = 0;
    update();
}

} // namespace rbterm
