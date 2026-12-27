// Differential tests for cEdithObjectTypeAttribute (src/ts/cEdithObjectTypeAttribute.h): Create, the deleting destructor and
// every slot through both vtables.
//
// The original side is an attribute from the original Create 0x436130 carrying a copy of the game's vtable 0xdc4a3c; ours is
// one from our Create carrying a copy of our vtable (docs/standalone-shape.md, "Tests"). Every function is called through its
// side's pristine table, in the slot where the game's holds it. The copies' slot 1 (AddRef, reached by QueryInterface) and
// slot 11 (the deleting destructor, reached by Release) are logging fakes, so a self-call that skips the vtable shows as a
// missing event. The event log's capacity is reserved first, so its growth is never one of the frees recorded. Fields are laid from a seed on both sides alike (count, id, the values through the vector of our type: same
// STL); compared: the result, the out word, the count, id, values and capacity, the vtable word as a code, the event log, and
// the sizes of the blocks freed. Only vtable words are normalised.
//
// No slot has an adapter: with the Create hook in, no object carries the game's vtable (it is stored by the original Create
// alone), so the old bodies are trapped rather than hooked, and there is no adapter route.
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "shape.h"
#include "ts/cEdithObjectTypeAttribute.h"

#include <windows.h>

#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <random>
#include <vector>

namespace {
using Attr = cEdithObjectTypeAttribute;
using Blob = std::vector<uint32_t>;
constexpr unsigned kSlots = 12;

Blob gEv;
void Ev(std::initializer_list<uint32_t> items)
{
    difftest::NotCounted quiet;
    gEv.insert(gEv.end(), items);
}
enum : uint32_t { evAddRef = 0xad00, evDelete };

void *const *OurVt()
{
    static void *const *vt = nullptr;
    if (!vt) {
        Attr *a = Attr::Create();
        vt = shape::VTableAt(a, 0);
        delete a;
    }
    return vt;
}
void *const *GameVt() { return shape::GameVTable(Attr::kVTable); }
void *const *SideVt(int side) { return side ? OurVt() : GameVt(); }

// The object's vtable copy: the side's table with the logging slots 1 / 11.
void *gCopy[kSlots];
uint32_t __fastcall LogAddRef(Attr *a, void *)
{
    Ev({evAddRef});
    return ++a->mRefCount;
}
Attr *__fastcall LogDelete(Attr *a, void *, uint32_t flags)
{
    Ev({evDelete, flags});
    return a;
}

Attr *NewAttr(difftest::Context &ctx, int side)
{
    return side ? Attr::Create() : ctx.Original<Attr *(__cdecl *)()>(0x436130)();
}
// Frees an attribute (values and block) without going through either side's code under test.
void FreeAttr(Attr *a)
{
    shape::VTableAt(a, 0) = const_cast<void **>(OurVt());
    delete a;
}

uint32_t VtCode(const Attr *a)
{
    const uint32_t w = shape::Word(a, 0);
    if (w == shape::P(GameVt()) || w == shape::P(OurVt())) return 0x7d00;
    if (w == shape::P(gCopy)) return 0x7d01;
    return w;
}

// Seeded fields: the count (boundaries of Release), the id, 0-8 values with spare capacity at times, or many (a block past
// 0x1000 bytes, the aligned allocation).
void Lay(Attr *a, std::mt19937 &r)
{
    static const uint32_t refs[] = {0, 1, 2, 3, 0xffffffffu, 0x80000000u};
    a->mRefCount = r() % 3 ? refs[r() % 6] : r();
    a->mId = r() % 2 ? r() % 16 : r();
    const unsigned pick = r() % 8;
    const unsigned n = pick == 0 ? 0 : pick == 1 ? 0x800 + r() % 0x20 : r() % 9;
    a->mValues.clear();
    a->mValues.shrink_to_fit();
    if (r() % 3 == 0) a->mValues.reserve(n + 1 + r() % 4);
    for (unsigned i = 0; i < n; ++i) a->mValues.push_back(uint16_t(r() % 4 ? r() : 0));
}

void Capture(Blob &b, const Attr *a)
{
    b.insert(b.end(), {0xa77a, VtCode(a), a->mRefCount, a->mId, uint32_t(a->mValues.size()),
                       uint32_t(a->mValues.capacity()), uint32_t(a->mValues.data() == nullptr)});
    for (uint16_t v : a->mValues) b.push_back(v);
}

bool Same(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    if (at == a.size() && at == b.size()) return true;
    ctx.Fail("%s seed %u differs at word %zu (original %x, replacement %x; sizes %zu/%zu)", what, seed, at,
        at < a.size() ? a[at] : 0xdeadbeef, at < b.size() ? b[at] : 0xdeadbeef, a.size(), b.size());
    return false;
}

void AddFrees(Blob &b, const difftest::FreeRecorder &rec)
{
    size_t sizes[16];
    const size_t n = rec.SortedSizes(sizes, 16);
    b.push_back(0xf3ee);
    b.push_back(uint32_t(rec.Count()));
    for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
}

// An index around the boundaries of the values (and beyond either end).
int32_t PickIndex(std::mt19937 &r, uint32_t count)
{
    switch (r() % 7) {
    case 0: return -1;
    case 1: return 0;
    case 2: return int32_t(count) - 1;
    case 3: return int32_t(count);
    case 4: return int32_t(count) + 1;
    case 5: return int32_t(r());
    default: return count ? int32_t(r() % count) : 0;
    }
}
} // namespace

DIFF_TEST(EdithObjectTypeAttribute_Create, 0x436130)
{
    OurVt(); // learnt (one Create and delete) before any recorder runs
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        // The heap's free blocks of the object's size are filled first, so a field the constructor skips shows.
        {
            void *junk[32];
            for (void *&p : junk) {
                p = std::malloc(Attr::kSize);
                if (p) std::memset(p, 0x5a, Attr::kSize);
            }
            for (void *p : junk) std::free(p);
        }
        Attr *a = NewAttr(ctx, side);
        Blob &b = blobs[side];
        b.push_back(a != nullptr);
        if (!a) continue;
        b.push_back(shape::VTableAt(a, 0) == SideVt(side) ? 0x7d00 : shape::Word(a, 0));
        for (uint32_t i = 4; i < Attr::kSize; i += 4) b.push_back(shape::Word(a, i));
        b.push_back(uint32_t(HeapSize(GetProcessHeap(), 0, a)) >= Attr::kSize);
        difftest::FreeRecorder rec;
        FreeAttr(a);
        rec.Stop();
        b.push_back(rec.Freed(a));
        AddFrees(b, rec);
    }
    Same(ctx, blobs[0], blobs[1], "Create", 0);
}

// Slot 11 (0x4360a0 on the original side): the values freed, the block by bit 0; returns this.
DIFF_TEST(EdithObjectTypeAttribute_DeletingDestructor, 0x4360a0)
{
    using Fn = Attr *(__thiscall *)(Attr *, uint32_t);
    const unsigned slot = shape::SlotOf(Attr::kVTable, kSlots, 0x4360a0);
    if (slot != 11) ctx.Fail("0x4360a0 is in slot %u", slot);
    gEv.reserve(64);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 3);
            const uint32_t flags = seed % 4 == 0 ? 0 : seed % 4 == 1 ? 1 : (r() & ~1u) | (seed % 4 == 3 ? 1 : 0);
            Attr *a = NewAttr(ctx, side);
            Lay(a, r);
            std::memcpy(gCopy, SideVt(side), sizeof(gCopy));
            shape::VTableAt(a, 0) = gCopy;
            gEv.clear();
            Blob &b = blobs[side];
            difftest::FreeRecorder rec;
            Attr *res = reinterpret_cast<Fn>(SideVt(side)[slot])(a, flags);
            rec.Stop();
            const bool freed = rec.Freed(a);
            b.insert(b.end(), {uint32_t(res == a), uint32_t(freed)});
            AddFrees(b, rec);
            if (!freed) {
                // The destructor leaves the vector empty (begin, end and capacity null) and a vtable of the class's own.
                // Narrowing (a demand beyond what the game relies on): the vtable word left in the destroyed object is not
                // compared. The original stores the class's vtable on entry; our defaulted destructor (nothing virtual runs
                // in it) leaves the word as it was. Nothing reads a destroyed attribute (its direct caller, Release, passes 1 and frees it).
                b.insert(b.end(), {shape::Word(a, 0xc), shape::Word(a, 0x10), shape::Word(a, 0x14), a->mRefCount, a->mId});
                ::operator delete(a, Attr::kSize);
            }
            b.insert(b.end(), gEv.begin(), gEv.end());
        }
        if (!Same(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
}

// Slots 0-10 through both tables, each on the side's own object with the logging copy.
DIFF_TEST(EdithObjectTypeAttribute_Slots, 0x436210)
{
    struct Case {
        unsigned slot;
        uint32_t rva; // the body the game's table holds (checked)
    };
    const Case cases[] = {{0, 0x436250}, {1, 0x148fb0}, {2, 0x436280}, {3, 0x436220}, {4, 0x436210}, {5, 0x4361e0},
                          {6, 0x46390},  {7, 0x145770}, {8, 0x4362a0}, {9, 0x14a260}, {10, 0x436110}};
    static const uint32_t iids[] = {0, 1, 2, Attr::kInterfaceId, Attr::kInterfaceId - 1, Attr::kInterfaceId + 1,
                                    Attr::kClassId, 0xffffffffu};
    gEv.reserve(64);
    uint32_t seed = 0;
    for (const Case &c : cases) {
        if (GameVt()[c.slot] != GameAddress<void>(c.rva)) ctx.Fail("slot %u does not hold %x", c.slot, c.rva);
        for (uint32_t k = 0; k < 160; ++k, ++seed) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r(seed * 2654435761u + 11);
                Attr *a = NewAttr(ctx, side);
                Lay(a, r);
                std::memcpy(gCopy, SideVt(side), sizeof(gCopy));
                gCopy[1] = reinterpret_cast<void *>(&LogAddRef);
                gCopy[11] = reinterpret_cast<void *>(&LogDelete);
                shape::VTableAt(a, 0) = gCopy;
                void *const fn = SideVt(side)[c.slot];
                const uint32_t count = uint32_t(a->mValues.size());
                const uint32_t value = r() % 4 ? r() : r() % 0x20;
                const int32_t index = PickIndex(r, count);
                const uint32_t iid = iids[r() % std::size(iids)];
                const uint32_t newCount = r() % 6 == 0 ? 0x800 + r() % 8 : r() % 10;
                void *out = reinterpret_cast<void *>(0x5e5e5e5e);
                gEv.clear();
                Blob &b = blobs[side];
                uint32_t res = 0;
                difftest::FreeRecorder rec;
                switch (c.slot) {
                case 0:
                    res = reinterpret_cast<bool(__thiscall *)(Attr *, uint32_t, void **)>(fn)(a, iid, &out);
                    break;
                case 3: res = reinterpret_cast<bool(__thiscall *)(Attr *, uint32_t, uint32_t)>(fn)(a, value, newCount); break;
                case 5: res = reinterpret_cast<uint16_t(__thiscall *)(Attr *, int32_t)>(fn)(a, index); break;
                case 7: res = uint32_t(reinterpret_cast<uint16_t *(__thiscall *)(Attr *)>(fn)(a) == a->mValues.data()); break;
                case 8:
                    // No result (the original's al is left over).
                    reinterpret_cast<void(__thiscall *)(Attr *, int32_t, uint16_t)>(fn)(a, index, uint16_t(value));
                    break;
                case 9: reinterpret_cast<void(__thiscall *)(Attr *, uint32_t)>(fn)(a, value); break;
                case 10: reinterpret_cast<void(__thiscall *)(Attr *)>(fn)(a); break;
                default: res = reinterpret_cast<uint32_t(__thiscall *)(Attr *)>(fn)(a); break;
                }
                rec.Stop();
                if (c.slot == 0 || c.slot == 3) res &= 0xff;
                b.push_back(res);
                b.push_back(out == a ? 0xa000 : shape::P(out));
                // Never freed here (slot 11 is the logging fake); checked so a direct delete cannot read freed memory.
                const bool freed = rec.Freed(a);
                b.push_back(freed);
                if (!freed) Capture(b, a);
                AddFrees(b, rec);
                b.insert(b.end(), gEv.begin(), gEv.end());
                if (!freed) FreeAttr(a);
            }
            if (!Same(ctx, blobs[0], blobs[1], "Slots", seed)) return;
        }
    }
}
