// Settings and profiles, kept in one INI file:
//   Linux and macOS: $XDG_CONFIG_HOME/rb-term/rb-term.ini (~/.config/rb-term/rb-term.ini)
//   Windows: %APPDATA%\RB-Term\rb-term.ini
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#pragma once

#include "channel.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace rbterm {

// A tiny INI reader and writer that keeps sections and keys in their order.
class Ini {
public:
    bool load(const std::string &path);
    bool save(const std::string &path) const;
    void parse(const std::string &text);
    std::string serialize() const;
    std::string get(const std::string &section, const std::string &key, const std::string &fallback = {}) const;
    void set(const std::string &section, const std::string &key, const std::string &value);
    std::vector<std::string> sections() const;
    bool has(const std::string &section) const;

private:
    std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> m_sections;
};

enum class ProfileType { Program, Serial, Tcp };

struct Profile {
    std::string name;
    ProfileType type = ProfileType::Program;
    std::string command;          // Program: a command line; empty is your shell
    std::string runOnStart;       // Program: typed into the shell once it starts, such as "gromfetch"
    std::string workingDirectory;
    std::string port;             // Serial: /dev/ttyUSB0, /dev/cu.usbserial-0001 or COM3
    int baud = 115200;
    std::string host = "127.0.0.1"; // Tcp
    int tcpPort = 4444;
    std::string about;            // one line shown in the profile menu

    std::unique_ptr<Channel> open(int rows, int cols, std::string *error) const;
};

struct Settings {
    std::string theme = "auto";       // auto (follow the system), rose or dawn
    double opacity = 0.92;            // the window's background; 1 is solid
    bool blur = true;                 // blur behind the window where the desktop can
    std::string font;                 // empty: the system's fixed-width font
#ifdef __APPLE__
    int fontSize = 13;                // a point is smaller on a Mac's screen than elsewhere
#else
    int fontSize = 11;
#endif
    int scrollback = 10000;
    std::string defaultProfile = "Shell";
    std::string dropdownKey = "F12";
    std::string rbiKernelIso;         // for the "RBI Kernel (QEMU)" profile; empty: defaultRbiKernelIso()
    bool restoreSession = true;       // reopen last time's tabs and splits, each in its folder
    std::vector<Profile> profiles;

    static std::string configPath();
    static Settings load();           // from configPath(), with built-in profiles filled in
    static Settings fromIni(const Ini &ini);
    Ini toIni() const;
    bool save() const;
    const Profile *profile(const std::string &name) const;
};

// The profiles every RB-Term starts with.
std::string defaultRbiKernelIso();
std::vector<Profile> builtinProfiles(const Settings &settings);

} // namespace rbterm
