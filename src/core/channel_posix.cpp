// Pseudo-terminals, serial ports and TCP on Linux and macOS.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "channel.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <thread>
#include <unistd.h>
#if defined(__APPLE__)
#include <libproc.h>
#endif

#if defined(__APPLE__)
#include <util.h>
#else
#include <pty.h>
#endif

namespace rbterm {

namespace {

// Reads and writes a file descriptor on a thread of its own, until it closes or we're told to stop. Whoever calls write()
// never waits: a program that isn't reading, or a slow serial line, can't hold up the window.
class FdPump {
public:
    ~FdPump() { stop(); }

    void start(int fd, std::function<void(std::string_view)> onData, std::function<void()> onEnd)
    {
        if (pipe(m_wake) != 0) { m_wake[0] = m_wake[1] = -1; }
        for (int w : m_wake)
            if (w >= 0) {
                fcntl(w, F_SETFD, FD_CLOEXEC);
                fcntl(w, F_SETFL, O_NONBLOCK);
            }
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
        int type = 0;
        socklen_t size = sizeof type;
        m_socket = getsockopt(fd, SOL_SOCKET, SO_TYPE, &type, &size) == 0;
#ifdef SO_NOSIGPIPE
        const int on = 1;
        if (m_socket) setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
        m_thread = std::thread([this, fd, onData = std::move(onData), onEnd = std::move(onEnd)] {
            char buf[16384];
            while (!m_stop) {
                pollfd fds[2] = {{fd, short(POLLIN | (waiting() ? POLLOUT : 0)), 0}, {m_wake[0], POLLIN, 0}};
                if (poll(fds, m_wake[0] >= 0 ? 2 : 1, m_wake[0] >= 0 ? -1 : 50) < 0) {
                    if (errno == EINTR) continue;
                    break;
                }
                if (m_wake[0] >= 0 && (fds[1].revents & POLLIN))
                    while (::read(m_wake[0], buf, sizeof buf) > 0) {}
                if (m_stop) break;
                if (fds[0].revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL)) {
                    const ssize_t got = ::read(fd, buf, sizeof buf);
                    if (got > 0) onData(std::string_view(buf, size_t(got)));
                    else if (!(got < 0 && (errno == EINTR || errno == EAGAIN))) break;   // 0 (closed) or EIO (the program has gone)
                }
                if (fds[0].revents & POLLOUT) send(fd);
            }
            m_over = true;
            onEnd();
        });
    }

    bool write(std::string_view bytes)
    {
        if (m_over || m_stop) return false;
        {
            std::lock_guard<std::mutex> lock(m_lock);
            m_out.append(bytes);
        }
        wake();
        return true;
    }

    void stop()
    {
        m_stop = true;
        if (m_thread.joinable()) {
            wake();
            if (m_thread.get_id() == std::this_thread::get_id()) m_thread.detach();
            else m_thread.join();
        }
        for (int &fd : m_wake) {
            if (fd >= 0) ::close(fd);
            fd = -1;
        }
    }

private:
    void wake()
    {
        const char c = 1;
        if (m_wake[1] >= 0) (void)!::write(m_wake[1], &c, 1);   // a full pipe is fine: it's awake already
    }

    bool waiting()
    {
        std::lock_guard<std::mutex> lock(m_lock);
        return !m_out.empty();
    }

    void send(int fd)
    {
        std::lock_guard<std::mutex> lock(m_lock);
        size_t done = 0;
        while (done < m_out.size()) {
            const size_t some = std::min<size_t>(m_out.size() - done, 4096);
            // A connection that has gone would otherwise stop the whole program with SIGPIPE
#ifdef MSG_NOSIGNAL
            const ssize_t n = m_socket ? ::send(fd, m_out.data() + done, some, MSG_NOSIGNAL) : ::write(fd, m_out.data() + done, some);
#else
            const ssize_t n = ::write(fd, m_out.data() + done, some);
#endif
            if (n < 0 && errno == EINTR) continue;
            if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) done = m_out.size();   // gone: reading will notice
            if (n <= 0) break;
            done += size_t(n);
        }
        m_out.erase(0, done);
    }

    std::thread m_thread;
    std::mutex m_lock;
    std::string m_out;
    std::atomic<bool> m_stop{false}, m_over{false};
    bool m_socket = false;
    int m_wake[2] = {-1, -1};
};

class PtyChannel final : public Channel {
public:
    PtyChannel(int master, pid_t pid, std::string what) : m_master(master), m_pid(pid), m_what(std::move(what)) {}
    ~PtyChannel() override { close(); }

    void start(std::function<void(std::string_view)> onData, std::function<void(int)> onClosed) override
    {
        m_pump.start(m_master, std::move(onData), [this, onClosed = std::move(onClosed)] {
            onClosed(reap(true));
        });
    }

    bool write(std::string_view bytes) override { return m_master >= 0 && m_pump.write(bytes); }

    void resize(int rows, int cols) override
    {
        winsize ws{};
        ws.ws_row = static_cast<unsigned short>(rows);
        ws.ws_col = static_cast<unsigned short>(cols);
        if (m_master >= 0) ioctl(m_master, TIOCSWINSZ, &ws);
    }

    void close() override
    {
        if (m_pid > 0 && !m_exited) kill(m_pid, SIGHUP);
        m_pump.stop();
        if (m_master >= 0) ::close(m_master);
        m_master = -1;
        reap(false);
    }

    bool running() const override { return !m_exited; }
    std::string describe() const override { return m_what; }

    // The shell's own folder, so a split or a restored tab starts where you were
    std::string currentDirectory() const override
    {
        if (m_pid <= 0 || m_exited) return {};
#if defined(__linux__)
        char buf[4096];
        const std::string link = "/proc/" + std::to_string(m_pid) + "/cwd";
        const ssize_t n = readlink(link.c_str(), buf, sizeof buf - 1);
        if (n <= 0) return {};
        return std::string(buf, size_t(n));
#elif defined(__APPLE__)
        proc_vnodepathinfo info{};
        if (proc_pidinfo(m_pid, PROC_PIDVNODEPATHINFO, 0, &info, sizeof info) <= 0) return {};
        return info.pvi_cdir.vip_path;
#else
        return {};
#endif
    }

private:
    int reap(bool wait)
    {
        std::lock_guard<std::mutex> lock(m_reapLock);
        if (m_pid <= 0 || m_exited) return m_exitCode;
        int status = 0;
        // the program may still be finishing; give it a moment, then stop waiting
        for (int i = 0; i < (wait ? 50 : 1); ++i) {
            const pid_t r = waitpid(m_pid, &status, WNOHANG);
            if (r == m_pid) {
                m_exited = true;
                m_exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + (WIFSIGNALED(status) ? WTERMSIG(status) : 0);
                return m_exitCode;
            }
            if (r < 0) { m_exited = true; return m_exitCode; }
            usleep(20000);
        }
        if (!wait) {
            kill(m_pid, SIGKILL);
            waitpid(m_pid, &status, 0);
            m_exited = true;
        }
        return m_exitCode;
    }

    int m_master;
    pid_t m_pid;
    std::string m_what;
    FdPump m_pump;
    std::atomic<bool> m_exited{false};
    int m_exitCode = 0;
    std::mutex m_reapLock;
};

class FdChannel final : public Channel {
public:
    FdChannel(int fd, std::string what) : m_fd(fd), m_what(std::move(what)) {}
    ~FdChannel() override { close(); }
    void start(std::function<void(std::string_view)> onData, std::function<void(int)> onClosed) override
    {
        m_pump.start(m_fd, std::move(onData), [this, onClosed = std::move(onClosed)] {
            m_open = false;
            onClosed(0);
        });
    }
    bool write(std::string_view bytes) override { return m_fd >= 0 && m_pump.write(bytes); }
    void close() override
    {
        m_pump.stop();
        if (m_fd >= 0) ::close(m_fd);
        m_fd = -1;
        m_open = false;
    }
    bool running() const override { return m_open; }
    std::string describe() const override { return m_what; }

private:
    int m_fd;
    std::string m_what;
    FdPump m_pump;
    std::atomic<bool> m_open{true};
};

// connect(), but only for so long: an address where nothing answers can otherwise take minutes.
bool connectBy(int fd, const sockaddr *to, socklen_t size, std::chrono::steady_clock::time_point end)
{
    const int flags = fcntl(fd, F_GETFL);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    if (::connect(fd, to, size) != 0) {
        if (errno != EINPROGRESS && errno != EINTR) return false;
        for (;;) {
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(end - std::chrono::steady_clock::now()).count();
            pollfd p{fd, POLLOUT, 0};
            const int n = left > 0 ? poll(&p, 1, int(left)) : 0;
            if (n < 0 && errno == EINTR) continue;
            if (n < 0) return false;
            if (n == 0) { errno = ETIMEDOUT; return false; }
            int why = 0;
            socklen_t len = sizeof why;
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &why, &len);
            if (why) { errno = why; return false; }
            break;
        }
    }
    fcntl(fd, F_SETFL, flags);
    return true;
}

speed_t baudConstant(int baud)
{
    switch (baud) {
    case 9600: return B9600;
    case 19200: return B19200;
    case 38400: return B38400;
    case 57600: return B57600;
    case 230400: return B230400;
#ifdef B460800
    case 460800: return B460800;
#endif
#ifdef B921600
    case 921600: return B921600;
#endif
    default: return B115200;
    }
}

} // namespace

std::unique_ptr<Channel> spawnProgram(const SpawnOptions &o, std::string *error)
{
    const std::string program = o.program.empty() ? defaultShell() : o.program;
    std::vector<std::string> argv{program};
    argv.insert(argv.end(), o.args.begin(), o.args.end());
    const std::string resolved = findProgram(program);
    if (resolved.empty()) {
        if (error) *error = "can't find " + program;
        return nullptr;
    }
    const std::string cwd = o.workingDirectory.empty() ? homeDirectory() : o.workingDirectory;

    winsize ws{};
    ws.ws_row = static_cast<unsigned short>(o.rows);
    ws.ws_col = static_cast<unsigned short>(o.cols);
    int master = -1;
    const pid_t pid = forkpty(&master, nullptr, nullptr, &ws);
    if (pid < 0) {
        if (error) *error = std::string("forkpty failed: ") + std::strerror(errno);
        return nullptr;
    }
    if (pid == 0) {
        // the child: become the program
        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        setenv("TERM_PROGRAM", "RB-Term", 1);
        for (const auto &[k, v] : o.env) setenv(k.c_str(), v.c_str(), 1);
        if (chdir(cwd.c_str()) != 0) (void)!chdir("/");
        std::vector<char *> args;
        for (const auto &a : argv) args.push_back(const_cast<char *>(a.c_str()));
        args.push_back(nullptr);
#if defined(__APPLE__)
        // An app started from the Dock knows nothing of your PATH or language. As in Apple's own Terminal,
        // the shell is a login shell (a name starting with a dash), which reads them from your settings.
        const std::string login = "-" + resolved.substr(resolved.rfind('/') + 1);
        if (o.program.empty() && o.args.empty()) args[0] = const_cast<char *>(login.c_str());
        if (!std::getenv("LANG") && !std::getenv("LC_ALL") && !std::getenv("LC_CTYPE")) setenv("LC_CTYPE", "UTF-8", 1);
#endif
        execv(resolved.c_str(), args.data());
        const char *msg = "RB-Term: could not start the program\r\n";
        (void)!::write(2, msg, strlen(msg));
        _exit(127);
    }
    fcntl(master, F_SETFD, FD_CLOEXEC);
    return std::make_unique<PtyChannel>(master, pid, program);
}

std::unique_ptr<Channel> openSerial(const std::string &port, int baud, std::string *error)
{
    const int fd = ::open(port.c_str(), O_RDWR | O_NOCTTY | O_CLOEXEC | O_NONBLOCK);   // without it, a port with nothing plugged in waits for ever
    if (fd < 0) {
        if (error) *error = "can't open " + port + ": " + std::strerror(errno);
        return nullptr;
    }
    termios tio{};
    if (tcgetattr(fd, &tio) == 0) {
        cfmakeraw(&tio);
        cfsetispeed(&tio, baudConstant(baud));
        cfsetospeed(&tio, baudConstant(baud));
        tio.c_cflag |= CLOCAL | CREAD;
        tio.c_cc[VMIN] = 1;
        tio.c_cc[VTIME] = 0;
        tcsetattr(fd, TCSANOW, &tio);
    }
    return std::make_unique<FdChannel>(fd, port + " at " + std::to_string(baud));
}

std::unique_ptr<Channel> connectTcp(const std::string &host, int port, std::string *error)
{
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    const std::string service = std::to_string(port);
    if (const int rc = getaddrinfo(host.c_str(), service.c_str(), &hints, &res); rc != 0) {
        if (error) *error = "can't find " + host + ": " + gai_strerror(rc);
        return nullptr;
    }
    int fd = -1, why = 0;
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(ConnectSeconds);
    for (addrinfo *a = res; a; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0) continue;
        fcntl(fd, F_SETFD, FD_CLOEXEC);   // macOS has no SOCK_CLOEXEC
        if (connectBy(fd, a->ai_addr, a->ai_addrlen, end)) break;
        why = errno;
        ::close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    if (fd < 0) {
        if (error) *error = "can't connect to " + host + ":" + service + ": " + std::strerror(why ? why : errno);
        return nullptr;
    }
    return std::make_unique<FdChannel>(fd, host + ":" + service);
}

} // namespace rbterm
