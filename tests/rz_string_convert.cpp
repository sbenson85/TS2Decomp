// Differential tests for cRZString's text copied into the standard strings (src/rz/RZStringConvert.h).
//
// The text: 0 ... 40 bytes of any value (high bytes and zeros included; past 15 the string's buffer is on the heap);
// the destination starts empty, short or long (its old text must go). Compared: the destination's size and contents
// and the source unchanged. Capacity is not compared (the image's std::string grows by its own policy; nothing reads
// it). The game's operator new / sized delete (0x824632 / 0x824624) are ours, so blocks cross sides.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"

#include "rz/RZStringConvert.h"
#include "rz/cRZString.h"

#include <cstdio>
#include <new>
#include <random>
#include <string>

namespace {

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Allocators {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
};

// A cRZString built by our Construct (the game's layout and vtable).
struct Text {
    union {
        cRZString s;
    };
    explicit Text(const std::string &text)
    {
        s.Construct();
        s.mString = text;
    }
    ~Text() { s.Destruct(); }
    Text(const Text &) = delete;
    Text &operator=(const Text &) = delete;
};

std::string RandomBytes(std::mt19937 &g)
{
    const uint32_t lengths[] = {0, 1, 2, 7, 15, 16, 17, 31, 40};
    const uint32_t length = g() % 3 ? lengths[g() % 9] : g() % 41;
    std::string text;
    for (uint32_t i = 0; i < length; ++i) {
        const uint32_t pick = g() % 4;
        text.push_back(static_cast<char>(pick == 0 ? 0x80 + g() % 0x80 : pick == 1 ? g() % 0x100 : 0x20 + g() % 0x5f));
    }
    return text;
}

std::string Hex(const void *data, size_t bytes)
{
    std::string out;
    char buf[4];
    for (size_t i = 0; i < bytes; ++i) {
        std::snprintf(buf, sizeof(buf), "%02x", static_cast<const uint8_t *>(data)[i]);
        out += buf;
    }
    return out;
}

} // namespace

DIFF_TEST(RZStringConvert_CopyText, 0x1ad324)
{
    Allocators allocators;
    using Fn = void(__cdecl *)(const cRZString *, std::string *);
    const Fn copy[2] = {ctx.Original<Fn>(0x1ad324), &rzstring::CopyText};
    for (uint32_t seed = 1; seed <= 3000 && ctx.failures.size() < 8; ++seed) {
        std::string out[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 g(seed);
            const std::string source = RandomBytes(g);
            Text text(source);
            std::string to = RandomBytes(g);
            copy[side](&text.s, &to);
            out[side] = std::to_string(to.size()) + " " + Hex(to.data(), to.size()) + " source " +
                        (text.s.mString == source ? "kept" : "changed");
        }
        ++ctx.cases;
        if (out[0] != out[1]) {
            ctx.Fail("seed %u original: %.200s", seed, out[0].c_str());
            ctx.Fail("seed %u ours:     %.200s", seed, out[1].c_str());
        }
    }
}

DIFF_TEST(RZStringConvert_CopyWidened, 0x1ad336)
{
    Allocators allocators;
    using Fn = void(__cdecl *)(const cRZString *, std::u16string *);
    const Fn copy[2] = {ctx.Original<Fn>(0x1ad336), &rzstring::CopyWidened};
    for (uint32_t seed = 1; seed <= 3000 && ctx.failures.size() < 8; ++seed) {
        std::string out[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 g(seed);
            const std::string source = RandomBytes(g);
            Text text(source);
            const std::string old = RandomBytes(g);
            std::u16string to(old.begin(), old.end());
            copy[side](&text.s, &to);
            out[side] = std::to_string(to.size()) + " " + Hex(to.data(), to.size() * 2) + " source " +
                        (text.s.mString == source ? "kept" : "changed");
        }
        ++ctx.cases;
        if (out[0] != out[1]) {
            ctx.Fail("seed %u original: %.200s", seed, out[0].c_str());
            ctx.Fail("seed %u ours:     %.200s", seed, out[1].c_str());
        }
    }
}
