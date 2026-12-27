// Differential tests for cTSBehaviorConstants (src/simantics/cTSBehaviorConstants.h): Create, the deleting destructor and
// every slot of both faces through both vtables.
//
// The original side is a BCON from the original factory 0x469ef0 carrying copies of the game's vtables 0xdc90f4 (+0) and
// 0xdc9138 (+4); ours is one from our Create carrying copies of our two tables (docs/standalone-shape.md, "Tests"). Every
// function is called through its side's pristine table, in the slot where the game's holds it (SlotOf). The copies' AddRef
// slots (reached by QueryInterface) and deleting destructor (reached by Release) are logging fakes, so a self-call that
// skips the vtable shows as a missing event. The constants are laid from a seed by the same std::map code on both sides
// (same STL; the node layout is the original's). Compared: the result, the out word, the refcount, key, flag, name (text and
// refcount), the constants in order, the event log, the stream logs and the sizes of the blocks freed. Only vtable words are
// normalised.
//
// In-class std::map node insert 0x469480 (replaced by std::map, trapped with the Create hook): exercised by Read and
// SetConstant in the Slots test.
// Narrowings (demands beyond what the game relies on, docs/verification.md): Read is given names that end inside the 0x40-byte
// field (the original ran an unbounded strlen over an uninitialised buffer otherwise) and counts below 0x70; allocation failure is not injected, so the null return of Create is not exercised; the sub-word
// returns (a bool in al, a 16-bit value in ax) are compared in their low 8 or 16 bits.
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "shape.h"
#include "stream_script_fakes.h"
#include "simantics/cTSBehaviorConstants.h"

#include <windows.h>

#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace {
using Bcon = cTSBehaviorConstants;
using Blob = std::vector<uint32_t>;
constexpr unsigned kSlots = 16;
constexpr unsigned kPersistSlots = 12;
constexpr uint32_t kNameOffset = 0x28;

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
    const void *name;
};
const Tables &Ours()
{
    static Tables t{};
    static bool done = false;
    if (!done) {
        Bcon *probe = Bcon::Create();
        t.main = shape::VTableAt(probe, 0);
        t.persist = shape::VTableAt(probe, 4);
        const void *nameTable = nullptr;
        std::memcpy(&nameTable, reinterpret_cast<const char *>(probe) + kNameOffset, sizeof nameTable);
        t.name = nameTable;
        delete probe;
        done = true;
    }
    return t;
}
Tables Game() { return {shape::GameVTable(Bcon::kVTable), shape::GameVTable(Bcon::kPersistVTable), cRZString::GameVTable()}; }
Tables SideTables(int side) { return side ? Ours() : Game(); }

void *gCopy[kSlots];
void *gPersistCopy[kPersistSlots];

uint32_t __fastcall LogAddRef(Bcon *t, void *)
{
    Ev({evAddRef, 0});
    return ++t->mRefCount;
}
uint32_t __fastcall LogAddRefPersist(char *p, void *)
{
    Ev({evAddRef, 4});
    return ++reinterpret_cast<Bcon *>(p - 4)->mRefCount;
}
void *__fastcall LogDelete(char *p, void *, uint32_t flags)
{
    Ev({evDelete, flags});
    return p;
}

Bcon *NewBcon(difftest::Context &ctx, int side)
{
    return side ? Bcon::Create() : ctx.Original<Bcon *(__cdecl *)()>(0x469ef0)();
}
// Frees an object (constants, name and block) without going through either side's code under test.
void FreeBcon(Bcon *t)
{
    shape::VTableAt(t, 0) = const_cast<void **>(Ours().main);
    shape::VTableAt(t, 4) = const_cast<void **>(Ours().persist);
    delete t;
}

uint32_t VtCode(uint32_t w)
{
    if (w == shape::P(Game().main) || w == shape::P(Ours().main)) return 0x7d00;
    if (w == shape::P(Game().persist) || w == shape::P(Ours().persist)) return 0x7d04;
    if (w == shape::P(Game().name) || w == shape::P(Ours().name)) return 0x7d0e;
    if (w == shape::P(gCopy)) return 0x7d01;
    if (w == shape::P(gPersistCopy)) return 0x7d05;
    return w;
}

std::string Text(std::mt19937 &r, unsigned maxLength)
{
    std::string s(r() % (maxLength + 1), '\0');
    for (char &c : s) c = char('a' + r() % 26);
    return s;
}

// Seeded fields: refcount (Release boundaries), key, flag byte, 0-12 constants with gaps (some past the count), a name
// of 0-70 characters (short, heap-held, past the 0x40-byte field).
void Lay(Bcon *t, std::mt19937 &r)
{
    static const uint32_t refs[] = {0, 1, 2, 3, 0xffffffffu, 0x80000000u};
    static const uint8_t flags[] = {0, 1, 2, 0x80, 0xff};
    t->mRefCount = r() % 3 ? refs[r() % 6] : r();
    t->mKey = {r() % 3 ? Bcon::kType : r(), r(), r(), r()};
    t->mFlag = r() % 3 ? flags[r() % 5] : uint8_t(r());
    t->mConstants.clear();
    const unsigned n = r() % 4 == 0 ? 0 : r() % 12;
    for (unsigned i = 0; i < n; ++i) {
        const int32_t key = r() % 4 ? int32_t(i) + (r() % 3 == 0) : int32_t(r() % 40) - 3;
        t->mConstants[key] = int16_t(r());
    }
    const unsigned nameKind = r() % 4;
    t->mName.mString = Text(r, nameKind == 0 ? 70 : nameKind == 1 ? 15 : 40);
    t->mName.mRefCount = r() % 3 ? 0 : r();
}

void CaptureText(Blob &b, const cRZString &s)
{
    b.insert(b.end(), {VtCode(shape::Word(&s, 0)), s.mRefCount, uint32_t(s.mString.size())});
    for (char c : s.mString) b.push_back(uint8_t(c));
}

void Capture(Blob &b, const Bcon *t)
{
    b.insert(b.end(), {0x7ab1, VtCode(shape::Word(t, 0)), VtCode(shape::Word(t, 4)), t->mRefCount});
    for (uint32_t off = 0xc; off < 0x1c; off += 4) b.push_back(shape::Word(t, off));
    b.push_back(t->mFlag);
    b.push_back(uint32_t(t->mConstants.size()));
    for (const auto &entry : t->mConstants) b.insert(b.end(), {uint32_t(entry.first), uint32_t(uint16_t(entry.second))});
    CaptureText(b, t->mName);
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
    size_t sizes[40];
    const size_t n = rec.SortedSizes(sizes, 40);
    b.push_back(0xf3ee);
    b.push_back(uint32_t(rec.Count()));
    for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
}

int32_t PickIndex(std::mt19937 &r, const Bcon *t)
{
    switch (r() % 5) {
    case 0: return -1;
    case 1: return int32_t(t->mConstants.size());
    case 2:
        if (!t->mConstants.empty()) {
            auto it = t->mConstants.begin();
            std::advance(it, r() % t->mConstants.size());
            return it->first;
        }
        [[fallthrough]];
    default: return int32_t(r() % 14);
    }
}

// The two logging copies on the object of the side.
void Dress(Bcon *t, int side)
{
    const Tables s = SideTables(side);
    std::memcpy(gCopy, s.main, sizeof(gCopy));
    std::memcpy(gPersistCopy, s.persist, sizeof(gPersistCopy));
    gCopy[1] = reinterpret_cast<void *>(&LogAddRef);
    gCopy[15] = reinterpret_cast<void *>(&LogDelete);
    gPersistCopy[1] = reinterpret_cast<void *>(&LogAddRefPersist);
    shape::VTableAt(t, 0) = gCopy;
    shape::VTableAt(t, 4) = gPersistCopy;
}
} // namespace

DIFF_TEST(TSBehaviorConstants_Create, 0x469ef0)
{
    Ours(); // learnt (one Create and delete) before any recorder runs
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        // The heap's free blocks of the object's size are filled first, so a field the constructor skips shows.
        {
            void *junk[32];
            for (void *&p : junk) {
                p = std::malloc(Bcon::kSize);
                if (p) std::memset(p, 0x5a, Bcon::kSize);
            }
            for (void *p : junk) std::free(p);
        }
        Bcon *t = NewBcon(ctx, side);
        Blob &b = blobs[side];
        b.push_back(t != nullptr);
        if (!t) continue;
        Capture(b, t);
        b.push_back(uint32_t(HeapSize(GetProcessHeap(), 0, t)) >= Bcon::kSize);
        difftest::FreeRecorder rec;
        FreeBcon(t);
        rec.Stop();
        b.push_back(rec.Freed(t));
        AddFrees(b, rec);
    }
    Same(ctx, blobs[0], blobs[1], "Create", 0);
}

// +0 slot 15 (0x469600): the constants and the name destroyed, the block freed by bit 0; returns this.
DIFF_TEST(TSBehaviorConstants_DeletingDestructor, 0x469600)
{
    using Slot = void *(__thiscall *)(void *, uint32_t);
    Ours(); // learnt before any recorder runs
    if (Game().main[15] != GameAddress<void>(0x469600)) ctx.Fail("slot 15 does not hold 0x469600");
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 3);
            const uint32_t flags = seed % 4 == 0 ? 0 : seed % 4 == 1 ? 1 : (r() & ~1u) | (seed % 4 == 3 ? 1 : 0);
            Bcon *t = NewBcon(ctx, side);
            Lay(t, r);
            Blob &b = blobs[side];
            difftest::FreeRecorder rec;
            void *res = reinterpret_cast<Slot>(SideTables(side).main[15])(t, flags);
            rec.Stop();
            const bool freed = rec.Freed(t);
            b.insert(b.end(), {uint32_t(res == t), uint32_t(freed)});
            AddFrees(b, rec);
            if (!freed) {
                // Narrowing (a demand beyond the game): the vtable words of a destroyed, unfreed object are not compared;
                // nothing reads a destroyed object (its direct caller, Release, passes 1 and frees it).
                b.insert(b.end(), {t->mRefCount, uint32_t(t->mConstants.size()), uint32_t(t->mName.mString.size())});
                ::operator delete(t, Bcon::kSize);
            }
        }
        if (!Same(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
}

// The +0 face, slots 0-14.
DIFF_TEST(TSBehaviorConstants_Slots, 0x46d050)
{
    struct Case {
        unsigned slot;
        uint32_t rva; // the body the game's table holds (checked)
    };
    const Case cases[] = {{0, 0x46d050}, {1, 0x145260}, {2, 0x1efc60}, {3, 0x46ee60},  {4, 0x46d120},  {5, 0x46a100},  {6, 0x1c04e0}, {7, 0x2279f0},
                          {8, 0x2281f0}, {9, 0x15e970}, {10, 0x46ee20}, {11, 0x46c2e0}, {12, 0x46e350}, {13, 0x46a840}, {14, 0x46e160}};
    static const uint32_t iids[] = {0, 1, 2, Bcon::kIid, Bcon::kIid - 1, Bcon::kIid + 1, Bcon::kSerializableIid, Bcon::kPersistIid, 0xffffffffu};
    gEv.reserve(64);
    uint32_t seed = 0;
    for (const Case &c : cases) {
        if (Game().main[c.slot] != GameAddress<void>(c.rva)) ctx.Fail("slot %u does not hold %x", c.slot, c.rva);
        for (uint32_t k = 0; k < 160; ++k, ++seed) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r(seed * 2654435761u + 11);
                Bcon *t = NewBcon(ctx, side);
                Lay(t, r);
                Dress(t, side);
                void *const fn = SideTables(side).main[c.slot];
                const int32_t index = PickIndex(r, t);
                const int32_t value = int32_t(r());
                const uint32_t iid = iids[r() % std::size(iids)];
                void *out = reinterpret_cast<void *>(0x5e5e5e5e);
                cRZString outName(Text(r, 30));
                const cRZString argName(Text(r, 70));
                streamfx::OutStream os;
                streamfx::InStream is;
                os.errorAnswer = is.errorAnswer = uint8_t(r() % 3 == 0 ? 1 : r() % 7 == 0 ? 0x80 : 0);
                // The reader: the 0x40 bytes of the name field (ended inside it), the count word (flag bit, count 0-111),
                // then a word a constant.
                const unsigned length = r() % 0x40;
                for (unsigned i = 0; i < 0x40; ++i) is.script.push_back(i < length ? 'a' + r() % 26 : i == length ? 0 : r());
                const uint32_t count = r() % 4 == 0 ? 0 : r() % 8 == 0 ? 12 + r() % 100 : r() % 12;
                is.script.push_back(((r() & 1) << 15) | count | (r() % 4 ? 0 : r() & 0xffff0000u));
                for (uint32_t i = 0; i < count; ++i) is.script.push_back(r());
                gEv.clear();
                Blob &b = blobs[side];
                uint32_t res = 0;
                difftest::FreeRecorder rec;
                switch (c.slot) {
                case 0: res = reinterpret_cast<bool(__thiscall *)(Bcon *, uint32_t, void **)>(fn)(t, iid, &out) & 0xff; break;
                case 3: res = reinterpret_cast<bool(__thiscall *)(Bcon *, ifaces::cIGZOStream *)>(fn)(t, &os) & 0xff; break;
                case 4: res = reinterpret_cast<bool(__thiscall *)(Bcon *, ifaces::cIGZIStream *)>(fn)(t, &is) & 0xff; break;
                case 6: res = shape::P(reinterpret_cast<void *(__thiscall *)(Bcon *)>(fn)(t)); break;
                case 7: res = reinterpret_cast<uint32_t(__thiscall *)(Bcon *)>(fn)(t) & 0xff; break;
                case 8: reinterpret_cast<void(__thiscall *)(Bcon *, uint32_t)>(fn)(t, value); break;
                case 10: res = reinterpret_cast<uint32_t(__thiscall *)(Bcon *, int32_t)>(fn)(t, index) & 0xff; break;
                case 11:
                    // Narrowing (a demand beyond the game): only the low 16 bits are compared (the value is the ax of the original).
                    res = reinterpret_cast<uint32_t(__thiscall *)(Bcon *, int32_t)>(fn)(t, index) & 0xffff;
                    break;
                case 12: reinterpret_cast<void(__thiscall *)(Bcon *, int32_t, int32_t)>(fn)(t, index, value); break;
                case 13: res = reinterpret_cast<uint32_t(__thiscall *)(Bcon *, cRZString *)>(fn)(t, &outName) & 0xff; break;
                case 14: reinterpret_cast<void(__thiscall *)(Bcon *, const cRZString *)>(fn)(t, &argName); break;
                default: res = reinterpret_cast<uint32_t(__thiscall *)(Bcon *)>(fn)(t); break;
                }
                rec.Stop();
                if (c.slot == 6) res = res == shape::P(t) + 4 ? 0xa004 : res == shape::P(t) ? 0xa000 : res;
                b.push_back(res);
                b.push_back(out == t ? 0xa000 : out == reinterpret_cast<char *>(t) + 4 ? 0xa004 : shape::P(out));
                const bool freed = rec.Freed(t);
                b.push_back(freed);
                if (!freed) Capture(b, t);
                CaptureText(b, outName);
                AddFrees(b, rec);
                b.insert(b.end(), gEv.begin(), gEv.end());
                b.push_back(0x57e0);
                b.insert(b.end(), os.log.begin(), os.log.end());
                b.push_back(0x57e1);
                b.insert(b.end(), is.log.begin(), is.log.end());
                if (!freed) FreeBcon(t);
            }
            if (!Same(ctx, blobs[0], blobs[1], "Slots", seed)) return;
        }
    }
}

// The +4 face (cIGZPersistResource), slots 0-11, with `this` the +4 address.
DIFF_TEST(TSBehaviorConstants_PersistSlots, 0x1ebbd0)
{
    struct Case {
        unsigned slot;
        uint32_t rva;
    };
    const Case cases[] = {{0, 0x46d0a2}, {1, 0x1448e9}, {2, 0x1efc77}, {3, 0x1ebbd0}, {4, 0x1eec50}, {5, 0x46390},
                          {6, 0x145770}, {7, 0x149cf0}, {8, 0x1eefc0}, {9, 0x1eeb70}, {10, 0x1eec40}, {11, 0x147a30}};
    gEv.reserve(64);
    uint32_t seed = 0;
    for (const Case &c : cases) {
        if (Game().persist[c.slot] != GameAddress<void>(c.rva)) ctx.Fail("+4 slot %u does not hold %x", c.slot, c.rva);
        for (uint32_t k = 0; k < 120; ++k, ++seed) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r(seed * 2654435761u + 17);
                Bcon *t = NewBcon(ctx, side);
                Lay(t, r);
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
                const uint32_t iid = r() % 3 ? (r() % 2 ? 1u : Bcon::kPersistIid) : r() % 2 ? Bcon::kIid : r();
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
                b.push_back(res);
                b.push_back(out == t ? 0xa000 : out == self ? 0xa004 : shape::P(out));
                const bool freed = rec.Freed(t);
                b.push_back(freed);
                if (!freed) Capture(b, t);
                AddFrees(b, rec);
                b.insert(b.end(), gEv.begin(), gEv.end());
                if (!freed) FreeBcon(t);
            }
            if (!Same(ctx, blobs[0], blobs[1], "PersistSlots", seed)) return;
        }
    }
}
