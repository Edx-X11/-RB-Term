// Where a terminal's bytes come from and go to: a program in a pseudo-terminal
// (forkpty on Linux and macOS, ConPTY on Windows), a serial port, or a TCP
// connection (QEMU's serial port, for the RBI Kernel).
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace rbterm {

class Channel {
public:
    virtual ~Channel() = default;

    // Starts reading on a background thread. onData and onClosed are called on that thread,
    // so a GUI must pass them on to its own thread.
    virtual void start(std::function<void(std::string_view)> onData, std::function<void(int exitCode)> onClosed) = 0;
    virtual bool write(std::string_view bytes) = 0;
    virtual void resize(int rows, int cols) { (void)rows; (void)cols; }
    // Stops the program (or closes the port) and waits for the reader to finish.
    virtual void close() = 0;
    virtual bool running() const = 0;
    // A short description for the tab: the program, the port or the address.
    virtual std::string describe() const = 0;
    // The folder the program is in now, where the system can tell (Linux and macOS); empty otherwise.
    virtual std::string currentDirectory() const { return {}; }
};

struct SpawnOptions {
    std::string program;                 // empty: the user's shell (SHELL, or PowerShell/cmd on Windows)
    std::vector<std::string> args;
    std::string workingDirectory;        // empty: the home folder
    std::map<std::string, std::string> env;   // added to the environment
    int rows = 24, cols = 80;
};

// A program in a pseudo-terminal. Returns nullptr and sets *error if it cannot start.
std::unique_ptr<Channel> spawnProgram(const SpawnOptions &options, std::string *error);

// A serial port: "/dev/ttyUSB0" on Linux, "/dev/cu.usbserial-0001" on macOS, "COM3" on Windows.
std::unique_ptr<Channel> openSerial(const std::string &port, int baud, std::string *error);

// A TCP connection, such as QEMU's "-serial tcp::4444,server,nowait".
// Gives up after ConnectSeconds: the window waits for this.
constexpr int ConnectSeconds = 5;
std::unique_ptr<Channel> connectTcp(const std::string &host, int port, std::string *error);

// The user's own shell: SHELL (or /bin/sh) on Linux; PowerShell 7, Windows PowerShell or cmd on Windows.
std::string defaultShell();
std::string homeDirectory();

// Finds a program on PATH. Returns an empty string if it isn't there.
std::string findProgram(const std::string &name);

// Splits a command line into words, with "double quotes" and 'single quotes' keeping spaces.
std::vector<std::string> splitCommandLine(std::string_view line);

} // namespace rbterm
