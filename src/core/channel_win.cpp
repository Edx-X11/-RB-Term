// Pseudo-consoles (ConPTY), COM ports and TCP on Windows 10 1809 and newer.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "channel.h"

#include <atomic>
#include <mutex>
#include <thread>

#pragma comment(lib, "ws2_32.lib")

namespace rbterm {

namespace {

std::wstring widen(const std::string &s)
{
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}

std::string lastError(const char *what)
{
    const DWORD code = GetLastError();
    char *msg = nullptr;
    FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0,
                   reinterpret_cast<char *>(&msg), 0, nullptr);
    std::string out = std::string(what) + ": " + (msg ? msg : "error " + std::to_string(code));
    if (msg) LocalFree(msg);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return out;
}

// Quotes one argument the way CommandLineToArgvW reads it back.
std::wstring quoteArg(const std::wstring &arg)
{
    if (!arg.empty() && arg.find_first_of(L" \t\"") == std::wstring::npos) return arg;
    std::wstring out = L"\"";
    size_t backslashes = 0;
    for (wchar_t c : arg) {
        if (c == L'\\') { ++backslashes; continue; }
        if (c == L'"') out.append(backslashes * 2 + 1, L'\\');
        else out.append(backslashes, L'\\');
        backslashes = 0;
        out += c;
    }
    out.append(backslashes * 2, L'\\');
    out += L'"';
    return out;
}

class ConPtyChannel final : public Channel {
public:
    ConPtyChannel(HPCON pc, HANDLE input, HANDLE output, PROCESS_INFORMATION pi, std::string what)
        : m_pc(pc), m_in(input), m_out(output), m_pi(pi), m_what(std::move(what)) {}
    ~ConPtyChannel() override { close(); }

    void start(std::function<void(std::string_view)> onData, std::function<void(int)> onClosed) override
    {
        m_reader = std::thread([this, onData = std::move(onData), onClosed = std::move(onClosed)] {
            char buf[16384];
            DWORD got = 0;
            while (ReadFile(m_out, buf, sizeof buf, &got, nullptr) && got > 0)
                onData(std::string_view(buf, got));
            m_running = false;
            DWORD code = 0;
            WaitForSingleObject(m_pi.hProcess, 2000);
            GetExitCodeProcess(m_pi.hProcess, &code);
            onClosed(int(code));
        });
        // ConPTY keeps its output pipe open after the program ends until the pseudo-console
        // closes, so watch the process and close the console when it exits.
        m_watcher = std::thread([this] {
            WaitForSingleObject(m_pi.hProcess, INFINITE);
            std::lock_guard<std::mutex> lock(m_lock);
            if (m_pc) {
                ClosePseudoConsole(m_pc);
                m_pc = nullptr;
            }
        });
    }

    bool write(std::string_view bytes) override
    {
        while (!bytes.empty()) {
            DWORD wrote = 0;
            if (!WriteFile(m_in, bytes.data(), DWORD(bytes.size()), &wrote, nullptr)) return false;
            bytes.remove_prefix(wrote);
        }
        return true;
    }

    void resize(int rows, int cols) override
    {
        std::lock_guard<std::mutex> lock(m_lock);
        if (m_pc) ResizePseudoConsole(m_pc, COORD{SHORT(cols), SHORT(rows)});
    }

    void close() override
    {
        if (m_closed.exchange(true)) return;
        if (m_running) TerminateProcess(m_pi.hProcess, 1);
        {
            std::lock_guard<std::mutex> lock(m_lock);
            if (m_pc) {
                ClosePseudoConsole(m_pc);
                m_pc = nullptr;
            }
        }
        for (std::thread *t : {&m_reader, &m_watcher}) {
            if (t->joinable()) {
                if (t->get_id() == std::this_thread::get_id()) t->detach();
                else t->join();
            }
        }
        CloseHandle(m_in);
        CloseHandle(m_out);
        CloseHandle(m_pi.hThread);
        CloseHandle(m_pi.hProcess);
    }

    bool running() const override { return m_running; }
    std::string describe() const override { return m_what; }

private:
    HPCON m_pc;
    HANDLE m_in, m_out;
    PROCESS_INFORMATION m_pi;
    std::string m_what;
    std::thread m_reader, m_watcher;
    std::mutex m_lock;
    std::atomic<bool> m_running{true}, m_closed{false};
};

// A HANDLE read on a thread: COM ports
class HandleChannel final : public Channel {
public:
    HandleChannel(HANDLE h, std::string what) : m_h(h), m_what(std::move(what)) {}
    ~HandleChannel() override { close(); }
    void start(std::function<void(std::string_view)> onData, std::function<void(int)> onClosed) override
    {
        m_reader = std::thread([this, onData = std::move(onData), onClosed = std::move(onClosed)] {
            char buf[4096];
            DWORD got = 0;
            while (!m_closed) {
                if (!ReadFile(m_h, buf, sizeof buf, &got, nullptr)) break;
                if (got) onData(std::string_view(buf, got));
            }
            m_open = false;
            onClosed(0);
        });
    }
    bool write(std::string_view bytes) override
    {
        DWORD wrote = 0;
        return WriteFile(m_h, bytes.data(), DWORD(bytes.size()), &wrote, nullptr) && wrote == bytes.size();
    }
    void close() override
    {
        if (m_closed.exchange(true)) return;
        CancelIoEx(m_h, nullptr);
        if (m_reader.joinable()) {
            if (m_reader.get_id() == std::this_thread::get_id()) m_reader.detach();
            else m_reader.join();
        }
        CloseHandle(m_h);
    }
    bool running() const override { return m_open; }
    std::string describe() const override { return m_what; }

private:
    HANDLE m_h;
    std::string m_what;
    std::thread m_reader;
    std::atomic<bool> m_open{true}, m_closed{false};
};

class SocketChannel final : public Channel {
public:
    SocketChannel(SOCKET s, std::string what) : m_s(s), m_what(std::move(what)) {}
    ~SocketChannel() override { close(); }
    void start(std::function<void(std::string_view)> onData, std::function<void(int)> onClosed) override
    {
        m_reader = std::thread([this, onData = std::move(onData), onClosed = std::move(onClosed)] {
            char buf[16384];
            for (;;) {
                const int got = recv(m_s, buf, sizeof buf, 0);
                if (got <= 0) break;
                onData(std::string_view(buf, size_t(got)));
            }
            m_open = false;
            onClosed(0);
        });
    }
    bool write(std::string_view bytes) override
    {
        while (!bytes.empty()) {
            const int n = send(m_s, bytes.data(), int(bytes.size()), 0);
            if (n <= 0) return false;
            bytes.remove_prefix(size_t(n));
        }
        return true;
    }
    void close() override
    {
        if (m_closed.exchange(true)) return;
        shutdown(m_s, SD_BOTH);
        closesocket(m_s);
        if (m_reader.joinable()) {
            if (m_reader.get_id() == std::this_thread::get_id()) m_reader.detach();
            else m_reader.join();
        }
    }
    bool running() const override { return m_open; }
    std::string describe() const override { return m_what; }

private:
    SOCKET m_s;
    std::string m_what;
    std::thread m_reader;
    std::atomic<bool> m_open{true}, m_closed{false};
};

} // namespace

std::unique_ptr<Channel> spawnProgram(const SpawnOptions &o, std::string *error)
{
    const std::string program = o.program.empty() ? defaultShell() : o.program;
    std::string resolved = findProgram(program);
    if (resolved.empty()) {
        if (error) *error = "can't find " + program;
        return nullptr;
    }
    std::wstring cmd = quoteArg(widen(resolved));
    for (const auto &a : o.args) cmd += L" " + quoteArg(widen(a));

    HANDLE inRead = nullptr, inWrite = nullptr, outRead = nullptr, outWrite = nullptr;
    if (!CreatePipe(&inRead, &inWrite, nullptr, 0) || !CreatePipe(&outRead, &outWrite, nullptr, 0)) {
        if (error) *error = lastError("CreatePipe");
        return nullptr;
    }
    HPCON pc = nullptr;
    const HRESULT hr = CreatePseudoConsole(COORD{SHORT(o.cols), SHORT(o.rows)}, inRead, outWrite, 0, &pc);
    // the console has its own copies now
    CloseHandle(inRead);
    CloseHandle(outWrite);
    if (FAILED(hr)) {
        if (error) *error = "CreatePseudoConsole failed (RB-Term needs Windows 10 1809 or newer)";
        CloseHandle(inWrite);
        CloseHandle(outRead);
        return nullptr;
    }

    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof si;
    // Without this, a program started from a console (or with redirected handles) would
    // inherit those and write past the pseudo-console.
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = nullptr;
    si.StartupInfo.hStdOutput = nullptr;
    si.StartupInfo.hStdError = nullptr;
    SIZE_T attrSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attrSize);
    std::vector<char> attrBuf(attrSize);
    si.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attrBuf.data());
    InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &attrSize);
    UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, pc, sizeof pc, nullptr, nullptr);

    // the environment: ours, plus TERM and the profile's own variables
    std::wstring envBlock;
    {
        LPWCH current = GetEnvironmentStringsW();
        for (LPWCH p = current; *p; p += wcslen(p) + 1) envBlock.append(p).push_back(L'\0');
        FreeEnvironmentStringsW(current);
        auto add = [&](const std::string &k, const std::string &v) { envBlock += widen(k) + L"=" + widen(v); envBlock.push_back(L'\0'); };
        add("TERM", "xterm-256color");
        add("COLORTERM", "truecolor");
        add("TERM_PROGRAM", "RB-Term");
        for (const auto &[k, v] : o.env) add(k, v);
        envBlock.push_back(L'\0');
    }
    const std::wstring cwd = widen(o.workingDirectory.empty() ? homeDirectory() : o.workingDirectory);

    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(L'\0');
    const BOOL ok = CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE,
                                   EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT, envBlock.data(),
                                   cwd.c_str(), &si.StartupInfo, &pi);
    DeleteProcThreadAttributeList(si.lpAttributeList);
    if (!ok) {
        if (error) *error = lastError(("can't start " + program).c_str());
        ClosePseudoConsole(pc);
        CloseHandle(inWrite);
        CloseHandle(outRead);
        return nullptr;
    }
    return std::make_unique<ConPtyChannel>(pc, inWrite, outRead, pi, program);
}

std::unique_ptr<Channel> openSerial(const std::string &port, int baud, std::string *error)
{
    const std::wstring path = widen(port.rfind("\\\\.\\", 0) == 0 ? port : "\\\\.\\" + port);
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        if (error) *error = lastError(("can't open " + port).c_str());
        return nullptr;
    }
    DCB dcb{};
    dcb.DCBlength = sizeof dcb;
    GetCommState(h, &dcb);
    dcb.BaudRate = DWORD(baud);
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    SetCommState(h, &dcb);
    COMMTIMEOUTS t{};
    t.ReadIntervalTimeout = 20;   // return as soon as a burst of bytes ends
    t.ReadTotalTimeoutConstant = 100;
    SetCommTimeouts(h, &t);
    return std::make_unique<HandleChannel>(h, port + " at " + std::to_string(baud));
}

// connect(), but only for so long: an address where nothing answers can otherwise take most of a minute.
static bool connectBy(SOCKET s, const sockaddr *to, int size, ULONGLONG end)
{
    u_long on = 1, off = 0;
    ioctlsocket(s, FIONBIO, &on);
    if (::connect(s, to, size) != 0) {
        if (WSAGetLastError() != WSAEWOULDBLOCK) return false;
        const ULONGLONG now = GetTickCount64();
        if (now >= end) return false;
        fd_set yes, no;
        FD_ZERO(&yes);
        FD_ZERO(&no);
        FD_SET(s, &yes);
        FD_SET(s, &no);
        timeval t{long((end - now) / 1000), long((end - now) % 1000 * 1000)};
        if (select(0, nullptr, &yes, &no, &t) <= 0 || FD_ISSET(s, &no) || !FD_ISSET(s, &yes)) return false;
    }
    return ioctlsocket(s, FIONBIO, &off) == 0;
}

std::unique_ptr<Channel> connectTcp(const std::string &host, int port, std::string *error)
{
    static const bool started = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }();
    if (!started) {
        if (error) *error = "Windows sockets didn't start";
        return nullptr;
    }
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    const std::string service = std::to_string(port);
    if (getaddrinfo(host.c_str(), service.c_str(), &hints, &res) != 0) {
        if (error) *error = "can't find " + host;
        return nullptr;
    }
    SOCKET s = INVALID_SOCKET;
    const ULONGLONG end = GetTickCount64() + ConnectSeconds * 1000;
    for (addrinfo *a = res; a; a = a->ai_next) {
        s = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (s == INVALID_SOCKET) continue;
        if (connectBy(s, a->ai_addr, int(a->ai_addrlen), end)) break;
        closesocket(s);
        s = INVALID_SOCKET;
    }
    freeaddrinfo(res);
    if (s == INVALID_SOCKET) {
        if (error) *error = "can't connect to " + host + ":" + service;
        return nullptr;
    }
    return std::make_unique<SocketChannel>(s, host + ":" + service);
}

} // namespace rbterm
