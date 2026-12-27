#pragma once
// Shared by the tests of the resource classes in the standalone shape (tests/ts_tree_constants.cpp, tests/ts_object_probe.cpp,
// tests/ts_catalog_resource.cpp): one face of a class on both sides (`Face`: the game's vtable, ours, and copies of either whose
// every slot logs and forwards), the call, and the compare.
//
// An object is always the side's own: the original's Create, or ours. A test calls a function through the pristine table of
// the side, in the slot where the game's table holds it (Face::Expect checks the RVA), on an object dressed with the logging
// copy, so a call the object makes to itself through its vtable is compared by slot and order.
#include "shape.h"
#include "ts_services_fixture.h"

#include "rz/cRZString.h"

#include <initializer_list>
#include <iterator>
#include <random>
#include <string>
#include <utility>

namespace resfx {
using svcfx::Blob;
using svcfx::Ev;
constexpr uint32_t evSelf = 0x5e1f; // {evSelf, face tag, slot}: a call through a dressed vtable

inline bool Same(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    if (at == a.size() && at == b.size()) return true;
    ctx.Fail("%s seed %u differs at word %zu (original %x, replacement %x; sizes %zu/%zu)", what, seed, at,
             at < a.size() ? a[at] : 0xdeadbeef, at < b.size() ? b[at] : 0xdeadbeef, a.size(), b.size());
    return false;
}

inline std::mt19937 Rng(uint32_t seed, uint32_t salt) { return std::mt19937(seed * 2654435761u + salt); }

inline std::string Text(std::mt19937 &r, unsigned maxLength)
{
    std::string s(r() % (maxLength + 1), '\0');
    for (char &c : s) c = char('a' + r() % 26);
    return s;
}

// The heap's free blocks of `size` filled, so a field a constructor skips shows.
inline void DirtyHeap(size_t size)
{
    void *junk[32];
    for (void *&p : junk) {
        p = std::malloc(size);
        if (p) std::memset(p, 0x5a, size);
    }
    for (void *p : junk) std::free(p);
}

inline void AddText(Blob &b, const std::string &text)
{
    b.push_back(uint32_t(text.size()));
    for (char c : text) b.push_back(uint8_t(c));
}
// A string the code under test holds: which side's table it carries (one code for both), its count, its text.
inline void AddString(Blob &b, const cRZString &s)
{
    const uint32_t table = shape::Word(&s, 0);
    b.push_back(table == shape::P(cRZString::GameVTable()) || table == shape::P(cRZString::OwnVTable()) ? 0x57a1 : table);
    b.push_back(s.mRefCount);
    AddText(b, s.mString);
}
// For a fake's custom handler: the text it was given.
inline void EvText(const cIGZString *text)
{
    difftest::NotCounted bookkeeping;
    AddText(svcfx::gEv, std::string(text->Data(), text->Strlen()));
}
template <class T> const T *PtrArg(uint32_t arg) { return reinterpret_cast<const T *>(uintptr_t(arg)); }
template <class T> T *OutArg(uint32_t arg) { return reinterpret_cast<T *>(uintptr_t(arg)); }

// The blocks freed (sizes) and what the call left allocated.
struct HeapWatch {
    difftest::FreeRecorder frees;
    difftest::AllocationCounter allocations;
    void Stop() { allocations.Stop(), frees.Stop(); }
    void Add(Blob &b) const
    {
        b.push_back(uint32_t(allocations.Blocks()));
        b.push_back(uint32_t(allocations.Bytes()));
        size_t sizes[64];
        const size_t n = frees.SortedSizes(sizes, 64);
        b.push_back(uint32_t(frees.Count()));
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
};

constexpr unsigned kMaxSlots = 32;
// One vtable of a class. `Tag` keeps the statics of two faces apart, over all the test files (tables 0x10, 0x14, 0x18; probe
// 0x20; catalog 0x30), and names the face in the log.
template <uint32_t Tag> class Face {
public:
    // args[s]: the stack words of slot s.
    Face(uint32_t gameRva, std::initializer_list<unsigned> args) : mGameRva(gameRva)
    {
        for (unsigned words : args) mArgs[mSlots++] = words;
    }
    void SetOurs(void *const *ours) { sOurs = ours; }
    static void *const *OursTable() { return sOurs; }
    unsigned Slots() const { return mSlots; }
    void *const *Game() const { return shape::GameVTable(mGameRva); }
    void *const *Table(int side) const { return side ? sOurs : Game(); }
    void Expect(difftest::Context &ctx, unsigned slot, uint32_t rva) const
    {
        ++ctx.cases;
        if (Game()[slot] != GameAddress<void>(rva)) ctx.Fail("table %x slot %u does not hold %x", mGameRva, slot, rva);
    }
    // The word of an object as a code: a table of this face (either side's, or the dressed copy).
    uint32_t Code(uint32_t word) const
    {
        if (word == shape::P(Game()) || word == shape::P(sOurs)) return 0x7d00 + Tag;
        if (word == shape::P(sDressed)) return 0x7e00 + Tag;
        return word;
    }
    void Dress(void *object, uint32_t offset, int side) const
    {
        sPristine = Table(side);
        for (unsigned s = 0; s < mSlots; ++s) sDressed[s] = Logger(s, mArgs[s]);
        shape::VTableAt(object, offset) = sDressed;
    }

private:
    template <unsigned Slot, size_t... I> struct Forward {
        template <size_t> using Word = uint32_t;
        static uint64_t __fastcall Fn(void *self, void *, Word<I>... a)
        {
            Ev(evSelf), Ev(Tag), Ev(Slot);
            return reinterpret_cast<uint64_t(__thiscall *)(void *, Word<I>...)>(sPristine[Slot])(self, a...);
        }
    };
    template <unsigned Slot, size_t... I> static void *Address(std::index_sequence<I...>)
    {
        return reinterpret_cast<void *>(&Forward<Slot, I...>::Fn);
    }
    template <unsigned Slot> static void *ForSlot(unsigned words)
    {
        void *const by[] = {Address<Slot>(std::make_index_sequence<0>()), Address<Slot>(std::make_index_sequence<1>()),
                            Address<Slot>(std::make_index_sequence<2>()), Address<Slot>(std::make_index_sequence<3>()),
                            Address<Slot>(std::make_index_sequence<4>())};
        return by[words];
    }
    template <size_t... S> static void *Pick(unsigned slot, unsigned words, std::index_sequence<S...>)
    {
        void *found = nullptr;
        ((S == slot ? void(found = ForSlot<unsigned(S)>(words)) : void()), ...);
        return found;
    }
    static void *Logger(unsigned slot, unsigned words) { return Pick(slot, words, std::make_index_sequence<kMaxSlots>()); }

    uint32_t mGameRva;
    unsigned mSlots = 0;
    unsigned mArgs[kMaxSlots] = {};
    static inline void *const *sOurs = nullptr;
    static inline void *const *sPristine = nullptr;
    static inline void *sDressed[kMaxSlots] = {};
};

template <class Fn> Fn Slot(void *const *table, unsigned slot) { return reinterpret_cast<Fn>(table[slot]); }

// Where an out pointer points: the object (+offset), or the raw word (null, or the 0x5e5e5e5e it was given).
inline uint32_t Where(const void *p, const void *object, uint32_t size)
{
    const uint32_t offset = shape::P(p) - shape::P(object);
    return offset < size ? 0xa000 + offset : shape::P(p);
}
} // namespace resfx
