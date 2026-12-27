// Differential tests for cEdithObjectFunctionTable (src/ts/cEdithObjectFunctionTable.h): Create, the deleting destructor and
// every slot of both faces through both vtables.
//
// The original side is a table from the original factory 0x437bc0 carrying copies of the game's vtables 0xdc4b78 (+0) and
// 0xdc4bac (+4); ours is one from our Create carrying copies of our two tables (docs/standalone-shape.md, "Tests"). Every
// function is called through its side's pristine table, in the slot where the game's holds it (SlotOf). The copies' AddRef
// slots (reached by QueryInterface) and the +4 face's deleting destructor (reached by Release) are logging fakes, so a
// self-call that skips the vtable shows as a missing event. Entries are laid from a seed by the same std::vector code on both
// sides (same STL) and carry the side's own element vtable. Compared: the result, the out word, the refcount, key, count,
// capacity, every entry (vtable as a code, refcount, both ids), the event log, the stream logs and the sizes of the blocks
// freed. Only vtable words are normalised.
//
// In-class vector helpers (replaced by std::vector, trapped with the Create hook, exercised by Read, CopyFrom and GetFunction
// growth in the Slots test): 0x437760 reserve, 0x4377b0 grow-insert, 0x437890 relocate, 0x4378e0 fill with copies, 0x437920 fill
// with defaults, 0x437950 destroy, 0x438120 move range, 0x4381b0 insert range.
// Narrowings (demands beyond what the game relies on, docs/verification.md): the sub-word returns (a bool in al, a 16-bit id
// in ax) are compared in their low 8 or 16 bits; allocation failure is not injected, so the null return of Create is not
// exercised.
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "shape.h"
#include "stream_script_fakes.h"
#include "ts/cEdithObjectFunctionTable.h"

#include <windows.h>

#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <random>
#include <vector>

namespace {
using Table = cEdithObjectFunctionTable;
using Elem = cEdithObjectFunction;
using Blob = std::vector<uint32_t>;
constexpr unsigned kSlots = 12;
constexpr unsigned kPersistSlots = 13;

Blob gEv;
void Ev(std::initializer_list<uint32_t> items)
{
    difftest::NotCounted quiet;
    gEv.insert(gEv.end(), items);
}
enum : uint32_t { evAddRef = 0xad00, evDelete };

struct Tables {
    void *const *main;
    void *const *persist;
    void *const *elem;
};
const Tables &Ours()
{
    static Tables t{};
    static bool done = false;
    if (!done) {
        Table *probe = Table::Create();
        t.main = shape::VTableAt(probe, 0);
        t.persist = shape::VTableAt(probe, 4);
        t.elem = shape::VTableAt(&probe->mFunctions.emplace_back(), 0);
        delete probe;
        done = true;
    }
    return t;
}
Tables Game() { return {shape::GameVTable(Table::kVTable), shape::GameVTable(Table::kPersistVTable), shape::GameVTable(Elem::kVTable)}; }
Tables SideTables(int side) { return side ? Ours() : Game(); }

void *gCopy[kSlots];
void *gPersistCopy[kPersistSlots];

uint32_t __fastcall LogAddRef(Table *t, void *)
{
    Ev({evAddRef, 0});
    return ++t->mRefCount;
}
uint32_t __fastcall LogAddRefPersist(char *p, void *)
{
    Ev({evAddRef, 4});
    return ++reinterpret_cast<Table *>(p - 4)->mRefCount;
}
void *__fastcall LogDelete(char *p, void *, uint32_t flags)
{
    Ev({evDelete, flags});
    return p;
}

Table *NewTable(difftest::Context &ctx, int side)
{
    return side ? Table::Create() : ctx.Original<Table *(__cdecl *)()>(0x437bc0)();
}
// Frees a table (entries and block) without going through either side's code under test.
void FreeTable(Table *t)
{
    shape::VTableAt(t, 0) = const_cast<void **>(Ours().main);
    shape::VTableAt(t, 4) = const_cast<void **>(Ours().persist);
    delete t;
}

uint32_t VtCode(uint32_t w)
{
    if (w == shape::P(Game().main) || w == shape::P(Ours().main)) return 0x7d00;
    if (w == shape::P(Game().persist) || w == shape::P(Ours().persist)) return 0x7d04;
    if (w == shape::P(Game().elem) || w == shape::P(Ours().elem)) return 0x7d0e;
    if (w == shape::P(gCopy)) return 0x7d01;
    if (w == shape::P(gPersistCopy)) return 0x7d05;
    return w;
}

// Seeded fields: refcount (Release boundaries), key, 0-40 entries (past the capacity of 0x20 at times) with ids and counts,
// the vector shrunk or with spare capacity.
void Lay(Table *t, int side, std::mt19937 &r)
{
    static const uint32_t refs[] = {0, 1, 2, 3, 0xffffffffu, 0x80000000u};
    t->mRefCount = r() % 3 ? refs[r() % 6] : r();
    for (uint32_t off = 8; off < 0x18; off += 4) *reinterpret_cast<uint32_t *>(reinterpret_cast<char *>(t) + off) = r();
    const unsigned pick = r() % 8;
    const unsigned n = pick == 0 ? 0 : pick == 1 ? 0x20 + r() % 6 : r() % 12;
    t->mFunctions.clear();
    if (r() % 3 == 0) {
        t->mFunctions.shrink_to_fit();
        t->mFunctions.reserve(n + 1 + r() % 4);
    }
    for (unsigned i = 0; i < n; ++i) {
        Elem &e = t->mFunctions.emplace_back();
        e.mRefCount = r() % 3 ? 0 : r();
        e.mTreeId = int16_t(r() % 3 ? r() % 40 : r());
        e.mFalseTreeId = int16_t(r() % 3 ? r() % 40 : r());
        if (!side) shape::VTableAt(&e, 0) = const_cast<void **>(Game().elem);
    }
}

void Capture(Blob &b, const Table *t)
{
    b.insert(b.end(), {0x7ab1, VtCode(shape::Word(t, 0)), VtCode(shape::Word(t, 4)), t->mRefCount});
    for (uint32_t off = 8; off < 0x18; off += 4) b.push_back(shape::Word(t, off));
    b.insert(b.end(), {uint32_t(t->mFunctions.size()), uint32_t(t->mFunctions.capacity()), uint32_t(t->mFunctions.data() == nullptr)});
    for (const Elem &e : t->mFunctions)
        b.insert(b.end(), {VtCode(shape::Word(&e, 0)), e.mRefCount, uint32_t(uint16_t(e.mTreeId)), uint32_t(uint16_t(e.mFalseTreeId))});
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

int32_t PickIndex(std::mt19937 &r, uint32_t count)
{
    switch (r() % 7) {
    case 0: return -1;
    case 1: return 0;
    case 2: return int32_t(count) - 1;
    case 3: return int32_t(count);
    case 4: return int32_t(count) + 1;
    case 5: return int32_t(r() % 0x40);
    default: return count ? int32_t(r() % count) : 0;
    }
}

// The two logging copies on the table of the side.
void Dress(Table *t, int side)
{
    const Tables s = SideTables(side);
    std::memcpy(gCopy, s.main, sizeof(gCopy));
    std::memcpy(gPersistCopy, s.persist, sizeof(gPersistCopy));
    gCopy[1] = reinterpret_cast<void *>(&LogAddRef);
    gPersistCopy[1] = reinterpret_cast<void *>(&LogAddRefPersist);
    gPersistCopy[12] = reinterpret_cast<void *>(&LogDelete);
    shape::VTableAt(t, 0) = gCopy;
    shape::VTableAt(t, 4) = gPersistCopy;
}
} // namespace

DIFF_TEST(EdithObjectFunctionTable_Create, 0x437bc0)
{
    Ours(); // learnt (one Create and delete) before any recorder runs
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        // The heap's free blocks of the object's size are filled first, so a field the constructor skips shows.
        {
            void *junk[32];
            for (void *&p : junk) {
                p = std::malloc(Table::kSize);
                if (p) std::memset(p, 0x5a, Table::kSize);
            }
            for (void *p : junk) std::free(p);
        }
        Table *t = NewTable(ctx, side);
        Blob &b = blobs[side];
        b.push_back(t != nullptr);
        if (!t) continue;
        Capture(b, t);
        b.push_back(uint32_t(HeapSize(GetProcessHeap(), 0, t)) >= Table::kSize);
        // The reserved block: 0x20 entries of 12 bytes.
        b.push_back(uint32_t(HeapSize(GetProcessHeap(), 0, t->mFunctions.data())) >= Table::kInitialCapacity * sizeof(Elem));
        difftest::FreeRecorder rec;
        FreeTable(t);
        rec.Stop();
        b.push_back(rec.Freed(t));
        AddFrees(b, rec);
    }
    Same(ctx, blobs[0], blobs[1], "Create", 0);
}

// +4 slot 12 (0x437b00 on the original side): the entries destroyed, the block freed by bit 0; returns this.
DIFF_TEST(EdithObjectFunctionTable_DeletingDestructor, 0x437b00)
{
    using Slot = void *(__thiscall *)(void *, uint32_t);
    const unsigned slot = shape::SlotOf(Table::kPersistVTable, kPersistSlots, 0x437ac8);
    Ours(); // learnt before any recorder runs
    if (slot != 12) ctx.Fail("0x437ac8 (the adjustor to 0x437b00) is in slot %u", slot);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 3);
            const uint32_t flags = seed % 4 == 0 ? 0 : seed % 4 == 1 ? 1 : (r() & ~1u) | (seed % 4 == 3 ? 1 : 0);
            Table *t = NewTable(ctx, side);
            Lay(t, side, r);
            Blob &b = blobs[side];
            difftest::FreeRecorder rec;
            void *res = reinterpret_cast<Slot>(SideTables(side).persist[slot])(reinterpret_cast<char *>(t) + 4, flags);
            rec.Stop();
            const bool freed = rec.Freed(t);
            b.insert(b.end(), {uint32_t(res == reinterpret_cast<char *>(t) + 4), uint32_t(freed)});
            AddFrees(b, rec);
            if (!freed) {
                // Narrowing (a demand beyond the game): the vtable words of a destroyed, unfreed table are not compared;
                // nothing reads a destroyed table (its direct caller, Release, passes 1 and frees it).
                b.insert(b.end(), {t->mRefCount, uint32_t(t->mFunctions.data() == nullptr), uint32_t(t->mFunctions.size())});
                ::operator delete(t, Table::kSize);
            }
        }
        if (!Same(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
}

// The +0 face, slots 0-11.
DIFF_TEST(EdithObjectFunctionTable_Slots, 0x437df0)
{
    struct Case {
        unsigned slot;
        uint32_t rva; // the body the game's table holds (checked)
    };
    const Case cases[] = {{0, 0x437df0}, {1, 0x165e30}, {2, 0x437f80}, {3, 0x438010}, {4, 0x437ea0}, {5, 0x437c80},
                          {6, 0x300a0},  {7, 0x437ba0}, {8, 0x437d80}, {9, 0x437c90}, {10, 0x437a00}, {11, 0x437cd0}};
    static const uint32_t iids[] = {0, 1, 2, Table::kClassId, Table::kClassId - 1, Table::kClassId + 1,
                                    Table::kSerializableIid, cTSPersistResourceImpl::kIidPersistResource, 0xffffffffu};
    gEv.reserve(64);
    uint32_t seed = 0;
    for (const Case &c : cases) {
        if (Game().main[c.slot] != GameAddress<void>(c.rva)) ctx.Fail("slot %u does not hold %x", c.slot, c.rva);
        for (uint32_t k = 0; k < 160; ++k, ++seed) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r(seed * 2654435761u + 11);
                Table *t = NewTable(ctx, side);
                Lay(t, side, r);
                Table *other = NewTable(ctx, side);
                Lay(other, side, r);
                Dress(t, side);
                void *const fn = SideTables(side).main[c.slot];
                const int32_t index = PickIndex(r, uint32_t(t->mFunctions.size()));
                const uint32_t iid = iids[r() % std::size(iids)];
                void *out = reinterpret_cast<void *>(0x5e5e5e5e);
                streamfx::OutStream os;
                streamfx::InStream is;
                os.errorAnswer = is.errorAnswer = uint8_t(r() % 3 == 0 ? 1 : r() % 7 == 0 ? 0x80 : 0);
                // The reader: three header words, the count (0-8, at times past the table's capacity), two ids an entry.
                const uint32_t count = r() % 5 == 0 ? 0x18 + r() % 0x10 : r() % 9;
                is.script = {r(), r(), r(), count};
                for (uint32_t i = 0; i < 2 * count; ++i) is.script.push_back(r());
                gEv.clear();
                Blob &b = blobs[side];
                uint32_t res = 0;
                void *ptrRes = nullptr;
                difftest::FreeRecorder rec;
                switch (c.slot) {
                case 0: res = reinterpret_cast<bool(__thiscall *)(Table *, uint32_t, void **)>(fn)(t, iid, &out); break;
                case 3: res = reinterpret_cast<bool(__thiscall *)(Table *, ifaces::cIGZOStream *)>(fn)(t, &os); break;
                case 4: res = reinterpret_cast<bool(__thiscall *)(Table *, ifaces::cIGZIStream *)>(fn)(t, &is); break;
                case 6: reinterpret_cast<void(__thiscall *)(Table *, void *)>(fn)(t, nullptr); break;
                case 8:
                case 9:
                    // Narrowing (a demand beyond the game): only the low 16 bits are compared. The original returns the
                    // 16-bit id in ax and leaves the vtable word it loaded in the upper half of eax; ours is the id.
                    res = reinterpret_cast<uint32_t(__thiscall *)(Table *, int32_t)>(fn)(t, index) & 0xffff;
                    break;
                case 10: reinterpret_cast<void(__thiscall *)(Table *, Table *)>(fn)(t, other); break;
                case 11:
                    ptrRes = reinterpret_cast<void *(__thiscall *)(Table *, int32_t)>(fn)(t, index);
                    res = ptrRes == nullptr ? 0xffffffffu : uint32_t(reinterpret_cast<char *>(ptrRes) - reinterpret_cast<char *>(t->mFunctions.data()));
                    break;
                default: res = reinterpret_cast<uint32_t(__thiscall *)(Table *)>(fn)(t); break;
                }
                rec.Stop();
                if (c.slot == 0 || c.slot == 3 || c.slot == 4) res &= 0xff;
                b.push_back(res);
                b.push_back(out == t ? 0xa000 : out == reinterpret_cast<char *>(t) + 4 ? 0xa004 : shape::P(out));
                const bool freed = rec.Freed(t);
                b.push_back(freed);
                if (!freed) Capture(b, t);
                Capture(b, other);
                AddFrees(b, rec);
                b.insert(b.end(), gEv.begin(), gEv.end());
                b.push_back(0x57e0);
                b.insert(b.end(), os.log.begin(), os.log.end());
                b.push_back(0x57e1);
                b.insert(b.end(), is.log.begin(), is.log.end());
                FreeTable(other);
                if (!freed) FreeTable(t);
            }
            if (!Same(ctx, blobs[0], blobs[1], "Slots", seed)) return;
        }
    }
}

// The +4 face (cTSPersistResourceImpl), slots 0-11, with `this` the +4 address.
DIFF_TEST(EdithObjectFunctionTable_PersistSlots, 0x437d70)
{
    struct Case {
        unsigned slot;
        uint32_t rva;
    };
    const Case cases[] = {{0, 0x437e26}, {1, 0x165e38}, {2, 0x437f9b}, {3, 0x437d70}, {4, 0x437fb0}, {5, 0x147a30}, {6, 0x46390}, {7, 0x145770},
                          {8, 0x437fc0}, {9, 0x1eefc0}, {10, 0x1eeb70}, {11, 0x149d00}};
    gEv.reserve(64);
    uint32_t seed = 0;
    for (const Case &c : cases) {
        if (Game().persist[c.slot] != GameAddress<void>(c.rva)) ctx.Fail("+4 slot %u does not hold %x", c.slot, c.rva);
        for (uint32_t k = 0; k < 120; ++k, ++seed) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r(seed * 2654435761u + 17);
                Table *t = NewTable(ctx, side);
                Lay(t, side, r);
                Dress(t, side);
                void *const fn = SideTables(side).persist[c.slot];
                char *const self = reinterpret_cast<char *>(t) + 4;
                cGZPersistResourceKey key{r(), r(), r(), r()};
                const uint32_t value = r();
                gEv.clear();
                Blob &b = blobs[side];
                uint32_t res = 0;
                void *out = reinterpret_cast<void *>(0x5e5e5e5e);
                difftest::FreeRecorder rec;
                const uint32_t iid = r() % 3 ? (r() % 2 ? 1u : cTSPersistResourceImpl::kIidPersistResource) : r() % 2 ? Table::kClassId : r();
                switch (c.slot) {
                case 0: res = reinterpret_cast<bool(__thiscall *)(char *, uint32_t, void **)>(fn)(self, iid, &out) & 0xff; break;
                case 3: {
                    cGZPersistResourceKey got{0x11111111, 0x22222222, 0x33333333, 0x44444444};
                    reinterpret_cast<void(__thiscall *)(char *, cGZPersistResourceKey *)>(fn)(self, &got);
                    b.insert(b.end(), {got.type, got.group, got.instance, got.resource});
                    break;
                }
                case 4:
                    res = reinterpret_cast<bool(__thiscall *)(char *, const cGZPersistResourceKey *)>(fn)(self, &key) & 0xff;
                    break;
                case 8:
                case 9:
                case 10: res = reinterpret_cast<bool(__thiscall *)(char *, uint32_t)>(fn)(self, value) & 0xff; break;
                default: res = reinterpret_cast<uint32_t(__thiscall *)(char *)>(fn)(self); break;
                }
                rec.Stop();
                if (c.slot == 0) res &= 0xff;
                b.push_back(res);
                b.push_back(out == t ? 0xa000 : out == self ? 0xa004 : shape::P(out));
                const bool freed = rec.Freed(t);
                b.push_back(freed);
                if (!freed) Capture(b, t);
                AddFrees(b, rec);
                b.insert(b.end(), gEv.begin(), gEv.end());
                if (!freed) FreeTable(t);
            }
            if (!Same(ctx, blobs[0], blobs[1], "PersistSlots", seed)) return;
        }
    }
}
