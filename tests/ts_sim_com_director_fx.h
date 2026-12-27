#pragma once
// Shared by the tests of the small classes cTSSimCOMDirector registers (lane 261226g): two-sided objects
// (tests/sided_object.h) that talk to recording fakes (tests/ts_services_fixture.h). A run does the same thing on the
// game's object and on ours and collects words; every call that reached a fake, in order, and the fakes' reference counts
// are added at its end.
#include "fuzz_helpers.h"
#include "sided_object.h"
#include "ts_services_fixture.h"

#include "rz/cRZString.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>

namespace simcomfx {

using namespace svcfx;
using sided::At;
using sided::CallSlot;
using sided::Face;
using sided::Game;
using sided::TableWord;

constexpr uint32_t kObjectTag = 0x0b000000; // the object under test, in logged pointers

// A class's table at `Offset`, for REGISTER_VT_PAIRS: the word an object its factory made holds there. The factory hands out
// the face at `FactoryFace`.
template <class T, uint32_t Offset, uint32_t FactoryFace = 0> const void *TableOf()
{
    static const void *const table = [] {
        auto *const face = T::Create();
        auto *const object = reinterpret_cast<uint8_t *>(face) - FactoryFace;
        const void *word;
        std::memcpy(&word, object + Offset, sizeof(word));
        face->Release();
        return word;
    }();
    return table;
}

// What the side's factory makes, from its start.
template <class T> void *Make(int side, uint32_t factoryRva, uint32_t factoryFace)
{
    auto *const face = side == 0 ? Game<uint8_t *(__cdecl *)()>(factoryRva)() : reinterpret_cast<uint8_t *>(T::Create());
    return face - factoryFace;
}

inline void AddText(Blob &b, const cRZString &text)
{
    b.push_back(uint32_t(text.mString.size()));
    for (const char c : text.mString) b.push_back(uint8_t(c));
}

inline std::string RandomText(std::mt19937 &rng)
{
    std::string text(rng() % 40, ' '); // on both sides of the string's own buffer
    for (char &c : text) c = rng() % 5 == 0 ? char(0xe9) : char('a' + rng() % 26);
    return text;
}

// run(side, blob) on both sides.
template <class Run> void Compare(difftest::Context &ctx, const char *what, uint32_t seed, Run &&run)
{
    Blob runs[2];
    for (int side = 0; side < 2; ++side) {
        ResetAll();
        gEv.reserve(1024); // the log's own blocks stay out of the counts
        run(side, runs[side]);
        runs[side].push_back(0xeeeeeeee);
        runs[side].insert(runs[side].end(), gEv.begin(), gEv.end());
        CaptureFakes(runs[side]);
    }
    ++ctx.cases;
    if (runs[0] == runs[1]) return;
    size_t at = 0;
    while (at < runs[0].size() && at < runs[1].size() && runs[0][at] == runs[1][at]) ++at;
    ctx.Fail("%s, seed %u: word %u of %u / %u differs (%08x / %08x)", what, seed, unsigned(at), unsigned(runs[0].size()),
             unsigned(runs[1].size()), at < runs[0].size() ? runs[0][at] : 0, at < runs[1].size() ? runs[1][at] : 0);
}

// Releases the object (its count is 0) and logs the sizes of the process heap's blocks that went with it.
inline void Destroy(Blob &b, void *object, int releaseSlot = 2)
{
    gEv.reserve(gEv.size() + 256);
    difftest::FreeRecorder rec;
    b.push_back(CallSlot<uint32_t>(object, releaseSlot));
    rec.Stop();
    sided::FreedSizes(b, rec);
}

// A new object: its tables, what the factory took from the heap, and the state after it.
template <class T, class State>
void CompareNew(difftest::Context &ctx, uint32_t factoryRva, uint32_t factoryFace, std::initializer_list<Face> faces, State &&state)
{
    Compare(ctx, "a new object", 0, [&](int side, Blob &b) {
        difftest::AllocationCounter heap;
        void *const object = Make<T>(side, factoryRva, factoryFace);
        b.push_back(uint32_t(heap.Allocations()));
        b.push_back(uint32_t(heap.Bytes()));
        for (const Face &face : faces) TableWord(b, side, object, face);
        state(b, side, object);
        Destroy(b, object);
        b.push_back(uint32_t(heap.Blocks()));
    });
}

} // namespace simcomfx
