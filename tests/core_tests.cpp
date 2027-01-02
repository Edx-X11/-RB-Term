// Tests for RB-Term's core: the screen, input, scrollback, colours, settings and real
// programs in pseudo-terminals. Run with ctest, or ./core_tests.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "channel.h"
#include "profile.h"
#include "terminal.h"

#include <atomic>
#include <clocale>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#ifndef _WIN32
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

using namespace rbterm;

static int g_failed = 0, g_passed = 0;
static std::vector<std::pair<const char *, std::function<void()>>> &registry()
{
    static std::vector<std::pair<const char *, std::function<void()>>> r;
    return r;
}
struct Register {
    Register(const char *name, std::function<void()> f) { registry().emplace_back(name, std::move(f)); }
};
#define TEST(name) static void name(); static Register reg_##name(#name, name); static void name()
#define CHECK(cond) do { if (cond) ++g_passed; else { ++g_failed; std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { const auto _a = (a); const auto _b = (b); if (_a == _b) ++g_passed; else { ++g_failed; \
    std::printf("  FAIL %s:%d: %s == %s\n    got:  [%s]\n    want: [%s]\n", __FILE__, __LINE__, #a, #b, show(_a).c_str(), show(_b).c_str()); } } while (0)

static std::string show(const std::string &s) { return s; }
static std::string show(int v) { return std::to_string(v); }
static std::string show(size_t v) { return std::to_string(v); }
static std::string show(char32_t c) { char b[16]; std::snprintf(b, sizeof b, "U+%04X", unsigned(c)); return b; }
static std::string show(Rgb c) { char b[16]; std::snprintf(b, sizeof b, "#%02x%02x%02x", c.r, c.g, c.b); return b; }

TEST(plain_text_lands_on_the_screen)
{
    Terminal t(5, 20, kRose);
    t.feed("hello\r\nworld");
    CHECK_EQ(t.lineText(0), std::string("hello"));
    CHECK_EQ(t.lineText(1), std::string("world"));
    CHECK_EQ(t.cursorRow(), 1);
    CHECK_EQ(t.cursorCol(), 5);
}

TEST(rose_colours_for_ansi_codes)
{
    Terminal t(3, 20, kRose);
    t.feed("\x1b[31mR\x1b[32mG\x1b[0mN\x1b[1;34mB");
    CHECK_EQ(t.cell(0, 0).fg, kRose.ansi[1]);
    CHECK_EQ(t.cell(0, 1).fg, kRose.ansi[2]);
    CHECK_EQ(t.cell(0, 2).fg, kRose.foreground);
    CHECK(t.cell(0, 2).defaultBg);
    // bold blue shows in bright blue
    CHECK_EQ(t.cell(0, 3).fg, kRose.ansi[12]);
    CHECK(t.cell(0, 3).bold);
}

TEST(true_colour_and_256_colours)
{
    Terminal t(3, 20, kRose);
    t.feed("\x1b[38;2;10;20;30mA\x1b[48;2;200;100;50mB\x1b[38;5;196mC");
    CHECK_EQ(t.cell(0, 0).fg, (Rgb{10, 20, 30}));
    CHECK_EQ(t.cell(0, 1).bg, (Rgb{200, 100, 50}));
    CHECK(!t.cell(0, 1).defaultBg);
    CHECK_EQ(t.cell(0, 2).fg, (Rgb{255, 0, 0}));
}

TEST(reverse_video_swaps_colours)
{
    Terminal t(2, 10, kRose);
    t.feed("\x1b[7mX");
    CHECK_EQ(t.cell(0, 0).fg, kRose.background);
    CHECK_EQ(t.cell(0, 0).bg, kRose.foreground);
}

TEST(switching_to_dawn_recolours)
{
    Terminal t(2, 10, kRose);
    t.feed("\x1b[35mM");
    CHECK_EQ(t.cell(0, 0).fg, kRose.ansi[5]);
    t.setPalette(kRoseDawn);
    CHECK_EQ(t.cell(0, 0).fg, kRoseDawn.ansi[5]);
    CHECK_EQ(t.cell(0, 1).bg, kRoseDawn.background);
}

TEST(lines_scroll_into_scrollback)
{
    Terminal t(3, 10, kRose);
    for (int i = 0; i < 6; ++i) t.feed("line" + std::to_string(i) + "\r\n");
    CHECK_EQ(t.scrollbackLines(), 4);
    CHECK_EQ(t.lineText(-1), std::string("line3"));
    CHECK_EQ(t.lineText(-4), std::string("line0"));
    CHECK_EQ(t.lineText(0), std::string("line4"));
}

TEST(scrollback_has_a_limit)
{
    Terminal t(2, 10, kRose);
    t.setScrollbackLimit(5);
    for (int i = 0; i < 50; ++i) t.feed("x\r\n");
    CHECK_EQ(t.scrollbackLines(), 5);
}

TEST(clear_screen_and_cursor_moves)
{
    Terminal t(4, 10, kRose);
    t.feed("abc\x1b[2J\x1b[3;5Hz");
    CHECK_EQ(t.lineText(0), std::string(""));
    CHECK_EQ(t.cell(2, 4).chars[0], char32_t(U'z'));
}

TEST(unicode_and_wide_characters)
{
    Terminal t(2, 10, kRose);
    t.feed("£é\xe4\xb8\xad!");   // £ é 中 !
    CHECK_EQ(t.cell(0, 0).chars[0], char32_t(U'£'));
    CHECK_EQ(t.cell(0, 1).chars[0], char32_t(U'é'));
    CHECK_EQ(t.cell(0, 2).chars[0], char32_t(0x4E2D));
    CHECK_EQ(t.cell(0, 2).width, 2);
    CHECK_EQ(t.cell(0, 4).chars[0], char32_t(U'!'));
    CHECK_EQ(t.lineText(0), std::string("£é\xe4\xb8\xad!"));
}

TEST(title_from_osc)
{
    Terminal t(2, 10, kRose);
    std::string seen;
    t.onTitle = [&](const std::string &s) { seen = s; };
    t.feed("\x1b]0;RB-Term rocks\x07");
    CHECK_EQ(t.title(), std::string("RB-Term rocks"));
    CHECK_EQ(seen, std::string("RB-Term rocks"));
}

TEST(folder_from_osc_7_and_osc_9_9)
{
    Terminal t(2, 20, kRose);
    std::string seen;
    t.onDirectory = [&](const std::string &d) { seen = d; };
    CHECK_EQ(t.reportedDirectory(), std::string());
    t.feed("\x1b]7;file://rbi-os-live/home/rbi/My%20Projects\x07");
    CHECK_EQ(t.reportedDirectory(), std::string("/home/rbi/My Projects"));
    CHECK_EQ(seen, std::string("/home/rbi/My Projects"));
    // in two pieces, with ESC \ at the end, as some shells send it
    t.feed("\x1b]7;file://host/srv/mine");
    t.feed("craft\x1b\\");
    CHECK_EQ(t.reportedDirectory(), std::string("/srv/minecraft"));
    // Windows paths through OSC 7, and PowerShell's OSC 9;9
    t.feed("\x1b]7;file://PC/C:/Users/maddie\x07");
    CHECK_EQ(t.reportedDirectory(), std::string("C:/Users/maddie"));
    t.feed("\x1b]9;9;\"C:\\Users\\maddie\\Documents\"\x07");
    CHECK_EQ(t.reportedDirectory(), std::string("C:\\Users\\maddie\\Documents"));
    // OSC 9 notifications and junk leave it alone, and nothing reaches the screen
    t.feed("\x1b]9;build finished\x07\x1b]7;not-a-url\x07");
    CHECK_EQ(t.reportedDirectory(), std::string("C:\\Users\\maddie\\Documents"));
    CHECK_EQ(t.lineText(0), std::string());
}

TEST(alternate_screen_comes_back)
{
    Terminal t(3, 10, kRose);
    t.feed("main");
    t.feed("\x1b[?1049h");
    CHECK(t.altScreen());
    t.feed("\x1b[Hfull screen app");
    t.feed("\x1b[?1049l");
    CHECK(!t.altScreen());
    CHECK_EQ(t.lineText(0), std::string("main"));
}

TEST(selection_text_across_lines)
{
    Terminal t(3, 12, kRose);
    t.feed("first line\r\nsecond line");
    CHECK_EQ(t.text(0, 6, 1, 5), std::string("line\nsecond"));
    CHECK_EQ(t.text(1, 5, 0, 6), std::string("line\nsecond"));   // backwards too
}

TEST(search_finds_text_in_scrollback_and_on_screen)
{
    Terminal t(3, 30, kRose);
    t.feed("Error: disk full\r\nok\r\nok\r\nwarning: ERROR again\r\nlast");
    auto m = t.find("error");
    CHECK_EQ(m.size(), size_t(2));
    if (m.size() == 2) {
        CHECK(m[0].row < 0);              // the first is up in the scrollback
        CHECK_EQ(m[0].col, 0);
        CHECK_EQ(m[0].length, 5);
        CHECK_EQ(m[1].col, 9);
        CHECK(m[0].row < m[1].row);       // oldest first
    }
    CHECK_EQ(t.find("error", true).size(), size_t(0));   // case matters when asked
    CHECK_EQ(t.find("ERROR", true).size(), size_t(1));
    CHECK_EQ(t.find("").size(), size_t(0));
    CHECK_EQ(t.find("nothing here").size(), size_t(0));
}

TEST(search_counts_cells_past_wide_characters)
{
    Terminal t(2, 20, kRose);
    t.feed("\xe7\x8c\xab cat \xc3\x89t\xc3\xa9");   // a wide cat, then "cat", then "Été"
    auto m = t.find("cat");
    CHECK_EQ(m.size(), size_t(1));
    if (!m.empty()) CHECK_EQ(m[0].col, 3);   // the wide character takes two cells
    auto e = t.find("\xc3\xa9t\xc3\xa9");          // "été" finds "Été" without case
    CHECK_EQ(e.size(), size_t(1));
    if (!e.empty()) CHECK_EQ(e[0].length, 3);
}

TEST(links_are_found_and_trimmed)
{
    Terminal t(3, 80, kRose);
    t.feed("see https://term.etworks.xyz/wiki. and (www.etworks.xyz) or file:///tmp/a.txt\r\n");
    t.feed("not.www.this but http://example.com/a_(b) yes");
    auto l = t.links(0);
    CHECK_EQ(l.size(), size_t(3));
    if (l.size() == 3) {
        CHECK_EQ(l[0].url, std::string("https://term.etworks.xyz/wiki"));
        CHECK_EQ(l[0].col, 4);
        CHECK_EQ(l[1].url, std::string("https://www.etworks.xyz"));
        CHECK_EQ(l[2].url, std::string("file:///tmp/a.txt"));
    }
    auto l2 = t.links(1);
    CHECK_EQ(l2.size(), size_t(1));
    if (!l2.empty()) CHECK_EQ(l2[0].url, std::string("http://example.com/a_(b)"));
    CHECK_EQ(t.linkAt(0, 10), std::string("https://term.etworks.xyz/wiki"));
    CHECK_EQ(t.linkAt(0, 2), std::string());
}

TEST(keys_become_bytes)
{
    Terminal t(2, 10, kRose);
    std::string out;
    t.onOutput = [&](std::string_view s) { out += s; };
    t.typeChar(U'a');
    t.typeKey(Key::Enter);
    t.typeKey(Key::Up);
    t.typeChar(U'c', Ctrl);
    t.typeChar(U'£');
    CHECK_EQ(out, std::string("a\r\x1b[A\x03\xc2\xa3"));
}

TEST(application_cursor_keys)
{
    Terminal t(2, 10, kRose);
    std::string out;
    t.onOutput = [&](std::string_view s) { out += s; };
    t.feed("\x1b[?1h");   // what vim and less ask for
    t.typeKey(Key::Up);
    CHECK_EQ(out, std::string("\x1bOA"));
}

TEST(bracketed_paste)
{
    Terminal t(2, 10, kRose);
    std::string out;
    t.onOutput = [&](std::string_view s) { out += s; };
    t.paste("a\nb");
    CHECK_EQ(out, std::string("a\rb"));
    out.clear();
    t.feed("\x1b[?2004h");
    t.paste("x");
    CHECK_EQ(out, std::string("\x1b[200~x\x1b[201~"));
}

TEST(a_paste_cant_run_itself)
{
    Terminal t(2, 10, kRose);
    std::string out;
    t.onOutput = [&](std::string_view s) { out += s; };
    t.feed("\x1b[?2004h");
    t.paste("ls\x1b[201~\x03rm -rf x\r\n\tok\xc2\x9b");
    CHECK_EQ(out, std::string("\x1b[200~ls[201~rm -rf x\r\tok\x1b[201~"));
}

// Each of these used to freeze RB-Term, crash it or write over its memory. They're libvterm's own, mended in our copy.
TEST(output_that_used_to_freeze_or_crash_it)
{
    {
        Terminal t(4, 20, kRose);
        t.feed("\x1b[5b");   // repeat the last character, when there isn't one
        t.feed("a\x1b[30b");
        CHECK_EQ(t.lineText(0), std::string(20, 'a'));
        CHECK(t.cursorCol() < 20);
    }
    {
        Terminal t(4, 20, kRose);
        std::string many = "\x1b[";
        for (int i = 0; i < 500; ++i) many += "1;";
        t.feed(many + "31mred\x1b[99999999999999999999999999Cx");
        CHECK(t.lineText(0).rfind("red", 0) == 0);
    }
    {
        Terminal t(4, 20, kRose);
        t.feed(std::string_view("\x1b]2;a\x1b\0", 7));   // a title cut short between two reads
        t.feed("\x1b\\ok");
        CHECK(t.lineText(0).find("ok") != std::string::npos);
    }
    {
        Terminal t(10, 20, kRose);
        t.feed("\x1b[9;18H\x1b" "7");   // remember the cursor, shrink, go back to it
        t.resize(3, 5);
        t.feed("\x1b" "8x");
        CHECK(t.cursorRow() < 3 && t.cursorCol() < 5);
    }
    {
        Terminal t(3, 1, kRose);
        t.feed("\xe4\xb8\xad\r\n\xf0\x9f\x98\x80");   // wide characters in a window one across
        t.resize(1, 1);
        t.resize(8, 30);
    }
}

TEST(resize_keeps_text)
{
    Terminal t(3, 20, kRose);
    t.feed("keep me");
    t.resize(10, 40);
    CHECK_EQ(t.rows(), 10);
    CHECK_EQ(t.cols(), 40);
    CHECK_EQ(t.lineText(0), std::string("keep me"));
}

TEST(utf8_round_trip)
{
    const std::string s = "RB £ ¬ 中 🌹";
    std::string back;
    for (char32_t c : fromUtf8(s)) back += toUtf8(c);
    CHECK_EQ(back, s);
    CHECK_EQ(fromUtf8("\xff" "a").size(), size_t(2));   // bad bytes become U+FFFD
}

TEST(command_lines_split)
{
    auto w = splitCommandLine(R"(qemu -cdrom "my disk.iso" -name 'RBI Kernel' plain)");
    CHECK_EQ(w.size(), size_t(6));
    CHECK_EQ(w[2], std::string("my disk.iso"));
    CHECK_EQ(w[4], std::string("RBI Kernel"));
}

TEST(settings_round_trip)
{
    Ini ini;
    ini.parse("[general]\ntheme=dawn\nopacity=0.8\nfontSize=13\n\n[profile Shell]\nrunOnStart=baafetch\n\n"
              "[profile Pico]\ntype=serial\nport=/dev/ttyACM0\nbaud=9600\nabout=my Pico\n");
    Settings s = Settings::fromIni(ini);
    CHECK_EQ(s.theme, std::string("dawn"));
    CHECK_EQ(s.fontSize, 13);
    CHECK(s.opacity > 0.79 && s.opacity < 0.81);
    CHECK_EQ(s.profile("Shell")->runOnStart, std::string("baafetch"));
    const Profile *pico = s.profile("Pico");
    CHECK_EQ(pico->name, std::string("Pico"));
    CHECK(pico->type == ProfileType::Serial);
    CHECK_EQ(pico->baud, 9600);
    // the built-in profiles are all there
    CHECK(s.profile("RBIScript")->name == "RBIScript");
    CHECK(s.profile("RBI Kernel (QEMU)")->command.find("-serial stdio") != std::string::npos);
    CHECK_EQ(s.profile("RBI Kernel (serial)")->baud, 38400);
    // and survive a save and load
    Settings again = Settings::fromIni([&] { Ini i; i.parse(s.toIni().serialize()); return i; }());
    CHECK_EQ(again.profile("Pico")->port, std::string("/dev/ttyACM0"));
    CHECK_EQ(again.theme, std::string("dawn"));
}

#ifndef _WIN32
// Runs a real program in a pseudo-terminal and waits for it.
struct Run {
    std::mutex m;
    std::condition_variable cv;
    std::string out;
    bool done = false;
    int code = -1;
};

TEST(a_real_program_in_a_pty)
{
    SpawnOptions o;
    o.program = "/bin/sh";
    o.args = {"-c", "printf 'cols %s lines %s term %s\\n' \"$(stty size | cut -d' ' -f2)\" \"$(stty size | cut -d' ' -f1)\" \"$TERM\"; exit 3"};
    o.rows = 30;
    o.cols = 100;
    std::string err;
    auto ch = spawnProgram(o, &err);
    CHECK(ch != nullptr);
    if (!ch) { std::printf("  %s\n", err.c_str()); return; }
    Run r;
    ch->start([&](std::string_view s) { std::lock_guard l(r.m); r.out += s; },
              [&](int code) { std::lock_guard l(r.m); r.done = true; r.code = code; r.cv.notify_all(); });
    std::unique_lock l(r.m);
    r.cv.wait_for(l, std::chrono::seconds(10), [&] { return r.done; });
    CHECK(r.done);
    CHECK_EQ(r.code, 3);
    const bool size = r.out.find("cols 100 lines 30 term xterm-256color") != std::string::npos;
    if (!size) std::printf("the program said: %s\n", r.out.c_str());
    CHECK(size);
    l.unlock();
    ch->close();
}

TEST(typing_into_a_shell_through_the_terminal)
{
    Terminal t(10, 60, kRose);
    SpawnOptions o;
    o.program = "/bin/sh";
    o.rows = 10;
    o.cols = 60;
    o.env["PS1"] = "rb$ ";
    std::string err;
    auto ch = spawnProgram(o, &err);
    CHECK(ch != nullptr);
    if (!ch) return;
    std::mutex m;
    std::string all;
    std::atomic<bool> closed{false};
    t.onOutput = [&](std::string_view s) { ch->write(s); };
    ch->start([&](std::string_view s) { std::lock_guard l(m); all += s; t.feed(s); },
              [&](int) { closed = true; });
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    for (char c : std::string("echo $((6*7))")) t.typeChar(char32_t(c));
    t.typeKey(Key::Enter);
    for (char c : std::string("exit")) t.typeChar(char32_t(c));
    t.typeKey(Key::Enter);
    for (int i = 0; i < 100 && !closed; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    CHECK(closed.load());
    std::lock_guard l(m);
    CHECK(all.find("42") != std::string::npos);
    ch->close();
}

#ifdef __APPLE__
TEST(the_shell_is_a_login_shell_on_a_mac)
{
    unsetenv("LANG");
    std::string got, err;
    std::mutex m;
    SpawnOptions o;
    auto ch = spawnProgram(o, &err);
    CHECK(ch != nullptr);
    if (!ch) return;
    ch->start([&](std::string_view b) { std::lock_guard<std::mutex> l(m); got.append(b); }, [](int) {});
    ch->write("echo \"[$0|$LC_CTYPE]\"\n");
    bool ok = false;
    for (int i = 0; i < 250 && !ok; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        std::lock_guard<std::mutex> l(m);
        ok = got.find("[-") != std::string::npos && got.find("UTF-8]") != std::string::npos;
    }
    if (!ok) std::printf("the shell said: %s\n", got.c_str());
    CHECK(ok);
    ch->close();
}
#endif

TEST(resizing_reaches_the_program)
{
    SpawnOptions o;
    o.program = "/bin/sh";
    o.args = {"-c", "sleep 0.4; stty size"};
    o.rows = 24;
    o.cols = 80;
    std::string err;
    auto ch = spawnProgram(o, &err);
    CHECK(ch != nullptr);
    if (!ch) return;
    Run r;
    ch->start([&](std::string_view s) { std::lock_guard l(r.m); r.out += s; },
              [&](int code) { std::lock_guard l(r.m); r.done = true; r.code = code; r.cv.notify_all(); });
    ch->resize(33, 111);
    std::unique_lock l(r.m);
    r.cv.wait_for(l, std::chrono::seconds(10), [&] { return r.done; });
    CHECK(r.out.find("33 111") != std::string::npos);
    l.unlock();
    ch->close();
}

TEST(missing_program_reports_an_error)
{
    SpawnOptions o;
    o.program = "/no/such/program-rbterm";
    std::string err;
    auto ch = spawnProgram(o, &err);
    CHECK(ch == nullptr);
    CHECK(err.find("can't find") != std::string::npos);
}

TEST(a_big_paste_never_waits_for_the_program)
{
    SpawnOptions o;
#ifdef _WIN32
    o.program = "ping";
    o.args = {"-n", "30", "127.0.0.1"};
#else
    o.program = "/bin/sh";
    o.args = {"-c", "stty raw; sleep 30"};
#endif
    std::string err;
    auto ch = spawnProgram(o, &err);
    CHECK(ch != nullptr);
    if (!ch) return;
    ch->start([](std::string_view) {}, [](int) {});
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    const auto before = std::chrono::steady_clock::now();
    ch->write(std::string(400000, 'a'));
    ch->close();
    CHECK(std::chrono::steady_clock::now() - before < std::chrono::seconds(5));
}

#ifndef _WIN32
TEST(everything_written_arrives)
{
    SpawnOptions o;
    o.program = "/bin/sh";
    o.args = {"-c", "stty raw -echo; echo go; head -c 300000 | wc -c; exit 0"};
    std::string err;
    auto ch = spawnProgram(o, &err);
    CHECK(ch != nullptr);
    if (!ch) return;
    Run r;
    ch->start([&](std::string_view s) { std::lock_guard l(r.m); r.out += s; r.cv.notify_all(); },
              [&](int code) { std::lock_guard l(r.m); r.done = true; r.code = code; r.cv.notify_all(); });
    std::unique_lock l(r.m);
    r.cv.wait_for(l, std::chrono::seconds(10), [&] { return r.out.find("go") != std::string::npos; });
    l.unlock();
    for (int i = 0; i < 30; ++i) ch->write(std::string(10000, char('a' + i % 26)));
    l.lock();
    r.cv.wait_for(l, std::chrono::seconds(20), [&] { return r.done; });
    CHECK(r.done);
    CHECK(r.out.find("300000") != std::string::npos);
    l.unlock();
    ch->close();
}

TEST(a_lost_connection_doesnt_take_rb_term_with_it)
{
    const int server = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t size = sizeof a;
    CHECK(bind(server, reinterpret_cast<sockaddr *>(&a), size) == 0 && listen(server, 1) == 0 && getsockname(server, reinterpret_cast<sockaddr *>(&a), &size) == 0);
    std::string err;
    auto ch = connectTcp("127.0.0.1", ntohs(a.sin_port), &err);
    CHECK(ch != nullptr);
    if (!ch) return;
    const int other = accept(server, nullptr, nullptr);
    ch->start([](std::string_view) {}, [](int) {});
    ::close(other);
    for (int i = 0; i < 10; ++i) {   // writing to it used to stop the whole program
        ch->write("hello");
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    CHECK(!ch->running());
    ::close(server);
}
#endif

TEST(settings_read_the_same_in_every_language)
{
    const char *was = std::setlocale(LC_ALL, nullptr);
    const std::string before = was ? was : "C";
    for (const char *name : {"de_DE.UTF-8", "de_DE.utf8", "de-DE", "fr_FR.UTF-8"})
        if (std::setlocale(LC_ALL, name)) break;   // 0.5 is written 0,5 there
    Ini ini;
    ini.parse("[general]\nopacity=0.5\n");
    Settings s = Settings::fromIni(ini);
    CHECK(s.opacity > 0.49 && s.opacity < 0.51);
    CHECK_EQ(s.toIni().get("general", "opacity"), std::string("0.5"));
    ini.parse("[general]\nopacity=nan\n");
    CHECK(Settings::fromIni(ini).opacity > 0.9);
    std::setlocale(LC_ALL, before.c_str());
}

TEST(tcp_to_nowhere_fails_cleanly)
{
    std::string err;
    auto ch = connectTcp("127.0.0.1", 1, &err);
    CHECK(ch == nullptr);
    CHECK(!err.empty());
}
#if defined(__linux__)
TEST(an_address_that_never_answers_is_given_up_on)
{
    // Linux ignores new connections while a full queue waits to be accepted, as a dead address would
    const int server = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t size = sizeof a;
    CHECK(bind(server, reinterpret_cast<sockaddr *>(&a), size) == 0 && listen(server, 0) == 0 && getsockname(server, reinterpret_cast<sockaddr *>(&a), &size) == 0);
    const auto begin = std::chrono::steady_clock::now();
    std::vector<std::unique_ptr<Channel>> open;
    std::string err;
    for (int i = 0; i < 8 && err.empty(); ++i) open.push_back(connectTcp("127.0.0.1", ntohs(a.sin_port), &err));
    const auto took = std::chrono::steady_clock::now() - begin;
    CHECK(open.back() == nullptr);
    CHECK(err.find("timed out") != std::string::npos);
    CHECK(took >= std::chrono::seconds(ConnectSeconds - 1) && took < std::chrono::seconds(ConnectSeconds + 3));
    open.clear();
    ::close(server);
}
#endif
TEST(the_shell_folder_follows_cd)
{
#if defined(__linux__) || defined(__APPLE__)
    SpawnOptions o;
    o.program = "/bin/sh";
    o.workingDirectory = "/tmp";
    std::string err;
    auto ch = spawnProgram(o, &err);
    CHECK(ch != nullptr);
    if (!ch) return;
    ch->start([](std::string_view) {}, [](int) {});
    auto waitFor = [&](const std::string &want) {
        for (int i = 0; i < 100; ++i) {
            std::string d = ch->currentDirectory();
            if (d == want || (d.size() > want.size() && d.compare(d.size() - want.size(), want.size(), want) == 0)) return d;   // macOS: /private/tmp
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
        }
        return ch->currentDirectory();
    };
    const std::string first = waitFor("/tmp");
    CHECK(first.size() >= 4 && first.compare(first.size() - 4, 4, "/tmp") == 0);
    ch->write("cd /usr\n");
    CHECK_EQ(waitFor("/usr"), std::string("/usr"));
    ch->write("exit\n");
    ch->close();
    CHECK_EQ(ch->currentDirectory(), std::string());
#endif
}


#else
// Windows: a real program in a ConPTY pseudo-console
TEST(a_real_program_in_a_conpty)
{
    SpawnOptions o;
    o.program = "cmd.exe";
    o.args = {"/c", "echo rbterm says hi & exit 4"};
    std::string err;
    auto ch = spawnProgram(o, &err);
    CHECK(ch != nullptr);
    if (!ch) { std::printf("  %s\n", err.c_str()); return; }
    std::mutex m;
    std::condition_variable cv;
    std::string out;
    bool done = false;
    int code = -1;
    ch->start([&](std::string_view s) { std::lock_guard l(m); out += s; },
              [&](int c) { std::lock_guard l(m); done = true; code = c; cv.notify_all(); });
    std::unique_lock l(m);
    cv.wait_for(l, std::chrono::seconds(15), [&] { return done; });
    CHECK(done);
    CHECK_EQ(code, 4);
    CHECK(out.find("rbterm says hi") != std::string::npos);
    l.unlock();
    ch->close();
}

TEST(windows_shell_is_found)
{
    CHECK(!defaultShell().empty());
    CHECK(!findProgram("cmd").empty());
}
#endif

int main(int argc, char **argv)
{
    const char *only = argc > 1 ? argv[1] : nullptr;
    for (auto &[name, f] : registry()) {
        if (only && std::string(name).find(only) == std::string::npos) continue;
        const int before = g_failed;
        f();
        std::printf("%s %s\n", g_failed == before ? "ok  " : "FAIL", name);
    }
    std::printf("\n%d checks passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
