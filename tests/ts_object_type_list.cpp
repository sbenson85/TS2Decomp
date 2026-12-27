// Differential tests for cTSObjectTypeList (src/ts/cTSObjectTypeList.h): Create, the deleting destructor, every slot through
// both vtables, and the helpers behind them (the pattern match, the refilter and the three sort orders).
//
// The original side is a list from the original factory 0x4cc960 carrying a copy of the game's vtable 0xdccdd4; ours is one
// from our Create carrying a copy of ours (docs/standalone-shape.md, "Tests"). Every function is called through its side's
// pristine table, in the slot where the game's holds it. In the copies AddRef, RemoveEntry and the deleting destructor log
// (the first two go on to the side's body), so a self-call that skips the vtable shows as a missing event. The object folder,
// the selectors, their definitions and their files are recording fakes: every call, its arguments and its order are compared
// (the sorts are the same std::sort on both sides, so the comparisons come in one order too).
//
// 0x4cc010, 0x4cbd80, 0x4cbbe0 and 0x4cbf50 are std::sort's own (instantiated for the selectors): not tested by
// themselves; the lists of up to 40 selectors reach all of them.
//
// Narrowings (demands beyond what the game relies on, docs/verification.md):
// 0x4cc330 / 0x4cce10 / 0x4ccf70: none; filter numbers above 31 wrap on both sides.
// 0x4cc350 / 0x4cce30 are given a folder whenever the selector is of a multi-tile object (0x4cc3b2 calls it unchecked).
// 0x4cc350 (0x4cc3d0) and 0x4cce30 (0x4cce6a) ask a multi-tile selector for its definition once more and drop the answer.
//   The getter (cTSObjectSelector::GetDefinition) only reads a member, so ours asks once, and these calls are not compared:
//   what is done with the answers is.
// 0x4cc4a0 is given a lead for every multi-tile selector (0x4cc51e calls it unchecked).
// 0x4cc960: allocation failure is not injected, so the null return of Create is not compared.
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "game/game.h"
#include "shape.h"
#include "ts/cTSObjectTypeList.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <cstdlib>
#include <cstring>
#include <iterator>
#include <random>
#include <string>
#include <vector>

using namespace svcfx;

namespace {
using List = cTSObjectTypeList;
constexpr unsigned kListSlots = 20;
constexpr uint32_t kFactory = 0x4cc960;
constexpr uint32_t kNamePattern = 0x18, kSelectors = 0x38;

const void *OurListTable()
{
    static const uint32_t at[] = {0};
    return shape::Ours<List>(at).face[0];
}
const vtpair::Entry kPairs[] = {{"cTSObjectTypeList", List::kVTable, &OurListTable}};
REGISTER_VT_PAIRS(kPairs);

void *const *Table(int side)
{
    return side ? static_cast<void *const *>(OurListTable()) : shape::GameVTable(List::kVTable);
}

// ---- the world the list reads ----

enum : unsigned { fGlobals, fFolder, fFileA, fFileB };
constexpr unsigned kMaxObjects = 40;
Obj gSelector[kMaxObjects], gDefinition[kMaxObjects];
struct Names {
    std::string display, record, catalog;
};
Names gNames[kMaxObjects];
unsigned gObjects;             // in the folder
std::vector<uint32_t> gParts;  // what the folder answers for a lead's members
uint32_t gLead;                // and for its lead contained

enum : uint32_t { evAddRef = 0xad00, evRemoveEntry, evDelete };

// GetField(index): the type (9) and the multi-tile master id (10).
uint32_t AnswerField(Obj *self, uint32_t *a) { return a[0] == 9 ? self->value[0] : a[0] == 10 ? self->value[1] : 0x7777; }
uint32_t PutName(uint32_t out, const std::string &text)
{
    reinterpret_cast<cRZString *>(out)->mString = text.c_str();
    return fuzz::DirtyBool(true);
}
uint32_t AnswerDisplayName(Obj *self, uint32_t *a) { return PutName(a[0], gNames[self->id - 300].display); }
uint32_t AnswerCatalogName(Obj *self, uint32_t *a) { return PutName(a[0], gNames[self->id - 300].catalog); }
uint32_t AnswerObjectAt(Obj *, uint32_t *a) { return a[0] < gObjects ? P(&gSelector[a[0]]) : 0; }
uint32_t AnswerLead(Obj *, uint32_t *) { return gLead; }
uint32_t AnswerMember(Obj *, uint32_t *a) { return a[1] < gParts.size() ? gParts[a[1]] : 0; }

// A name out of few, so that equal names (some equal but for their case) are common.
std::string DrawName(std::mt19937 &r)
{
    static const char *const names[] = {"",     "a",      "A",      "b",          "Chair",     "chair", "CHAIR - Dining", "aab",
                                        "aaab", "zZ[`@{", "ab*c",   "Table Lamp", "\xc4\xe4",  "abcabcabd",
                                        "a name well past the short string's buffer"};
    std::string s = names[r() % std::size(names)];
    if (r() % 6 == 0) s += char('0' + r() % 10);
    return s;
}
std::string DrawPattern(std::mt19937 &r)
{
    static const char *const patterns[] = {"*",   "",       "*a*",  "a*",  "*b",   "chair*", "*AIR*", "*aab", "a**b", "**",
                                           "abc", "*abcabd", "c*r", "*z[*", "*\xe4", "Table?Lamp", "*l*m*"};
    if (r() % 3) return patterns[r() % std::size(patterns)];
    std::string s;
    for (unsigned n = r() % 6; n; --n) s += "**abAB"[r() % 6];
    return s;
}

void LayFile(Obj &file, bool writable) { file.Set(9, "", fuzz::DirtyBool(writable, 9)); }

// Object i: single-tile or a part or lead of a group. `wide`: ids and group ids of any size (else near each other, as the
// folder's are to the sorts).
void LayObject(unsigned i, std::mt19937 &r, bool wide, bool leadAlways)
{
    Obj &s = gSelector[i], &d = gDefinition[i];
    s.Reset(300 + i);
    d.Reset(400 + i);
    AddRange(&s, sizeof s, 0x21000000 | i << 12);
    AddRange(&d, sizeof d, 0x22000000 | i << 12);
    gNames[i] = {DrawName(r), DrawName(r), DrawName(r)};
    const bool single = r() % 2 != 0;
    static const uint32_t types[] = {2, 2, 4, 8, 0x11, 0xf, 0x12, 0xffffffff};
    d.value[0] = types[r() % std::size(types)];
    d.value[1] = wide && r() % 2 ? r() : r() % 4;
    d.Set(3, "d", 0, &AnswerField);
    d.Set(8, "", fuzz::DirtyBool(single, r()));
    d.Set(9, "", fuzz::DirtyBool(!single && r() % 2, r()));
    s.Set(4, "", &d);
    s.Set(8, "", gNames[i].record.c_str());
    s.Set(24, "p", 0, &AnswerDisplayName);
    s.Set(27, "", leadAlways || r() % 4 ? &gSelector[r() % gObjects] : nullptr);
    s.Set(28, "", wide ? r() : 0x1000 + i * 7 % kMaxObjects);
    s.Set(49, "p", 0, &AnswerCatalogName);
    s.Set(67, "", &F(r() % 3 ? fFileA : fFileB));
}

void LayWorld(std::mt19937 &r, unsigned objects, bool wide, bool leadAlways)
{
    ResetAll();
    gObjects = objects;
    F(fGlobals).Set(24, "", &F(fFolder));
    LayFile(F(fFileA), r() % 2 != 0);
    LayFile(F(fFileB), r() % 3 == 0);
    for (unsigned i = 0; i < objects; ++i) LayObject(i, r, wide, leadAlways);
    F(fFolder).Set(11, "", objects);
    F(fFolder).Set(13, "d", 0, &AnswerObjectAt);
    F(fFolder).Set(21, "p", 0, &AnswerLead);
    F(fFolder).Set(23, "pd", 0, &AnswerMember);
}

// ---- the object ----

void *gCopy[kListSlots];
void *const *gPristine;

uint32_t __fastcall LogAddRef(void *t, void *)
{
    Ev(evAddRef);
    return reinterpret_cast<uint32_t(__thiscall *)(void *)>(gPristine[1])(t);
}
void __fastcall LogRemoveEntry(void *t, void *, uint32_t selector)
{
    Ev(evRemoveEntry);
    Ev(Norm(selector));
    reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(gPristine[16])(t, selector);
}
void *__fastcall LogDelete(void *t, void *, uint32_t flags)
{
    Ev(evDelete);
    Ev(flags);
    return t;
}

void *NewList(difftest::Context &ctx, int side)
{
    return side ? static_cast<void *>(List::Create()) : ctx.Original<void *(__cdecl *)()>(kFactory)();
}
void Dress(void *list, int side)
{
    gPristine = Table(side);
    std::memcpy(gCopy, gPristine, sizeof gCopy);
    gCopy[1] = reinterpret_cast<void *>(&LogAddRef);
    gCopy[16] = reinterpret_cast<void *>(&LogRemoveEntry);
    gCopy[19] = reinterpret_cast<void *>(&LogDelete);
    shape::VTableAt(list, 0) = gCopy;
}
template <class R, class... A> R Call(int side, void *list, unsigned slot, A... args)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>(Table(side)[slot])(list, args...);
}
void FreeList(void *list, int side)
{
    shape::VTableAt(list, 0) = const_cast<void **>(Table(side));
    Call<void *>(side, list, 19, 1u);
}

std::vector<uint32_t> &Selectors(void *list)
{
    return *reinterpret_cast<std::vector<uint32_t> *>(static_cast<char *>(list) + kSelectors);
}
cRZString &Pattern(void *list) { return *reinterpret_cast<cRZString *>(static_cast<char *>(list) + kNamePattern); }

void AddText(Blob &b, const cRZString &s)
{
    b.push_back(uint32_t(s.mString.size()));
    for (const char c : s.mString) b.push_back(uint8_t(c));
}
void Capture(Blob &b, void *list, int side)
{
    b.push_back(shape::Word(list, 0x04)); // the count
    b.push_back(shape::Word(list, 0x08)); // the order
    b.push_back(shape::Word(list, 0x0c)); // the filters
    b.push_back(static_cast<uint8_t *>(list)[0x10]);
    b.push_back(Norm(shape::Word(list, 0x14)));
    b.push_back(vtpair::IsTableOf(shape::Word(&Pattern(list), 0), side ? vtpair::Side::Ours : vtpair::Side::Original,
                                  cRZString::kVTable));
    AddText(b, Pattern(list));
    b.push_back(uint32_t(Selectors(list).size()));
    for (const uint32_t s : Selectors(list)) b.push_back(Norm(s));
}

bool SameBlob(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    if (at == a.size() && at == b.size()) return true;
    ctx.Fail("%s seed %u differs at word %zu (original %x, replacement %x; sizes %zu/%zu)", what, seed, at,
             at < a.size() ? a[at] : 0xdeadbeef, at < b.size() ? b[at] : 0xdeadbeef, a.size(), b.size());
    return false;
}
// The event log without the selectors' GetDefinition calls (the header comment).
void AddEvents(Blob &b)
{
    for (size_t i = 0; i < gEv.size(); ++i) {
        const bool getDefinition =
            gEv[i] == evCall && i + 3 < gEv.size() && gEv[i + 1] >= 300 && gEv[i + 1] < 400 && gEv[i + 2] == 4 && !gEv[i + 3];
        if (getDefinition) i += 3;
        else b.push_back(gEv[i]);
    }
}
void AddFrees(Blob &b, const difftest::FreeRecorder &rec)
{
    size_t sizes[16];
    const size_t n = rec.SortedSizes(sizes, std::size(sizes));
    b.push_back(uint32_t(rec.Count()));
    for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
}

// ---- the sequence test's operations ----

struct Op {
    uint32_t slot, a;
    std::string text;
};
constexpr uint32_t kDropFolder = 100; // the globals have no folder from here on, or have it again

// How often what the sequences are for took place on the original's side.
struct Seen {
    uint64_t filtered, longSorts, multiTileAdds, multiTileRemoves, noFolder, deletes, found, matchedPattern;
} gSeen;

struct World {
    int side;
    Globals globals;
    void *list;
    std::mt19937 rng;
    bool folder = true;

    World(difftest::Context &ctx, fuzz::Side which, uint32_t seed) : side(which == fuzz::Side::Ours), rng(seed * 2654435761u + 5)
    {
        LayWorld(rng, 1 + (rng() % 3 ? rng() % 10 : rng() % kMaxObjects), false, true);
        globals.Set(0x10cc288, &F(fGlobals));
        list = NewList(ctx, side);
        Dress(list, side);
    }
    ~World() { FreeList(list, side); }
    World(const World &) = delete;
    World &operator=(const World &) = delete;
};

Op DrawOp(std::mt19937 &r, uint32_t)
{
    static const uint32_t common[] = {3, 4, 7, 9, 10, 10, 10, 14, 14, 15, 16};
    Op op;
    const uint32_t kind = r() % 40;
    op.slot = kind < 19 ? kind : kind == 19 ? kDropFolder : common[r() % std::size(common)];
    op.a = r();
    op.text = op.slot == 9 ? (r() % 3 ? "*" : DrawPattern(r)) : "";
    return op;
}

Blob ApplyOp(World &w, const Op &op)
{
    const int side = w.side;
    void *const list = w.list;
    Blob b;
    const uint32_t selector = P(&gSelector[op.a % gObjects]);
    const Obj &definition = gDefinition[op.a % gObjects];
    const bool single = (definition.ret[8] & 0xff) != 0;
    // The members the folder names for a lead: a few selectors.
    gParts.clear();
    for (uint32_t i = 0, n = op.a / 7 % 4; i < n; ++i) gParts.push_back(P(&gSelector[(op.a / 31 + i * 3) % gObjects]));
    gLead = op.a / 11 % 4 ? P(&gSelector[op.a / 13 % gObjects]) : 0;
    gEv.clear();
    gEv.reserve(1 << 16);
    switch (op.slot) {
    case 0: {
        static const uint32_t iids[] = {0, 1, 2, List::kIid, List::kIid + 1, List::kIid - 1, 0xffffffff};
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        b.push_back(Call<bool>(side, list, 0, iids[op.a % std::size(iids)], &out));
        b.push_back(out == list ? 1 : P(out));
        break;
    }
    case 1: b.push_back(Call<uint32_t>(side, list, 1)); break;
    case 2: {
        const uint32_t left = Call<uint32_t>(side, list, 2);
        b.push_back(left);
        if (!side && !left) ++gSeen.deletes;
        break;
    }
    case 3:
    case 4: Call<void>(side, list, op.slot, op.a % 8 ? op.a / 8 % 7 : op.a); break;
    case 5: b.push_back(Call<bool>(side, list, 5, op.a % 8 ? op.a / 8 % 7 : op.a)); break;
    case 6:
    case 17: Call<void>(side, list, op.slot); break;
    case 7: Call<void>(side, list, 7, op.a % 13 == 0 ? op.a : op.a % 4); break;
    case 8: Call<void>(side, list, 8, op.a % 3 ? nullptr : &F(op.a % 2 ? fFileA : fFileB)); break;
    case 9: Call<void>(side, list, 9, op.text.c_str()); break;
    case 10: {
        const uint32_t count = Call<uint32_t>(side, list, 10);
        b.push_back(count);
        if (!side && count && !gEv.empty()) ++gSeen.filtered;
        if (!side && count > 32 && !gEv.empty() && shape::Word(list, 8) < 3) ++gSeen.longSorts;
        if (!side && count && Pattern(list).mString != "*") ++gSeen.matchedPattern;
        if (!side && !w.folder && !gEv.empty()) ++gSeen.noFolder;
        break;
    }
    case 11: b.push_back(Call<uint32_t>(side, list, 11)); break;
    case 12: {
        static const int32_t odd[] = {-1, INT32_MIN, INT32_MAX, 0x40000000};
        const int32_t index = op.a % 5 ? int32_t(op.a / 5 % (Selectors(list).size() + 2)) : odd[op.a / 5 % 4];
        b.push_back(Norm(Call<uint32_t>(side, list, 12, index)));
        break;
    }
    case 13:
    case 18: {
        const uint32_t id = op.a % 4 ? gSelector[op.a % gObjects].ret[28] : op.a;
        const uint32_t found = Call<uint32_t>(side, list, op.slot, id);
        b.push_back(op.slot == 13 ? Norm(found) : found);
        if (!side && op.slot == 18 && found != ~0u) ++gSeen.found;
        break;
    }
    case 14:
    case 15:
        if (!single && !w.folder) break;
        Call<void>(side, list, op.slot, selector);
        if (!side && !single && !gEv.empty()) ++(op.slot == 14 ? gSeen.multiTileAdds : gSeen.multiTileRemoves);
        break;
    case 16: Call<void>(side, list, 16, selector); break;
    case kDropFolder:
        w.folder = !w.folder;
        F(fGlobals).Set(24, "", w.folder ? &F(fFolder) : nullptr);
        break;
    default: std::abort();
    }
    Capture(b, list, side);
    AddEvents(b);
    return b;
}
std::string DescribeOp(const Op &op)
{
    return "slot " + std::to_string(op.slot) + " (" + std::to_string(op.a) + ", \"" + op.text + "\")";
}

struct GameSlot {
    unsigned slot;
    uint32_t rva;
};
constexpr GameSlot kGameSlots[] = {
    {0, 0x4ccdc0},  {1, 0x148fb0},  {2, 0x44cc60},  {3, 0x4cc330},  {4, 0x4cce10},  {5, 0x4ccf70},  {6, 0x4ccdf0},
    {7, 0x4ccf60},  {8, 0x4cc910},  {9, 0x4cc8f0},  {10, 0x4cc6b0}, {11, 0x4cc6a0}, {12, 0x4cca90}, {13, 0x4cca30},
    {14, 0x4cc350}, {15, 0x4cce30}, {16, 0x4ccf00}, {17, 0x4cc690}, {18, 0x4cc920}, {19, 0x4cc270}};
} // namespace

// 0x4cc960: the object the factory leaves, on dirty heap blocks.
DIFF_TEST(ObjectTypeList_Create, 0x4cc960)
{
    AllocatorScope allocator;
    OurListTable();
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        ResetAll();
        {
            void *junk[32];
            for (void *&p : junk) {
                p = std::malloc(List::kSize);
                if (p) std::memset(p, 0x5a, List::kSize);
            }
            for (void *p : junk) std::free(p);
        }
        void *const list = NewList(ctx, side);
        if (!list) return ctx.Fail("no list");
        blobs[side].push_back(vtpair::IsTableOf(shape::Word(list, 0), side ? vtpair::Side::Ours : vtpair::Side::Original, List::kVTable));
        Capture(blobs[side], list, side);
        FreeList(list, side);
    }
    if (blobs[0][0] != 1) ctx.Fail("the original's table is not %x", List::kVTable);
    SameBlob(ctx, blobs[0], blobs[1], "Create", 0);
}

// 0x4cc270 (slot 19): the selectors and the pattern destroyed, the block freed by bit 0; returns this.
DIFF_TEST(ObjectTypeList_DeletingDestructor, 0x4cc270)
{
    AllocatorScope allocator;
    OurListTable();
    uint64_t freedBlocks = 0;
    for (const uint32_t seed : fuzz::Seeds(200)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 3);
            LayWorld(r, 8, false, true);
            void *const list = NewList(ctx, side);
            const std::string pattern = r() % 2 ? "a pattern well past the short string's buffer*" : DrawPattern(r);
            Call<void>(side, list, 9, pattern.c_str());
            for (uint32_t n = r() % 4; n; --n) {
                const Obj &s = gSelector[r() % 8];
                Selectors(list).push_back(P(&s));
            }
            const uint32_t pick = r() % 4; // no bit, bit 0 alone, or any others beside it
            const uint32_t flags = pick < 2 ? pick : (r() & ~5u) | (pick & 1);
            difftest::FreeRecorder rec;
            void *const result = Call<void *>(side, list, 19, flags);
            rec.Stop();
            Blob &b = blobs[side];
            b.insert(b.end(), {uint32_t(result == list), uint32_t(rec.Freed(list))});
            AddFrees(b, rec);
            if (!side) freedBlocks += rec.Freed(list);
            if (!rec.Freed(list)) ::operator delete(list);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "a list was freed", freedBlocks);
}

// Every slot, in random sequences on one list.
DIFF_TEST(ObjectTypeList_Slots, 0x4cc350)
{
    AllocatorScope allocator;
    OurListTable();
    for (const GameSlot &s : kGameSlots)
        if (Table(0)[s.slot] != GameAddress<void>(s.rva)) ctx.Fail("slot %u does not hold %x", s.slot, s.rva);
    gSeen = {};
    fuzz::SequenceOptions options;
    options.seeds = 400;
    options.steps = 40;
    fuzz::RunSequence(
        ctx, "ObjectTypeList", options, [&](fuzz::Side side, uint32_t seed) { return World(ctx, side, seed); }, &DrawOp, &ApplyOp,
        &DescribeOp);
    fuzz::RequireOccurred(ctx, "a refilter that found something", gSeen.filtered, 100);
    fuzz::RequireOccurred(ctx, "a sort of more than 32", gSeen.longSorts, 5);
    fuzz::RequireOccurred(ctx, "a name matched a pattern", gSeen.matchedPattern, 20);
    fuzz::RequireOccurred(ctx, "a refilter without a folder", gSeen.noFolder, 5);
    fuzz::RequireOccurred(ctx, "a multi-tile object added", gSeen.multiTileAdds, 20);
    fuzz::RequireOccurred(ctx, "a multi-tile object removed", gSeen.multiTileRemoves, 20);
    fuzz::RequireOccurred(ctx, "a release to zero", gSeen.deletes, 10);
    fuzz::RequireOccurred(ctx, "an id found", gSeen.found, 10);
}

// 0x4ccac0: names against patterns, through the member.
DIFF_TEST(ObjectTypeList_MatchesPattern, 0x4ccac0)
{
    AllocatorScope allocator;
    OurListTable();
    ResetAll();
    void *const lists[2] = {NewList(ctx, 0), NewList(ctx, 1)};
    const auto original = ctx.Original<bool(__thiscall *)(void *, const char *)>(0x4ccac0);
    uint64_t matched = 0, missed = 0;
    for (const uint32_t seed : fuzz::Seeds(20000)) {
        std::mt19937 r(seed * 2654435761u + 7);
        const std::string pattern = DrawPattern(r);
        std::string name;
        if (r() % 3) {
            for (unsigned n = r() % 8; n; --n) name += "abABab*"[r() % 7];
        } else {
            name = DrawName(r);
        }
        for (int side = 0; side < 2; ++side) Call<void>(side, lists[side], 9, pattern.c_str());
        const bool a = original(lists[0], name.c_str());
        const bool b = static_cast<List *>(lists[1])->MatchesPattern(name.c_str());
        ++(a ? matched : missed);
        ++ctx.cases;
        if (a != b) return ctx.Fail("seed %u: \"%s\" against \"%s\": original %d, ours %d", seed, name.c_str(), pattern.c_str(), a, b);
    }
    for (int side = 0; side < 2; ++side) FreeList(lists[side], side);
    fuzz::RequireOccurred(ctx, "a name that matched", matched, 1000);
    fuzz::RequireOccurred(ctx, "a name that did not", missed, 1000);
}

// 0x4ccf90, called directly: the list is walked again only when marked, whatever it held is dropped.
DIFF_TEST(ObjectTypeList_Refilter, 0x4ccf90)
{
    AllocatorScope allocator;
    OurListTable();
    uint64_t walked = 0, dropped[7] = {};
    for (const uint32_t seed : fuzz::Seeds(1500)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 13);
            LayWorld(r, 1 + r() % 12, false, true);
            Globals globals;
            globals.Set(0x10cc288, &F(fGlobals));
            void *const list = NewList(ctx, side);
            const uint32_t filter = r() % 7;
            Call<void>(side, list, 3, filter);
            Call<void>(side, list, 7, r() % 4);
            if (r() % 4 == 0) Call<void>(side, list, 8, &F(fFileB));
            if (r() % 4 == 0) Call<void>(side, list, 9, DrawPattern(r).c_str());
            Selectors(list).push_back(P(&gSelector[0]));
            const bool marked = r() % 5 != 0;
            static_cast<uint8_t *>(list)[0x10] = marked;
            gEv.clear();
            if (side) static_cast<List *>(list)->Refilter();
            else ctx.Original<void(__thiscall *)(void *)>(0x4ccf90)(list);
            Capture(blobs[side], list, side);
            AddEvents(blobs[side]);
            if (!side && marked) ++walked, dropped[filter] += Selectors(list).size() < gObjects;
            FreeList(list, side);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "Refilter", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "a walk of the folder", walked, 500);
    for (const uint32_t filter : {0, 1, 2, 4, 5, 6})
        fuzz::RequireOccurred(ctx, ("filter " + std::to_string(filter) + " dropped an object").c_str(), dropped[filter], 10);
}

// The three orders on pairs of selectors, called directly; ids and group ids of any size. File names: some multi-tile
// selectors without a lead.
static void TestOrder(difftest::Context &ctx, uint32_t rva, List::Order ours, bool leadAlways)
{
    AllocatorScope allocator;
    using Order = bool(__cdecl *)(cITSObjectSelector *const &, cITSObjectSelector *const &);
    uint64_t before = 0, ties = 0;
    for (const uint32_t seed : fuzz::Seeds(6000)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 19);
            LayWorld(r, 3, true, leadAlways);
            // Names equal more often than the draws make them, so that the order reaches the later keys.
            if (r() % 2) gNames[1].display = gNames[0].display, gNames[1].catalog = gNames[0].catalog;
            if (r() % 2) gSelector[1].Set(8, "", gNames[0].record.c_str());
            if (r() % 2) gDefinition[1].value[1] = gDefinition[0].value[1];
            if (r() % 4 == 0) gSelector[1].ret[28] = gSelector[0].ret[28] + r() % 3 - 1;
            // Ids whose difference alone (not which is larger) decides: apart by more than 0x7fffffff.
            if (r() % 8 == 0) gSelector[0].ret[28] = 0x90000000, gSelector[1].ret[28] = 0x7000000 + r() % 0x20000000;
            auto *const a = reinterpret_cast<cITSObjectSelector *>(&gSelector[0]);
            auto *const b = reinterpret_cast<cITSObjectSelector *>(&gSelector[1]);
            gEv.clear();
            const bool less = (side ? ours : ctx.Original<Order>(rva))(a, b);
            blobs[side].push_back(less);
            AddEvents(blobs[side]);
            if (side) continue;
            before += less;
            for (size_t i = 0; i + 3 < gEv.size(); ++i) // both ids asked for: every name was equal
                if (gEv[i] == evCall && gEv[i + 2] == 28) { ++ties; break; }
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "order", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "the first came before", before, 500);
    fuzz::RequireOccurred(ctx, "the ids decided", ties, 100);
}
DIFF_TEST(ObjectTypeList_DisplayNameBefore, 0x4cc6d0) { TestOrder(ctx, 0x4cc6d0, &List::DisplayNameBefore, true); }
DIFF_TEST(ObjectTypeList_FileNameBefore, 0x4ccbc0) { TestOrder(ctx, 0x4ccbc0, &List::FileNameBefore, false); }
DIFF_TEST(ObjectTypeList_CatalogNameBefore, 0x4cc4a0) { TestOrder(ctx, 0x4cc4a0, &List::CatalogNameBefore, true); }
