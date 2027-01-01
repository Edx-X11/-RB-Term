// Throws random output, sizes, searches and typing at the terminal, to find anything that freezes or crashes it.
//   fuzz_terminal FIRST_SEED HOW_MANY      a seed always gives the same session, so a bad one can be looked at again
// Build it with -fsanitize=address,undefined to catch memory mistakes too.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "terminal.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <thread>

using namespace rbterm;

static const char *const kBits[] = {
    // text: wide, joined, combining, cut short and wrong
    "\xe4\xb8\xad", "\xf0\x9f\x98\x80", "\xc3\xa9", "e\xcc\x81", "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x91\xa7", "\xff", "\xe4\xb8", "a", "hello ",
    "https://x.y/(z)", "www.ab.cd", "\r\n", "\n", "\r", "\b", "\t", "\x0e", "\x0f",
    // editing and erasing
    "\x1b[P", "\x1b[3P", "\x1b[@", "\x1b[2@", "\x1b[K", "\x1b[1K", "\x1b[J", "\x1b[2J", "\x1b[3J", "\x1b[L", "\x1b[M", "\x1b[S", "\x1b[3T", "\x1b[20b", "\x1b[5b",
    "\x1b[1$}", "\x1b[2'}", "\x1b[2'~", "\x1b#8", "\x1b#6", "\x1b#3",
    // moving, margins and modes
    "\x1bM", "\x1b[A", "\x1b[5D", "\x1b[1;1H", "\x1b[999;999H", "\x1b[2;4r", "\x1b[r", "\x1b[?69h", "\x1b[2;7s", "\x1b[s", "\x1b[u", "\x1b" "7", "\x1b" "8",
    "\x1b[?6h", "\x1b[4h", "\x1b[4l", "\x1b[?7l", "\x1b[?7h", "\x1b[?1049h", "\x1b[?1049l", "\x1b[?1047h", "\x1b[?3h", "\x1b[g", "\x1bH", "\x1b[I", "\x1b[Z",
    "\x1b[2 q", "\x1b[!p", "\x1b" "c",
    // colours, titles and questions
    "\x1b[7m", "\x1b[1;31m", "\x1b[38;2;1;2;3m", "\x1b[0m", "\x1b[4:3m", "\x1b[58:5:1m", "\x1b[1;2;3;4;5;6;7;8;9;10;11;12;13;14;15;16;17;18;19;20;21m",
    "\x1b]2;title\x07", "\x1b]7;file://h/tmp/%4\x07", "\x1b]9;9;\"C:\\x\"\x07", "\x1b]2;", "\x1b\\", "\x1b[c", "\x1b[6n", "\x1b[?1003h", "\x1b[?1006h",
    "\x1b[?2004h", "\x1bP$qm\x1b\\", "\x1b(0", "qqq", "\x1b(B", "\x1b[999999999999999999b", "\x1b]99999999999999;x\x07",
    // codes cut in half
    "\x1b", "\x1b[", "\x1b]", "\x1bP",
};
static constexpr int kCount = int(sizeof kBits / sizeof *kBits);

int main(int argc, char **argv)
{
    const unsigned first = argc > 1 ? unsigned(std::strtoul(argv[1], nullptr, 10)) : 1;
    const unsigned many = argc > 2 ? unsigned(std::strtoul(argv[2], nullptr, 10)) : 1000;
    std::atomic<unsigned> at{first};
    std::atomic<bool> over{false};
    std::thread watch([&] {   // a session takes milliseconds: twenty seconds on one is a freeze
        unsigned seen = first;
        int still = 0;
        while (!over) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            still = at == seen ? still + 1 : 0;
            seen = at;
            if (still > 200) {
                std::printf("FAIL it froze with seed %u\n", seen);
                std::fflush(stdout);
                std::_Exit(1);
            }
        }
    });
    for (unsigned seed = first; seed != first + many; ++seed) {
        at = seed;
        std::mt19937 rng(seed);
        auto r = [&](int below) { return int(rng() % unsigned(below)); };
        const int rows = 1 + r(8), cols = 1 + r(24);
        Terminal t(rows, cols, r(2) ? kRose : kRoseDawn);
        t.onOutput = [](std::string_view) {};
        for (int i = 0; i < 140; ++i) {
            switch (const int what = r(30)) {
            case 20: t.feed(std::string_view("\0", 1)); break;
            case 21: case 22: {
                std::string s;
                for (int k = r(20); k > 0; --k) s += char(r(256));
                t.feed(s);
                break;
            }
            case 23: case 24: { const int h = r(12), w = r(40); t.resize(h, w); break; }
            case 25: t.find(kBits[r(10)], r(2)); break;
            case 26: { const int y = r(20) - 10; t.links(y); t.linkAt(y, r(30)); break; }
            case 27: { const int a = r(30) - 15, b = r(40) - 5, c = r(30) - 15, d = r(40) - 5; t.text(a, b, c, d); break; }
            case 28: t.paste(kBits[r(12)]); break;
            case 29: {
                const int y = r(10) - 2, x = r(30) - 2;
                t.mouseMove(y, x);
                t.mouseButton(1 + r(5), r(2));
                t.typeChar(char32_t(32 + r(70000)), unsigned(r(8)));
                t.typeKey(Key(r(int(Key::F1) + 12)), unsigned(r(8)));
                break;
            }
            default: (void)what; t.feed(kBits[r(kCount)]); break;
            }
        }
        for (int y = -t.scrollbackLines() - 1; y <= t.rows(); ++y) t.lineText(y);
    }
    over = true;
    watch.join();
    std::printf("ok   %u random sessions\n", many);
    return 0;
}
