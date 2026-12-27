// Differential tests of the connection event's hooked entry points (src/gz/cConnectionManager.h,
// cConnectionChangedEventAdapters) against the originals they replace: Assign (0x1aa6c4), GetEventType (0x1aafc5) and
// the copy constructor (0x1aa5d2), each run on game-shaped memory with random fields. Results and the whole 0x18 bytes
// are compared; the copy constructor's vtable word is normalised (ours stores our table for the event, the original the
// image's 0xda239c: docs/lane/test/normalised-words.md). tests/gz_event_faces.cpp checks the tables slot by slot.
#include "difftest.h"

#include "game/game.h"
#include "gz/cConnectionManager.h"

#include <cstring>
#include <random>

namespace {
using nGZEvent::cConnectionChangedEvent;
using Adapters = nGZEvent::cConnectionChangedEventAdapters;
using Words = uint32_t[6];
static_assert(sizeof(Words) == sizeof(cConnectionChangedEvent), "six words");

void Fill(std::mt19937 &rng, Words &w)
{
    for (uint32_t &x : w) x = rng();
}
} // namespace

DIFF_TEST(ConnectionChangedEvent_Adapters, 0x1aa6c4)
{
    auto assign = ctx.Original<void *(__thiscall *)(void *, const void *)>(0x1aa6c4);
    auto getType = ctx.Original<uint32_t(__thiscall *)(const void *)>(0x1aafc5);
    auto copy = ctx.Original<void *(__thiscall *)(void *, const void *)>(0x1aa5d2);
    const uint32_t image = uint32_t(uintptr_t(GameAddress<void>(cConnectionChangedEvent::kVTable)));
    const uint32_t own = uint32_t(uintptr_t(cConnectionChangedEvent::OwnVTable()));
    std::mt19937 rng(0x1aa6c4);
    for (uint32_t i = 0; i < 200; ++i) {
        Words source, dest[2];
        Fill(rng, source);
        Fill(rng, dest[0]);
        std::memcpy(dest[1], dest[0], sizeof(Words));

        // Assign: the five body words copied, the vtable kept.
        void *r0 = assign(dest[0], source);
        void *r1 = Adapters::Assign(reinterpret_cast<cConnectionChangedEvent *>(dest[1]), nullptr,
                                    reinterpret_cast<const cConnectionChangedEvent *>(source));
        ++ctx.cases;
        if (r0 != dest[0] || r1 != dest[1] || std::memcmp(dest[0], dest[1], sizeof(Words)) != 0)
            ctx.Fail("Assign case %u: result %+d / %+d, objects %s", i, int(uintptr_t(r0) - uintptr_t(dest[0])),
                     int(uintptr_t(r1) - uintptr_t(dest[1])),
                     std::memcmp(dest[0], dest[1], sizeof(Words)) ? "differ" : "same");

        // GetEventType: whatever the fields.
        uint32_t t0 = getType(source);
        uint32_t t1 = Adapters::GetEventType(reinterpret_cast<const cConnectionChangedEvent *>(source), nullptr);
        ++ctx.cases;
        if (t0 != t1) ctx.Fail("GetEventType: original 0x%x, ours 0x%x", t0, t1);

        // The copy constructor: over garbage memory, the vtable stored and the body copied.
        Fill(rng, dest[0]);
        std::memcpy(dest[1], dest[0], sizeof(Words));
        r0 = copy(dest[0], source);
        r1 = Adapters::CopyConstruct(reinterpret_cast<cConnectionChangedEvent *>(dest[1]), nullptr,
                                     reinterpret_cast<const cConnectionChangedEvent *>(source));
        if (dest[1][0] == own) dest[1][0] = image;
        ++ctx.cases;
        if (r0 != dest[0] || r1 != dest[1] || std::memcmp(dest[0], dest[1], sizeof(Words)) != 0)
            ctx.Fail("CopyConstruct case %u: vtable 0x%x / 0x%x, objects %s", i, dest[0][0], dest[1][0],
                     std::memcmp(dest[0], dest[1], sizeof(Words)) ? "differ" : "same");
    }
}
