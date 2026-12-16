// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "channel.h"

#include <cstdlib>
#include <filesystem>

namespace rbterm {

std::vector<std::string> splitCommandLine(std::string_view line)
{
    std::vector<std::string> words;
    std::string word;
    bool inWord = false;
    char quote = 0;
    for (size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (quote) {
            if (c == quote) quote = 0;
            else if (c == '\\' && quote == '"' && i + 1 < line.size() && (line[i + 1] == '"' || line[i + 1] == '\\')) word += line[++i];
            else word += c;
        } else if (c == '"' || c == '\'') {
            quote = c;
            inWord = true;
        } else if (c == ' ' || c == '\t') {
            if (inWord) words.push_back(word);
            word.clear();
            inWord = false;
        } else {
            word += c;
            inWord = true;
        }
    }
    if (inWord) words.push_back(word);
    return words;
}

std::string findProgram(const std::string &name)
{
    namespace fs = std::filesystem;
    if (name.empty())
        return {};
    if (name.find('/') != std::string::npos || name.find('\\') != std::string::npos)
        return fs::exists(name) ? name : std::string();
    const char *path = std::getenv("PATH");
    if (!path)
        return {};
#ifdef _WIN32
    const char sep = ';';
    const std::vector<std::string> exts = {"", ".exe", ".cmd", ".bat"};
#else
    const char sep = ':';
    const std::vector<std::string> exts = {""};
#endif
    std::string_view rest(path);
    while (!rest.empty()) {
        const size_t cut = rest.find(sep);
        const std::string dir(rest.substr(0, cut));
        rest = cut == std::string_view::npos ? std::string_view() : rest.substr(cut + 1);
        if (dir.empty()) continue;
        for (const auto &ext : exts) {
            std::error_code ec;
            const fs::path candidate = fs::path(dir) / (name + ext);
            if (fs::is_regular_file(candidate, ec))
                return candidate.string();
        }
    }
    return {};
}

std::string homeDirectory()
{
#ifdef _WIN32
    if (const char *p = std::getenv("USERPROFILE")) return p;
#else
    if (const char *p = std::getenv("HOME")) return p;
#endif
    return ".";
}

std::string defaultShell()
{
#ifdef _WIN32
    for (const char *candidate : {"pwsh", "powershell"}) {
        std::string found = findProgram(candidate);
        if (!found.empty()) return found;
    }
    if (const char *comspec = std::getenv("COMSPEC")) return comspec;
    return "cmd.exe";
#else
    if (const char *shell = std::getenv("SHELL"); shell && *shell) return shell;
    return "/bin/sh";
#endif
}

} // namespace rbterm
