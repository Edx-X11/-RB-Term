// The terminal screen: libvterm underneath, with scrollback, colours from a Palette,
// selection text and keyboard input. Knows nothing about windows or processes.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#pragma once

#include "palette.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <string_view>
#include <vector>
#include <vector>

struct VTerm;
struct VTermScreen;
struct VTermState;

namespace rbterm {

struct Cell {
    char32_t chars[6] = {};   // the character, plus any combining marks
    int width = 1;            // 2 for wide (CJK, emoji), 0 for the right half of one
    Rgb fg, bg;
    bool bold = false, italic = false, underline = false, strike = false, reverse = false, blink = false;
    bool defaultBg = true;    // drawn in the window's own (possibly see-through) background
};

enum class Key {
    Enter, Tab, Backspace, Escape, Up, Down, Left, Right, Insert, Delete, Home, End, PageUp, PageDown,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12
};

enum Mods : unsigned { NoMods = 0, Shift = 1, Alt = 2, Ctrl = 4 };

enum class CursorShape { Block, Underline, Bar };

class Terminal {
public:
    Terminal(int rows, int cols, const Palette &palette);
    ~Terminal();
    Terminal(const Terminal &) = delete;
    Terminal &operator=(const Terminal &) = delete;

    // Bytes from the program running in the terminal.
    void feed(std::string_view bytes);
    void resize(int rows, int cols);
    void setPalette(const Palette &palette);
    const Palette &palette() const { return *m_palette; }

    int rows() const { return m_rows; }
    int cols() const { return m_cols; }

    // row 0 .. rows()-1 is the screen; -1 .. -scrollbackLines() are older lines above it
    Cell cell(int row, int col) const;
    int scrollbackLines() const { return int(m_scrollback.size()); }
    void setScrollbackLimit(size_t lines) { m_scrollbackLimit = lines; }
    void clearScrollback() { m_scrollback.clear(); }

    int cursorRow() const;
    int cursorCol() const;
    bool cursorVisible() const { return m_cursorVisible; }
    bool cursorBlink() const { return m_cursorBlink; }
    CursorShape cursorShape() const { return m_cursorShape; }
    bool altScreen() const { return m_altScreen; }
    bool mouseReporting() const { return m_mouseMode != 0; }
    const std::string &title() const { return m_title; }
    // The folder the shell says it's in: OSC 7 (file://host/path, from fish, zsh and others) or
    // OSC 9;9 ("path", Windows Terminal's convention for PowerShell). Empty until one arrives.
    const std::string &reportedDirectory() const { return m_directory; }

    // The text between two cells (inclusive), rows may be negative (scrollback).
    // Lines join with '\n'; spaces at the end of each line are dropped.
    std::string text(int row0, int col0, int row1, int col1) const;
    // One line as plain text, for searching
    std::string lineText(int row) const;

    // Every place `needle` appears, oldest line first. Rows may be negative (scrollback); col and
    // length count cells, so a match lines up with what's drawn even past wide characters.
    struct Match { int row, col, length; };
    std::vector<Match> find(std::string_view needle, bool caseSensitive = false) const;

    // Web addresses (http://, https://, www.) and file:// links on a line, for Ctrl+click.
    struct Link { int col, length; std::string url; };
    std::vector<Link> links(int row) const;
    std::string linkAt(int row, int col) const;   // empty if there's none there

    // Keyboard and mouse: these call onOutput with the bytes to send to the program.
    void typeChar(char32_t ch, unsigned mods = NoMods);
    void typeKey(Key key, unsigned mods = NoMods);
    void paste(std::string_view text);
    void mouseMove(int row, int col, unsigned mods = NoMods);
    void mouseButton(int button, bool pressed, unsigned mods = NoMods);

    std::function<void(std::string_view)> onOutput;   // send to the program
    std::function<void()> onDamage;                    // something on screen changed
    std::function<void()> onBell;
    std::function<void(const std::string &)> onTitle;
    std::function<void(const std::string &)> onDirectory;

private:
    friend struct TerminalCallbacks;
    friend struct TerminalFallbacks;
    Cell convert(const void *vtermCell) const;
    void applyPalette();

    VTerm *m_vt = nullptr;
    VTermScreen *m_screen = nullptr;
    VTermState *m_state = nullptr;
    const Palette *m_palette;
    int m_rows, m_cols;
    std::deque<std::vector<Cell>> m_scrollback;
    size_t m_scrollbackLimit = 10000;
    bool m_cursorVisible = true, m_cursorBlink = true, m_altScreen = false;
    int m_mouseMode = 0;
    CursorShape m_cursorShape = CursorShape::Block;
    std::string m_title;
    std::string m_directory;
    std::string m_oscBuffer;   // an OSC string arriving in fragments

};

std::string toUtf8(char32_t ch);
std::u32string fromUtf8(std::string_view s);

} // namespace rbterm
