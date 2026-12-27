// Differential tests for cEdithObjectFunction (src/ts/cEdithObjectFunction.h): the deleting destructor and every slot through
// both vtables.
//
// The class has no creator of its own (the table holds its entries by value), so both sides build the object by hand: the
// original side is a 12-byte block carrying a copy of the game's vtable 0xdc4b44 and the three fields laid from a seed; ours
// is a cEdithObjectFunction carrying a copy of our vtable. Every function is called through its side's table, in the slot
// where the game's holds it (SlotOf). The copies' slot 1 (AddRef, reached by QueryInterface) and slot 11 (the deleting
// destructor, reached by Release) are logging fakes, so a self-call that skips the vtable shows as a missing event; the
// "other" object of CopyFrom answers slots 6 and 8 with logging fakes for the same reason. Compared: result, fields, the
// vtable word as a code, the event log, the stream log and the sizes of the blocks freed.
// The entry constructor 0x4379e0 runs inside every test that builds entries (the table's Read and GetFunction growth).
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "shape.h"
#include "stream_script_fakes.h"
#include "ts/cEdithObjectFunction.h"

#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <new>
#include <random>
#include <vector>

namespace {
using Fn = cEdithObjectFunction;
using Blob = std::vector<uint32_t>;
constexpr unsigned kSlots = 12;

Blob gEv;
void Ev(std::initializer_list<uint32_t> items)
{
    difftest::NotCounted quiet;
    gEv.insert(gEv.end(), items);
}
enum : uint32_t { evAddRef = 0xad00, evDelete, evGetTree, evGetFalse };

void *const *OurVt()
{
    static void *const *vt = nullptr;
    if (!vt) {
        Fn probe;
        vt = shape::VTableAt(&probe, 0);
    }
    return vt;
}
void *const *GameVt() { return shape::GameVTable(Fn::kVTable); }
void *const *SideVt(int side) { return side ? OurVt() : GameVt(); }

void *gCopy[kSlots];
void *gOtherCopy[kSlots];

uint32_t __fastcall LogAddRef(Fn *a, void *)
{
    Ev({evAddRef});
    return ++a->mRefCount;
}
Fn *__fastcall LogDelete(Fn *a, void *, uint32_t flags)
{
    Ev({evDelete, flags});
    return a;
}
int16_t __fastcall LogGetTree(Fn *a, void *)
{
    Ev({evGetTree});
    return a->mTreeId;
}
int16_t __fastcall LogGetFalse(Fn *a, void *)
{
    Ev({evGetFalse});
    return a->mFalseTreeId;
}

// A function object of the side: an uninitialised block the side's constructor would have filled, so the test lays every
// field itself.
Fn *NewFn(int side)
{
    void *block = ::operator new(Fn::kSize);
    std::memset(block, 0x5a, Fn::kSize);
    if (side) ::new (block) Fn;
    else shape::VTableAt(block, 0) = const_cast<void **>(GameVt());
    return static_cast<Fn *>(block);
}
void FreeFn(Fn *a)
{
    ::operator delete(a, Fn::kSize);
}

uint32_t VtCode(const Fn *a)
{
    const uint32_t w = shape::Word(a, 0);
    if (w == shape::P(GameVt()) || w == shape::P(OurVt())) return 0x7d00;
    if (w == shape::P(gCopy)) return 0x7d01;
    if (w == shape::P(gOtherCopy)) return 0x7d02;
    return w;
}

void Lay(Fn *a, std::mt19937 &r)
{
    static const uint32_t refs[] = {0, 1, 2, 3, 0xffffffffu, 0x80000000u};
    a->mRefCount = r() % 3 ? refs[r() % 6] : r();
    a->mTreeId = int16_t(r() % 3 ? r() % 40 : r());
    a->mFalseTreeId = int16_t(r() % 3 ? r() % 40 : r());
}

void Capture(Blob &b, const Fn *a)
{
    b.insert(b.end(), {0xf0f0, VtCode(a), a->mRefCount, uint32_t(uint16_t(a->mTreeId)), uint32_t(uint16_t(a->mFalseTreeId))});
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
} // namespace

// Slot 11 (0x437ad0 on the original side): returns this; the block is freed when bit 0 of the flags is set.
DIFF_TEST(EdithObjectFunction_DeletingDestructor, 0x437ad0)
{
    using Slot = Fn *(__thiscall *)(Fn *, uint32_t);
    const unsigned slot = shape::SlotOf(Fn::kVTable, kSlots, 0x437ad0);
    if (slot != 11) ctx.Fail("0x437ad0 is in slot %u", slot);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 3);
            const uint32_t flags = seed % 4 == 0 ? 0 : seed % 4 == 1 ? 1 : (r() & ~1u) | (seed % 4 == 3 ? 1 : 0);
            Fn *a = NewFn(side);
            Lay(a, r);
            Blob &b = blobs[side];
            difftest::FreeRecorder rec;
            Fn *res = reinterpret_cast<Slot>(SideVt(side)[slot])(a, flags);
            rec.Stop();
            const bool freed = rec.Freed(a);
            b.insert(b.end(), {uint32_t(res == a), uint32_t(freed)});
            AddFrees(b, rec);
            // Narrowing (a demand beyond what the game relies on): the fields and the vtable word of a destroyed object left
            // in place are not compared; nothing reads a destroyed function, and its direct caller (Release) frees it.
            if (!freed) FreeFn(a);
        }
        if (!Same(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
}

// Slots 0-10 through both tables, each on the side's own object with the logging copy.
DIFF_TEST(EdithObjectFunction_Slots, 0x437dc0)
{
    struct Case {
        unsigned slot;
        uint32_t rva; // the body the game's table holds (checked)
    };
    const Case cases[] = {{0, 0x437dc0}, {1, 0x148fb0}, {2, 0x436280}, {3, 0x437fd0}, {4, 0x437e60}, {5, 0x6c6b0},
                          {6, 0x432e30}, {7, 0x4351b0}, {8, 0x4328e0}, {9, 0x4350e0}, {10, 0x437b70}};
    static const uint32_t iids[] = {0, 1, 2, Fn::kIid, Fn::kIid - 1, Fn::kIid + 1, Fn::kClassIid, 0xffffffffu};
    gEv.reserve(64);
    uint32_t seed = 0;
    for (const Case &c : cases) {
        if (GameVt()[c.slot] != GameAddress<void>(c.rva)) ctx.Fail("slot %u does not hold %x", c.slot, c.rva);
        for (uint32_t k = 0; k < 160; ++k, ++seed) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r(seed * 2654435761u + 11);
                Fn *a = NewFn(side);
                Lay(a, r);
                std::memcpy(gCopy, SideVt(side), sizeof(gCopy));
                gCopy[1] = reinterpret_cast<void *>(&LogAddRef);
                gCopy[11] = reinterpret_cast<void *>(&LogDelete);
                shape::VTableAt(a, 0) = gCopy;
                void *const fn = SideVt(side)[c.slot];
                // The object CopyFrom reads: its own fields, the getters (slots 6, 8) logging.
                Fn *other = NewFn(side);
                Lay(other, r);
                std::memcpy(gOtherCopy, SideVt(side), sizeof(gOtherCopy));
                gOtherCopy[6] = reinterpret_cast<void *>(&LogGetTree);
                gOtherCopy[8] = reinterpret_cast<void *>(&LogGetFalse);
                shape::VTableAt(other, 0) = gOtherCopy;
                const int16_t id = int16_t(r() % 3 ? r() % 40 : r());
                const uint32_t iid = iids[r() % std::size(iids)];
                void *out = reinterpret_cast<void *>(0x5e5e5e5e);
                streamfx::OutStream os;
                streamfx::InStream is;
                os.errorAnswer = is.errorAnswer = uint8_t(r() % 3 == 0 ? 1 : r() % 7 == 0 ? 0x80 : 0);
                is.script = {r(), r()};
                gEv.clear();
                Blob &b = blobs[side];
                uint32_t res = 0;
                difftest::FreeRecorder rec;
                switch (c.slot) {
                case 0: res = reinterpret_cast<bool(__thiscall *)(Fn *, uint32_t, void **)>(fn)(a, iid, &out); break;
                case 3: res = reinterpret_cast<bool(__thiscall *)(Fn *, ifaces::cIGZOStream *)>(fn)(a, &os); break;
                case 4: res = reinterpret_cast<bool(__thiscall *)(Fn *, ifaces::cIGZIStream *)>(fn)(a, &is); break;
                case 7: reinterpret_cast<void(__thiscall *)(Fn *, int16_t)>(fn)(a, id); break;
                case 9: reinterpret_cast<void(__thiscall *)(Fn *, int16_t)>(fn)(a, id); break;
                case 10: reinterpret_cast<void(__thiscall *)(Fn *, Fn *)>(fn)(a, other); break;
                case 6:
                case 8: res = uint16_t(reinterpret_cast<int16_t(__thiscall *)(Fn *)>(fn)(a)); break;
                default: res = reinterpret_cast<uint32_t(__thiscall *)(Fn *)>(fn)(a); break;
                }
                rec.Stop();
                if (c.slot == 0 || c.slot == 3 || c.slot == 4) res &= 0xff;
                b.push_back(res);
                b.push_back(out == a ? 0xa000 : shape::P(out));
                const bool freed = rec.Freed(a);
                b.push_back(freed);
                Capture(b, other);
                if (!freed) Capture(b, a);
                AddFrees(b, rec);
                b.insert(b.end(), gEv.begin(), gEv.end());
                b.push_back(0x57e0);
                b.insert(b.end(), os.log.begin(), os.log.end());
                b.push_back(0x57e1);
                b.insert(b.end(), is.log.begin(), is.log.end());
                FreeFn(other);
                if (!freed) FreeFn(a);
            }
            if (!Same(ctx, blobs[0], blobs[1], "Slots", seed)) return;
        }
    }
}
