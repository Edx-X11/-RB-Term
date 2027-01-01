// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "terminal.h"

extern "C" {
#include <vterm.h>
}

#include <algorithm>
#include <cctype>
#include <cstring>
#include <utility>

namespace rbterm {

std::string toUtf8(char32_t c)
{
    std::string out;
    if (c < 0x80) {
        out += char(c);
    } else if (c < 0x800) {
        out += char(0xC0 | (c >> 6));
        out += char(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += char(0xE0 | (c >> 12));
        out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
    } else {
        out += char(0xF0 | (c >> 18));
        out += char(0x80 | ((c >> 12) & 0x3F));
        out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
    }
    return out;
}

std::u32string fromUtf8(std::string_view s)
{
    std::u32string out;
    const size_t n = s.size();
    size_t i = 0;
    while (i < n) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp;
        size_t extra;
        if (c < 0x80) { cp = c; extra = 0; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
        else { out += U'\uFFFD'; ++i; continue; }
        bool ok = i + extra < n;
        for (size_t k = 1; ok && k <= extra; ++k) {
            const unsigned char cc = static_cast<unsigned char>(s[i + k]);
            if ((cc & 0xC0) != 0x80) ok = false;
            else cp = (cp << 6) | (cc & 0x3F);
        }
        if (!ok) { out += U'\uFFFD'; ++i; continue; }
        out += cp;
        i += extra + 1;
    }
    return out;
}

static VTermColor toVTerm(Rgb c)
{
    VTermColor v;
    vterm_color_rgb(&v, c.r, c.g, c.b);
    return v;
}

static VTermModifier toVTermMods(unsigned mods)
{
    int m = VTERM_MOD_NONE;
    if (mods & Shift) m |= VTERM_MOD_SHIFT;
    if (mods & Alt) m |= VTERM_MOD_ALT;
    if (mods & Ctrl) m |= VTERM_MOD_CTRL;
    return VTermModifier(m);
}

struct TerminalCallbacks {
    static int damage(VTermRect, void *user)
    {
        auto *t = static_cast<Terminal *>(user);
        if (t->onDamage) t->onDamage();
        return 1;
    }
    static int movecursor(VTermPos, VTermPos, int visible, void *user)
    {
        auto *t = static_cast<Terminal *>(user);
        t->m_cursorVisible = visible;
        if (t->onDamage) t->onDamage();
        return 1;
    }
    static int settermprop(VTermProp prop, VTermValue *val, void *user)
    {
        auto *t = static_cast<Terminal *>(user);
        switch (prop) {
        case VTERM_PROP_CURSORVISIBLE: t->m_cursorVisible = val->boolean; break;
        case VTERM_PROP_CURSORBLINK: t->m_cursorBlink = val->boolean; break;
        case VTERM_PROP_ALTSCREEN: t->m_altScreen = val->boolean; break;
        case VTERM_PROP_MOUSE: t->m_mouseMode = val->number; break;
        case VTERM_PROP_CURSORSHAPE:
            t->m_cursorShape = val->number == VTERM_PROP_CURSORSHAPE_UNDERLINE ? CursorShape::Underline
                             : val->number == VTERM_PROP_CURSORSHAPE_BAR_LEFT ? CursorShape::Bar
                                                                               : CursorShape::Block;
            break;
        case VTERM_PROP_TITLE:
            // the title may arrive in fragments
            if (val->string.initial) t->m_title.clear();
            if (t->m_title.size() < 4096) t->m_title.append(val->string.str, std::min<size_t>(val->string.len, 4096));
            if (val->string.final && t->onTitle) t->onTitle(t->m_title);
            break;
        default: break;
        }
        return 1;
    }
    static int bell(void *user)
    {
        auto *t = static_cast<Terminal *>(user);
        if (t->onBell) t->onBell();
        return 1;
    }
    static int sb_pushline(int cols, const VTermScreenCell *cells, void *user)
    {
        auto *t = static_cast<Terminal *>(user);
        std::vector<Cell> line;
        line.reserve(cols);
        for (int i = 0; i < cols; ++i)
            line.push_back(t->convert(&cells[i]));
        t->m_scrollback.push_front(std::move(line));
        while (t->m_scrollback.size() > t->m_scrollbackLimit)
            t->m_scrollback.pop_back();
        return 1;
    }
    static int sb_popline(int cols, VTermScreenCell *cells, void *user)
    {
        auto *t = static_cast<Terminal *>(user);
        if (t->m_scrollback.empty())
            return 0;
        const auto &line = t->m_scrollback.front();
        for (int i = 0; i < cols; ++i) {
            VTermScreenCell &c = cells[i];
            std::memset(&c, 0, sizeof c);
            c.width = 1;
            vterm_color_rgb(&c.fg, t->m_palette->foreground.r, t->m_palette->foreground.g, t->m_palette->foreground.b);
            vterm_color_rgb(&c.bg, t->m_palette->background.r, t->m_palette->background.g, t->m_palette->background.b);
            c.fg.type |= VTERM_COLOR_DEFAULT_FG;
            c.bg.type |= VTERM_COLOR_DEFAULT_BG;
            if (i < int(line.size())) {
                const Cell &s = line[i];
                for (int k = 0; k < 6 && k < VTERM_MAX_CHARS_PER_CELL; ++k) c.chars[k] = s.chars[k];
                c.width = char(std::max(1, int(s.width)));   // half a wide character, left when the other was written over, is a blank
                vterm_color_rgb(&c.fg, s.fg.r, s.fg.g, s.fg.b);
                vterm_color_rgb(&c.bg, s.bg.r, s.bg.g, s.bg.b);
                if (s.defaultBg) c.bg.type |= VTERM_COLOR_DEFAULT_BG;
                c.attrs.bold = s.bold;
                c.attrs.italic = s.italic;
                c.attrs.underline = s.underline;
                c.attrs.strike = s.strike;
                c.attrs.blink = s.blink;
            }
        }
        t->m_scrollback.pop_front();
        return 1;
    }
    static int sb_clear(void *user)
    {
        static_cast<Terminal *>(user)->m_scrollback.clear();
        return 1;
    }
    static void output(const char *s, size_t len, void *user)
    {
        auto *t = static_cast<Terminal *>(user);
        if (t->onOutput) t->onOutput(std::string_view(s, len));
    }
};

// OSC 7 is file://host/path with %XX escapes; on Windows the path looks like /C:/Users/me.
static std::string decodeFileUrl(const std::string &url)
{
    std::string rest;
    if (url.rfind("file://", 0) == 0) {
        const size_t slash = url.find('/', 7);
        if (slash == std::string::npos) return {};
        rest = url.substr(slash);
    } else if (!url.empty() && url[0] == '/') {
        rest = url;
    } else {
        return {};
    }
    std::string out;
    for (size_t i = 0; i < rest.size(); ++i) {
        auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
        if (rest[i] == '%' && i + 2 < rest.size() && hex(rest[i + 1]) >= 0 && hex(rest[i + 2]) >= 0) {
            out += char(hex(rest[i + 1]) * 16 + hex(rest[i + 2]));
            i += 2;
        } else {
            out += rest[i];
        }
    }
    if (out.size() >= 3 && out[0] == '/' && std::isalpha((unsigned char)out[1]) && out[2] == ':') out.erase(0, 1);   // /C:/x -> C:/x
    return out;
}

struct TerminalFallbacks {
    static int osc(int command, VTermStringFragment frag, void *user)
    {
        auto *t = static_cast<Terminal *>(user);
        if (command != 7 && command != 9) return 0;
        if (frag.initial) t->m_oscBuffer.clear();
        if (t->m_oscBuffer.size() < 8192) t->m_oscBuffer.append(frag.str, frag.len);
        if (!frag.final) return 1;
        std::string dir;
        if (command == 7) {
            dir = decodeFileUrl(t->m_oscBuffer);
        } else if (t->m_oscBuffer.rfind("9;", 0) == 0) {   // OSC 9;9;"C:\path"
            dir = t->m_oscBuffer.substr(2);
            if (dir.size() >= 2 && dir.front() == '"' && dir.back() == '"') dir = dir.substr(1, dir.size() - 2);
        } else {
            return 0;   // other OSC 9 uses (notifications) aren't ours
        }
        t->m_oscBuffer.clear();
        if (!dir.empty() && dir != t->m_directory) {
            t->m_directory = dir;
            if (t->onDirectory) t->onDirectory(dir);
        }
        return 1;
    }
};

static const VTermStateFallbacks kFallbacks = {
    /*control*/ nullptr, /*csi*/ nullptr, /*osc*/ TerminalFallbacks::osc, /*dcs*/ nullptr,
    /*apc*/ nullptr, /*pm*/ nullptr, /*sos*/ nullptr,
};

static const VTermScreenCallbacks kScreenCallbacks = {
    /*damage*/ TerminalCallbacks::damage,
    /*moverect*/ nullptr,
    /*movecursor*/ TerminalCallbacks::movecursor,
    /*settermprop*/ TerminalCallbacks::settermprop,
    /*bell*/ TerminalCallbacks::bell,
    /*resize*/ nullptr,
    /*sb_pushline*/ TerminalCallbacks::sb_pushline,
    /*sb_popline*/ TerminalCallbacks::sb_popline,
    /*sb_clear*/ TerminalCallbacks::sb_clear,
    /*sb_pushline4*/ nullptr,
};

Terminal::Terminal(int rows, int cols, const Palette &palette)
    : m_palette(&palette), m_rows(std::max(rows, 1)), m_cols(std::max(cols, 1))
{
    m_vt = vterm_new(m_rows, m_cols);
    vterm_set_utf8(m_vt, 1);
    vterm_output_set_callback(m_vt, TerminalCallbacks::output, this);
    m_screen = vterm_obtain_screen(m_vt);
    m_state = vterm_obtain_state(m_vt);
    vterm_screen_set_callbacks(m_screen, &kScreenCallbacks, this);
    vterm_screen_set_unrecognised_fallbacks(m_screen, &kFallbacks, this);
    vterm_screen_set_damage_merge(m_screen, VTERM_DAMAGE_SCROLL);
    vterm_screen_enable_altscreen(m_screen, 1);
    vterm_screen_enable_reflow(m_screen, true);
    applyPalette();
    vterm_screen_reset(m_screen, 1);
}

Terminal::~Terminal()
{
    vterm_free(m_vt);
}

void Terminal::applyPalette()
{
    VTermColor fg = toVTerm(m_palette->foreground), bg = toVTerm(m_palette->background);
    vterm_screen_set_default_colors(m_screen, &fg, &bg);
    for (int i = 0; i < 16; ++i) {
        VTermColor c = toVTerm(m_palette->ansi[i]);
        vterm_state_set_palette_color(m_state, i, &c);
    }
}

void Terminal::setPalette(const Palette &palette)
{
    m_palette = &palette;
    applyPalette();
    if (onDamage) onDamage();
}

void Terminal::feed(std::string_view bytes)
{
    vterm_input_write(m_vt, bytes.data(), bytes.size());
    vterm_screen_flush_damage(m_screen);
}

void Terminal::resize(int rows, int cols)
{
    rows = std::max(rows, 1);
    cols = std::max(cols, 1);
    if (rows == m_rows && cols == m_cols)
        return;
    m_rows = rows;
    m_cols = cols;
    vterm_set_size(m_vt, rows, cols);
    vterm_screen_flush_damage(m_screen);
}

Cell Terminal::convert(const void *p) const
{
    const auto *v = static_cast<const VTermScreenCell *>(p);
    Cell c;
    for (int i = 0; i < VTERM_MAX_CHARS_PER_CELL && i < 6; ++i) c.chars[i] = v->chars[i];
    c.width = v->width;
    if (v->chars[0] == uint32_t(-1)) {
        // the right half of a wide character
        c.chars[0] = 0;
        c.width = 0;
    }
    VTermColor fg = v->fg, bg = v->bg;
    const bool defaultFg = VTERM_COLOR_IS_DEFAULT_FG(&fg);
    c.defaultBg = VTERM_COLOR_IS_DEFAULT_BG(&bg);
    vterm_screen_convert_color_to_rgb(m_screen, &fg);
    vterm_screen_convert_color_to_rgb(m_screen, &bg);
    c.fg = defaultFg ? m_palette->foreground : Rgb{fg.rgb.red, fg.rgb.green, fg.rgb.blue};
    c.bg = c.defaultBg ? m_palette->background : Rgb{bg.rgb.red, bg.rgb.green, bg.rgb.blue};
    c.bold = v->attrs.bold;
    c.italic = v->attrs.italic;
    c.underline = v->attrs.underline != 0;
    c.strike = v->attrs.strike;
    c.reverse = v->attrs.reverse;
    c.blink = v->attrs.blink;
    // bold text in one of the first 8 colours shows in its bright colour, as most terminals do
    if (c.bold && VTERM_COLOR_IS_INDEXED(&v->fg) && v->fg.indexed.idx < 8)
        c.fg = m_palette->ansi[v->fg.indexed.idx + 8];
    if (c.reverse) {
        std::swap(c.fg, c.bg);
        c.defaultBg = false;
    }
    return c;
}

Cell Terminal::cell(int row, int col) const
{
    if (col < 0 || col >= m_cols)
        return Cell{{}, 1, m_palette->foreground, m_palette->background};
    if (row < 0) {
        const size_t index = size_t(-row - 1);
        if (index >= m_scrollback.size())
            return Cell{{}, 1, m_palette->foreground, m_palette->background};
        const auto &line = m_scrollback[index];
        if (col < int(line.size()))
            return line[col];
        return Cell{{}, 1, m_palette->foreground, m_palette->background};
    }
    VTermScreenCell v;
    if (!vterm_screen_get_cell(m_screen, VTermPos{row, col}, &v))
        return Cell{{}, 1, m_palette->foreground, m_palette->background};
    return convert(&v);
}

int Terminal::cursorRow() const
{
    VTermPos p;
    vterm_state_get_cursorpos(m_state, &p);
    return p.row;
}

int Terminal::cursorCol() const
{
    VTermPos p;
    vterm_state_get_cursorpos(m_state, &p);
    return p.col;
}

std::string Terminal::lineText(int row) const
{
    std::string line;
    for (int col = 0; col < m_cols; ++col) {
        Cell c = cell(row, col);
        if (c.width == 0)
            continue;   // the second half of a wide character
        if (!c.chars[0]) {
            line += ' ';
            continue;
        }
        for (int k = 0; k < 6 && c.chars[k]; ++k) line += toUtf8(c.chars[k]);
    }
    while (!line.empty() && line.back() == ' ') line.pop_back();
    return line;
}

namespace {

// One line as characters, with the cell each one starts in.
struct LineChars {
    std::u32string chars;
    std::vector<int> col;
};

char32_t fold(char32_t c)
{
    if (c >= U'A' && c <= U'Z') return c + 32;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;   // Latin-1 capitals
    return c;
}

} // namespace

static LineChars lineChars(const Terminal &t, int row)
{
    LineChars out;
    for (int col = 0; col < t.cols(); ++col) {
        Cell c = t.cell(row, col);
        if (c.width == 0) continue;   // the right half of a wide character
        if (!c.chars[0]) {
            out.chars += U' ';
            out.col.push_back(col);
            continue;
        }
        for (int k = 0; k < 6 && c.chars[k]; ++k) {
            out.chars += c.chars[k];
            out.col.push_back(col);
        }
    }
    out.col.push_back(t.cols());   // the end
    return out;
}

std::vector<Terminal::Match> Terminal::find(std::string_view needle, bool caseSensitive) const
{
    std::vector<Match> out;
    std::u32string n = fromUtf8(needle);
    if (n.empty()) return out;
    if (!caseSensitive)
        for (auto &c : n) c = fold(c);
    for (int row = -scrollbackLines(); row < m_rows; ++row) {
        LineChars line = lineChars(*this, row);
        if (!caseSensitive)
            for (auto &c : line.chars) c = fold(c);
        for (size_t at = line.chars.find(n); at != std::u32string::npos; at = line.chars.find(n, at + 1)) {
            const int first = line.col[at];
            const size_t lastIndex = at + n.size() - 1;
            const int last = line.col[lastIndex];
            const Cell lc = cell(row, last);
            out.push_back({row, first, last + std::max(1, int(lc.width)) - first});
        }
    }
    return out;
}

std::vector<Terminal::Link> Terminal::links(int row) const
{
    std::vector<Link> out;
    LineChars line = lineChars(*this, row);
    const std::u32string &s = line.chars;
    auto stop = [](char32_t c) {
        return c <= U' ' || c == U'"' || c == U'\'' || c == U'<' || c == U'>' || c == U'`' || c == U'|' || c == 0x7F;
    };
    size_t i = 0;
    while (i < s.size()) {
        size_t start = std::u32string::npos;
        for (const char32_t *scheme : {U"https://", U"http://", U"file://", U"www."}) {
            const size_t at = s.find(scheme, i);
            if (at != std::u32string::npos && (start == std::u32string::npos || at < start)) start = at;
        }
        if (start == std::u32string::npos) break;
        // "www." only counts at the start of a word
        if (s.compare(start, 4, U"www.") == 0 && start > 0 && !stop(s[start - 1]) && s[start - 1] != U'(' && s[start - 1] != U'[') {
            i = start + 4;
            continue;
        }
        size_t end = start;
        while (end < s.size() && !stop(s[end])) ++end;
        // trailing punctuation belongs to the sentence, and a ) only if it has its (
        while (end > start) {
            const char32_t c = s[end - 1];
            if (c == U'.' || c == U',' || c == U';' || c == U':' || c == U'!' || c == U'?') {
                --end;
                continue;
            }
            if (c == U')' || c == U']') {
                const char32_t open = c == U')' ? U'(' : U'[';
                int depth = 0;
                for (size_t k = start; k < end; ++k) depth += s[k] == open ? 1 : s[k] == c ? -1 : 0;
                if (depth < 0) {
                    --end;
                    continue;
                }
            }
            break;
        }
        std::u32string url = s.substr(start, end - start);
        const bool bare = url.compare(0, 4, U"www.") == 0;
        if (url.size() > (bare ? 5u : 8u)) {
            std::string u8;
            for (char32_t c : url) u8 += toUtf8(c);
            if (bare) u8 = "https://" + u8;
            const int c0 = line.col[start];
            const int c1 = line.col[end];
            out.push_back({c0, c1 - c0, u8});
        }
        i = end > start ? end : start + 1;
    }
    return out;
}

std::string Terminal::linkAt(int row, int col) const
{
    for (const Link &l : links(row))
        if (col >= l.col && col < l.col + l.length) return l.url;
    return {};
}

std::string Terminal::text(int row0, int col0, int row1, int col1) const
{
    if (row1 < row0 || (row1 == row0 && col1 < col0)) {
        std::swap(row0, row1);
        std::swap(col0, col1);
    }
    std::string out;
    for (int row = row0; row <= row1; ++row) {
        std::string line;
        const int from = row == row0 ? col0 : 0;
        const int to = row == row1 ? col1 : m_cols - 1;
        for (int col = from; col <= to && col < m_cols; ++col) {
            Cell c = cell(row, col);
            if (c.width == 0) continue;
            if (!c.chars[0]) { line += ' '; continue; }
            for (int k = 0; k < 6 && c.chars[k]; ++k) line += toUtf8(c.chars[k]);
        }
        while (!line.empty() && line.back() == ' ') line.pop_back();
        out += line;
        if (row != row1) out += '\n';
    }
    return out;
}

void Terminal::typeChar(char32_t ch, unsigned mods)
{
    vterm_keyboard_unichar(m_vt, ch, toVTermMods(mods));
}

void Terminal::typeKey(Key key, unsigned mods)
{
    VTermKey k = VTERM_KEY_NONE;
    switch (key) {
    case Key::Enter: k = VTERM_KEY_ENTER; break;
    case Key::Tab: k = VTERM_KEY_TAB; break;
    case Key::Backspace: k = VTERM_KEY_BACKSPACE; break;
    case Key::Escape: k = VTERM_KEY_ESCAPE; break;
    case Key::Up: k = VTERM_KEY_UP; break;
    case Key::Down: k = VTERM_KEY_DOWN; break;
    case Key::Left: k = VTERM_KEY_LEFT; break;
    case Key::Right: k = VTERM_KEY_RIGHT; break;
    case Key::Insert: k = VTERM_KEY_INS; break;
    case Key::Delete: k = VTERM_KEY_DEL; break;
    case Key::Home: k = VTERM_KEY_HOME; break;
    case Key::End: k = VTERM_KEY_END; break;
    case Key::PageUp: k = VTERM_KEY_PAGEUP; break;
    case Key::PageDown: k = VTERM_KEY_PAGEDOWN; break;
    default: k = VTermKey(VTERM_KEY_FUNCTION(int(key) - int(Key::F1) + 1)); break;
    }
    vterm_keyboard_key(m_vt, k, toVTermMods(mods));
}

void Terminal::paste(std::string_view text)
{
    vterm_keyboard_start_paste(m_vt);
    char32_t before = 0;
    for (char32_t c : fromUtf8(text)) {
        if (c == U'\n' && std::exchange(before, c) == U'\r') continue;   // a Windows new line is one Return, not two
        before = c;
        if (c == U'\n') c = U'\r';   // terminals send Return for new lines
        // A web page can hide control codes in what it has you copy. Escape could end the paste early, and then the rest
        // would run as if you'd typed it.
        if ((c < 0x20 && c != U'\r' && c != U'\t') || (c >= 0x7F && c < 0xA0)) continue;
        vterm_keyboard_unichar(m_vt, c, VTERM_MOD_NONE);
    }
    vterm_keyboard_end_paste(m_vt);
}

void Terminal::mouseMove(int row, int col, unsigned mods)
{
    vterm_mouse_move(m_vt, row, col, toVTermMods(mods));
}

void Terminal::mouseButton(int button, bool pressed, unsigned mods)
{
    vterm_mouse_button(m_vt, button, pressed, toVTermMods(mods));
}

} // namespace rbterm
