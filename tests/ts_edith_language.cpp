// Differential tests for cEdithLanguage (src/ts/cEdithLanguage.h): Create, slots 0 to 3 and 10, and the deleting
// destructor, through both vtables. The questions about nodes, the constants, the string sets and the described objects:
// tests/ts_edith_language_nodes.cpp; the names and descriptions: tests/ts_edith_language_descriptions.cpp and _node.cpp.
//
// The original side is a language from the original factory 0x449d30 carrying a copy of the game's vtable 0xdc4bfc; ours is
// one from our Create carrying a copy of ours (docs/standalone-shape.md, "Tests"). Every function is called through its
// side's pristine table. In the copies AddRef and the deleting destructor log, so a self-call that skips the vtable shows as
// a missing event. The object selectors are recording fakes: their counts and the order of the count calls are compared.
//
// Narrowings (demands beyond what the game relies on, docs/verification.md):
// 0x449d30: allocation failure is not injected, so the null return of Create is not compared.
// 0x438480 is given counts at rest; what a destroyed, unfreed language holds is compared (its object word only).
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "game/game.h"
#include "shape.h"
#include "ts/cEdithLanguage.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <cstdlib>
#include <cstring>
#include <iterator>
#include <random>
#include <vector>

using namespace svcfx;

namespace {
using Language = cEdithLanguage;
constexpr unsigned kLanguageSlots = 19;

const void *OurLanguageTable()
{
    static const uint32_t at[] = {0};
    return shape::Ours<Language>(at).face[0];
}
const vtpair::Entry kPairs[] = {{"cEdithLanguage", Language::kVTable, &OurLanguageTable}};
REGISTER_VT_PAIRS(kPairs);

void *const *Table(int side)
{
    return side ? static_cast<void *const *>(OurLanguageTable()) : shape::GameVTable(Language::kVTable);
}

enum : uint32_t { evAddRef = 0xad00, evDelete };
void *gCopy[kLanguageSlots];
void *const *gPristine;

uint32_t __fastcall LogAddRef(void *t, void *)
{
    Ev(evAddRef);
    return reinterpret_cast<uint32_t(__thiscall *)(void *)>(gPristine[1])(t);
}
void *__fastcall LogDelete(void *t, void *, uint32_t flags)
{
    Ev(evDelete);
    Ev(flags);
    return t;
}

void *NewLanguage(difftest::Context &ctx, int side)
{
    return side ? static_cast<void *>(Language::Create()) : ctx.Original<void *(__cdecl *)()>(0x449d30)();
}
template <class R, class... A> R Call(int side, void *t, unsigned slot, A... args)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>(Table(side)[slot])(t, args...);
}
void Dress(void *t, int side)
{
    gPristine = Table(side);
    std::memcpy(gCopy, gPristine, sizeof gCopy);
    gCopy[1] = reinterpret_cast<void *>(&LogAddRef);
    gCopy[18] = reinterpret_cast<void *>(&LogDelete);
    shape::VTableAt(t, 0) = gCopy;
}
void FreeLanguage(void *t, int side)
{
    shape::VTableAt(t, 0) = const_cast<void **>(Table(side));
    Call<void *>(side, t, 18, 1u);
}
uint32_t &Count(void *t) { return *reinterpret_cast<uint32_t *>(static_cast<char *>(t) + 4); }

bool SameBlob(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    if (a == b) return true;
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    ctx.Fail("%s seed %u differs at word %zu (original %x, replacement %x; sizes %zu/%zu)", what, seed, at,
             at < a.size() ? a[at] : 0xdeadbeef, at < b.size() ? b[at] : 0xdeadbeef, a.size(), b.size());
    return false;
}

struct Op {
    uint32_t slot, a;
};
uint64_t gRebound, gDeletes;

struct World {
    int side;
    void *language;
    World(difftest::Context &ctx, fuzz::Side which) : side(which == fuzz::Side::Ours)
    {
        ResetAll();
        language = NewLanguage(ctx, side);
        Dress(language, side);
    }
    ~World() { FreeLanguage(language, side); }
    World(const World &) = delete;
    World &operator=(const World &) = delete;
};

Blob ApplyOp(World &w, const Op &op)
{
    Blob b;
    void *const t = w.language;
    gEv.clear();
    switch (op.slot) {
    case 0: {
        static const uint32_t iids[] = {0, 1, 2, Language::kIid, Language::kIid + 1, Language::kIid - 1, 0xffffffff};
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        b.push_back(Call<bool>(w.side, t, 0, iids[op.a % std::size(iids)], &out));
        b.push_back(out == t ? 1 : P(out));
        break;
    }
    case 2: {
        const uint32_t left = Call<uint32_t>(w.side, t, 2);
        b.push_back(left);
        if (!w.side && !left) ++gDeletes;
        break;
    }
    case 3: {
        const uint32_t held = shape::Word(t, 8);
        const void *const object = op.a % 4 ? &F(op.a % 4) : nullptr;
        b.push_back(Call<bool>(w.side, t, 3, object));
        if (!w.side && held && object && held != P(object)) ++gRebound;
        break;
    }
    case 10: b.push_back(Norm(Call<uint32_t>(w.side, t, 10))); break;
    default: b.push_back(Call<uint32_t>(w.side, t, 1)); break;
    }
    b.push_back(Count(t));
    b.push_back(Norm(shape::Word(t, 8)));
    CaptureFakes(b);
    b.insert(b.end(), gEv.begin(), gEv.end());
    return b;
}

struct GameSlot {
    unsigned slot;
    uint32_t rva;
};
constexpr GameSlot kGameSlots[] = {
    {0, 0x44b060},  {1, 0x148fb0},  {2, 0x44b090},  {3, 0x44ad50},  {4, 0x44aca0},  {5, 0x44a280},  {6, 0x44a810},
    {7, 0x44abf0},  {8, 0x44ad90},  {9, 0x44afb0},  {10, 0x46390},  {11, 0x449e40}, {12, 0x449da0}, {13, 0x449ea0},
    {14, 0x449f00}, {15, 0x449f90}, {16, 0x44b0b0}, {17, 0x44b100}, {18, 0x438480}};
} // namespace

// 0x449d30: the object the factory leaves, on dirty heap blocks.
DIFF_TEST(EdithLanguage_Create, 0x449d30)
{
    AllocatorScope allocator;
    OurLanguageTable();
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        ResetAll();
        {
            void *junk[64];
            for (void *&p : junk) {
                p = std::malloc(Language::kSize);
                if (p) std::memset(p, 0x5a, Language::kSize);
            }
            for (void *p : junk) std::free(p);
        }
        void *const t = NewLanguage(ctx, side);
        if (!t) return ctx.Fail("no language");
        const auto which = side ? vtpair::Side::Ours : vtpair::Side::Original;
        blobs[side] = {vtpair::IsTableOf(shape::Word(t, 0), which, Language::kVTable), Count(t), shape::Word(t, 8)};
        if (shape::Word(t, 8)) return ctx.Fail("%s starts with an object", side ? "ours" : "the original");
        FreeLanguage(t, side);
    }
    if (blobs[0][0] != 1) ctx.Fail("the original's table is not %x", Language::kVTable);
    SameBlob(ctx, blobs[0], blobs[1], "Create", 0);
}

// Slots 0 to 3 and 10, in random sequences on one language.
DIFF_TEST(EdithLanguage_Slots, 0x44ad50)
{
    AllocatorScope allocator;
    OurLanguageTable();
    for (const GameSlot &s : kGameSlots)
        if (Table(0)[s.slot] != GameAddress<void>(s.rva)) ctx.Fail("slot %u does not hold %x", s.slot, s.rva);
    gRebound = gDeletes = 0;
    fuzz::RunSequence(
        ctx, "EdithLanguage", {}, [&](fuzz::Side side, uint32_t) { return World(ctx, side); },
        [](std::mt19937 &r, uint32_t) {
            static const uint32_t slots[] = {0, 1, 2, 3, 3, 10};
            const uint32_t slot = slots[r() % std::size(slots)];
            return Op{slot, r()};
        },
        &ApplyOp, [](const Op &op) { return "slot " + std::to_string(op.slot) + " (" + std::to_string(op.a) + ")"; });
    fuzz::RequireOccurred(ctx, "an object replaced by another", gRebound, 20);
    fuzz::RequireOccurred(ctx, "a release to zero", gDeletes, 20);
}

// 0x438480 (slot 18): the object let go, the block freed by bit 0; returns this.
DIFF_TEST(EdithLanguage_DeletingDestructor, 0x438480)
{
    AllocatorScope allocator;
    OurLanguageTable();
    uint64_t released = 0;
    for (const uint32_t seed : fuzz::Seeds(100)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 3);
            ResetAll();
            void *const t = NewLanguage(ctx, side);
            if (r() % 3) Call<bool>(side, t, 3, static_cast<const void *>(&F(1)));
            const uint32_t pick = r() % 4; // no bit, bit 0 alone, or any others beside it
            const uint32_t flags = pick < 2 ? pick : (r() & ~5u) | (pick & 1);
            gEv.clear();
            difftest::FreeRecorder rec;
            void *const result = Call<void *>(side, t, 18, flags);
            rec.Stop();
            Blob &b = blobs[side];
            b = {uint32_t(result == t), uint32_t(rec.Freed(t)), uint32_t(rec.Count())};
            if (!rec.Freed(t)) {
                b.push_back(shape::Word(t, 8));
                ::operator delete(t);
            }
            if (!side) released += !gEv.empty();
            CaptureFakes(b);
            b.insert(b.end(), gEv.begin(), gEv.end());
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "an object was let go", released, 20);
}
