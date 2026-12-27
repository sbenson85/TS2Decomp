// Differential tests for nGZSceneGraph::cLODLevelsTable and its LOD command (lane QS; src/sg/cLODLevels.h,
// src/hook/tables/cLODLevels.cpp).
//
// The constructor (0xab6b00) and the factory (0xab6fa0) run cBaseParser's constructor for real on both sides (the image's
// 0xafd800 on the original's, ours on ours: verified equal by tests/gz_base_parser.cpp) and are compared as the parser
// Form (tests/gz_base_parser_form.h) of the whole 0x1cc bytes, each side's table words checked to be its own side's
// (tests/vt_pairs.h) and then blanked. The bodies of slots 0, 1 and 9 and the deleting destructor stand in for the
// cBaseParser call they make (the image's body on the original's side, our cBaseParser's on ours, each logging the
// cBaseParser `this` as an offset in the table) and are reached through the image's vtordisp thunks and the compiler's
// (our face table's slots). The LOD command runs on a table whose cIBaseParser face has a fake vtable (slot 32, EvalInt,
// answers from a list). The faces' shifted thunks are checked as tests/sg_config_parser_state.cpp checks
// cConfigParserState's. Last, a whole table runs synthetic LOD text through the image's RunText: the original's table
// built and initialised by the image, ours by our constructor with our command body patched over the image's.
//
// Narrowing (Initialise): a registered command's 16 bytes are compared by words 0..2 (vtable, parser, count: what
// cCommand's constructor writes). Word 3 (cCommandT's state) is written by neither side's Initialise (the state is set
// later by SetContextState); the original's block holds the allocator's fill there, which the test checks, ours whatever
// the heap left.
#define NOMINMAX
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "gz_base_parser_form.h"
#include "shape.h"
#include "vt_pairs.h"

#include "gz/CommandParser.h"
#include "gz/cBaseParser.h"
#include "hook/hooks.h"
#include "rz/RZMemory.h"
#include "sg/cLODLevels.h"
#include "gz_base_parser_bodies.h"

#include <malloc.h>

#include <climits>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

namespace cp = nGZCommandParser;
using cp::cBaseParser;
using cp::cBaseParserAdapters;
using nGZSceneGraph::cLODCommand;
using nGZSceneGraph::cLODLevelsTable;
using nGZSceneGraph::LODLevel;

namespace {

// New memory from the game's operator new is filled with a pattern, so that words nobody writes are the same on both sides.
void *__cdecl GameNew(size_t n)
{
    void *p = ::operator new(n);
    std::memset(p, 0xa5, n);
    return p;
}
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Allocators {
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
};

uint32_t P(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

std::string Hex(uint32_t v)
{
    char b[16];
    std::snprintf(b, sizeof(b), "%x", v);
    return b;
}

void Junk(std::mt19937 &g, void *p, size_t n)
{
    auto *b = static_cast<uint8_t *>(p);
    for (size_t i = 0; i < n; ++i) b[i] = static_cast<uint8_t>(g());
}

struct Log : std::string { // never shrinks or regrows between runs: the sides' heap traffic must not depend on earlier logs
    Log() { reserve(1 << 22); }
};
Log gLog;
const uint8_t *gTable = nullptr; // the table of the side running: `this` pointers are logged as offsets in it
int gSide = 0;
uint32_t gBaseResult = 0;

std::string Offset(const void *p) { return Hex(P(p) - P(gTable)); }

uint32_t ImageBase() { return P(GameAddress<void>(0)); }
bool InImage(uint32_t p) { return p - ImageBase() < 0x1800000u; }
// A vtable pair's table of ours is written as the game's (tests/vt_pairs.h).
std::string WordText(uint32_t w) { w = vtpair::ToGame(w); return InImage(w) ? "i" + Hex(w - ImageBase()) : Hex(w); }

uint32_t &At(void *o, size_t off) { return *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(o) + off); }
uint32_t At(const void *o, size_t off) { return *reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(o) + off); }

// The table's own words (its tables) and where they are.
struct TableWord {
    const char *name;
    size_t off;
    uint32_t rva;
};
const TableWord kTableWords[] = {{"primary", 0, cLODLevelsTable::kVTable},
                                 {"vbtable", 8, cLODLevelsTable::kVbTable},
                                 {"cIGZUnknown", 0x1bc, cLODLevelsTable::kUnknownVTable},
                                 {"cIBaseParser", 0x1c4, cLODLevelsTable::kParserVTable},
                                 {"cIBaseParser vbtable", 0x1c8, cLODLevelsTable::kParserFaceVbTable}};

// Each of the table's words checked to be its side's table, then zeroed (so the Forms compare the rest). The virtual base
// tables' words, which a constructor called for a base (`asBase`) leaves alone, are the caller's (the image's).
void BlankTableWords(difftest::Context &ctx, const char *what, int round, int side, void *t, bool asBase = false)
{
    for (const TableWord &w : kTableWords) {
        const bool vbWord = w.off == 0x008 || w.off == 0x1c8;
        const vtpair::Side who = side == 0 || (asBase && vbWord) ? vtpair::Side::Original : vtpair::Side::Ours;
        if (!vtpair::IsTableOf(At(t, w.off), who, w.rva)) ctx.Fail("%s round %d side %d: the %s word %s is not its side's table", what, round, side, w.name, WordText(At(t, w.off)).c_str());
        At(t, w.off) = 0;
    }
}

int32_t Vtordisp(std::mt19937 &g, int round) { return round % 4 == 3 ? 0xc + 4 * static_cast<int32_t>(g() % 12) : 0; }

// Our face table's slot (the compiler's thunk).
const void *OurSlot(uint32_t table, size_t slot) { return vtpair::OurTable(table)[slot]; }

// Runs a face's slot through the image's entry (the original's) or our table's (the compiler's thunk), on the face moved by
// a vtordisp (the thunk takes it off). R the entry's result type (the face entries are __fastcall with an unused edx, ecx
// the face).
template <class R, class... A>
std::string RunFace(int side, uint32_t entry, const void *ours, difftest::Context &ctx, cLODLevelsTable *t, uint32_t faceOffset,
                    int32_t vtordisp, A... args)
{
    using Sig = R(__fastcall *)(void *, void *, A...);
    uint8_t *faceAt = reinterpret_cast<uint8_t *>(t) + faceOffset + vtordisp;
    struct Restore { // also when a throw escapes the body
        uint8_t *at;
        alignas(4) uint8_t saved[8];
        ~Restore() { std::memcpy(at, saved, 8); }
    } restore{faceAt - 4, {}};
    std::memcpy(restore.saved, faceAt - 4, 8);
    std::memcpy(faceAt - 4, &vtordisp, 4);
    if (vtordisp) std::memcpy(faceAt, reinterpret_cast<uint8_t *>(t) + faceOffset, 4); // the face's vtable word moves too
    const Sig fn = side == 0 ? ctx.Original<Sig>(entry) : reinterpret_cast<Sig>(ours);
    if constexpr (std::is_void_v<R>) {
        fn(faceAt, nullptr, args...);
        return "-> void";
    } else {
        const R r = fn(faceAt, nullptr, args...);
        return "-> " + Hex(static_cast<uint32_t>(r) & (std::is_same_v<R, bool> ? 0xffu : 0xffffffffu));
    }
}

// ---- a table for the body tests --------------------------------------------------------------------------------------
//
// 0x1cc bytes of junk with what the bodies read: the vbtable (+8, the game's), both vtordisps, a copy of the game's
// cIBaseParser face vtable (some slots replaced) at +0x1c4, and an std::vector of levels at +0x1ac. The block has 0x40
// bytes more (junk too): a face moved by a vtordisp has its vtordisp word past the table.

struct FaceVTable {
    void *slots[51];
    explicit FaceVTable(difftest::Context &ctx) { std::memcpy(slots, ctx.image.At(cLODLevelsTable::kParserVTable), sizeof(slots)); }
};

cLODLevelsTable *NewTable(std::mt19937 &g, const FaceVTable &face, const std::vector<LODLevel> &levels, size_t capacity)
{
    auto *t = static_cast<cLODLevelsTable *>(::operator new(cLODLevelsTable::kSize + 0x40));
    Junk(g, t, cLODLevelsTable::kSize + 0x40);
    At(t, 8) = P(GameAddress<void>(cLODLevelsTable::kVbTable));
    At(t, 0x1b8) = 0; // the faces' vtordisps
    At(t, 0x1c0) = 0;
    At(t, 0x1bc) = P(GameAddress<void>(cLODLevelsTable::kUnknownVTable));
    At(t, 0x1c4) = P(face.slots);
    At(t, 0x1c8) = P(GameAddress<void>(cLODLevelsTable::kParserFaceVbTable));
    ::new (&t->mLevels) std::vector<LODLevel>();
    t->mLevels.reserve(capacity);
    t->mLevels.assign(levels.begin(), levels.end());
    return t;
}

void FreeTable(cLODLevelsTable *t)
{
    std::destroy_at(&t->mLevels);
    ::operator delete(t);
}

// Two tables made from the same junk (one generator state each).
struct Pair {
    cLODLevelsTable *t[2];
    Pair(uint32_t seed, const FaceVTable &face, const std::vector<LODLevel> &levels, size_t capacity)
    {
        for (int side = 0; side < 2; ++side) {
            std::mt19937 g(seed);
            t[side] = NewTable(g, face, levels, capacity);
        }
    }
    ~Pair()
    {
        FreeTable(t[0]);
        FreeTable(t[1]);
    }
};

// The table's bytes with the vector's three words replaced by its size, capacity and contents.
std::string TableBytes(const cLODLevelsTable *t)
{
    std::vector<uint8_t> bytes(reinterpret_cast<const uint8_t *>(t), reinterpret_cast<const uint8_t *>(t) + cLODLevelsTable::kSize);
    std::memset(bytes.data() + 0x1ac, 0, 12);
    std::string s(bytes.begin(), bytes.end());
    s += " size " + std::to_string(t->mLevels.size()) + " capacity " + std::to_string(t->mLevels.capacity()) + ":";
    for (const LODLevel &l : t->mLevels) s += " " + std::to_string(l.size) + "/" + std::to_string(l.level);
    return s;
}

std::string Levels(const cLODLevelsTable *t)
{
    std::string s = "size " + std::to_string(t->mLevels.size()) + " capacity " + std::to_string(t->mLevels.capacity()) + ":";
    for (const LODLevel &l : t->mLevels) s += " " + std::to_string(l.size) + "/" + std::to_string(l.level);
    return s;
}

std::vector<LODLevel> SomeLevels(std::mt19937 &g, size_t n)
{
    std::vector<LODLevel> v(n);
    for (LODLevel &l : v) l = {static_cast<int32_t>(g()), static_cast<int32_t>(g() % 40)};
    return v;
}

// ---- stand-ins for the cBaseParser calls ---------------------------------------------------------------------------
// Both sides' bodies take the face cBaseParser has (+0x1b8 of its part), as virtuals its virtual bases introduce do;
// so one stand-in serves both.

std::string Snapshot(const cBaseParser *parser)
{
    // What the body has done to the table by the time it calls the base: the levels.
    return " levels " + Levels(reinterpret_cast<const cLODLevelsTable *>(parser));
}

bool __fastcall FaceBaseInitialise(void *face, void *, uint32_t caseSensitive)
{
    const cBaseParser *p = cBaseParser::FromParserFace(face);
    gLog += "base Initialise this " + Offset(p) + " case " + Hex(caseSensitive & 0xff) + Snapshot(p) + "\n";
    return (gBaseResult & 1) != 0;
}
bool __fastcall FaceBaseShutdown(void *face, void *)
{
    const cBaseParser *p = cBaseParser::FromParserFace(face);
    gLog += "base Shutdown this " + Offset(p) + Snapshot(p) + "\n";
    return (gBaseResult & 1) != 0;
}
void __fastcall FaceBaseReset(void *face, void *)
{
    const cBaseParser *p = cBaseParser::FromParserFace(face);
    gLog += "base Reset this " + Offset(p) + Snapshot(p) + "\n";
}
// The destructor's base call (0xafe1b0) takes the part itself on both sides.
void __fastcall BaseDestruct(cBaseParser *self, void *)
{
    const auto *t = reinterpret_cast<const cLODLevelsTable *>(self);
    const uint32_t *w = reinterpret_cast<const uint32_t *>(t);
    // The tables each side stores before the base call (ours written as the game's), the vtordisps, the vector's words.
    gLog += "base Destruct this " + Offset(self) + " vtables " + WordText(w[0]) + " " + WordText(w[0x1bc / 4]) + " " +
            WordText(w[0x1c4 / 4]) + " vtordisps " + Hex(w[0x1b8 / 4]) + " " + Hex(w[0x1c0 / 4]) + " vector words " +
            Hex(w[0x1ac / 4]) + " " + Hex(w[0x1b0 / 4]) + " " + Hex(w[0x1b4 / 4]) + "\n";
}

// Face slot 4 (RegisterCommand): the command by its words (see the narrowing above), then freed.
void __fastcall FakeRegisterCommand(void *face, void *, void *command)
{
    gLog += "register on " + Offset(face);
    if (command) {
        const uint32_t *w = static_cast<const uint32_t *>(command);
        gLog += " vtable " + WordText(w[0]) + " parser " + Hex(w[1]) + " count " + Hex(w[2]) + " block " + std::to_string(_msize(command));
        if (gSide == 0 && w[3] != 0xa5a5a5a5u) gLog += " state written " + Hex(w[3]);
        ::operator delete(command);
    } else {
        gLog += " null";
    }
    gLog += "\n";
}

} // namespace

// 0xab6b00 (__thiscall, ret 4): the whole table (flag 1, and flags with other bits) and the table as a base (flag 0, the
// virtual bases' words then left as the caller had them, the vbtables the table's own). Compared: the result and the
// parser Form of all 0x1cc bytes (cBaseParser's heap members by what they hold, the vector words as bytes), each side's
// table words checked to be its own side's and blanked (the base case: the caller's words, the game's, on both).
DIFF_TEST(LODLevelsTable_Construct, 0xab6b00)
{
    Allocators allocators;
    using Fn = void *(__thiscall *)(void *, uint32_t);
    auto orig = ctx.Original<Fn>(0xab6b00);
    auto ours = reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cLODLevelsTable_Constructor));
    std::mt19937 g(0xab6b00);
    for (int round = 0; round < 40; ++round) {
        const uint32_t flag = round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : (g() | 1u);
        alignas(16) uint8_t a[cLODLevelsTable::kSize], b[cLODLevelsTable::kSize];
        Junk(g, a, sizeof(a));
        if (!flag) {
            const uint32_t vb = P(GameAddress<void>(cLODLevelsTable::kVbTable));
            const uint32_t faceVb = P(GameAddress<void>(cLODLevelsTable::kParserFaceVbTable));
            std::memcpy(a + 8, &vb, 4);
            std::memcpy(a + 0x1c8, &faceVb, 4);
        }
        std::memcpy(b, a, sizeof(a));
        void *ra = orig(a, flag);
        void *rb = ours(b, flag);
        ++ctx.cases;
        if (ra != a || rb != b) ctx.Fail("round %d: returned %p / %p, expected this", round, ra, rb);
        // The layout on the original's side.
        const auto *ta = reinterpret_cast<const cLODLevelsTable *>(a);
        if (!ta->mLevels.empty() || ta->mLevels.capacity() != 0 || At(a, 0x1b8) != 0 || At(a, 0x1c0) != 0)
            ctx.Fail("round %d: the original's table does not have the layout's fields", round);
        uint8_t ca[sizeof(a)], cb[sizeof(b)];
        std::memcpy(ca, a, sizeof(a));
        std::memcpy(cb, b, sizeof(b));
        BlankTableWords(ctx, "construct", round, 0, ca, !flag);
        BlankTableWords(ctx, "construct", round, 1, cb, !flag);
        const auto fa = parserform::ParserForm(ca, sizeof(ca)), fb = parserform::ParserForm(cb, sizeof(cb));
        if (fa != fb) ctx.Fail("round %d (flag %08x): the tables differ from byte %ld", round, flag, parserform::FirstDiff(fa, fb));
        parserform::TearDownParser(*reinterpret_cast<cBaseParser *>(a));
        parserform::TearDownParser(*reinterpret_cast<cBaseParser *>(b));
    }
}

// 0xab6fa0 (__cdecl): the face returned (as an offset in its block) and the new table's Form (the bytes no constructor
// writes left out: the two blocks are different heap memory). Then each table freed by the original's deleting destructor
// with the base destructor stood in, so only the vector and the block go.
DIFF_TEST(LODLevelsTable_Create, 0xab6fa0)
{
    Allocators allocators;
    for (int round = 0; round < 10; ++round) {
        void *fa = ctx.Original<void *(__cdecl *)()>(0xab6fa0)();
        void *fb = cLODLevelsTable::Create();
        ++ctx.cases;
        if (!fa || !fb) {
            ctx.Fail("round %d: null face %p / %p", round, fa, fb);
            return;
        }
        auto *a = static_cast<uint8_t *>(fa) - 0x1bc, *b = static_cast<uint8_t *>(fb) - 0x1bc;
        if (_msize(a) != cLODLevelsTable::kSize || _msize(b) != cLODLevelsTable::kSize) ctx.Fail("round %d: blocks of %zu / %zu bytes", round, _msize(a), _msize(b));
        auto form = [&](int side, const uint8_t *t) {
            uint8_t copy[cLODLevelsTable::kSize];
            std::memcpy(copy, t, sizeof(copy));
            BlankTableWords(ctx, "create", round, side, copy);
            return parserform::ParserForm(copy, sizeof(copy), true);
        };
        const auto ga = form(0, a), gb = form(1, b);
        if (ga != gb) ctx.Fail("round %d: the tables differ from byte %ld", round, parserform::FirstDiff(ga, gb));
        for (uint8_t *t : {a, b}) {
            parserform::TearDownParser(*reinterpret_cast<cBaseParser *>(t));
            std::destroy_at(&reinterpret_cast<cLODLevelsTable *>(t)->mLevels);
            ::operator delete(t);
        }
    }
}

// Slot 0 of the cIBaseParser face (thunk 0xab7203 -> 0xab7210, ret 4): the case flag (with junk in the argument's upper
// bytes), the base's result 0 or 1, vtordisps 0 and others. Logged: the base call (its `this`, flag), the command
// registered through face slot 4 (its words; the block's size), the result.
DIFF_TEST(LODLevelsTable_Initialise, 0xab7210)
{
    Allocators allocators;
    FaceVTable face(ctx);
    face.slots[4] = reinterpret_cast<void *>(&FakeRegisterCommand);
    shape::StandIn base(0xb02880u, parserbodies::Initialise(), &FaceBaseInitialise);
    shape::CodePatch ourBase(parserbodies::Initialise(), shape::CodeOf(&FaceBaseInitialise));
    std::mt19937 g(0xab7210);
    for (int round = 0; round < 40; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        const uint32_t arg = (g() & 0xffffff00u) | (round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : (g() & 0xff));
        gBaseResult = g() & 1;
        Pair pair(g(), face, SomeLevels(g, round % 5), 8);
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            cLODLevelsTable *t = pair.t[side];
            gTable = reinterpret_cast<const uint8_t *>(t);
            gSide = side;
            gLog.clear();
            const std::string r = RunFace<bool>(side, 0xab7203, OurSlot(cLODLevelsTable::kParserVTable, 0), ctx, t, 0x1c4, vtordisp, arg);
            got[side] = gLog + r + "\n" + TableBytes(t);
        }
        gSide = 0;
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (vtordisp %d arg %08x base %u):\n%s\n----\n%s", round, vtordisp, arg, gBaseResult, got[0].c_str(), got[1].c_str());
    }
}

// Slots 1 (thunk 0xab794c -> 0xab7960) and 9 (thunk 0xab6cfd -> 0xab6d10): levels of 0..40 rows with spare capacity or
// none, the base's result 0 or 1. Logged: the base call and the levels when it is made, the result (slot 1), then the
// table's bytes, the vector's size, capacity and rows.
template <bool IsShutdown> void RunEmptying(difftest::Context &ctx, uint32_t thunk, uint32_t seed)
{
    Allocators allocators;
    FaceVTable face(ctx);
    std::unique_ptr<shape::StandIn> base;
    if constexpr (IsShutdown) base = std::make_unique<shape::StandIn>(0xb06760u, parserbodies::Shutdown(), &FaceBaseShutdown);
    else base = std::make_unique<shape::StandIn>(0xaff120u, parserbodies::Reset(), &FaceBaseReset);
    shape::CodePatch ourBase(IsShutdown ? parserbodies::Shutdown() : parserbodies::Reset(),
                             IsShutdown ? shape::CodeOf(&FaceBaseShutdown) : shape::CodeOf(&FaceBaseReset));
    const void *ours = OurSlot(cLODLevelsTable::kParserVTable, IsShutdown ? 1 : 9);
    std::mt19937 g(seed);
    for (int round = 0; round < 60; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        const size_t n = round < 10 ? static_cast<size_t>(round) : g() % 41;
        const size_t capacity = n + (round % 2 ? g() % 9 : 0);
        gBaseResult = g() & 1;
        Pair pair(g(), face, SomeLevels(g, n), capacity);
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            cLODLevelsTable *t = pair.t[side];
            const LODLevel *data = t->mLevels.data();
            gTable = reinterpret_cast<const uint8_t *>(t);
            gLog.clear();
            std::string r;
            if constexpr (IsShutdown) r = RunFace<bool>(side, thunk, ours, ctx, t, 0x1c4, vtordisp);
            else r = RunFace<void>(side, thunk, ours, ctx, t, 0x1c4, vtordisp);
            got[side] = gLog + r + (t->mLevels.data() == data ? " same storage\n" : " moved\n") + TableBytes(t);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (vtordisp %d n %zu capacity %zu base %u):\n%s\n----\n%s", round, vtordisp, n, capacity, gBaseResult, got[0].c_str(), got[1].c_str());
    }
}

DIFF_TEST(LODLevelsTable_Shutdown, 0xab7960) { RunEmptying<true>(ctx, 0xab794c, 0xab7960); }
DIFF_TEST(LODLevelsTable_Reset, 0xab6d10) { RunEmptying<false>(ctx, 0xab6cfd, 0xab6d10); }

// Primary slot 0 (0xab6c50, ret 4): flags 0, 1 and others; levels 0..20 rows. The base destructor (0xafe1b0) stood in on
// both sides logs the vtables and the vector's words when it is called. Compared: the result, the log, which blocks were
// freed (the storage, the table), and with the table kept, its bytes afterwards.
DIFF_TEST(LODLevelsTable_DeletingDestructor, 0xab6c50)
{
    Allocators allocators;
    FaceVTable face(ctx);
    shape::StandIn base(0xafe1b0u, &nGZCommandParser::AN_cBaseParser_Destructor, &BaseDestruct);
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn sides[2] = {ctx.Original<Fn>(0xab6c50), reinterpret_cast<Fn>(const_cast<void *>(OurSlot(cLODLevelsTable::kVTable, 0)))};
    std::mt19937 g(0xab6c50);
    for (int round = 0; round < 40; ++round) {
        const uint32_t flags = round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : g();
        const size_t n = round % 7 == 0 ? 0 : g() % 21;
        const uint32_t seed = g();
        const std::vector<LODLevel> levels = SomeLevels(g, n);
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 tg(seed);
            cLODLevelsTable *t = NewTable(tg, face, levels, n);
            // The words the destructor writes before the base call: junk, so that what it writes shows.
            for (size_t off : {0x1bcu, 0x1c4u, 0x1b8u, 0x1c0u}) At(t, off) = tg();
            const LODLevel *data = t->mLevels.data();
            gTable = reinterpret_cast<const uint8_t *>(t);
            gLog.clear();
            void *r;
            bool dataFreed, tableFreed;
            {
                difftest::FreeRecorder frees;
                r = sides[side](t, nullptr, flags);
                frees.Stop();
                dataFreed = data && frees.Freed(data);
                tableFreed = frees.Freed(t);
            }
            got[side] = gLog + "-> " + Offset(r) + " storage freed " + std::to_string(dataFreed) + " table freed " + std::to_string(tableFreed);
            if (!tableFreed) {
                // The table words as the game's (ours written as the pairs' game tables), then the other bytes.
                std::string bytes(reinterpret_cast<const char *>(t), cLODLevelsTable::kSize);
                for (const TableWord &w : kTableWords) {
                    got[side] += " " + std::string(w.name) + " " + WordText(At(t, w.off));
                    std::memset(bytes.data() + w.off, 0, 4);
                }
                got[side] += "\n" + bytes;
                ::operator delete(t);
            }
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (flags %08x n %zu):\n%s\n----\n%s", round, flags, n, got[0].c_str(), got[1].c_str());
    }
}

namespace {

// ---- the LOD command ------------------------------------------------------------------------------------------------

// The argument list: slot 15 prepares, slot 11 hands out the texts.
const char *gArgv[2];
void __fastcall ArgsPrepare(void *, void *) { gLog += "args prepare\n"; }
const char *const *__fastcall ArgsGet(void *, void *, uint32_t count)
{
    gLog += "args get " + Hex(count) + "\n";
    return gArgv;
}
void *gArgsVTable[16];
struct FakeArgs {
    void **vtable = gArgsVTable;
};

// EvalInt (face slot 32): the text logged, its value from the list (by the text, so the order of the calls shows).
std::vector<std::pair<std::string, int32_t>> gValues;
int32_t __fastcall FakeEvalInt(void *face, void *, const char *text)
{
    gLog += "EvalInt on " + Offset(face) + " '" + text + "'\n";
    for (const auto &[t, v] : gValues)
        if (t == text) return v;
    return -12345;
}

} // namespace

// Slot 4 of the command (0xab6e90, ret 4): levels from a list with the edges (negative, 29, 30, 31, INT_MIN, INT_MAX)
// and random ones, sizes random, appended to vectors of 0..40 rows with spare capacity or none (so the storage grows by
// the toolchain's rule, the game's operator new being ours on both sides). Compared: the log, the table's bytes, size,
// capacity and rows.
DIFF_TEST(LODLevelsTable_CommandExecute, 0xab6e90)
{
    Allocators allocators;
    FaceVTable face(ctx);
    face.slots[32] = reinterpret_cast<void *>(&FakeEvalInt);
    for (int i = 0; i < 16; ++i) gArgsVTable[i] = reinterpret_cast<void *>(&ArgsPrepare);
    gArgsVTable[11] = reinterpret_cast<void *>(&ArgsGet);
    using Fn = void(__fastcall *)(void *, void *, void *);
    const Fn sides[2] = {ctx.Original<Fn>(0xab6e90), reinterpret_cast<Fn>(MemberAddress(&cLODCommand::Execute))};
    static const int32_t kEdges[] = {0, 1, -1, 29, 30, 31, 100, INT_MIN, INT_MAX, -30};
    std::mt19937 g(0xab6e90);
    for (int round = 0; round < 300; ++round) {
        const size_t n = round < 20 ? static_cast<size_t>(round) : g() % 41;
        const size_t capacity = n + (round % 2 ? g() % 5 : 0);
        const int32_t level = round < 40 ? kEdges[round % std::size(kEdges)] : static_cast<int32_t>(g() % 80) - 20;
        const int32_t size = round % 9 == 0 ? level : static_cast<int32_t>(g());
        gValues = {{"lvl", level}, {"sz", size}};
        gArgv[0] = "lvl";
        gArgv[1] = "sz";
        Pair pair(g(), face, SomeLevels(g, n), capacity);
        const uint32_t refCount = g();
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            cLODLevelsTable *t = pair.t[side];
            gTable = reinterpret_cast<const uint8_t *>(t);
            cLODCommand command;
            command.mVTable = GameAddress<void>(cLODCommand::kVTable);
            command.mParser = nullptr;
            command.mRefCount = static_cast<int32_t>(refCount);
            command.mState = t;
            FakeArgs args;
            gLog.clear();
            sides[side](&command, nullptr, &args);
            got[side] = gLog + TableBytes(t) + " command " + Hex(P(command.mParser)) + " " + Hex(static_cast<uint32_t>(command.mRefCount)) + " " + Offset(command.mState);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (level %d size %d n %zu):\n%s\n----\n%s", round, level, size, n, got[0].c_str(), got[1].c_str());
    }
}

// Slot 5 of the command (0xab7320): the name.
DIFF_TEST(LODLevelsTable_CommandGetName, 0xab7320)
{
    using Fn = const char *(__fastcall *)(void *, void *);
    alignas(4) uint8_t junk[16] = {};
    const char *a = ctx.Original<Fn>(0xab7320)(junk, nullptr);
    const char *b = reinterpret_cast<Fn>(MemberAddress(&cLODCommand::GetName))(junk, nullptr);
    ++ctx.cases;
    if (a != b) ctx.Fail("name %p / %p", static_cast<const void *>(a), static_cast<const void *>(b));
    if (!a || std::strcmp(a, "LOD") != 0) ctx.Fail("the original's name is not \"LOD\"");
}

namespace {

// ---- the faces' shifted thunks --------------------------------------------------------------------------------------

alignas(16) uint8_t gBuffer[0x400];
std::string gSeen;
uint32_t gResult = 0;

template <class T> uint32_t WordOf(T v)
{
    if constexpr (std::is_pointer_v<T>) return P(v);
    else return static_cast<uint32_t>(v);
}

template <class T> T Make(std::mt19937 &g)
{
    if constexpr (std::is_pointer_v<T>) return reinterpret_cast<T>(static_cast<uintptr_t>(g()));
    else if constexpr (std::is_same_v<T, bool>) return (g() & 1) != 0;
    else return static_cast<T>(g());
}

template <class R> R Result()
{
    if constexpr (std::is_void_v<R>) return;
    else if constexpr (std::is_pointer_v<R>) return reinterpret_cast<R>(static_cast<uintptr_t>(gResult));
    else if constexpr (std::is_same_v<R, bool>) return (gResult & 1) != 0;
    else return static_cast<R>(gResult);
}

template <auto Adapter> struct Recorder;
template <class R, class... Args, R(__fastcall *Adapter)(void *, void *, Args...)> struct Recorder<Adapter> {
    static R __fastcall Call(void *self, void *, Args... args)
    {
        gSeen = "this " + Hex(P(self) - P(gBuffer));
        ((gSeen += " " + Hex(WordOf(args))), ...);
        return Result<R>();
    }
};

const HookSpec *HookAt(uint32_t rva)
{
    for (const HookSpec *h : RegisteredHooks())
        if (h->rva == rva) return h;
    return nullptr;
}

template <class R> std::string ResultText(R r)
{
    if constexpr (std::is_same_v<R, float>) {
        uint32_t bits;
        std::memcpy(&bits, &r, 4);
        return "f" + Hex(bits);
    } else return Hex(WordOf(r));
}

const int32_t kFixedVtordisps[] = {0, 4, 8, 0x10, -8, -0x14, 0x1b8, -0x100};
int32_t ThunkVtordisp(std::mt19937 &g, int i) { return i < 8 ? kFixedVtordisps[i] : static_cast<int32_t>(g() % 129) * 4 - 0x100; }

// `sub ecx, [ecx-4]; sub ecx, 0xc; jmp body`.
const uint8_t kShiftedPrefix[] = {0x2b, 0x49, 0xfc, 0x83, 0xe9, 0x0c, 0xe9};

// The code a thunk reaches: its `sub ecx, [ecx-4]` and `sub ecx, imm8` skipped, then `jmp rel32`s followed.
const uint8_t *Follow(const void *code)
{
    const auto *c = static_cast<const uint8_t *>(code);
    if (c[0] == 0x2b && c[1] == 0x49 && c[2] == 0xfc) c += 3;
    if (c[0] == 0x83 && c[1] == 0xe9) c += 3;
    for (int hops = 0; hops < 4 && c[0] == 0xe9; ++hops) {
        int32_t rel;
        std::memcpy(&rel, c + 1, 4);
        c += 5 + rel;
    }
    return c;
}

// The face table (the image's kUnknownVTable or kParserVTable) and slot holding the image's thunk `thunk` (the first slot).
bool SlotOf(uint32_t thunk, uint32_t &table, size_t &slot)
{
    const uint32_t base = ImageBase();
    const struct { uint32_t rva; size_t count; } faces[] = {{cLODLevelsTable::kUnknownVTable, 3}, {cLODLevelsTable::kParserVTable, 51}};
    for (const auto &f : faces)
        for (size_t i = 0; i < f.count; ++i)
            if (GameAddress<uint32_t>(f.rva)[i] - base == thunk) {
                table = f.rva;
                slot = i;
                return true;
            }
    return false;
}

// cBaseParser's face table matching one of ours.
uint32_t BaseFace(uint32_t table) { return table == cLODLevelsTable::kUnknownVTable ? cBaseParser::kUnknownVTable : cBaseParser::kParserVTable; }

// A shifted thunk whose body is one of cBaseParser's (its registered hook the adapter): the image's thunk and our table's slot
// (the compiler's thunk, reaching our cBaseParser's body: the one cBaseParser's own table reaches) called on a face with a
// vtordisp, the body stood in for on both sides. The image's thunk is no hook point (every live object has our tables).
template <auto Adapter> struct Check;
template <class R, class... Args, R(__fastcall *Adapter)(void *, void *, Args...)> struct Check<Adapter> {
    static void Run(difftest::Context &ctx, uint32_t thunk, const char *name, std::mt19937 &g, int forceSlot = -1)
    {
        using Fn = R(__fastcall *)(void *, void *, Args...);
        const uint8_t *code = ctx.image.At<uint8_t>(thunk);
        if (std::memcmp(code, kShiftedPrefix, sizeof(kShiftedPrefix)) != 0) {
            ctx.Fail("%s %x: not a shifted vtordisp thunk", name, thunk);
            return;
        }
        int32_t rel;
        std::memcpy(&rel, code + 7, 4);
        const uint32_t body = thunk + 11 + rel;
        uint32_t table = 0;
        size_t slot = 0;
        if (!SlotOf(thunk, table, slot)) {
            ctx.Fail("%s %x: in neither face table", name, thunk);
            return;
        }
        if (forceSlot >= 0) slot = static_cast<size_t>(forceSlot);
        const HookSpec *bodyHook = HookAt(body);
        if (!bodyHook || bodyHook->replacement != reinterpret_cast<void *>(Adapter)) {
            ctx.Fail("%s %x: the body %x is not hooked to this adapter", name, thunk, body);
            return;
        }
        ++ctx.cases;
        if (HookAt(thunk)) ctx.Fail("%s %x: the thunk is hooked (thunks are not hook points)", name, thunk);
        const void *ours = OurSlot(table, slot);
        const uint8_t *ourBody = Follow(OurSlot(BaseFace(table), slot));
        if (Follow(ours) != ourBody) {
            ctx.Fail("%s slot %zu: our thunk reaches %p, our cBaseParser's table %p", name, slot, static_cast<const void *>(Follow(ours)),
                     static_cast<const void *>(ourBody));
            return;
        }
        if (InImage(P(ourBody))) {
            ctx.Fail("%s slot %zu: our thunk reaches the image", name, slot);
            return;
        }
        shape::StandIn stand(body, const_cast<uint8_t *>(ourBody), &Recorder<Adapter>::Call);
        for (int i = 0; i < 24; ++i) {
            const int32_t d = ThunkVtordisp(g, i);
            uint8_t *face = gBuffer + 0x200;
            std::memcpy(face - 4, &d, 4);
            const std::tuple<Args...> args{Make<Args>(g)...};
            gResult = g();
            std::string got[2];
            for (int side = 0; side < 2; ++side) {
                gSeen = "not reached";
                const Fn fn = side == 0 ? ctx.Original<Fn>(GameAddress<uint32_t>(table)[slot] - ImageBase()) : reinterpret_cast<Fn>(ours);
                if constexpr (std::is_void_v<R>) {
                    std::apply([&](Args... a) { fn(face, nullptr, a...); }, args);
                    got[side] = gSeen;
                } else {
                    const R r = std::apply([&](Args... a) { return fn(face, nullptr, a...); }, args);
                    got[side] = gSeen + " -> " + ResultText(r);
                }
            }
            ++ctx.cases;
            if (got[0] != got[1]) ctx.Fail("%s %x vtordisp %d: %s / %s", name, thunk, d, got[0].c_str(), got[1].c_str());
        }
    }
};

// A `sub ecx, [ecx-4]; jmp body` thunk of the image: its body and the thunk not hooked (only the image's vtable reaches them:
// the body trapped), and our table's slot the compiler's thunk of the same form (taking the vtordisp off, reaching our body:
// the tests above run it).
void CheckOwnThunk(difftest::Context &ctx, uint32_t thunk, uint32_t body, size_t slot, const char *name)
{
    const uint8_t *code = ctx.image.At<uint8_t>(thunk);
    ++ctx.cases;
    if (!(code[0] == 0x2b && code[1] == 0x49 && code[2] == 0xfc && code[3] == 0xe9)) {
        ctx.Fail("%s %x: not a vtordisp thunk", name, thunk);
        return;
    }
    int32_t rel;
    std::memcpy(&rel, code + 4, 4);
    if (thunk + 8 + rel != body) ctx.Fail("%s %x: the body is %x, not %x", name, thunk, thunk + 8 + rel, body);
    if (GameAddress<uint32_t>(cLODLevelsTable::kParserVTable)[slot] - ImageBase() != thunk) ctx.Fail("%s: the image's slot %zu is not %x", name, slot, thunk);
    if (HookAt(thunk)) ctx.Fail("%s %x: the thunk is hooked (thunks are not hook points)", name, thunk);
    if (HookAt(body)) ctx.Fail("%s %x: the body %x is hooked (only the image's vtable reaches it: trapped)", name, thunk, body);
    const auto *ours = static_cast<const uint8_t *>(OurSlot(cLODLevelsTable::kParserVTable, slot));
    if (!(ours[0] == 0x2b && ours[1] == 0x49 && ours[2] == 0xfc && ours[3] == 0xe9) || InImage(P(Follow(ours))))
        ctx.Fail("%s: our slot %zu is not a vtordisp thunk into our code", name, slot);
}

} // namespace

// Every shifted thunk of the two faces (+0x1bc: 0xe767d0 slots 0..2; +0x1c4: 0xe767e0, all but 0, 1, 9 and the folded
// 11, 45; 33 shares 32's), the image's thunk against our table's slot, each with its cBaseParser body's adapter standing
// in; the three own thunks (slots 0, 1, 9: their bodies, unhooked, and our slots' thunk form); slot 33 against the image's
// shared entry; slots 11 and 45 (shifted thunks into folded bodies: a bare `ret` and the version word) against our
// table's slots on random buffers.
DIFF_TEST(LODLevelsTable_FaceThunks, 0xab7448)
{
    std::mt19937 g(0xab7448);
#define X(rva, adapter) Check<&cBaseParserAdapters::adapter>::Run(ctx, rva, #adapter, g);
    X(0xab7448, QueryInterface)
    X(0xab6cd2, AddRef)
    X(0xab7765, Release)
    X(0xab77ce, SetVersionRange)
    X(0xab77e4, SetContextState)
    X(0xab774f, RegisterCommand)
    X(0xab79b1, UnregisterCommand)
    X(0xab79a6, UnregisterCommandObject)
    X(0xab775a, RegisterMetaCommand)
    X(0xab7770, RestartViaReset)
    X(0xab7331, ResetBlocks)
    X(0xab7398, RunFile)
    X(0xab73c4, RunFiles)
    X(0xab73b9, RunText)
    X(0xab738d, RunLine)
    X(0xab7985, PushOpenBlock)
    X(0xab7990, PushMetaBlock)
    X(0xab6e76, PopMetaBlock)
    X(0xab7805, RunExpandedText)
    X(0xab743d, PushNamespace)
    X(0xab7427, PopNamespace)
    X(0xab7432, PurgeNamespace)
    X(0xab6f2f, GetFunctions)
    X(0xab77ef, SetOutput)
    X(0xab77fa, SetHandler)
    X(0xab77d9, SetSource)
    X(0xab79bc, FindVariable)
    X(0xab6d49, GetNamespacePath)
    X(0xab799b, ExpandVariables)
    X(0xab7382, EvalBool)
    X(0xab73cf, EvalFloat)
    X(0xab73da, EvalInt)
    X(0xab7406, EvalVector2)
    X(0xab7411, EvalVector3)
    X(0xab741c, EvalVector4)
    X(0xab73e5, EvalColorRGBA)
    X(0xab73f0, EvalColorARGB)
    X(0xab73fb, EvalColorRGB)
    X(0xab7326, CommandCount)
    X(0xab6d28, CommandAt)
    X(0xab72a0, IsInitialised)
    X(0xab7295, IsCaseSensitive)
    X(0xab7314, GetText)
    X(0xab73ae, GetFileName)
    X(0xab73a3, GetLine)
    X(0xab6d54, HasDefinition)
    X(0xab6d33, HasCommand)
    X(0xab797a, GetSource)
#undef X
    CheckOwnThunk(ctx, 0xab7203, 0xab7210, 0, "Initialise");
    CheckOwnThunk(ctx, 0xab794c, 0xab7960, 1, "Shutdown");
    CheckOwnThunk(ctx, 0xab6cfd, 0xab6d10, 9, "Reset");
    // The image's slot-33 entry is slot 32's thunk (EvalUint folded into EvalInt); ours is EvalUint's thunk, run against it.
    ++ctx.cases;
    if (GameAddress<uint32_t>(cLODLevelsTable::kParserVTable)[33] != GameAddress<uint32_t>(cLODLevelsTable::kParserVTable)[32])
        ctx.Fail("slot 33 is not slot 32's thunk");
    Check<&cBaseParserAdapters::EvalInt>::Run(ctx, 0xab73da, "EvalUint", g, 33);

    // Slots 11 and 45: shifted thunks into folded bodies (not hookable); no stand-in (the bodies are run), the buffer's words random.
    ++ctx.cases;
    if (HookAt(0xab6d3e) || HookAt(0xab79c7) || GameAddress<uint32_t>(cLODLevelsTable::kParserVTable)[11] - ImageBase() != 0xab6d3e ||
        GameAddress<uint32_t>(cLODLevelsTable::kParserVTable)[45] - ImageBase() != 0xab79c7 ||
        std::memcmp(ctx.image.At<uint8_t>(0xab6d3e), kShiftedPrefix, 7) != 0 ||
        std::memcmp(ctx.image.At<uint8_t>(0xab79c7), kShiftedPrefix, 7) != 0) {
        ctx.Fail("slots 11 / 45: hooked, or not the image's shifted thunks");
        return;
    }
    const void *noOp = OurSlot(cLODLevelsTable::kParserVTable, 11), *version = OurSlot(cLODLevelsTable::kParserVTable, 45);
    for (int i = 0; i < 64; ++i) {
        Junk(g, gBuffer, sizeof(gBuffer));
        const int32_t d = ThunkVtordisp(g, i % 24);
        uint8_t *face = gBuffer + 0x200;
        std::memcpy(face - 4, &d, 4);
        using VersionFn = int32_t(__fastcall *)(void *, void *);
        const int32_t a = ctx.Original<VersionFn>(0xab79c7)(face, nullptr);
        const int32_t b = reinterpret_cast<VersionFn>(version)(face, nullptr);
        using NoOpFn = void(__fastcall *)(void *, void *);
        std::vector<uint8_t> before(gBuffer, gBuffer + sizeof(gBuffer));
        ctx.Original<NoOpFn>(0xab6d3e)(face, nullptr);
        reinterpret_cast<NoOpFn>(noOp)(face, nullptr);
        ++ctx.cases;
        if (a != b) ctx.Fail("slot 45 vtordisp %d: %d / %d", d, a, b);
        if (std::memcmp(before.data(), gBuffer, sizeof(gBuffer)) != 0) ctx.Fail("slot 11 wrote to the buffer");
    }
}

namespace {

// The allocator service (cache 0x10c95d4, guard 0x10c95d8 as after its first use; tests/gz_parser_run_text.cpp's).
uint32_t __fastcall ServiceNop(void *, void *) { return 0; }
void *__fastcall ServiceAlloc(void *, void *, uint32_t n) { return std::malloc(n ? n : 1); }
void __fastcall ServiceFree(void *, void *, void *p) { std::free(p); }
void *gServiceVTable[5] = {reinterpret_cast<void *>(&ServiceNop), reinterpret_cast<void *>(&ServiceNop), reinterpret_cast<void *>(&ServiceNop),
                           reinterpret_cast<void *>(&ServiceAlloc), reinterpret_cast<void *>(&ServiceFree)};
void *gServiceObject = gServiceVTable;

struct ServiceFake {
    void **cache;
    int32_t *guard;
    void *savedCache;
    int32_t savedGuard;
    explicit ServiceFake(difftest::Context &ctx)
        : cache(ctx.image.At<void *>(0x10c95d4)), guard(ctx.image.At<int32_t>(0x10c95d8)), savedCache(*cache), savedGuard(*guard)
    {
        *cache = &gServiceObject;
        *guard = INT32_MIN;
    }
    ~ServiceFake()
    {
        *cache = savedCache;
        *guard = savedGuard;
    }
};

// The RZ heap the parser's line and argument code allocates from (tests/gz_parser_run.cpp's stand-ins).
void *__cdecl TestRzMalloc(uint32_t bytes) { return std::malloc(bytes ? bytes : 1); }
void __cdecl TestRzFree(void *p) { std::free(p); }
struct RzHeap {
    shape::StandIn rzMalloc{0x1be3b0, &RZMemory::Malloc, &TestRzMalloc};
    shape::StandIn rzFree{0x1be3a1, &RZMemory::Free, &TestRzFree};
};

} // namespace

// A whole table running synthetic LOD text: 1..30 lines "LOD <level> <size>" (levels -5..40, sizes 0..2000, some written
// with a leading zero), on the original's side a table built (0xab6b00), initialised (thunk 0xab7203) and run by the
// image; on ours built and initialised by our code with our command body patched over the image's 0xab6e90. The text
// runs through the game's face vtable (slot 14, the image's RunText and evaluator on both sides). Compared: the rows and
// the command count (face slot 40); each table then destroyed by its own side's deleting destructor.
DIFF_TEST(LODLevelsTable_RunText, 0xab6e90)
{
    Allocators allocators;
    ServiceFake service(ctx);
    RzHeap heap;
    std::mt19937 g(0x10d);
    using RunTextFn = void(__thiscall *)(void *, char *, uint32_t, const char *);
    using CountFn = uint32_t(__thiscall *)(void *);
    for (int round = 0; round < 60; ++round) {
        std::string text;
        const int lines = 1 + static_cast<int>(g() % 30);
        for (int i = 0; i < lines; ++i) {
            const int level = static_cast<int>(g() % 46) - 5;
            const int size = static_cast<int>(g() % 2001);
            text += "LOD " + std::to_string(level) + " " + (g() % 5 == 0 ? "0" : "") + std::to_string(size) + "\n";
        }
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            auto *t = static_cast<cLODLevelsTable *>(::operator new(cLODLevelsTable::kSize));
            void *face;
            if (side == 0) {
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xab6b00)(t, 1);
                face = reinterpret_cast<uint8_t *>(t) + 0x1c4;
                ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0xab7203)(face, 1);
            } else {
                new (t) cLODLevelsTable;
                face = reinterpret_cast<uint8_t *>(t) + 0x1c4;
                t->Initialise(1);
            }
            std::vector<char> buffer(text.begin(), text.end());
            buffer.push_back(0);
            {
                std::unique_ptr<shape::CodePatch> ours;
                if (side == 1) ours = std::make_unique<shape::CodePatch>(0xab6e90u, MemberAddress(&cLODCommand::Execute));
                const auto run = (*reinterpret_cast<RunTextFn *const *>(face))[14];
                run(face, buffer.data(), static_cast<uint32_t>(buffer.size() - 1), "lod.txt");
            }
            const uint32_t commands = (*reinterpret_cast<CountFn *const *>(face))[40](face);
            got[side] = Levels(t) + " commands " + std::to_string(commands);
            if (side == 0) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xab6c50)(t, 1);
            else delete t;
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d:\n%s\n%s\n----\n%s", round, text.c_str(), got[0].c_str(), got[1].c_str());
        if (round == 0 && got[0].find("size 0 ") == 0) ctx.Fail("the original's table took no rows:\n%s", text.c_str());
    }
}
