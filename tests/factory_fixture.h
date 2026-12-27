#pragma once
// COM class factories (0 arguments, a face of a new object with no reference taken): one run of a factory on each side,
// compared whole. A side's run makes an object, logs its block's size and every word of it (heap pointers by the block
// they reach, tests/norm_words.h), asks its unknown face for interfaces, takes and releases references until the object
// deletes itself, and logs what is left of the heap. The words a constructor does not store are the pattern the block was
// handed out with (tests/heap_poison.h), so a word left unstored, or stored by one side only, shows.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "fuzz_helpers.h"
#include "free_recorder.h"
#include "heap_poison.h"
#include "rz/RZMemory.h"
#include "rz/cRZCallbackTimer.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <utility>
#include <vector>

namespace factoryfx {

struct Table {
    uint32_t offset, gameRva;
};
struct Factory {
    const char *label;
    uint32_t rva;
    void *(*ours)();
    uint32_t size;                  // the whole object
    uint32_t face;                  // where in it the answered face is
    std::vector<Table> tables;      // the vtable words, checked against each side's own table
    std::vector<uint32_t> pointers; // the words that hold pointers
    std::vector<uint32_t> ids;      // interfaces the face answers
    void (*note)(const void *object) = nullptr; // logs the object itself, when its words and `pointers` do not say enough
};

// A callback timer inside an object. Its constructor and destructor (0x9ccf32, 0x9ccfa9) keep a global set of live timers
// the harness does not initialise: stood in for on both sides, the timer's slots answer through a fake. The segments' own
// allocator (RZMemory, the game's general allocator, not constructed either) is the process heap for both sides.
inline constexpr drawfx::Slot kUnusedTimerSlot{0, drawfx::Ret::Int, false, "", ""};
inline constexpr drawfx::Slot kTimerSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ua"},
    {0, drawfx::Ret::Int, true, "AddRef", ""},
    {0, drawfx::Ret::Int, true, "Release", ""},
    {1, drawfx::Ret::Int, true, "SetPeriod", "u"},
    kUnusedTimerSlot,
    {2, drawfx::Ret::Int, true, "StartRepeating", "ua"},
    kUnusedTimerSlot,
    {0, drawfx::Ret::Int, true, "Stop", ""},
    {0, drawfx::Ret::Int, true, "IsActive", ""},
    {2, drawfx::Ret::Int, true, "SetCallback", "aa"},
};
inline constexpr drawfx::Iface kTimer{"cRZCallbackTimer", 10, kTimerSlots};
inline drawfx::Fake gTimer;
struct StandIns {
    static void *__fastcall TimerConstruct(void *timer, void *)
    {
        drawfx::Note("timer constructed", drawfx::Ptr(timer));
        gTimer.Reset<kTimer>(900);
        gTimer.AllowDefault(8, "the timer is not running");
        gTimer.Embed(timer);
        return timer;
    }
    static void __fastcall TimerDestruct(void *timer, void *) { drawfx::Note("timer destroyed", drawfx::Ptr(timer)); }
    static void *__cdecl Allocate(uint32_t bytes) { return std::malloc(bytes); }
    static void __cdecl Free(void *block) { std::free(block); }

    shape::StandIn timerConstruct{0x9ccf32, reinterpret_cast<void *>(&cRZCallbackTimer_Constructor), &TimerConstruct};
    shape::StandIn timerDestruct{0x9ccfa9, reinterpret_cast<void *>(&cRZCallbackTimer_Destructor), &TimerDestruct};
    shape::StandIn allocate{0x1be3b0, &RZMemory::Malloc, &Allocate};
    shape::StandIn free{0x1be3a1, &RZMemory::Free, &Free};
};

inline uint32_t Word(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

template <class R, class... A> R Slot(void *face, unsigned slot, A... args)
{
    return (*reinterpret_cast<R(__thiscall *const *const *)(void *, A...)>(face))[slot](face, args...);
}

// `pattern`: what the block held before the constructor (a pointer it does not store is logged as that).
inline void NoteObject(const void *object, uint32_t size, const std::vector<uint32_t> &pointers, uint8_t pattern)
{
    for (uint32_t at = 0; at < size; at += 4) {
        const uint32_t word = vtpair::WordAt(object, at);
        const bool pointer = std::find(pointers.begin(), pointers.end(), at) != pointers.end();
        drawfx::Note("word", {at, pointer && word != pattern * 0x01010101u ? drawfx::Ptr(word) : word});
    }
}

// QueryInterface for `iid`: what it answers, and the out word (left as it was when it answers false).
inline bool Query(void *face, uint32_t iid)
{
    constexpr uint32_t kUntouched = 0xcdcdcdcd;
    void *out = reinterpret_cast<void *>(uintptr_t(kUntouched));
    const bool found = Slot<bool>(face, 0, iid, &out);
    drawfx::Note("QueryInterface", {iid, found, Word(out) == kUntouched ? kUntouched : drawfx::Ptr(out)});
    return found;
}

// One side's object, from the factory to its last Release.
inline void Live(difftest::Context &ctx, const Factory &factory, int side, uint8_t pattern, uint32_t &answered)
{
    difftest::AllocationCounter heap;
    void *const face = side == 0 ? ctx.Original<void *(__cdecl *)()>(factory.rva)() : factory.ours();
    if (!face) return ctx.Fail("%s side %d: no object", factory.label, side);
    auto *const object = static_cast<uint8_t *>(face) - factory.face;
    drawfx::Note("object", {drawfx::Ptr(object), uint32_t(HeapSize(GetProcessHeap(), 0, object))});
    if (HeapSize(GetProcessHeap(), 0, object) != factory.size)
        ctx.Fail("%s side %d: the block is not %#x bytes", factory.label, side, factory.size);
    for (const Table &table : factory.tables) {
        if (!vtpair::IsTableOf(vtpair::WordAt(object, table.offset), side ? vtpair::Side::Ours : vtpair::Side::Original,
                               table.gameRva))
            ctx.Fail("%s side %d: +%#x is not the table %#x", factory.label, side, table.offset, table.gameRva);
    }
    if (factory.note) factory.note(object);
    else NoteObject(object, factory.size, factory.pointers, pattern);

    uint32_t references = 0;
    for (uint32_t iid : factory.ids) {
        if (Query(face, iid)) ++references, ++answered;
    }
    Query(face, 0x7badbeef);
    drawfx::Note("AddRef", Slot<uint32_t>(face, 1));
    for (++references; references; --references) drawfx::Note("Release", Slot<uint32_t>(face, 2));
    heap.Stop();
    drawfx::Note("heap left", {uint32_t(heap.Blocks()), uint32_t(heap.Bytes())});
    if (heap.Blocks() != 0) ctx.Fail("%s side %d: %lld blocks left", factory.label, side, heap.Blocks());
}

// `prepare(seed)` builds a side's world (fakes, cells) after the log was cleared.
template <class Prepare> void Run(difftest::Context &ctx, const Factory &factory, uint32_t seeds, Prepare &&prepare)
{
    StandIns standIns;
    uint32_t answered = 0;
    bool warm = false;
    for (uint32_t seed : fuzz::Seeds(seeds)) {
        constexpr uint8_t kPatterns[] = {0xcd, 0x00, 0x5a, 0xff};
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        // Each side once first, unrecorded: one-time allocations (a registry, a service) are not the object's.
        for (int pass = warm ? 1 : 0; pass < 2; ++pass) {
            for (int side = 0; side < 2; ++side) {
                auto out = drawfx::Side([&] { prepare(seed); },
                                        [&] {
                                            heappoison::Scope poison(ctx, kPatterns[seed % 4]);
                                            if (pass == 1) return Live(ctx, factory, side, kPatterns[seed % 4], answered);
                                            void *const face =
                                                side == 0 ? ctx.Original<void *(__cdecl *)()>(factory.rva)() : factory.ours();
                                            Slot<uint32_t>(face, 2);
                                        });
                logs[side] = std::move(out.first);
                errors.insert(errors.end(), out.second.begin(), out.second.end());
            }
        }
        warm = true;
        if (!drawfx::Same(ctx, logs[0], logs[1], factory.label, seed, errors)) return;
    }
    fuzz::RequireOccurred(ctx, "an interface was answered", answered, factory.ids.size());
}
inline void Run(difftest::Context &ctx, const Factory &factory, uint32_t seeds = 8)
{
    Run(ctx, factory, seeds, [](uint32_t) {});
}

// A compiler adjustor thunk of a face: `make()` gives one of our objects for each side; the original's thunk and our
// face's slot are called with `call(function, face)`, and the object compared after.
// `frees`: the call deletes the object.
template <class Fn, class Call>
void RunThunk(difftest::Context &ctx, const Factory &factory, const char *what, uint32_t rva, uint32_t face, unsigned slot,
              uint32_t seeds, bool frees, Call &&call)
{
    StandIns standIns;
    for (uint32_t seed : fuzz::Seeds(seeds)) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([] {}, [&] {
                heappoison::Scope poison(ctx, 0xcd);
                void *const answered = factory.ours();
                auto *const object = static_cast<uint8_t *>(answered) - factory.face;
                void *const at = object + face;
                drawfx::Note("object", drawfx::Ptr(object));
                Fn fn = ctx.Original<Fn>(rva);
                if (side == 1) {
                    const void *const *table;
                    std::memcpy(&table, at, sizeof table);
                    fn = reinterpret_cast<Fn>(reinterpret_cast<uintptr_t>(table[slot]));
                }
                difftest::AllocationCounter heap;
                call(fn, at, seed);
                heap.Stop();
                drawfx::Note("heap", {uint32_t(heap.Blocks()), uint32_t(heap.Bytes())});
                if (frees) return;
                NoteObject(object, factory.size, factory.pointers, 0xcd);
                // The object is ours on both sides and its last reference deletes it.
                while (Slot<uint32_t>(answered, 2)) {}
            });
            logs[side] = std::move(out.first);
            errors.insert(errors.end(), out.second.begin(), out.second.end());
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], what, seed, errors)) return;
    }
}

} // namespace factoryfx
