#pragma once
// What the tests of the HIT classes of lane 261223t share (audio_hit_channel.cpp, audio_hit_list.cpp, audio_hit_ini.cpp): fake
// objects with hand-built tables, a log of the calls that reach them, and the comparison of two sides' words. Each test file
// has its own copy of the state (an unnamed namespace).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "hook/hooks.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <map>
#include <new>
#include <random>
#include <utility>
#include <vector>

namespace {

using shape::P;

using Words = std::vector<uint32_t>;
Words gLog;
void Log(std::initializer_list<uint32_t> words) { gLog.insert(gLog.end(), words); }

[[maybe_unused]] uint32_t Hash(const char *text)
{
    uint32_t h = 0x811c9dc5;
    for (; *text; ++text) h = (h ^ uint8_t(*text)) * 0x01000193;
    return h;
}
[[maybe_unused]] uint32_t Bits(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}
constexpr uint32_t kDirty = 0x5a5a00; // the upper bytes of the fakes' bool results
uint32_t Bool(bool value) { return kDirty | uint32_t(value); }

// ---- fakes ----

constexpr unsigned kMaxSlots = 64;
struct Fake {
    int refs = 0;
};
struct Face {
    void **vtable;
    Fake *owner;
};

uint32_t __fastcall Undefined(Face *, void *)
{
    std::fprintf(stderr, "a fake's undefined slot was called\n");
    std::abort(); // the slot's arguments are unknown: going on would lose the stack
}
uint32_t __fastcall FakeAddRef(Face *face, void *) { return uint32_t(++face->owner->refs); }
uint32_t __fastcall FakeRelease(Face *face, void *) { return uint32_t(--face->owner->refs); }
uint32_t __fastcall NoInterface(Face *, void *, uint32_t, void **) { return Bool(false); }

struct Table {
    void *slot[kMaxSlots];
    Table(std::initializer_list<std::pair<unsigned, void *>> defined)
    {
        for (void *&s : slot) s = reinterpret_cast<void *>(&Undefined);
        slot[0] = reinterpret_cast<void *>(&NoInterface);
        slot[1] = reinterpret_cast<void *>(&FakeAddRef);
        slot[2] = reinterpret_cast<void *>(&FakeRelease);
        for (const auto &d : defined) slot[d.first] = d.second;
    }
};
template <class F> std::pair<unsigned, void *> S(unsigned slot, F function) { return {slot, reinterpret_cast<void *>(function)}; }

struct Object : Fake {
    Face face;
};

// ---- memory ----

void *__cdecl GameNew(size_t size)
{
    void *block = ::operator new(size);
    std::memset(block, 0, size);
    return block;
}
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }

// The image's operator new and delete, for blocks either side may free.
struct GameHeap {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)}, gameDelete{0x824624, shape::CodeOf(&GameDelete)};
};

template <class T> struct Cell {
    T *at;
    T saved;
    explicit Cell(uint32_t rva) : at(GameAddress<T>(rva)), saved(*at) {}
    ~Cell() { *at = saved; }
    Cell(const Cell &) = delete;
    Cell &operator=(const Cell &) = delete;
};

// ---- the sides ----

bool gOurs;
difftest::Context *gContext;
// A function that isn't virtual: the image's at `rva`, or the hook's adapter.
template <class F> F Pick(uint32_t rva, F ours) { return gOurs ? ours : gContext->Original<F>(rva); }

// A face's table in the image with our hooks in it: every hooked slot goes through its adapter. The folded bodies are the
// image's.
using HookedTable = std::array<uint32_t, kMaxSlots>;
[[maybe_unused]] HookedTable MakeHookedTable(uint32_t gameRva, unsigned slots)
{
    static const std::map<uint32_t, uint32_t> replacements = [] {
        std::map<uint32_t, uint32_t> made;
        for (const HookSpec *hook : RegisteredHooks()) made[P(GameAddress<void>(hook->rva))] = P(hook->replacement);
        return made;
    }();
    HookedTable table{};
    const uint32_t *const game = GameAddress<uint32_t>(gameRva);
    for (unsigned slot = 0; slot < slots; ++slot) {
        const auto hooked = replacements.find(game[slot]);
        table[slot] = hooked == replacements.end() ? game[slot] : hooked->second;
    }
    return table;
}

bool Differs(difftest::Context &ctx, const char *what, const Words &original, const Words &ours, uint32_t seed)
{
    if (original == ours) return false;
    size_t i = 0;
    while (i < original.size() && i < ours.size() && original[i] == ours[i]) ++i;
    const auto at = [](const Words &words, size_t index) { return index < words.size() ? words[index] : 0; };
    ctx.Fail("seed %u: %s differ at word %u of %u / %u: original %08x %08x, ours %08x %08x", seed, what, unsigned(i),
             unsigned(original.size()), unsigned(ours.size()), at(original, i), at(original, i + 1), at(ours, i), at(ours, i + 1));
    return true;
}

} // namespace
