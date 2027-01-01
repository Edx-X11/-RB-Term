// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "profile.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>

namespace rbterm {

namespace fs = std::filesystem;

static std::string trim(std::string s)
{
    const auto notSpace = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

void Ini::parse(const std::string &text)
{
    m_sections.clear();
    std::istringstream in(text);
    std::string line, section;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::string t = trim(line);
        if (t.empty() || t[0] == '#' || t[0] == ';') continue;
        if (t.front() == '[' && t.back() == ']') {
            section = trim(t.substr(1, t.size() - 2));
            if (!has(section)) m_sections.push_back({section, {}});
            continue;
        }
        const size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        set(section, trim(t.substr(0, eq)), trim(t.substr(eq + 1)));
    }
}

bool Ini::load(const std::string &path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    parse(ss.str());
    return true;
}

std::string Ini::serialize() const
{
    std::string out;
    for (const auto &[name, keys] : m_sections) {
        if (!out.empty()) out += '\n';
        out += "[" + name + "]\n";
        for (const auto &[k, v] : keys) out += k + "=" + v + "\n";
    }
    return out;
}

bool Ini::save(const std::string &path) const
{
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    const std::string tmp = path + ".new";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << "# RB-Term settings. Edit while RB-Term is closed, or use its Settings window.\n" << serialize();
        if (!f) return false;
    }
    fs::rename(tmp, path, ec);
    return !ec;
}

std::string Ini::get(const std::string &section, const std::string &key, const std::string &fallback) const
{
    for (const auto &[name, keys] : m_sections)
        if (name == section)
            for (const auto &[k, v] : keys)
                if (k == key) return v;
    return fallback;
}

void Ini::set(const std::string &section, const std::string &key, const std::string &value)
{
    for (auto &[name, keys] : m_sections) {
        if (name != section) continue;
        for (auto &[k, v] : keys)
            if (k == key) { v = value; return; }
        keys.emplace_back(key, value);
        return;
    }
    m_sections.push_back({section, {{key, value}}});
}

std::vector<std::string> Ini::sections() const
{
    std::vector<std::string> out;
    for (const auto &s : m_sections) out.push_back(s.first);
    return out;
}

bool Ini::has(const std::string &section) const
{
    return std::any_of(m_sections.begin(), m_sections.end(), [&](const auto &s) { return s.first == section; });
}

std::unique_ptr<Channel> Profile::open(int rows, int cols, std::string *error) const
{
    switch (type) {
    case ProfileType::Serial:
        return openSerial(port, baud, error);
    case ProfileType::Tcp:
        return connectTcp(host, tcpPort, error);
    case ProfileType::Program:
    default: {
        SpawnOptions o;
        auto words = splitCommandLine(command);
        if (!words.empty()) {
            o.program = words.front();
            o.args.assign(words.begin() + 1, words.end());
        }
        o.workingDirectory = workingDirectory;
        o.rows = rows;
        o.cols = cols;
        return spawnProgram(o, error);
    }
    }
}

std::string Settings::configPath()
{
#ifdef _WIN32
    const char *base = std::getenv("APPDATA");
    return (fs::path(base ? base : homeDirectory()) / "RB-Term" / "rb-term.ini").string();
#else
    const char *xdg = std::getenv("XDG_CONFIG_HOME");
    const fs::path base = (xdg && *xdg) ? fs::path(xdg) : fs::path(homeDirectory()) / ".config";
    return (base / "rb-term" / "rb-term.ini").string();
#endif
}

// Where the RBI Kernel image is when nothing is set: the rbi-kernel package's copy on Linux
// (sudo pacman -S rbi-kernel), otherwise rbi-kernel.iso in the folder RB-Term starts in.
std::string defaultRbiKernelIso()
{
#ifndef _WIN32
    for (const char *p : {"/usr/share/rbi-os/rbi-kernel.iso", "/usr/local/share/rbi-os/rbi-kernel.iso"}) {
        std::error_code ec;
        if (std::filesystem::exists(p, ec)) return p;
    }
#endif
    return "rbi-kernel.iso";
}

std::vector<Profile> builtinProfiles(const Settings &s)
{
    std::vector<Profile> out;
    Profile shell;
    shell.name = "Shell";
    shell.about = "Your own shell";
#ifndef _WIN32
    if (!findProgram("gromfetch").empty()) shell.runOnStart = "gromfetch";
#endif
    out.push_back(shell);

    Profile rbis;
    rbis.name = "RBIScript";
    rbis.about = "The RBIScript REPL (rbis)";
    rbis.command = "rbis";
    out.push_back(rbis);

    Profile qemu;
    qemu.name = "RBI Kernel (QEMU)";
    qemu.about = "Boots the RBI Kernel in QEMU, with its serial console here";
    const std::string iso = s.rbiKernelIso.empty() ? defaultRbiKernelIso() : s.rbiKernelIso;
    qemu.command = "qemu-system-x86_64 -M q35 -m 256M -display none -serial stdio -no-reboot -cdrom \"" + iso + "\"";
    out.push_back(qemu);

    Profile serial;
    serial.name = "RBI Kernel (serial)";
    serial.about = "A PC running the RBI Kernel, on a serial cable";
    serial.type = ProfileType::Serial;
    serial.baud = 38400;   // the speed the RBI Kernel sets COM1 to
#ifdef _WIN32
    serial.port = "COM1";
#elif defined(__APPLE__)
    serial.port = "/dev/cu.usbserial-0001";
#else
    serial.port = "/dev/ttyUSB0";
#endif
    out.push_back(serial);

    Profile tcp;
    tcp.name = "RBI Kernel (QEMU over TCP)";
    tcp.about = "QEMU started with -serial tcp::4444,server,nowait";
    tcp.type = ProfileType::Tcp;
    out.push_back(tcp);
    return out;
}

static ProfileType typeFrom(const std::string &s)
{
    if (s == "serial") return ProfileType::Serial;
    if (s == "tcp") return ProfileType::Tcp;
    return ProfileType::Program;
}

static const char *typeName(ProfileType t)
{
    return t == ProfileType::Serial ? "serial" : t == ProfileType::Tcp ? "tcp" : "program";
}

static int toInt(const std::string &s, int fallback)
{
    try { return s.empty() ? fallback : std::stoi(s); } catch (...) { return fallback; }
}

Settings Settings::fromIni(const Ini &ini)
{
    Settings s;
    s.theme = ini.get("general", "theme", s.theme);
    {   // not std::stod, which reads 0.92 as 0 on a computer that writes it 0,92
        std::istringstream in(ini.get("general", "opacity"));
        in.imbue(std::locale::classic());
        double v = 0;
        if (in >> v && v == v) s.opacity = std::clamp(v, 0.3, 1.0);
    }
    s.blur = ini.get("general", "blur", "true") != "false";
    s.restoreSession = ini.get("general", "restore_session", "true") != "false";
    s.font = ini.get("general", "font");
    s.fontSize = std::clamp(toInt(ini.get("general", "fontSize"), s.fontSize), 6, 48);
    s.scrollback = std::clamp(toInt(ini.get("general", "scrollback"), 10000), 0, 1000000);
    s.defaultProfile = ini.get("general", "defaultProfile", s.defaultProfile);
    s.dropdownKey = ini.get("general", "dropdownKey", s.dropdownKey);
    s.rbiKernelIso = ini.get("general", "rbiKernelIso");

    // built-in profiles first; a section of the same name changes them
    s.profiles = builtinProfiles(s);
    for (const auto &section : ini.sections()) {
        if (section.rfind("profile ", 0) != 0) continue;
        const std::string name = section.substr(8);
        Profile p;
        auto it = std::find_if(s.profiles.begin(), s.profiles.end(), [&](const Profile &x) { return x.name == name; });
        if (it != s.profiles.end()) p = *it;
        p.name = name;
        p.type = typeFrom(ini.get(section, "type", typeName(p.type)));
        p.command = ini.get(section, "command", p.command);
        p.runOnStart = ini.get(section, "runOnStart", p.runOnStart);
        p.workingDirectory = ini.get(section, "workingDirectory", p.workingDirectory);
        p.port = ini.get(section, "port", p.port);
        p.baud = toInt(ini.get(section, "baud"), p.baud);
        p.host = ini.get(section, "host", p.host);
        p.tcpPort = toInt(ini.get(section, "tcpPort"), p.tcpPort);
        p.about = ini.get(section, "about", p.about);
        if (it != s.profiles.end()) *it = p;
        else s.profiles.push_back(p);
    }
    return s;
}

Ini Settings::toIni() const
{
    Ini ini;
    ini.set("general", "theme", theme);
    std::ostringstream op;
    op.imbue(std::locale::classic());
    op << opacity;
    ini.set("general", "opacity", op.str());
    ini.set("general", "blur", blur ? "true" : "false");
    ini.set("general", "restore_session", restoreSession ? "true" : "false");
    ini.set("general", "font", font);
    ini.set("general", "fontSize", std::to_string(fontSize));
    ini.set("general", "scrollback", std::to_string(scrollback));
    ini.set("general", "defaultProfile", defaultProfile);
    ini.set("general", "dropdownKey", dropdownKey);
    ini.set("general", "rbiKernelIso", rbiKernelIso);
    for (const auto &p : profiles) {
        const std::string section = "profile " + p.name;
        ini.set(section, "type", typeName(p.type));
        ini.set(section, "about", p.about);
        if (p.type == ProfileType::Program) {
            ini.set(section, "command", p.command);
            ini.set(section, "runOnStart", p.runOnStart);
            ini.set(section, "workingDirectory", p.workingDirectory);
        } else if (p.type == ProfileType::Serial) {
            ini.set(section, "port", p.port);
            ini.set(section, "baud", std::to_string(p.baud));
        } else {
            ini.set(section, "host", p.host);
            ini.set(section, "tcpPort", std::to_string(p.tcpPort));
        }
    }
    return ini;
}

Settings Settings::load()
{
    Ini ini;
    ini.load(configPath());
    return fromIni(ini);
}

bool Settings::save() const
{
    return toIni().save(configPath());
}

const Profile *Settings::profile(const std::string &name) const
{
    for (const auto &p : profiles)
        if (p.name == name) return &p;
    return profiles.empty() ? nullptr : &profiles.front();
}

} // namespace rbterm
