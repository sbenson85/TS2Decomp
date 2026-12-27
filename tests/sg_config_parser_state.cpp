// Differential tests for nTSSG::cConfigParserState and its four commands (lane 261126n, scenegraph wave 1;
// src/sg/cConfigParserState.h, src/hook/tables/cConfigParserState.cpp).
//
// The class is a real cBaseParser derivative (since lane 261201s): the constructor runs cBaseParser's constructor for real on
// both sides and is compared as the parser Form of the whole object; the destructors and the faces' own bodies (QueryInterface,
// Initialise, Reset, FindVariable) run on objects built of the same junk and random lists on both sides, with the cBaseParser
// bodies they call stood in for (the image's on the original's side, our member's body on ours, each logging); ours are reached
// through the compiler's vtordisp thunks in our face tables, as the original's through the image's. The faces' other slots (the
// compiler's thunks into cBaseParser's bodies) are run against the image's thunks; a whole parser built by the image is compared
// with ours through its own tables. The commands run on a state with random lists and a fake argument list (cIArguments slot 11,
// PositionalExactly, the call the commands make: logged, sometimes throwing).
//
// Narrowing (tests/sg_config_parser_state.cpp, Initialise): a registered command's 16 bytes are compared by words 0..2 (vtable,
// parser, count: what cCommand's constructor writes). Word 3 (cCommandT's state) is written by neither side's Initialise (the
// state is set later by SetContextState); the original's block holds the allocator's fill there, which the test checks, ours
// whatever the heap left.
#define NOMINMAX
#include "code_patch.h"
#include "command_parser.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "gz_base_parser_form.h"
#include "shape.h"

#include "gz/CommandParser.h"
#include "gz/cBaseParser.h"
#include "hook/hooks.h"
#include "rz/cRZString.h"
#include "sg/cConfigParserState.h"
#include "gz_base_parser_bodies.h"

#include <malloc.h>

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

namespace cp = nGZCommandParser;
using cp::cBaseParser;
using cp::cBaseParserAdapters;
using nTSSG::cConfigParserState;
using State = cConfigParserState;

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
const uint8_t *gObj = nullptr; // the object of the side running: `this` pointers are logged as offsets in it
int gSide = 0;
uint32_t gBaseResult = 0;

std::string Offset(const void *p) { return Hex(P(p) - P(gObj)); }

uint32_t ImageBase() { return P(GameAddress<void>(0)); }
bool InImage(uint32_t p) { return p - ImageBase() < 0x1800000u; }
// A vtable pair's table of ours is written as the game's (tests/vt_pairs.h).
std::string WordText(uint32_t w) { w = vtpair::ToGame(w); return InImage(w) ? "i" + Hex(w - ImageBase()) : Hex(w); }

// The words the lists and commands are drawn from: empty, one character, a name, printf specifiers, 15 and 16 characters
// (the inline buffer's edge), 40, and 5000 (a block of 4 KB and more).
const std::string &Long5000()
{
    static const std::string s = [] {
        std::string t(5000, 'x');
        for (size_t i = 0; i < t.size(); ++i) t[i] = static_cast<char>('a' + i % 23);
        return t;
    }();
    return s;
}
const char *PoolText(uint32_t i)
{
    static const char *const kPool[] = {"", "a", "a-walk-anim", "%s%d%%", "fifteen_chars__", "sixteen_chars___",
                                        "a resource name of forty characters long"};
    i %= 8;
    return i < 7 ? kPool[i] : Long5000().c_str();
}

// ---- the lists (std::vector<cRZString> as the class's commands fill them) --------------------------------------------------

cRZStringVector *Lists(State *o) { return &o->mPreloadAnims; }

// Null; empty with storage; or 0..4 strings at capacity exactly, one or three more.
void FillList(cRZStringVector &list, std::mt19937 &g)
{
    const uint32_t mode = g() % 6;
    if (mode == 0) {
        list.mFirst = list.mLast = list.mEnd = nullptr;
        return;
    }
    static const uint32_t kExtra[] = {0, 1, 3};
    const uint32_t n = mode == 1 ? 0 : g() % 5;
    const uint32_t cap = n + (mode == 1 ? 1 + g() % 3 : kExtra[g() % 3]);
    if (cap == 0) {
        list.mFirst = list.mLast = list.mEnd = nullptr;
        return;
    }
    auto *block = static_cast<cRZString *>(::operator new(cap * sizeof(cRZString)));
    for (uint32_t i = 0; i < n; ++i) {
        block[i].Construct(PoolText(g()));
        block[i].mRefCount = g() % 4;
    }
    list.mFirst = block;
    list.mLast = block + n;
    list.mEnd = block + cap;
}

void DescribeList(std::string &s, const cRZStringVector &list)
{
    if (!list.mFirst) {
        s += " [null " + Hex(P(list.mLast)) + " " + Hex(P(list.mEnd)) + "]";
        return;
    }
    s += " [" + std::to_string(list.mLast - list.mFirst) + "/" + std::to_string(list.mEnd - list.mFirst);
    for (const cRZString *e = list.mFirst; e < list.mLast; ++e) {
        s += " {" + WordText(*reinterpret_cast<const uint32_t *>(e)) + " rc " + Hex(e->mRefCount) + " " +
             std::to_string(e->mString.size()) + "/" + std::to_string(e->mString.capacity()) + " '" +
             e->mString.substr(0, 24) + "'}";
    }
    s += "]";
}

// The word at `off` in an object (the virtual bases' words, which the class reaches only through its faces).
uint32_t &At(void *o, size_t off) { return *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(o) + off); }
uint32_t At(const void *o, size_t off) { return *reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(o) + off); }

uint32_t Fnv(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}

// The object as the bodies leave it: the cBaseParser part (its bytes' hash: nobody here writes it), the lot, the faces' words,
// the lists.
std::string Describe(const State *o)
{
    std::string s = "base " + Hex(Fnv(reinterpret_cast<const uint8_t *>(o), 0x1ac)) + " lot " + Hex(static_cast<uint32_t>(o->mLot)) +
                    " faces " + Hex(At(o, 0x1e0)) + " " + WordText(At(o, 0x1e4)) + " " + Hex(At(o, 0x1e8)) + " " +
                    WordText(At(o, 0x1ec)) + " " + WordText(At(o, 0x1f0)) + " lists";
    for (int i = 0; i < 4; ++i) DescribeList(s, Lists(const_cast<State *>(o))[i]);
    return s;
}

// ---- an object for the body tests ----------------------------------------------------------------------------------------------
// kSize + 0x80 bytes of junk with what the bodies read: the vbtable (+8, the game's), the vtordisps zero, the faces' vtables (the
// cIBaseParser one a copy of the game's with some slots replaced, the cIGZUnknown one a fake), random lists and lot.

struct FaceVTable {
    void *slots[51];
    explicit FaceVTable(difftest::Context &ctx) { std::memcpy(slots, ctx.image.At(State::kParserVTable), sizeof(slots)); }
};

// The cIGZUnknown face's slot 1 (AddRef, which QueryInterface calls): logged.
uint32_t __fastcall FakeAddRef(void *face, void *)
{
    gLog += "AddRef on " + Offset(face) + "\n";
    return 7;
}
void *gUnknownVt[3] = {nullptr, reinterpret_cast<void *>(&FakeAddRef), nullptr};

State *NewObject(std::mt19937 &g, const FaceVTable *face)
{
    auto *o = static_cast<State *>(::operator new(State::kSize + 0x80));
    Junk(g, o, State::kSize + 0x80);
    At(o, 0x008) = P(GameAddress<void>(State::kVbTable));
    At(o, 0x1e0) = 0; // the vtordisps
    At(o, 0x1e8) = 0;
    At(o, 0x1e4) = P(gUnknownVt);
    At(o, 0x1ec) = face ? P(face->slots) : P(GameAddress<void>(State::kParserVTable));
    At(o, 0x1f0) = P(GameAddress<void>(State::kFace2VbTable));
    for (int i = 0; i < 4; ++i) FillList(Lists(o)[i], g);
    return o;
}

void FreeObject(State *o)
{
    for (int i = 0; i < 4; ++i) Lists(o)[i].Tidy();
    ::operator delete(o);
}

// Two objects made from the same junk and lists (one generator state each).
struct Pair {
    State *o[2];
    explicit Pair(uint32_t seed, const FaceVTable *face = nullptr)
    {
        for (int side = 0; side < 2; ++side) {
            std::mt19937 g(seed);
            o[side] = NewObject(g, face);
        }
    }
    ~Pair()
    {
        FreeObject(o[0]);
        FreeObject(o[1]);
    }
};

// The frees in order: a list's block by its list, the others by size.
std::string Frees(const difftest::FreeRecorder &frees, const void *const blocks[4])
{
    std::string s = "frees " + std::to_string(frees.Count()) + (frees.Overflowed() ? " overflow" : "") + ":";
    const void *live[4] = {blocks[0], blocks[1], blocks[2], blocks[3]};
    for (size_t i = 0; i < frees.Count(); ++i) {
        int which = -1;
        for (int k = 0; k < 4; ++k)
            if (live[k] && frees.Pointer(i) == live[k]) which = k;
        // A list's block is named once: the later frees at its address are of blocks the heap gave out again there.
        if (which >= 0) live[which] = nullptr;
        s += which >= 0 ? " list" + std::to_string(which) : " " + std::to_string(frees.Size(i));
    }
    return s;
}

struct Blocks {
    const void *at[4];
    explicit Blocks(State *o)
    {
        for (int k = 0; k < 4; ++k) at[k] = Lists(o)[k].mFirst;
    }
    std::string Moved(State *o) const
    {
        std::string s = " storage";
        for (int k = 0; k < 4; ++k) s += at[k] == Lists(o)[k].mFirst ? " same" : " moved";
        return s;
    }
};

// The first line where two multi-line texts differ, and the text up to there (the head of each side's line).
std::string Diff(const std::string &a, const std::string &b)
{
    size_t i = 0, line = 0, start = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) {
        if (a[i] == '\n') {
            ++line;
            start = i + 1;
        }
        ++i;
    }
    auto lineAt = [&](const std::string &t) {
        size_t e = t.find('\n', start);
        std::string l = t.substr(start, e == std::string::npos ? std::string::npos : e - start);
        return l.size() > 400 ? l.substr(0, 400) + "..." : l;
    };
    size_t col = i - start;
    auto cut = [&](std::string l) { return col > 60 ? "..." + l.substr(std::min(col - 60, l.size())) : l; };
    return "line " + std::to_string(line) + " col " + std::to_string(col) + "\n  A: " + cut(lineAt(a)) + "\n  B: " + cut(lineAt(b));
}

int32_t Vtordisp(std::mt19937 &g, int round) { return round % 4 == 3 ? 0x20 + 4 * static_cast<int32_t>(g() % 8) : 0; }

// What the faked calls throw: the layout cptest::CaptureThrown reads (a vtable word, then the text).
struct FakeError {
    uint32_t vtable;
    std::string text;
};

// ---- stand-ins for the cBaseParser calls ---------------------------------------------------------------------------------------
// Both sides' bodies take the face cBaseParser has (+0x1b0 cIGZUnknown, +0x1b8 cIBaseParser of its part), as virtuals its
// virtual bases introduce do; so one stand-in serves both.

const State *AsObject(const cBaseParser *p) { return reinterpret_cast<const State *>(p); }

bool BaseQueryInterface(const cBaseParser *p, uint32_t iid, void **out)
{
    gLog += "base QueryInterface this " + Offset(p) + " iid " + Hex(iid) + " out " + (out ? Offset(out) : std::string("null")) + "\n";
    return (gBaseResult & 1) != 0;
}
bool __fastcall FaceBaseQueryInterface(void *face, void *, uint32_t iid, void **out)
{
    return BaseQueryInterface(cBaseParser::FromUnknownFace(face), iid, out);
}

bool BaseInitialise(const cBaseParser *p, uint32_t caseSensitive)
{
    gLog += "base Initialise this " + Offset(p) + " case " + Hex(caseSensitive & 0xff) + "\n" + Describe(AsObject(p)) + "\n";
    return (gBaseResult & 1) != 0;
}
bool __fastcall FaceBaseInitialise(void *face, void *, uint32_t caseSensitive)
{
    return BaseInitialise(cBaseParser::FromParserFace(face), caseSensitive);
}

void BaseReset(const cBaseParser *p) { gLog += "base Reset this " + Offset(p) + "\n" + Describe(AsObject(p)) + "\n"; }
void __fastcall FaceBaseReset(void *face, void *) { BaseReset(cBaseParser::FromParserFace(face)); }

// FindVariable's: the variables planted for the round (name -> value), a throw at call `gThrowAt` (1-based; 0 none).
std::map<std::string, const char *> gVariables;
int gCalls = 0, gThrowAt = 0;
const char *BaseFindVariable(const cBaseParser *p, const char *name)
{
    ++gCalls;
    gLog += "base FindVariable this " + Offset(p) + " '" + std::string(name).substr(0, 64) + "' length " +
            std::to_string(std::strlen(name)) + "\n";
    if (gCalls == gThrowAt) throw FakeError{0x1234, "lookup failed"};
    const auto it = gVariables.find(name);
    return it == gVariables.end() ? nullptr : it->second;
}
const char *__fastcall FaceBaseFindVariable(void *face, void *, const char *name)
{
    return BaseFindVariable(cBaseParser::FromParserFace(face), name);
}

// The destructor's base call (0xafe1b0) takes the part itself on both sides: the words the destructor stored, mapped to the
// image's tables (the original's object holds the image's, ours ours), and the lists as left.
void __fastcall BaseDestruct(cBaseParser *self, void *)
{
    const uint32_t *w = reinterpret_cast<const uint32_t *>(self);
    auto vt = [&](size_t off) { return Hex(vtpair::ToGame(w[off / 4])); };
    gLog += "base Destruct this " + Offset(self) + " vtables " + vt(0) + " " + vt(0x1e4) + " " + vt(0x1ec) + " vtordisps " +
            Hex(w[0x1e0 / 4]) + " " +
            Hex(w[0x1e8 / 4]) + " lists";
    for (size_t off = 0x1ac; off < 0x1dc; off += 4) gLog += " " + Hex(w[off / 4]);
    gLog += "\n";
}

// Face slot 2 (SetVersionRange) and 4 (RegisterCommand): logged; the commands freed.
void __fastcall FakeSetVersionRange(void *face, void *, int32_t low, int32_t high)
{
    gLog += "range on " + Offset(face) + " " + std::to_string(low) + " " + std::to_string(high) + "\n";
}
void __fastcall FakeRegisterCommand(void *face, void *, void *command)
{
    gLog += "command on " + Offset(face);
    if (command) {
        const uint32_t *w = static_cast<const uint32_t *>(command);
        // cCommand's constructor's words (vtable, parser, count) and the block's size; word 3 (the state) is unwritten (see the
        // narrowing above): the original's still holds the allocator's fill.
        gLog += " vtable " + WordText(w[0]) + " parser " + Hex(w[1]) + " count " + Hex(w[2]) + " block " + std::to_string(_msize(command));
        if (gSide == 0 && w[3] != 0xa5a5a5a5u) gLog += " state written " + Hex(w[3]);
        ::operator delete(command);
    } else {
        gLog += " null";
    }
    gLog += "\n";
}

// Runs a face's slot through the image's entry (the original's) or our table's (the compiler's thunk), on the face moved by a
// vtordisp (the thunk takes it off).
// Our face table's slot (the compiler's thunk).
const void *OurSlot(uint32_t table, size_t slot) { return vtpair::OurTable(table)[slot]; }

// R the entry's result type (the face entries are __fastcall with an unused edx, ecx the face).
template <class R, class... A>
std::string RunFace(int side, uint32_t entry, const void *ours, difftest::Context &ctx, State *o, uint32_t faceOffset, int32_t vtordisp,
                    A... args)
{
    using Sig = R(__fastcall *)(void *, void *, A...);
    uint8_t *faceAt = reinterpret_cast<uint8_t *>(o) + faceOffset + vtordisp;
    struct Restore { // also when a throw escapes the body
        uint8_t *at;
        alignas(4) uint8_t saved[8];
        ~Restore() { std::memcpy(at, saved, 8); }
    } restore{faceAt - 4, {}};
    std::memcpy(restore.saved, faceAt - 4, 8);
    std::memcpy(faceAt - 4, &vtordisp, 4);
    if (vtordisp) std::memcpy(faceAt, reinterpret_cast<uint8_t *>(o) + faceOffset, 4); // the face's vtable word moves too
    const Sig fn = side == 0 ? ctx.Original<Sig>(entry) : reinterpret_cast<Sig>(ours);
    if constexpr (std::is_void_v<R>) {
        fn(faceAt, nullptr, args...);
        return "-> void";
    } else {
        const R r = fn(faceAt, nullptr, args...);
        uintptr_t word;
        if constexpr (std::is_pointer_v<R>) word = reinterpret_cast<uintptr_t>(r);
        else word = static_cast<uintptr_t>(r);
        return "-> " + Hex(static_cast<uint32_t>(word) & (std::is_same_v<R, bool> ? 0xffu : 0xffffffffu));
    }
}

} // namespace

// 0x3a1ae0 (__thiscall, ret 4): the whole parser (flag 1, and flags with other bits) and the parser as a base (flag 0, the
// virtual bases' words then left as the caller had them). Compared: the result and the parser Form of the whole object (the
// vtable and vbtable words checked per side, then blanked; the lists, lot and vtordisps as raw bytes).
DIFF_TEST(ConfigParser_Construct, 0x3a1ae0)
{
    Allocators allocators;
    using Fn = void *(__thiscall *)(void *, uint32_t);
    auto orig = ctx.Original<Fn>(0x3a1ae0);
    auto ours = reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cConfigParserState_Constructor));
    std::mt19937 g(0x3a1ae0);
    for (int round = 0; round < 40; ++round) {
        const uint32_t flag = round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : (g() | 1u);
        alignas(16) uint8_t a[State::kSize], b[State::kSize];
        Junk(g, a, sizeof(a));
        if (!flag) {
            const uint32_t vb = P(GameAddress<void>(State::kVbTable));
            const uint32_t face2 = P(GameAddress<void>(State::kFace2VbTable));
            std::memcpy(a + 8, &vb, 4);
            std::memcpy(a + 0x1f0, &face2, 4);
        }
        std::memcpy(b, a, sizeof(a));
        void *ra = orig(a, flag);
        void *rb = ours(b, flag);
        ++ctx.cases;
        if (ra != a || rb != b) ctx.Fail("round %d: returned %p / %p, expected this", round, ra, rb);
        std::vector<uint8_t> forms[2];
        uint8_t *objects[2] = {a, b};
        for (int side = 0; side < 2; ++side) {
            std::vector<uint8_t> copy(objects[side], objects[side] + State::kSize);
            struct Word {
                size_t off;
                uint32_t table;
            };
            const Word words[] = {{0x000, State::kVTable}, {0x1e4, State::kUnknownVTable}, {0x1ec, State::kParserVTable},
                                  {0x008, State::kVbTable}, {0x1f0, State::kFace2VbTable}};
            for (const Word &w : words) {
                // Each side's object holds its own side's tables; the virtual base tables' words, which a constructor called
                // for a base leaves alone, the caller's (the image's).
                const bool vbWord = w.off == 0x008 || w.off == 0x1f0;
                const vtpair::Side who = side == 0 || (!flag && vbWord) ? vtpair::Side::Original : vtpair::Side::Ours;
                if (!vtpair::IsTableOf(parserform::Word(copy.data(), w.off), who, w.table))
                    ctx.Fail("round %d (flag %08x): side %d word %03zx is %08x, not its side's table %x", round, flag, side, w.off,
                             parserform::Word(copy.data(), w.off), w.table);
                std::memset(copy.data() + w.off, 0, 4);
            }
            forms[side] = parserform::ParserForm(copy.data(), copy.size(), true);
        }
        if (forms[0] != forms[1])
            ctx.Fail("round %d (flag %08x): the objects differ from byte %ld", round, flag, parserform::FirstDiff(forms[0], forms[1]));
        const auto *oa = reinterpret_cast<const State *>(a);
        if (oa->mPreloadAnims.mFirst || oa->mPrecompositeUsers.mEnd || oa->mLot != 0 || At(oa, 0x1e0) != 0)
            ctx.Fail("round %d: the original's object does not have the layout's fields", round);
        for (uint8_t *object : objects) parserform::TearDownParser(*reinterpret_cast<cBaseParser *>(object));
    }
}

namespace {

// The destructor tests: both sides' objects destroyed by the side's destructor (the base destructor, 0xafe1b0, stood in for on
// both), compared by the log (the base call), the frees in order and whether the object itself was freed.
template <class Run> void RunDestroy(difftest::Context &ctx, uint32_t seed, Run run)
{
    Allocators allocators;
    shape::StandIn base(0xafe1b0u, &nGZCommandParser::AN_cBaseParser_Destructor, &BaseDestruct);
    std::mt19937 g(seed);
    for (int round = 0; round < 80; ++round) {
        const uint32_t flags = round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : g();
        const uint32_t objectSeed = g();
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 og(objectSeed);
            State *o = NewObject(og, nullptr);
            // The words the destructor stores start as junk, so a store left out shows in the base call's log.
            At(o, 0x1e4) = og();
            At(o, 0x1ec) = og();
            At(o, 0x1e0) = og();
            At(o, 0x1e8) = og();
            gObj = reinterpret_cast<const uint8_t *>(o);
            gLog.clear();
            const Blocks blocks(o);
            bool freed;
            std::string frees;
            void *r;
            {
                difftest::FreeRecorder recorder;
                r = run(side, o, flags);
                recorder.Stop();
                freed = recorder.Freed(o);
                frees = Frees(recorder, blocks.at);
            }
            got[side] = gLog + "-> " + Offset(r) + " object freed " + std::to_string(freed) + " " + frees;
            if (!freed) ::operator delete(o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (flags %08x): %s", round, flags, Diff(got[0], got[1]).c_str());
    }
}

} // namespace

// 0x3a1c00 (__thiscall, plain ret): the vtables and vtordisps stored again, the lists destroyed and freed in reverse order, the
// base destructor. The object is not freed.
DIFF_TEST(ConfigParser_Destruct, 0x3a1c00)
{
    using Fn = void(__thiscall *)(void *);
    auto orig = ctx.Original<Fn>(0x3a1c00);
    auto ours = reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cConfigParserState_Destructor));
    RunDestroy(ctx, 0x3a1c00, [&](int side, State *o, uint32_t) -> void * {
        if (side == 0) orig(o);
        else ours(o);
        return o;
    });
}

// Primary slot 0 (0x3a1c80, ret 4; ours our table's slot 0): flags 0, 1 and others; the memory freed when bit 0 is set.
DIFF_TEST(ConfigParser_DeletingDestructor, 0x3a1c80)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    auto orig = ctx.Original<Fn>(0x3a1c80);
    auto ours = reinterpret_cast<Fn>(const_cast<void *>(OurSlot(State::kVTable, 0)));
    RunDestroy(ctx, 0x3a1c80, [&](int side, State *o, uint32_t flags) -> void * {
        if (side == 0) return orig(o, flags);
        return ours(o, flags);
    });
}

// The cIGZUnknown face's slot 0 (the image's 0x3a23c2, ret 8, takes the vtordisp off and goes on to the body 0x3a23d0; ours the
// compiler's thunk in our table, the same way into ours): kIID gives the
// object (AddRef through the cIGZUnknown face found by the vbtable), other ids (kIID +-1, cBaseParser's 1 and 0x95035f4, 0,
// random) cBaseParser's QueryInterface (0xb05940, stood in for: its result 0 or 1) on the part's face; out null for those too.
DIFF_TEST(ConfigParser_QueryInterface, 0x3a23d0)
{
    Allocators allocators;
    shape::StandIn base(0xb05940u, parserbodies::QueryInterface(), &FaceBaseQueryInterface);
    shape::CodePatch ourBase(parserbodies::QueryInterface(), shape::CodeOf(&FaceBaseQueryInterface));
    std::mt19937 g(0x3a23c2);
    for (int round = 0; round < 96; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        const uint32_t kinds[] = {State::kIID, State::kIID + 1, State::kIID - 1, 1u, 0x95035f4u, 0u, g()};
        const uint32_t iid = kinds[round % 7];
        const bool nullOut = iid != State::kIID && round % 5 == 2;
        gBaseResult = (round / 7) & 1;
        Pair pair(g());
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            State *o = pair.o[side];
            gObj = reinterpret_cast<const uint8_t *>(o);
            gLog.clear();
            void **out = nullOut ? nullptr : reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(o) + State::kSize + 0x40);
            if (out) *out = reinterpret_cast<void *>(static_cast<uintptr_t>(0x5a5a5a5au));
            const std::string r = RunFace<bool>(
                side, 0x3a23c2, OurSlot(State::kUnknownVTable, 0), ctx, o, 0x1e4, vtordisp, iid, out);
            got[side] = gLog + r + " out " + (out ? (P(*out) == 0x5a5a5a5au ? std::string("untouched") : Offset(*out)) : std::string("null")) +
                        "\n" + Describe(o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (iid %08x vtordisp %d): %s", round, iid, vtordisp, Diff(got[0], got[1]).c_str());
        if (round == 0 && got[0].find("AddRef on 1e4") == std::string::npos) ctx.Fail("kIID: the original did not AddRef:\n%s", got[0].c_str());
    }
}

// The cIBaseParser face's slot 0 (thunk 0x3a2104 -> 0x3a2110, ret 4): the case flag (with junk in the argument's upper bytes), the
// base's result 0 or 1, vtordisps 0 and others. Logged: the base call (its `this`, flag, the object then), the version range, and
// the four commands registered through the face (their words and blocks' sizes).
DIFF_TEST(ConfigParser_Initialise, 0x3a2110)
{
    Allocators allocators;
    FaceVTable face(ctx);
    face.slots[2] = reinterpret_cast<void *>(&FakeSetVersionRange);
    face.slots[4] = reinterpret_cast<void *>(&FakeRegisterCommand);
    shape::StandIn base(0xb02880u, parserbodies::Initialise(), &FaceBaseInitialise);
    shape::CodePatch ourBase(parserbodies::Initialise(), shape::CodeOf(&FaceBaseInitialise));
    std::mt19937 g(0x3a2110);
    for (int round = 0; round < 24; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        const uint32_t arg = (g() & 0xffffff00u) | (round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : (g() & 0xff));
        gBaseResult = round % 5 == 4 ? 0 : 1;
        Pair pair(g(), &face);
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            State *o = pair.o[side];
            gObj = reinterpret_cast<const uint8_t *>(o);
            gSide = side;
            gLog.clear();
            const std::string r = RunFace<bool>(
                side, 0x3a2104, OurSlot(State::kParserVTable, 0), ctx, o, 0x1ec, vtordisp, arg);
            got[side] = gLog + r + "\n" + Describe(o);
        }
        gSide = 0;
        ++ctx.cases;
        if (got[0] != got[1])
            ctx.Fail("round %d (vtordisp %d arg %08x base %u): %s", round, vtordisp, arg, gBaseResult, Diff(got[0], got[1]).c_str());
        if (round == 0 && got[0].find("command on") == std::string::npos) ctx.Fail("the original registered no command:\n%s", got[0].c_str());
    }
}

// The cIBaseParser face's slot 9 (thunk 0x3a1cae -> 0x3a1cc0): the base's Reset (0xaff120, stood in for: the lists as they were
// then), then the four lists emptied. Compared besides the object: the frees in order and whether the lists kept their storage.
DIFF_TEST(ConfigParser_Reset, 0x3a1cc0)
{
    Allocators allocators;
    shape::StandIn base(0xaff120u, parserbodies::Reset(), &FaceBaseReset);
    shape::CodePatch ourBase(parserbodies::Reset(), shape::CodeOf(&FaceBaseReset));
    std::mt19937 g(0x3a1cc0);
    for (int round = 0; round < 100; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        Pair pair(g());
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            State *o = pair.o[side];
            gObj = reinterpret_cast<const uint8_t *>(o);
            gLog.clear();
            const Blocks blocks(o);
            difftest::FreeRecorder recorder;
            const std::string r = RunFace<void>(side, 0x3a1cae, OurSlot(State::kParserVTable, 9), ctx, o,
                                                                               0x1ec, vtordisp);
            recorder.Stop();
            got[side] = gLog + r + "\n" + Frees(recorder, blocks.at) + "\n" + Describe(o) + blocks.Moved(o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (vtordisp %d): %s", round, vtordisp, Diff(got[0], got[1]).c_str());
    }
}

// The cIBaseParser face's slot 27 (thunk 0x3a24dc -> 0x3a24f0, ret 4): "Lot<lot>:<name>" looked up first, then the name when that
// gave null (cBaseParser's FindVariable, 0xb07520, stood in for: planted variables, sometimes a throw at the first or second
// call). Lots 0, -1, INT_MIN, INT_MAX and random; names from the pool (empty, '%' specifiers, the inline buffer's edges, 5000
// characters). Compared: the calls, the result (the planted value's pointer), what was thrown and the frees (the formatted name).
DIFF_TEST(ConfigParser_FindVariable, 0x3a24f0)
{
    Allocators allocators;
    shape::StandIn base(0xb07520u, parserbodies::FindVariable(), &FaceBaseFindVariable);
    shape::CodePatch ourBase(parserbodies::FindVariable(), shape::CodeOf(&FaceBaseFindVariable));
    static const char kLotValue[] = "the lot's value", kValue[] = "the value";
    std::mt19937 g(0x3a24f0);
    int found[3] = {};
    for (int round = 0; round < 160; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        const int32_t lots[] = {0, -1, INT_MIN, INT_MAX, 7, static_cast<int32_t>(g())};
        const int32_t lot = lots[round % 6];
        const char *name = PoolText(g());
        gVariables.clear();
        char lotName[5100];
        std::snprintf(lotName, sizeof(lotName), "Lot%d:%s", lot, name);
        const uint32_t plant = g() % 4; // bit 0: the lot's variable; bit 1: the plain one
        if (plant & 1) gVariables[lotName] = kLotValue;
        if (plant & 2) gVariables[name] = kValue;
        gThrowAt = round % 9 == 4 ? 1 : round % 9 == 7 ? 2 : 0;
        Pair pair(g());
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            State *o = pair.o[side];
            o->mLot = lot;
            gObj = reinterpret_cast<const uint8_t *>(o);
            gLog.clear();
            gCalls = 0;
            std::string r;
            std::string frees;
            cptest::Outcome outcome;
            {
                difftest::FreeRecorder recorder;
                outcome = cptest::RunGuarded([&] {
                    r = RunFace<const char *>(
                        side, 0x3a24dc, OurSlot(State::kParserVTable, 27), ctx, o, 0x1ec, vtordisp, name);
                });
                recorder.Stop();
                const void *none[4] = {};
                frees = Frees(recorder, none);
            }
            got[side] = gLog + r + (outcome.threw ? " threw " + outcome.detail : std::string()) + "\n" + frees + "\n" + Describe(o);
            if (side == 0) {
                if (r.find(Hex(P(kLotValue))) != std::string::npos) ++found[0];
                else if (r.find(Hex(P(kValue))) != std::string::npos) ++found[1];
                if (outcome.threw) ++found[2];
            }
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (lot %d name '%.20s' plant %u): %s", round, lot, name, plant, Diff(got[0], got[1]).c_str());
    }
    ++ctx.cases;
    if (found[0] < 10 || found[1] < 10 || found[2] < 10)
        ctx.Fail("the original found the lot's variable %d times, the plain one %d, threw %d", found[0], found[1], found[2]);
}

// Primary slots 5 (0x3a2440, ret 4: SetLot) and 6 (0x3a1d90: GetLot) on junk, ours our table's slots: the bytes written and the
// result.
DIFF_TEST(ConfigParser_Lot, 0x3a2440)
{
    using SetFn = void(__thiscall *)(void *, int32_t);
    using GetFn = int32_t(__thiscall *)(void *);
    auto ourGet = reinterpret_cast<GetFn>(const_cast<void *>(OurSlot(State::kVTable, 6)));
    auto ourSet = reinterpret_cast<SetFn>(const_cast<void *>(OurSlot(State::kVTable, 5)));
    std::mt19937 g(0x3a2440);
    for (int round = 0; round < 32; ++round) {
        alignas(16) uint8_t a[State::kSize], b[State::kSize];
        Junk(g, a, sizeof(a));
        std::memcpy(b, a, sizeof(a));
        const int32_t lot = round == 0 ? 0 : round == 1 ? -1 : static_cast<int32_t>(g());
        const int32_t ga = ctx.Original<GetFn>(0x3a1d90)(a);
        const int32_t gb = ourGet(b);
        ctx.Original<SetFn>(0x3a2440)(a, lot);
        ourSet(b, lot);
        const int32_t ga2 = ctx.Original<GetFn>(0x3a1d90)(a);
        const int32_t gb2 = ourGet(b);
        ++ctx.cases;
        if (ga != gb || ga2 != gb2 || ga2 != lot) ctx.Fail("round %d: get %d / %d, after set %d / %d (lot %d)", round, ga, gb, ga2, gb2, lot);
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("round %d: the objects differ", round);
    }
}

namespace {

// ---- the faces' shifted thunks ----------------------------------------------------------------------------------------------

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

// `sub ecx, [ecx-4]; sub ecx, 0x34; jmp body`.
const uint8_t kShiftedPrefix[] = {0x2b, 0x49, 0xfc, 0x83, 0xe9, 0x34, 0xe9};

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
    const struct { uint32_t rva; size_t count; } faces[] = {{State::kUnknownVTable, 3}, {State::kParserVTable, 51}};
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
uint32_t BaseFace(uint32_t table) { return table == State::kUnknownVTable ? cBaseParser::kUnknownVTable : cBaseParser::kParserVTable; }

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
            ctx.Fail("%s slot %zu: our thunk reaches %p, our cBaseParser's table %p", name, slot, Follow(ours), ourBody);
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
            if (got[0] != got[1]) ctx.Fail("%s %x vtordisp %d: %s", name, thunk, d, Diff(got[0], got[1]).c_str());
        }
    }
};

// A `sub ecx, [ecx-4]; jmp body` thunk of the image: its body and the thunk not hooked (only the image's vtable reaches them:
// the body trapped), and our table's slot the
// compiler's thunk of the same form (taking the vtordisp off, reaching our body: the tests above run it).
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
    if (GameAddress<uint32_t>(State::kParserVTable)[slot] - ImageBase() != thunk) ctx.Fail("%s: the image's slot %zu is not %x", name, slot, thunk);
    if (HookAt(thunk)) ctx.Fail("%s %x: the thunk is hooked (thunks are not hook points)", name, thunk);
    if (HookAt(body)) ctx.Fail("%s %x: the body %x is hooked (only the image's vtable reaches it: trapped)", name, thunk, body);
    const auto *ours = static_cast<const uint8_t *>(OurSlot(State::kParserVTable, slot));
    if (!(ours[0] == 0x2b && ours[1] == 0x49 && ours[2] == 0xfc && ours[3] == 0xe9) || InImage(P(Follow(ours))))
        ctx.Fail("%s: our slot %zu is not a vtordisp thunk into our code", name, slot);
}

} // namespace

// Every shifted thunk of the faces (+0x1e4: slots 1, 2; +0x1ec: all but 0, 9, 27 and the folded-body 11, 45; 33 shares 32's),
// each against our table's slot, its cBaseParser body stood in for; the own thunks (the cIBaseParser face's slots 0, 9, 27: their
// bodies trapped, ours the compiler's); slots 11 (into the folded no-op 0x140fe0) and 45 (into the folded getter 0x9d6630) against
// ours, called unstood on random buffers.
DIFF_TEST(ConfigParser_FaceThunks, 0x3a1ca3)
{
    std::mt19937 g(0x3a1ca3);
#define X(rva, adapter) Check<&cBaseParserAdapters::adapter>::Run(ctx, rva, #adapter, g);
    X(0x3a1ca3, AddRef)
    X(0x3a2427, Release)
    X(0x3a248f, Shutdown)
    X(0x3a244d, SetVersionRange)
    X(0x3a2463, SetContextState)
    X(0x3a2411, RegisterCommand)
    X(0x3a24d1, UnregisterCommand)
    X(0x3a24c6, UnregisterCommandObject)
    X(0x3a241c, RegisterMetaCommand)
    X(0x3a2432, RestartViaReset)
    X(0x3a22f1, ResetBlocks)
    X(0x3a2312, RunFile)
    X(0x3a233e, RunFiles)
    X(0x3a2333, RunText)
    X(0x3a2307, RunLine)
    X(0x3a24a5, PushOpenBlock)
    X(0x3a24b0, PushMetaBlock)
    X(0x3a1dad, PopMetaBlock)
    X(0x3a2484, RunExpandedText)
    X(0x3a23b7, PushNamespace)
    X(0x3a23a1, PopNamespace)
    X(0x3a23ac, PurgeNamespace)
    X(0x3a20f9, GetFunctions)
    X(0x3a246e, SetOutput)
    X(0x3a2479, SetHandler)
    X(0x3a2458, SetSource)
    X(0x3a1d97, GetNamespacePath)
    X(0x3a24bb, ExpandVariables)
    X(0x3a22fc, EvalBool)
    X(0x3a2349, EvalFloat)
    X(0x3a2354, EvalInt)
    X(0x3a2380, EvalVector2)
    X(0x3a238b, EvalVector3)
    X(0x3a2396, EvalVector4)
    X(0x3a235f, EvalColorRGBA)
    X(0x3a236a, EvalColorARGB)
    X(0x3a2375, EvalColorRGB)
    X(0x3a22e6, CommandCount)
    X(0x3a1d64, CommandAt)
    X(0x3a2293, IsInitialised)
    X(0x3a2288, IsCaseSensitive)
    X(0x3a229e, GetText)
    X(0x3a2328, GetFileName)
    X(0x3a231d, GetLine)
    X(0x3a1da2, HasDefinition)
    X(0x3a1d6f, HasCommand)
    X(0x3a249a, GetSource)
#undef X
    CheckOwnThunk(ctx, 0x3a2104, 0x3a2110, 0, "Initialise");
    CheckOwnThunk(ctx, 0x3a1cae, 0x3a1cc0, 9, "Reset");
    CheckOwnThunk(ctx, 0x3a24dc, 0x3a24f0, 27, "FindVariable");
    // The image's slot-33 entry is slot 32's thunk (EvalUint folded into EvalInt); ours is EvalUint's thunk, run against it.
    ++ctx.cases;
    if (GameAddress<uint32_t>(State::kParserVTable)[33] != GameAddress<uint32_t>(State::kParserVTable)[32])
        ctx.Fail("slot 33 is not slot 32's thunk");
    Check<&cBaseParserAdapters::EvalInt>::Run(ctx, 0x3a2354, "EvalUint", g, 33);

    // Slots 11 and 45: shifted thunks into folded bodies (not hookable); no stand-in (the bodies are run), the buffer's words random.
    ++ctx.cases;
    if (HookAt(0x3a1d7a) || HookAt(0x3a25cc) || GameAddress<uint32_t>(State::kParserVTable)[11] - ImageBase() != 0x3a1d7a ||
        GameAddress<uint32_t>(State::kParserVTable)[45] - ImageBase() != 0x3a25cc ||
        std::memcmp(ctx.image.At<uint8_t>(0x3a1d7a), kShiftedPrefix, 7) != 0 ||
        std::memcmp(ctx.image.At<uint8_t>(0x3a25cc), kShiftedPrefix, 7) != 0) {
        ctx.Fail("slots 11 / 45: hooked, or not the image's shifted thunks");
        return;
    }
    const void *noOp = OurSlot(State::kParserVTable, 11), *version = OurSlot(State::kParserVTable, 45);
    for (int i = 0; i < 64; ++i) {
        Junk(g, gBuffer, sizeof(gBuffer));
        const int32_t d = ThunkVtordisp(g, i % 24);
        uint8_t *face = gBuffer + 0x200;
        std::memcpy(face - 4, &d, 4);
        using VersionFn = int32_t(__fastcall *)(void *, void *);
        const int32_t a = ctx.Original<VersionFn>(0x3a25cc)(face, nullptr);
        const int32_t b = reinterpret_cast<VersionFn>(version)(face, nullptr);
        using NoOpFn = void(__fastcall *)(void *, void *);
        std::vector<uint8_t> before(gBuffer, gBuffer + sizeof(gBuffer));
        ctx.Original<NoOpFn>(0x3a1d7a)(face, nullptr);
        reinterpret_cast<NoOpFn>(noOp)(face, nullptr);
        ++ctx.cases;
        if (a != b) ctx.Fail("slot 45 vtordisp %d: %d / %d", d, a, b);
        if (std::memcmp(before.data(), gBuffer, sizeof(gBuffer)) != 0) ctx.Fail("slot 11 wrote to the buffer");
    }
}

// A whole parser: the original's built (0x3a1ae0) and initialised (thunk 0x3a2104) by the image, ours by our code, both on the real
// cBaseParser (the real face vtable, the commands registered for real). Compared through the object's own tables: the command
// count (face slot 40) and HasCommand (49) for the names the class registers (in other cases too) and others; variables set
// (primary slot 1) plain and per lot, the lot set (primary slot 5) and read (6), and FindVariable (face slot 27) of each.
DIFF_TEST(ConfigParser_Whole, 0x3a2104)
{
    Allocators allocators;
    using CountFn = uint32_t(__thiscall *)(void *);
    using HasFn = uint32_t(__thiscall *)(void *, const char *);
    using SetVarFn = void(__thiscall *)(void *, const char *, const char *);
    using SetLotFn = void(__thiscall *)(void *, int32_t);
    using GetLotFn = int32_t(__thiscall *)(void *);
    using FindFn = const char *(__thiscall *)(void *, const char *);
    const char *const names[] = {"preloadAnim", "preloadTexture", "preloadSkin", "precompositeUser", "PRELOADANIM",
                                 "preloadanim", "PreCompositeUser", "preCompositeUser", "lightrig", ""};
    for (int round = 0; round < 6; ++round) {
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            auto *o = static_cast<State *>(::operator new(State::kSize));
            uint8_t *face = reinterpret_cast<uint8_t *>(o) + 0x1ec;
            if (side == 0) {
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x3a1ae0)(o, 1);
                ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x3a2104)(face, round & 1);
            } else {
                new (o) State;
                o->Initialise(static_cast<uint8_t>(round & 1));
            }
            auto **vtable = *reinterpret_cast<void ***>(face);
            auto **primary = *reinterpret_cast<void ***>(o);
            std::string &s = got[side];
            s = "commands " + std::to_string(reinterpret_cast<CountFn>(vtable[40])(face));
            for (const char *name : names) s += std::string(" ") + name + "=" + std::to_string(reinterpret_cast<HasFn>(vtable[49])(face, name) & 0xff);
            const cptest::Outcome set = cptest::RunGuarded([&] {
                reinterpret_cast<SetVarFn>(primary[1])(o, "x", "plain x");
                reinterpret_cast<SetVarFn>(primary[1])(o, "Lot5:x", "lot 5's x");
                reinterpret_cast<SetVarFn>(primary[1])(o, "y", "plain y");
            });
            s += set.threw ? " set threw " + set.detail : std::string(" set");
            for (int32_t lot : {0, 5, -1, 5 + round}) {
                reinterpret_cast<SetLotFn>(primary[5])(o, lot);
                s += " lot " + std::to_string(reinterpret_cast<GetLotFn>(primary[6])(o));
                for (const char *name : {"x", "y", "z", ""}) {
                    const char *value = nullptr;
                    const cptest::Outcome find = cptest::RunGuarded([&] { value = reinterpret_cast<FindFn>(vtable[27])(face, name); });
                    s += std::string(" ") + name + "=" + (find.threw ? "threw " + find.detail : value ? std::string(value) : std::string("null"));
                }
            }
            if (side == 0) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x3a1c80)(o, 1);
            else reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(primary[0])(o, 1);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d: %s", round, Diff(got[0], got[1]).c_str());
        if (round == 0 && (got[0].find("preloadSkin=1") == std::string::npos || got[0].find("lot's") != std::string::npos))
            ctx.Fail("the original's parser: %s", got[0].c_str());
    }
}

// Our tables against the image's (the pairs registered in tests/vt_pairs.cpp): the virtual base tables' words are the image's;
// the primary table's slots 1..4 are cBaseParser's own on both sides (the image's its image entries, ours our cBaseParser's);
// the faces' slots are checked by ConfigParser_FaceThunks and the body tests; and each side's whole object holds its own side's
// tables and dispatches slot for slot through them: the same results.
DIFF_TEST(ConfigParser_VTables, 0xdbd06c)
{
    struct Vb {
        const char *name;
        uint32_t image;
        size_t count;
    };
    for (const Vb &t : {Vb{"vbtable", State::kVbTable, 3}, Vb{"cIBaseParser vbtable", State::kFace2VbTable, 2}}) {
        ++ctx.cases;
        const void *ours = vtpair::OurTable(t.image);
        if (!ours) ctx.Fail("%s: no pair registered", t.name);
        else if (std::memcmp(GameAddress<int32_t>(t.image), ours, 4 * t.count) != 0) ctx.Fail("%s: differs from the image's", t.name);
    }
    {
        const uint32_t *image = GameAddress<uint32_t>(State::kVTable), *imageBase = GameAddress<uint32_t>(cBaseParser::kVTable);
        void **ours = vtpair::OurTable(State::kVTable), **oursBase = vtpair::OurTable(cBaseParser::kVTable);
        for (size_t i = 1; i <= 4; ++i) {
            ++ctx.cases;
            if (image[i] != imageBase[i]) ctx.Fail("primary slot %zu: the image's is not cBaseParser's", i);
            if (ours[i] != oursBase[i]) ctx.Fail("primary slot %zu: ours is not our cBaseParser's", i);
        }
    }

    // Dispatch on whole objects (the original's built by the image, ours by our constructor), both initialised.
    Allocators allocators;
    using Fn0 = uint32_t(__thiscall *)(void *);
    using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);
    using QiFn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    for (int round = 0; round < 4; ++round) {
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            auto *o = static_cast<State *>(::operator new(State::kSize));
            gObj = reinterpret_cast<const uint8_t *>(o);
            if (side == 0) {
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x3a1ae0)(o, 1);
                ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x3a2104)(reinterpret_cast<uint8_t *>(o) + 0x1ec, round & 1);
            } else {
                new (o) State;
                o->Initialise(static_cast<uint8_t>(round & 1));
            }
            const vtpair::Side who = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
            struct Word {
                const char *name;
                size_t off;
                uint32_t rva;
            };
            for (const Word &w : {Word{"primary", 0, State::kVTable}, Word{"vbtable", 8, State::kVbTable},
                                  Word{"cIGZUnknown", 0x1e4, State::kUnknownVTable}, Word{"cIBaseParser", 0x1ec, State::kParserVTable},
                                  Word{"cIBaseParser vbtable", 0x1f0, State::kFace2VbTable}}) {
                ++ctx.cases;
                if (!vtpair::IsTableOf(At(o, w.off), who, w.rva)) ctx.Fail("side %d: the %s word is not its side's table", side, w.name);
            }
            uint8_t *unknown = reinterpret_cast<uint8_t *>(o) + 0x1e4, *parser = reinterpret_cast<uint8_t *>(o) + 0x1ec;
            auto **uv = *reinterpret_cast<void ***>(unknown);
            auto **pv = *reinterpret_cast<void ***>(parser);
            std::string &s = got[side];
            auto word = [&](uint32_t v) { s += " " + Hex(v); };
            word(reinterpret_cast<Fn0>(pv[40])(parser));                            // CommandCount
            word(reinterpret_cast<Fn0>(pv[42])(parser) & 0xff);                     // IsInitialised
            word(reinterpret_cast<Fn0>(pv[43])(parser) & 0xff);                     // IsCaseSensitive
            word(reinterpret_cast<Fn0>(pv[45])(parser));                            // GetVersion
            word(reinterpret_cast<Fn1>(pv[49])(parser, P("preloadSkin")) & 0xff);   // HasCommand
            word(reinterpret_cast<Fn0>(uv[1])(unknown));                            // AddRef
            word(reinterpret_cast<Fn0>(uv[1])(unknown));
            word(reinterpret_cast<Fn0>(uv[2])(unknown));                            // Release
            for (uint32_t iid : {State::kIID, 1u, 0x95035f4u, 0x1234u}) {           // QueryInterface
                void *out = nullptr;
                word(reinterpret_cast<QiFn>(uv[0])(unknown, iid, &out) & 0xff);
                s += " " + (out ? Offset(out) : std::string("null"));
                if (out) word(reinterpret_cast<Fn0>(uv[2])(unknown));
            }
            reinterpret_cast<Fn0>(pv[9])(parser);                                   // Reset on the empty lists
            word(P(o->mPreloadAnims.mFirst) | P(o->mPrecompositeUsers.mLast));
            auto **vt = *reinterpret_cast<void ***>(o);
            for (uint32_t value : {0x1234u + round, 0u, 0xffffffffu}) {             // the folded setter and getter (slots 2, 3)
                reinterpret_cast<Fn1>(vt[2])(o, value);
                word(reinterpret_cast<Fn0>(vt[3])(o));
                word(o->mDefinitionLevel);
                reinterpret_cast<Fn1>(vt[5])(o, value + 1);                         // SetLot, GetLot
                word(reinterpret_cast<Fn0>(vt[6])(o));
            }
            if (side == 0) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x3a1c80)(o, 1);
            else reinterpret_cast<Fn1>(vt[0])(o, 1);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d: %s / %s", round, got[0].c_str(), got[1].c_str());
    }
}

// ---- the commands ------------------------------------------------------------------------------------------------------------

namespace {

// The argument list: slot 11 PositionalExactly(count) (ret 4, the call the commands make; cArguments::PositionalExactly,
// 0xb0c630, throws when the words given are not `count`): logged; it throws when `wrongCount`, else the words after the name.
struct FakeArgs {
    void **vt;
    const char *argv[3];
    bool wrongCount;
};
const char *const *__fastcall ArgsPositionalExactly(FakeArgs *self, void *, uint32_t count)
{
    gLog += "positional exactly " + Hex(count) + "\n";
    if (self->wrongCount) throw FakeError{0x5678, "wrong number of arguments"};
    return self->argv + 1;
}
void *gArgsVt[17] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                     reinterpret_cast<void *>(&ArgsPositionalExactly)};

// One side's world: the state (kSize + 0x80 of junk with random lists), the command (16 bytes: the game's vtable, junk, the state
// at +0xc) and the arguments.
struct World {
    State *o = nullptr;
    alignas(16) uint8_t command[16];
    FakeArgs args{};

    // `vtable` is the command's word 0: the game's table for the original's side, our class's own for ours.
    World(uint32_t seed, const void *vtable)
    {
        std::mt19937 g(seed);
        o = NewObject(g, nullptr);
        Junk(g, command, sizeof(command));
        std::memcpy(command, &vtable, sizeof(vtable));
        *reinterpret_cast<State **>(command + 0xc) = o;
        args.vt = gArgsVt;
        args.argv[0] = "cmd";
        args.argv[1] = PoolText(g());
        args.argv[2] = "extra";
        args.wrongCount = g() % 6 == 0;
    }
    ~World() { FreeObject(o); }
    World(const World &) = delete;
    World &operator=(const World &) = delete;

    std::string Describe()
    {
        std::string s = ::Describe(o) + "\ncommand";
        for (size_t i = 0; i < sizeof(command); i += 4) {
            uint32_t word;
            std::memcpy(&word, command + i, 4);
            s += " " + (word == P(o) ? std::string("state") : WordText(word));
        }
        return s;
    }
};

// The vtable word of a command of ours (read off one made for the purpose).
template <class Command> const void *OurVTable()
{
    Command probe;
    const void *word;
    std::memcpy(&word, &probe, sizeof(word));
    return word;
}

template <class Command> void RunExecute(difftest::Context &ctx, uint32_t rva, uint32_t gameVTable, int list)
{
    Allocators allocators;
    using Fn = void(__thiscall *)(void *, void *);
    auto orig = ctx.Original<Fn>(rva);
    std::mt19937 g(rva);
    int threw = 0, grew = 0;
    for (int round = 0; round < 200; ++round) {
        const uint32_t worldSeed = g();
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            World w(worldSeed, side == 0 ? GameAddress<void>(gameVTable) : OurVTable<Command>());
            gObj = reinterpret_cast<const uint8_t *>(w.o);
            gLog.clear();
            const Blocks blocks(w.o);
            const bool full = Lists(w.o)[list].mLast == Lists(w.o)[list].mEnd;
            cptest::Outcome outcome;
            {
                difftest::FreeRecorder recorder;
                outcome = side == 0 ? cptest::RunGuarded([&] { orig(w.command, &w.args); })
                                    : cptest::RunGuarded([&] { reinterpret_cast<Command *>(w.command)->Execute(reinterpret_cast<cp::cIArguments *>(&w.args)); });
                recorder.Stop();
                got[side] = gLog + (outcome.threw ? "threw " + outcome.detail : std::string("returned")) + "\n" + Frees(recorder, blocks.at) +
                            "\n" + w.Describe() + blocks.Moved(w.o);
            }
            if (side == 0 && outcome.threw) ++threw;
            if (side == 0 && full && !outcome.threw) ++grew;
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("%x round %d: %s", rva, round, Diff(got[0], got[1]).c_str());
    }
    ++ctx.cases;
    if (threw < 10 || threw > 100 || grew < 20) ctx.Fail("%x: the original threw in %d of 200 rounds, grew its list in %d", rva, threw, grew);
}

} // namespace

// The commands' slot 4 (ret 4): exactly one word (the arguments' slot 11; a throw passes through), a cRZString of it appended to
// the command's list (the list growing when full), the local one freed. Each on its own list.
DIFF_TEST(ConfigParser_PreloadAnimExecute, 0x3a1e90) { RunExecute<nTSSG::cPreloadAnimCommand>(ctx, 0x3a1e90, 0xdbd180, 0); }
DIFF_TEST(ConfigParser_PreloadTextureExecute, 0x3a2030) { RunExecute<nTSSG::cPreloadTextureCommand>(ctx, 0x3a2030, 0xdbd1b8, 1); }
DIFF_TEST(ConfigParser_PreloadSkinExecute, 0x3a1f60) { RunExecute<nTSSG::cPreloadSkinCommand>(ctx, 0x3a1f60, 0xdbd1f4, 2); }
DIFF_TEST(ConfigParser_PrecompositeUserExecute, 0x3a1dc0) { RunExecute<nTSSG::cPreCompositeSkinsForUserCommand>(ctx, 0x3a1dc0, 0xdbd22c, 3); }

// The commands' slot 5 (GetName): the image's text. (Narrowing: ours is a literal of our own, not the image's string, so the
// text is compared, not the pointer: nothing compares the pointers.)
DIFF_TEST(ConfigParser_Names, 0x3a22c0)
{
    using Fn = const char *(__thiscall *)(const void *);
    struct Name {
        uint32_t rva;
        const char *(*ours)(const void *);
        const char *text;
    };
    const Name names[] = {
        {0x3a22c0, [](const void *) { nTSSG::cPreloadAnimCommand command; return command.GetName(); }, "preloadAnim"},
        {0x3a22e0, [](const void *) { nTSSG::cPreloadTextureCommand command; return command.GetName(); }, "preloadTexture"},
        {0x3a22d0, [](const void *) { nTSSG::cPreloadSkinCommand command; return command.GetName(); }, "preloadSkin"},
        {0x3a22b0, [](const void *) { nTSSG::cPreCompositeSkinsForUserCommand command; return command.GetName(); }, "precompositeUser"},
    };
    alignas(16) uint8_t command[16];
    std::mt19937 g(0x3a22c0);
    for (const Name &n : names) {
        for (int round = 0; round < 4; ++round) {
            Junk(g, command, sizeof(command));
            const char *a = ctx.Original<Fn>(n.rva)(command);
            const char *b = n.ours(command);
            ++ctx.cases;
            if (std::strcmp(a, n.text) != 0 || std::strcmp(b, n.text) != 0) ctx.Fail("%x: '%s' / '%s'", n.rva, a, b);
        }
    }
}
