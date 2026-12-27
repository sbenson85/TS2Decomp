// Differential tests for the lighting script's parsers (lane 261110y, scenegraph LG3g and LG7f; src/sg/cLightingParserState.h,
// src/hook/tables/cLightingParserState.cpp): cTSLightingParserState (its destructors, FindState, the state assignment and the room
// settings copy it uses, its faces' own bodies, the timeOfDay command and the help texts of the state's commands) and
// nTSSG::cLightingParserState (its destructor and its parser face's own bodies), then every face thunk of both and both classes'
// vtables.
//
// The bodies run on objects built twice from one seed (junk, the game's virtual base tables, fake face vtables and random members);
// the calls they make to cBaseParser, to each other and to the light settings are stood in for by logging fakes (the image's callee
// on the original's side, our member on ours, each told apart only by the `this` it is given). Each run is measured: the calls in
// order with the heap's live block count at each, what was thrown (std::bad_alloc, the fakes' int, anything else), the allocations
// and the live block count after, and the sizes of the blocks freed in order. Each run is repeated with each of its allocations
// failing in turn (std::bad_alloc from the n-th, the image's operator new and ours both redirected).
#define NOMINMAX
// Narrowing (lane 261209o, Initialise tests): the commands are real classes both sides build with their real constructors, so the
// stood-in constructors and their "command constructed" log lines are gone; a registered command is compared by its table (our
// table mapped to the game's), parser word, count word and block size. The block command's word 3 (cBlockCommand's own field)
// is not compared: the original's holds the allocator's fill, ours is default-initialized to nullptr (mValue).
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "shape.h"

#include "app/AppInit.h"
#include "gz/CommandParser.h"
#include "gz/LightingCommands.h"
#include "gz/cBaseParser.h"
#include "gz/cParserThunks.h"
#include "hook/hooks.h"
#include "sg/cLightSettings.h"
#include "sg/cLightingParserState.h"
#include "gz_base_parser_bodies.h"

#include <malloc.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
using Base = cTSLightingParserState;
using Derived = nTSSG::cLightingParserState;

namespace {

// ---- allocation, logging, measuring --------------------------------------------------------------------------------------------

difftest::AllocationCounter *gCounter = nullptr;
int gNews = 0, gFailAt = -1, gQuiet = 0, gLastNews = 0;

// The image's operator new and ours: a pattern in new memory (words nobody writes are the same on both sides); the gFailAt-th
// allocation (counted from the run's start) throws std::bad_alloc. Allocations made while a fake logs (gQuiet) are not counted.
void *__cdecl FailingNew(size_t n)
{
    if (!gQuiet && gNews++ == gFailAt) throw std::bad_alloc();
    void *p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    std::memset(p, 0xa5, n);
    return p;
}
void __cdecl GameDelete(void *p, size_t) { std::free(p); }

using NewFn = void *(__cdecl *)(size_t);
struct Allocators {
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&FailingNew)};
    shape::CodePatch ourNew{reinterpret_cast<void *>(static_cast<NewFn>(&::operator new)), shape::CodeOf(&FailingNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
};

struct Quiet { // a fake's own bookkeeping: not counted, never failed
    difftest::NotCounted notCounted;
    Quiet() { ++gQuiet; }
    ~Quiet() { --gQuiet; }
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

uint32_t Fnv(const void *p, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const uint8_t *>(p)[i]) * 16777619u;
    return h;
}

struct Log : std::string { // reserved once: appending while a run is measured never allocates
    Log() { reserve(1 << 22); }
};
Log gLog;
const uint8_t *gObj = nullptr; // the object of the side running: pointers are logged as offsets in it

std::string Offset(const void *p) { return p ? Hex(P(p) - P(gObj)) : std::string("null"); }

uint32_t ImageBase() { return P(GameAddress<void>(0)); }
bool InImage(uint32_t p) { return p - ImageBase() < 0x1800000u; }
// A vtable pair's table of ours is written as the game's (tests/vt_pairs.h).
std::string WordText(uint32_t w) { w = vtpair::ToGame(w); return InImage(w) ? "i" + Hex(w - ImageBase()) : Hex(w); }
// Slot `slot` of our table paired with the game's `table`.
const void *OurSlot(uint32_t table, size_t slot) { return vtpair::OurTable(table)[slot]; }
// Through a thunk's this-adjustments and jumps to the code it ends in (a body).
const uint8_t *Follow(const void *code)
{
    const auto *c = static_cast<const uint8_t *>(code);
    if (c[0] == 0x2b && c[1] == 0x49 && c[2] == 0xfc) c += 3;
    if (c[0] == 0x81 && c[1] == 0xe9) c += 6;
    else if (c[0] == 0x83 && c[1] == 0xe9) c += 3;
    for (int hops = 0; hops < 4 && c[0] == 0xe9; ++hops) {
        int32_t rel;
        std::memcpy(&rel, c + 1, 4);
        c += 5 + rel;
    }
    return c;
}

void L(const char *s) { gLog += s; }
void L(uint32_t v)
{
    gLog += ' ';
    gLog += Hex(v); // at most eight characters: in the string's own buffer
}
void LOffset(const void *p) { L(P(p) - P(gObj)); }
void LBlocks()
{
    L(" blocks");
    L(gCounter ? static_cast<uint32_t>(gCounter->Blocks()) : 0xffffffffu);
    L("\n");
}

// The fakes' throws: gThrow names the fake that throws an int this run (0: none).
enum : int { kThrowNone, kThrowBase, kThrowSettings, kThrowSettingsCtor, kThrowEval };
int gThrow = kThrowNone;
void MaybeThrow(int who)
{
    if (gThrow == who) {
        L(" throws\n");
        throw who;
    }
}

// Runs f with the allocation numbered failAt failing. Returns the log, the outcome, the allocations, the live blocks after and the
// sizes of the blocks freed in order.
template <class F> std::string Measured(int failAt, F &&f)
{
    gLog.clear();
    gNews = 0;
    gFailAt = failAt;
    int thrown = 0, value = 0;
    long long blocks = 0;
    size_t sizes[96];
    size_t count = 0, recorded = 0;
    bool overflow = false;
    {
        difftest::AllocationCounter counter;
        gCounter = &counter;
        difftest::FreeRecorder frees;
        try {
            f();
        } catch (const std::bad_alloc &) {
            thrown = 1;
        } catch (int v) {
            thrown = 2;
            value = v;
        } catch (...) {
            thrown = 3;
        }
        frees.Stop();
        gCounter = nullptr;
        gFailAt = -1;
        blocks = counter.Blocks();
        count = frees.Count();
        recorded = std::min<size_t>(count, 96);
        for (size_t i = 0; i < recorded; ++i) sizes[i] = frees.Size(i);
        overflow = frees.Overflowed();
    }
    gLastNews = gNews;
    static const char *const kOutcome[] = {"returned", "threw bad_alloc", "threw int", "threw something else"};
    std::string s = gLog + kOutcome[thrown] + (thrown == 2 ? " " + std::to_string(value) : std::string()) + " news " +
                    std::to_string(gNews) + " blocks " + std::to_string(blocks) + "\nfrees " + std::to_string(count) +
                    (overflow ? " overflow" : "") + ":";
    for (size_t i = 0; i < recorded; ++i) s += " " + std::to_string(sizes[i]);
    return s + "\n";
}

// The first line where two multi-line texts differ, and that line of each.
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
    const size_t col = i - start;
    auto cut = [&](std::string l) { return col > 60 ? "..." + l.substr(std::min(col - 60, l.size())) : l; };
    return "line " + std::to_string(line) + " col " + std::to_string(col) + "\n  A: " + cut(lineAt(a)) + "\n  B: " + cut(lineAt(b));
}

// The run once(side, -1), then with each of the original's allocations failing in turn (at most `cap`).
template <class Once> void EachFailure(difftest::Context &ctx, const std::string &label, Once once, int cap = 8)
{
    std::string a = once(0, -1);
    const int n = gLastNews;
    std::string b = once(1, -1);
    ++ctx.cases;
    if (a != b) ctx.Fail("%s: %s", label.c_str(), Diff(a, b).c_str());
    for (int f = 0; f < n && f < cap; ++f) {
        a = once(0, f);
        b = once(1, f);
        ++ctx.cases;
        if (a != b) ctx.Fail("%s, allocation %d failing: %s", label.c_str(), f, Diff(a, b).c_str());
        if (a.find("threw bad_alloc") == std::string::npos) ctx.Fail("%s: allocation %d failing did not throw", label.c_str(), f);
    }
}

const HookSpec *HookAt(uint32_t rva)
{
    for (const HookSpec *h : RegisteredHooks())
        if (h->rva == rva) return h;
    return nullptr;
}

// ---- texts and members ------------------------------------------------------------------------------------------------------

const std::string &Long5000()
{
    static const std::string s = [] {
        std::string t(5000, 'x');
        for (size_t i = 0; i < t.size(); ++i) t[i] = static_cast<char>('a' + i % 23);
        return t;
    }();
    return s;
}
// Names: empty, short, the same name in two cases, one past the inline buffer, 5000 characters (a block over 4 KB).
const char *PoolText(uint32_t i)
{
    static const char *const kPool[] = {"", "day", "night", "Day", "dawn", "a state name longer than the inline buffer"};
    i %= 7;
    return i < 6 ? kPool[i] : Long5000().c_str();
}

void FillText(std::string &s, std::mt19937 &g)
{
    if (g() % 2 == 0) {
        s = PoolText(g());
        return;
    }
    static const size_t kLens[] = {0, 3, 15, 16, 33, 100};
    const size_t len = kLens[g() % 6];
    const size_t cap = g() % 5 == 0 ? 300 : len;
    s.assign(cap, 'q');
    s.resize(len);
    for (size_t i = 0; i < len; ++i) s[i] = static_cast<char>('a' + g() % 26);
}

void DescribeText(std::string &s, const std::string &t)
{
    s += " text " + std::to_string(t.size()) + "/" + std::to_string(t.capacity()) + " " + Hex(Fnv(t.data(), t.size() + 1));
}
void DescribeRZ(std::string &s, const cRZString &r)
{
    s += " rz " + WordText(P(r.mVTable)) + " refs " + Hex(r.mRefCount);
    DescribeText(s, r.mString);
}
void DescribeState(std::string &s, const LightingState &st)
{
    DescribeRZ(s, st.mName);
    s += " values " + Hex(Fnv(&st.mValues, sizeof(st.mValues)));
}
template <class V> void DescribeVector(std::string &s, const char *name, const V &v)
{
    s += std::string("\n") + name + " " + std::to_string(v.size()) + "/" + std::to_string(v.capacity()) + ":";
}
void DescribeEntry(std::string &s, const LightingSettingsEntry &e)
{
    s += " [config " + Hex(Fnv(&e.mBlock.mConfig, sizeof(e.mBlock.mConfig)));
    DescribeRZ(s, e.mBlock.mText);
    s += "]";
}

// A state built in raw memory: the defaults (ours), a random name and refcount, random values.
void BuildState(LightingState *st, std::mt19937 &g)
{
    st->Construct();
    FillText(st->mName.mString, g);
    st->mName.mRefCount = g() % 3;
    Junk(g, &st->mValues, sizeof(st->mValues));
}

void FillBaseMembers(Base *o, std::mt19937 &g)
{
    ::new (&o->mStates) std::vector<LightingState>();
    const size_t states = g() % 5;
    o->mStates.reserve(states + g() % 3);
    for (size_t i = 0; i < states; ++i) {
        alignas(4) uint8_t raw[sizeof(LightingState)];
        auto *st = reinterpret_cast<LightingState *>(raw);
        BuildState(st, g);
        if (g() % 2) st->mName.mString = PoolText(g());
        o->mStates.push_back(*st);
        st->~LightingState();
    }
    BuildState(&o->mCurrent, g);
    ::new (&o->mRoomSettings) std::vector<LightingSettingsEntry>();
    const size_t rooms = g() % 4;
    o->mRoomSettings.reserve(rooms + g() % 2);
    for (size_t i = 0; i < rooms; ++i) {
        LightingSettingsEntry &e = o->mRoomSettings.emplace_back();
        Junk(g, &e.mBlock.mConfig, sizeof(e.mBlock.mConfig));
        FillText(e.mBlock.mText.mString, g);
    }
    o->mUnidentified3d8.Construct();
    if (g() % 3 == 0) FillText(o->mUnidentified3d8.mString, g);
    ::new (&o->mTimesOfDay) std::vector<LightingTimeOfDay>();
    const size_t times = g() % 5;
    o->mTimesOfDay.reserve(times + g() % 3);
    for (size_t i = 0; i < times; ++i) {
        LightingTimeOfDay t;
        const uint32_t a = g(), b = g();
        std::memcpy(&t.mTime, &a, 4);
        std::memcpy(&t.mValue, &b, 4);
        FillText(t.mName, g);
        o->mTimesOfDay.push_back(t);
    }
}

void DestroyBaseMembers(Base *o)
{
    std::destroy_at(&o->mTimesOfDay);
    o->mUnidentified3d8.Destruct();
    std::destroy_at(&o->mRoomSettings);
    std::destroy_at(&o->mCurrent);
    std::destroy_at(&o->mStates);
}

std::string Raw(const void *p, size_t n, size_t blankFrom, size_t blankTo)
{
    std::string s;
    const auto *b = static_cast<const uint8_t *>(p);
    for (size_t i = 0; i < n; i += 4) {
        if (i >= blankFrom && i < blankTo) continue;
        uint32_t w;
        std::memcpy(&w, b + i, 4);
        s += Hex(w) + " ";
    }
    return s;
}

std::string DescribeBase(const Base *o)
{
    std::string s = "words " + Raw(o, Base::kSize, 0x1ac, 0x404);
    DescribeVector(s, "states", o->mStates);
    for (const LightingState &st : o->mStates) {
        s += " [";
        DescribeState(s, st);
        s += "]";
    }
    s += "\ncurrent";
    DescribeState(s, o->mCurrent);
    DescribeVector(s, "rooms", o->mRoomSettings);
    for (const LightingSettingsEntry &e : o->mRoomSettings) DescribeEntry(s, e);
    s += "\nm3d8";
    DescribeRZ(s, o->mUnidentified3d8);
    DescribeVector(s, "times", o->mTimesOfDay);
    for (const LightingTimeOfDay &t : o->mTimesOfDay) {
        uint32_t a, b;
        std::memcpy(&a, &t.mTime, 4);
        std::memcpy(&b, &t.mValue, 4);
        s += " [" + Hex(a) + " " + Hex(b);
        DescribeText(s, t.mName);
        s += "]";
    }
    return s + "\n";
}

// ---- the fake faces -----------------------------------------------------------------------------------------------------------

uint32_t gBaseResult = 1;
void **gAnswerCell = nullptr; // QueryInterface's out cell: FakeAddRef logs what it holds when called (coordinator mutants LY)

uint32_t __fastcall FakeAddRef(void *face, void *)
{
    Quiet q;
    L("addref on");
    LOffset(face);
    if (gAnswerCell) L("cell holds"), LOffset(*gAnswerCell);
    LBlocks();
    return 3;
}
uint32_t __fastcall FakeRelease(void *face, void *)
{
    Quiet q;
    L("release on");
    LOffset(face);
    LBlocks();
    return 2;
}
void __fastcall FakeSetVersionRange(void *face, void *, int32_t low, int32_t high)
{
    Quiet q;
    L("range on");
    LOffset(face);
    L(static_cast<uint32_t>(low));
    L(static_cast<uint32_t>(high));
    LBlocks();
}

// Slot 4: the command's words (cCommand's vtable, parser and count; a block command's value), its block's size; then freed.
void __fastcall FakeRegisterCommand(void *face, void *, void *command)
{
    Quiet q;
    L("command on");
    LOffset(face);
    if (command) {
        const uint32_t *w = static_cast<const uint32_t *>(command);
        const size_t size = _msize(command);
        L(" vtable");
        const uint32_t vt = vtpair::ToGame(w[0]);
        L(InImage(vt) ? vt - ImageBase() : vt);
        L(" parser");
        L(w[1]);
        L(" count");
        L(w[2]);
        L(" size");
        L(static_cast<uint32_t>(size));
        LBlocks();
        ::operator delete(command);
    } else {
        L(" null");
        LBlocks();
    }
}

// The faces' tables of one class: the unknown face's a fake; the parser face's a copy of the game's with slots 2 and 4 faked.
struct Faces {
    void *unknown[3] = {nullptr, reinterpret_cast<void *>(&FakeAddRef), reinterpret_cast<void *>(&FakeRelease)};
    void *parser[51];
    Faces(difftest::Context &ctx, uint32_t parserVTable)
    {
        std::memcpy(parser, ctx.image.At<uint8_t>(parserVTable), sizeof(parser));
        parser[2] = reinterpret_cast<void *>(&FakeSetVersionRange);
        parser[4] = reinterpret_cast<void *>(&FakeRegisterCommand);
    }
};

template <class T> void Store(void *at, T v) { std::memcpy(at, &v, sizeof(v)); }
template <class T> T Load(const void *at)
{
    T v;
    std::memcpy(&v, at, sizeof(v));
    return v;
}

// kSize + 0x80 bytes of junk with the game's vbtables, the vtordisps zero, the faces' tables and random members.
Base *NewBase(std::mt19937 &g, const Faces &f)
{
    auto *o = static_cast<Base *>(::operator new(Base::kSize + 0x80));
    Junk(g, o, Base::kSize + 0x80);
    auto *b = reinterpret_cast<uint8_t *>(o);
    Store(b + 8, GameAddress<void>(Base::kVbTable));
    Store(b + 0x414, GameAddress<void>(Base::kParserFaceVbTable));
    Store<uint32_t>(b + 0x404, 0);
    Store<uint32_t>(b + 0x40c, 0);
    Store<const void *>(b + 0x408, f.unknown);
    Store<const void *>(b + 0x410, f.parser);
    FillBaseMembers(o, g);
    return o;
}
void FreeBase(Base *o)
{
    DestroyBaseMembers(o);
    ::operator delete(o);
}

// A face moved by a vtordisp (the thunk takes it off), restored at the end of the scope.
struct FaceShift {
    uint8_t *at;
    alignas(4) uint8_t saved[8];
    void *face;
    FaceShift(void *object, uint32_t offset, int32_t vtordisp)
    {
        uint8_t *const f = static_cast<uint8_t *>(object) + offset + vtordisp;
        at = f - 4;
        std::memcpy(saved, at, 8);
        if (vtordisp) std::memcpy(f, static_cast<uint8_t *>(object) + offset, 4); // the vtable word
        Store(at, vtordisp);
        face = f;
    }
    ~FaceShift() { std::memcpy(at, saved, 8); }
};

int32_t Vtordisp(std::mt19937 &g, int round) { return round % 4 == 3 ? 0x20 + 4 * static_cast<int32_t>(g() % 8) : 0; }

// The face slot: the image's entry `thunk` (the original's thunk) on side 0, our table's (the compiler's thunk) on side 1.
template <class Fn> Fn SideFn(difftest::Context &ctx, int side, uint32_t thunk, const void *ours)
{
    return side == 0 ? ctx.Original<Fn>(thunk) : reinterpret_cast<Fn>(const_cast<void *>(ours));
}

// ---- stand-ins for cBaseParser's bodies -----------------------------------------------------------------------------------------
// Both sides' bodies take cBaseParser's face (+0x1b8 of its part; QueryInterface the unknown face, +0x1b0), as virtuals
// its virtual bases introduce do; so one stand-in serves both.

void LogBase(const char *what, const void *part)
{
    L("base ");
    L(what);
    L(" this");
    LOffset(part);
}
bool __fastcall FaceParserInitialise(void *face, void *, uint32_t caseSensitive)
{
    Quiet q;
    LogBase("Initialise", static_cast<uint8_t *>(face) - 0x1b8);
    L(caseSensitive & 0xff);
    LBlocks();
    MaybeThrow(kThrowBase);
    return gBaseResult & 1;
}
#define PARSER_FAKES(Name, Ret, value)                                                                                             \
    Ret __fastcall FaceParser##Name(void *face, void *)                                                                           \
    {                                                                                                                              \
        Quiet q;                                                                                                                   \
        LogBase(#Name, static_cast<uint8_t *>(face) - 0x1b8);                                                                     \
        LBlocks();                                                                                                                 \
        MaybeThrow(kThrowBase);                                                                                                    \
        return value;                                                                                                              \
    }
PARSER_FAKES(Shutdown, bool, (gBaseResult & 1) != 0)
PARSER_FAKES(Reset, void, void())
PARSER_FAKES(ResetBlocks, void, void())
PARSER_FAKES(RestartViaReset, void, void())
#undef PARSER_FAKES
bool __fastcall FaceParserQueryInterface(void *face, void *, uint32_t iid, void **out)
{
    Quiet q;
    LogBase("QueryInterface", static_cast<uint8_t *>(face) - 0x1b0);
    L(iid);
    LBlocks();
    *out = reinterpret_cast<void *>(static_cast<uintptr_t>(0x51500000u + (iid & 0xffff)));
    return gBaseResult & 1;
}

// The image's body and ours of a base call, both stood in for (by one fake when both take the same `this`).
struct BaseStandIn {
    shape::CodePatch image, ours;
    template <class Fake>
    BaseStandIn(uint32_t rva, void *ourBody, Fake fake) : image(rva, shape::CodeOf(fake)), ours(ourBody, shape::CodeOf(fake))
    {
    }
    template <class ImageFake, class OurFake>
    BaseStandIn(uint32_t rva, void *ourBody, ImageFake imageFake, OurFake ourFake)
        : image(rva, shape::CodeOf(imageFake)), ours(ourBody, shape::CodeOf(ourFake))
    {
    }
};

} // namespace

// ---- cTSLightingParserState: the destructors ------------------------------------------------------------------------------------

namespace {

// The base destructor (0xafe1b0, the part itself on both sides): the words the destructor stored again (ours named by the image's
// table they stand for).
void __fastcall BaseDestruct(cBaseParser *self, void *)
{
    Quiet q;
    const uint8_t *b = reinterpret_cast<const uint8_t *>(self);
    auto vt = [&](size_t off) {
        const uint32_t w = vtpair::ToGame(Load<uint32_t>(b + off));
        L(InImage(w) ? w - ImageBase() : w);
    };
    LogBase("Destruct", self);
    L(" vtables");
    vt(0);
    vt(0x408);
    vt(0x410);
    L(" vtordisps");
    L(Load<uint32_t>(b + 0x404));
    L(Load<uint32_t>(b + 0x40c));
    LBlocks();
}

template <class Run> void RunBaseDestroy(difftest::Context &ctx, uint32_t seed, Run run)
{
    Allocators allocators;
    Faces faces(ctx, Base::kParserVTable);
    shape::StandIn base(0xafe1b0u, &nGZCommandParser::AN_cBaseParser_Destructor, &BaseDestruct);
    std::mt19937 g(seed);
    for (int round = 0; round < 60; ++round) {
        const uint32_t flags = round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : g();
        const uint32_t objectSeed = g();
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 og(objectSeed);
            Base *o = NewBase(og, faces);
            auto *b = reinterpret_cast<uint8_t *>(o);
            // The words the destructor stores again start as junk, so one left out shows in the base call's log.
            for (uint32_t off : {0x0u, 0x404u, 0x408u, 0x40cu, 0x410u}) Store<uint32_t>(b + off, og());
            gObj = b;
            bool freed = false;
            void *r = nullptr;
            std::string m = Measured(-1, [&] { r = run(side, o, flags); });
            {
                // Freed: the object's block among the frees (its size, kSize + 0x80, is unlike any member's).
                freed = m.find(" " + std::to_string(Base::kSize + 0x80)) != std::string::npos;
            }
            got[side] = m + "-> " + Offset(r) + " object freed " + std::to_string(freed);
            if (!freed) ::operator delete(o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (flags %08x): %s", round, flags, Diff(got[0], got[1]).c_str());
    }
}

} // namespace

// 0xb3d3e0 (__thiscall): the three vtables and the vtordisps stored again, the members destroyed (times, the
// mUnidentified3d8 string, the rooms, the current state, the states: each block's size in the order freed), the base
// destructor. The object is not freed.
DIFF_TEST(LightingParserState_Destruct, 0xb3d3e0)
{
    // Ours is the compiler's destructor (the hook of 0xb3d3e0).
    using Fn = void(__thiscall *)(void *);
    const Fn sides[2] = {ctx.Original<Fn>(0xb3d3e0), reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cTSLightingParserState_Destructor))};
    RunBaseDestroy(ctx, 0xb3d3e0, [&](int side, Base *o, uint32_t) -> void * {
        sides[side](o);
        return o;
    });
}

// Primary slot 0 (0xb3d860, ret 4): flags 0, 1 and others; the memory freed when bit 0 is set.
DIFF_TEST(LightingParserState_DeletingDestructor, 0xb3d860)
{
    // Ours is our primary table's slot 0 (the compiler's deleting destructor; the image's is trapped).
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn sides[2] = {ctx.Original<Fn>(0xb3d860), reinterpret_cast<Fn>(const_cast<void *>(OurSlot(Base::kVTable, 0)))};
    RunBaseDestroy(ctx, 0xb3d860, [&](int side, Base *o, uint32_t flags) -> void * { return sides[side](o, flags); });
}

// ---- FindState and the two copies it and Reset use ----------------------------------------------------------------------------

// Primary slot 5 (0xb3eda0, ret 0xc): names in the states, in another case, empty, long, absent; the out state's own name short,
// long or the same text. Compared: the result, the index word, the out state, the parser, and each allocation failing.
DIFF_TEST(LightingParserState_FindState, 0xb3eda0)
{
    Allocators allocators;
    Faces faces(ctx, Base::kParserVTable);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, const char *, void *, uint32_t *)>(0xb3eda0);
    std::mt19937 g(0xb3eda0);
    for (int round = 0; round < 120; ++round) {
        const uint32_t seed = g(), pick = g();
        EachFailure(ctx, "round " + std::to_string(round), [&](int side, int failAt) {
            std::mt19937 og(seed);
            Base *o = NewBase(og, faces);
            alignas(4) uint8_t raw[sizeof(LightingState)];
            auto *out = reinterpret_cast<LightingState *>(raw);
            BuildState(out, og);
            uint32_t index = og();
            std::string name = PoolText(pick);
            if (pick % 5 == 0 && !o->mStates.empty()) name = o->mStates[pick % o->mStates.size()].mName.mString;
            if (pick % 11 == 1) name = "absent";
            gObj = reinterpret_cast<uint8_t *>(o);
            uint32_t r = 0;
            std::string s = Measured(failAt, [&] {
                // Ours called as the member (qualified: the object's primary vtable word is junk here).
                r = side == 0 ? orig(o, name.c_str(), out, &index) : o->Base::FindState(name.c_str(), out, &index);
            });
            s += "-> " + Hex(r & 0xff) + " index " + Hex(index) + "\nout";
            DescribeState(s, *out);
            s += "\n" + DescribeBase(o);
            out->~LightingState();
            FreeBase(o);
            return s;
        });
    }
}

// 0xb3d510 (__thiscall, ret 4, returns this): another state's name text and values; the state itself (the name kept).
DIFF_TEST(LightingParserState_AssignState, 0xb3d510)
{
    Allocators allocators;
    auto orig = ctx.Original<void *(__thiscall *)(void *, const void *)>(0xb3d510);
    std::mt19937 g(0xb3d510);
    for (int round = 0; round < 150; ++round) {
        const uint32_t seed = g();
        const bool self = round % 9 == 4;
        EachFailure(ctx, "round " + std::to_string(round), [&](int side, int failAt) {
            std::mt19937 og(seed);
            auto *a = static_cast<LightingState *>(::operator new(sizeof(LightingState)));
            auto *b = static_cast<LightingState *>(::operator new(sizeof(LightingState)));
            BuildState(a, og);
            BuildState(b, og);
            LightingState *other = self ? a : b;
            gObj = reinterpret_cast<uint8_t *>(a);
            void *r = nullptr;
            std::string s = Measured(failAt, [&] { r = side == 0 ? orig(a, other) : &a->operator=(*other); });
            s += "-> " + Offset(r) + "\nself";
            DescribeState(s, *a);
            s += "\nother";
            DescribeState(s, *b);
            std::destroy_at(a);
            std::destroy_at(b);
            ::operator delete(a);
            ::operator delete(b);
            return s;
        });
    }
}

// 0xb3d190 (__thiscall, ret 4, returns this): a room settings entry copied into junk memory (the config words, the text's
// characters, a new vtable word and count 0).
DIFF_TEST(LightingParserState_CopySettings, 0xb3d190)
{
    Allocators allocators;
    auto orig = ctx.Original<void *(__thiscall *)(void *, const void *)>(0xb3d190);
    std::mt19937 g(0xb3d190);
    for (int round = 0; round < 120; ++round) {
        const uint32_t seed = g();
        EachFailure(ctx, "round " + std::to_string(round), [&](int side, int failAt) {
            std::mt19937 og(seed);
            auto *other = static_cast<LightingSettingsEntry *>(::operator new(sizeof(LightingSettingsEntry)));
            ::new (other) LightingSettingsEntry();
            Junk(og, &other->mBlock.mConfig, sizeof(other->mBlock.mConfig));
            FillText(other->mBlock.mText.mString, og);
            other->mBlock.mText.mRefCount = og();
            auto *self = static_cast<uint8_t *>(::operator new(sizeof(LightingSettingsEntry)));
            Junk(og, self, sizeof(LightingSettingsEntry));
            gObj = self;
            void *r = nullptr;
            std::string s = Measured(failAt, [&] {
                r = side == 0 ? orig(self, other) : reinterpret_cast<LightingSettingsEntry *>(self)->CopyConstruct(*other);
            });
            const bool made = s.find("returned") != std::string::npos;
            // A copy that threw is not an object (nothing reads it); only its config words are compared then.
            s += "-> " + Offset(r) + "\nconfig " + Raw(self, 0x30, 0, 0);
            if (made) {
                s += "\nself";
                DescribeEntry(s, *reinterpret_cast<LightingSettingsEntry *>(self));
                s += " string words " + Hex(Load<uint32_t>(self + 0x44)) + " " + Hex(Load<uint32_t>(self + 0x48));
                std::destroy_at(reinterpret_cast<LightingSettingsEntry *>(self));
            }
            s += "\nother";
            DescribeEntry(s, *other);
            std::destroy_at(other);
            ::operator delete(other);
            ::operator delete(self);
            return s;
        });
    }
}

// ---- cTSLightingParserState: the faces' own bodies ------------------------------------------------------------------------------

// The unknown face's slot 0 (thunk 0xb3f632 -> 0xb3f640, ret 8): kIID gives the object itself (AddRef on the unknown face); others
// cBaseParser's (0xb05940 at the unknown face less 0x258; stood in for), whatever it answers.
DIFF_TEST(LightingParserState_QueryInterface, 0xb3f640)
{
    Allocators allocators;
    Faces faces(ctx, Base::kParserVTable);
    BaseStandIn qi(0xb05940u, parserbodies::QueryInterface(), &FaceParserQueryInterface);
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
    std::mt19937 g(0xb3f640);
    const uint32_t kIids[] = {Base::kIID, 1, 0x95035f4, 0, Base::kIID ^ 1, 0xffffffff};
    for (int round = 0; round < 48; ++round) {
        const uint32_t seed = g();
        const uint32_t iid = round < 6 ? kIids[round] : round % 3 == 0 ? Base::kIID : g();
        const int32_t vtordisp = Vtordisp(g, round);
        gBaseResult = round % 5 == 2 ? 0 : 1;
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 og(seed);
            Base *o = NewBase(og, faces);
            gObj = reinterpret_cast<uint8_t *>(o);
            void *out = reinterpret_cast<void *>(static_cast<uintptr_t>(og()));
            uint32_t r = 0;
            std::string s;
            {
                FaceShift shift(o, 0x408, vtordisp);
                const Fn fn = SideFn<Fn>(ctx, side, 0xb3f632, OurSlot(Base::kUnknownVTable, 0));
                gAnswerCell = &out;
                s = Measured(-1, [&] { r = fn(shift.face, nullptr, iid, &out); });
                gAnswerCell = nullptr;
            }
            s += "-> " + Hex(r & 0xff) + " out " + (InImage(P(out)) || (P(out) >> 16) == 0x5150 ? Hex(P(out)) : Offset(out)) + "\n" +
                 DescribeBase(o);
            got[side] = s;
            FreeBase(o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (iid %08x vtordisp %d): %s", round, iid, vtordisp, Diff(got[0], got[1]).c_str());
    }
}

// The parser face's slot 0 (thunk 0xb3ee93 -> 0xb3eea0, ret 4): the parser's Initialise (stood in for; its result 0 or 1, ignored),
// versions 4..10, the lightingState and timeOfDay commands made (0x44 bytes each) and registered through the face; true. The case
// flag with junk in its upper bytes; vtordisps; each allocation failing; the base's call throwing.
DIFF_TEST(LightingParserState_Initialise, 0xb3eea0)
{
    Allocators allocators;
    Faces faces(ctx, Base::kParserVTable);
    BaseStandIn init(0xb02880u, parserbodies::Initialise(), &FaceParserInitialise);
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t);
    std::mt19937 g(0xb3eea0);
    for (int round = 0; round < 24; ++round) {
        const uint32_t seed = g();
        const uint32_t arg = (g() & 0xffffff00u) | (round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : (g() & 0xff));
        const int32_t vtordisp = Vtordisp(g, round);
        gBaseResult = round % 5 == 4 ? 0 : 1;
        gThrow = round % 7 == 6 ? kThrowBase : kThrowNone;
        EachFailure(ctx, "round " + std::to_string(round), [&](int side, int failAt) {
            std::mt19937 og(seed);
            Base *o = NewBase(og, faces);
            gObj = reinterpret_cast<uint8_t *>(o);
            uint32_t r = 0;
            std::string s;
            {
                FaceShift shift(o, 0x410, vtordisp);
                const Fn fn = SideFn<Fn>(ctx, side, 0xb3ee93, OurSlot(Base::kParserVTable, 0));
                s = Measured(failAt, [&] { r = fn(shift.face, nullptr, arg); });
            }
            s += "-> " + Hex(r & 0xff) + "\n" + DescribeBase(o);
            FreeBase(o);
            return s;
        });
        if (round == 0) {
            std::mt19937 og(seed);
            Base *o = NewBase(og, faces);
            gObj = reinterpret_cast<uint8_t *>(o);
            const std::string s = Measured(-1, [&] { ctx.Original<Fn>(0xb3ee93)(reinterpret_cast<uint8_t *>(o) + 0x410, nullptr, 1); });
            if (s.find("command on") == std::string::npos) ctx.Fail("the original registered no command:\n%s", s.c_str());
            FreeBase(o);
        }
    }
    gThrow = kThrowNone;
    gBaseResult = 1;
}

// The parser face's slot 9 (thunk 0xb3d891 -> 0xb3d8a0): the parser's Reset (0xaff120, stood in for), the states, rooms and times
// emptied (their blocks freed in order), one room of the defaults appended (the room vector's block made when it had none).
DIFF_TEST(LightingParserState_Reset, 0xb3d8a0)
{
    Allocators allocators;
    Faces faces(ctx, Base::kParserVTable);
    BaseStandIn reset(0xaff120u, parserbodies::Reset(), &FaceParserReset);
    using Fn = void(__fastcall *)(void *, void *);
    std::mt19937 g(0xb3d8a0);
    for (int round = 0; round < 60; ++round) {
        const uint32_t seed = g();
        const int32_t vtordisp = Vtordisp(g, round);
        const bool noRooms = round % 4 == 1;
        gThrow = round % 9 == 7 ? kThrowBase : kThrowNone;
        EachFailure(ctx, "round " + std::to_string(round), [&](int side, int failAt) {
            std::mt19937 og(seed);
            Base *o = NewBase(og, faces);
            if (noRooms) std::vector<LightingSettingsEntry>().swap(o->mRoomSettings);
            gObj = reinterpret_cast<uint8_t *>(o);
            std::string s;
            {
                FaceShift shift(o, 0x410, vtordisp);
                const Fn fn = SideFn<Fn>(ctx, side, 0xb3d891, OurSlot(Base::kParserVTable, 9));
                s = Measured(failAt, [&] { fn(shift.face, nullptr); });
            }
            s += DescribeBase(o);
            FreeBase(o);
            return s;
        });
    }
    gThrow = kThrowNone;
}

// The parser face's slots 10 (thunk 0xb3f130 -> 0xb3f140, the parser's ResetBlocks 0xb03e50) and 1 (thunk 0xb3f710 -> 0xb3f720,
// the parser's Shutdown 0xb06760, its result returned): the parser's bodies stood in for, nothing else done.
DIFF_TEST(LightingParserState_ResetBlocksShutdown, 0xb3f140)
{
    Allocators allocators;
    Faces faces(ctx, Base::kParserVTable);
    BaseStandIn blocks(0xb03e50u, parserbodies::ResetBlocks(), &FaceParserResetBlocks);
    BaseStandIn shutdown(0xb06760u, parserbodies::Shutdown(), &FaceParserShutdown);
    using Fn = uint32_t(__fastcall *)(void *, void *);
    std::mt19937 g(0xb3f140);
    for (int round = 0; round < 32; ++round) {
        const uint32_t seed = g();
        const int32_t vtordisp = Vtordisp(g, round);
        gBaseResult = round % 3 == 0 ? 0 : 1;
        gThrow = round % 8 == 5 ? kThrowBase : kThrowNone;
        for (uint32_t thunk : {0xb3f130u, 0xb3f710u}) {
            std::string got[2];
            for (int side = 0; side < 2; ++side) {
                std::mt19937 og(seed);
                Base *o = NewBase(og, faces);
                gObj = reinterpret_cast<uint8_t *>(o);
                uint32_t r = 0;
                std::string s;
                {
                    FaceShift shift(o, 0x410, vtordisp);
                    const Fn fn = SideFn<Fn>(ctx, side, thunk, OurSlot(Base::kParserVTable, thunk == 0xb3f710u ? 1 : 10));
                    s = Measured(-1, [&] { r = fn(shift.face, nullptr); });
                }
                got[side] = s + "-> " + (thunk == 0xb3f710u ? Hex(r & 0xff) : std::string("void")) + "\n" + DescribeBase(o);
                FreeBase(o);
            }
            ++ctx.cases;
            if (got[0] != got[1]) ctx.Fail("%x round %d: %s", thunk, round, Diff(got[0], got[1]).c_str());
        }
    }
    gThrow = kThrowNone;
    gBaseResult = 1;
}

// ---- the timeOfDay command and the state's commands' texts ------------------------------------------------------------------

namespace {

// The argument list: slot 10 Positional(count *, least, most) (ret 0xc). Logged.
struct FakeArgs {
    void **vt;
    const char *argv[5];
    uint32_t posCount; // what Positional stores
};
const char *const *__fastcall ArgsPositional(FakeArgs *self, void *, uint32_t *count, uint32_t least, uint32_t most)
{
    Quiet q;
    L("positional");
    L(least);
    L(most);
    L(count ? " out" : " null");
    LBlocks();
    if (count) *count = self->posCount;
    return self->argv + 1;
}
void *gArgsVt[16] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                     reinterpret_cast<void *>(&ArgsPositional)};

// The command's parser face: slot 31 EvalFloat(text), logged (the text's length and hash), its value from the text; "throw" throws.
float __fastcall FaceEvalFloat(void *face, void *, const char *text)
{
    Quiet q;
    const size_t n = std::strlen(text);
    L("eval");
    L(static_cast<uint32_t>(n));
    L(Fnv(text, n));
    LBlocks();
    if (std::strcmp(text, "throw") == 0) MaybeThrow(kThrowEval);
    return static_cast<float>(Fnv(text, n) % 100000) / 7.0f;
}
void *gEvalVt[51] = {};
struct FakeFace {
    void **vt;
};

const char *ArgText(uint32_t i)
{
    static const char *const kArgs[] = {"noon", "", "1.5", "throw", "a time name longer than the inline buffer", "dusk"};
    i %= 7;
    return i < 6 ? kArgs[i] : Long5000().c_str();
}

} // namespace

// Slot 4 of cTimeOfDayCommand (0xb3ea80, ret 4): Positional(2, 3); the name (argv[0]) copied; the time evaluated (argv[1]) and the
// value (argv[2]) when Positional gave 3 (else 0); the entry appended to the parser's times. Positional counts 2, 3 and 4; names
// short, long and 5000 characters; times vectors full and not; an evaluation throwing; each allocation failing.
DIFF_TEST(LightingParserState_TimeOfDay, 0xb3ea80)
{
    Allocators allocators;
    Faces faces(ctx, Base::kParserVTable);
    gEvalVt[31] = reinterpret_cast<void *>(&FaceEvalFloat);
    auto orig = ctx.Original<void(__thiscall *)(void *, void *)>(0xb3ea80);
    std::mt19937 g(0xb3ea80);
    for (int round = 0; round < 100; ++round) {
        const uint32_t seed = g();
        FakeArgs args{gArgsVt, {"timeOfDay", ArgText(g()), ArgText(g()), ArgText(g()), "x"}, 2 + g() % 3};
        if (round % 6 == 0) args.argv[2] = "throw";
        if (round % 6 == 1) args.argv[3] = "throw";
        gThrow = kThrowEval;
        EachFailure(ctx, "round " + std::to_string(round), [&](int side, int failAt) {
            std::mt19937 og(seed);
            Base *o = NewBase(og, faces);
            alignas(4) uint8_t command[0x44];
            Junk(og, command, sizeof(command));
            FakeFace face{gEvalVt};
            Store(command + 4, &face);
            Store(command + 0x40, o);
            gObj = reinterpret_cast<uint8_t *>(o);
            std::string s = Measured(failAt, [&] {
                if (side == 0) orig(command, &args);
                else reinterpret_cast<nTSSG::cTimeOfDayCommand *>(command)->nTSSG::cTimeOfDayCommand::Execute(reinterpret_cast<cp::cIArguments *>(&args));
            });
            s += DescribeBase(o);
            FreeBase(o);
            return s;
        });
    }
    gThrow = kThrowNone;
}

// The text slots of the state's commands: cTimeOfDayCommand's GetName (0xb3f080) and the GetHelp (slot 6) of timeOfDay, control,
// fog, lightMap, transitionTimes and unlitRoomColor, for indices 0..7, -1 and random. Compared: GetName's text and the help texts.
DIFF_TEST(LightingParserState_CommandTexts, 0xb3f080)
{
    using HelpFn = const char *(__thiscall *)(void *, uint32_t);
    using NameFn = const char *(__thiscall *)(void *);
    alignas(4) uint8_t command[0x80];
    std::mt19937 g(0xb3f080);
    Junk(g, command, sizeof(command));
    // timeOfDay's two texts are ours (the class is real; no hook): called qualified on raw memory, compared by text with the image's.
    auto *tod = reinterpret_cast<nTSSG::cTimeOfDayCommand *>(command);
    ++ctx.cases;
    if (std::strcmp(ctx.Original<NameFn>(0xb3f080)(command), tod->nTSSG::cTimeOfDayCommand::GetName()) != 0)
        ctx.Fail("GetName: %s / %s", ctx.Original<NameFn>(0xb3f080)(command), tod->nTSSG::cTimeOfDayCommand::GetName());
    for (int i = 0; i < 24; ++i) {
        const uint32_t index = i < 8 ? static_cast<uint32_t>(i) : i == 8 ? 0xffffffffu : g();
        const char *a = ctx.Original<HelpFn>(0xb3da50)(command, index);
        const char *b = tod->nTSSG::cTimeOfDayCommand::GetHelp(index);
        ++ctx.cases;
        if (std::strcmp(a, b) != 0) ctx.Fail("b3da50 index %u: %s / %s", index, a, b);
    }
    // The five other help slots are ours too (real classes, no hook rows since lane 261209o): called qualified on the raw
    // memory and compared by text with the image's. (Narrowing: the texts, not their addresses; ours are our own copies.)
    const auto compare = [&](uint32_t rva, auto ours) {
        for (int i = 0; i < 24; ++i) {
            const uint32_t index = i < 8 ? static_cast<uint32_t>(i) : i == 8 ? 0xffffffffu : g();
            const char *a = ctx.Original<HelpFn>(rva)(command, index);
            const char *b = ours(index);
            ++ctx.cases;
            if (std::strcmp(a ? a : "(null)", b ? b : "(null)") != 0 || (a == nullptr) != (b == nullptr))
                ctx.Fail("%x index %u: %s / %s", rva, index, a ? a : "(null)", b ? b : "(null)");
        }
    };
    compare(0xb3da00, [&](uint32_t i) { return reinterpret_cast<cControlCommand *>(command)->cControlCommand::GetHelp(i); });
    compare(0xb3da30, [&](uint32_t i) { return reinterpret_cast<cFogCommand *>(command)->cFogCommand::GetHelp(i); });
    compare(0xb3da40, [&](uint32_t i) { return reinterpret_cast<cLightMapCommand *>(command)->cLightMapCommand::GetHelp(i); });
    compare(0xb3da60, [&](uint32_t i) { return reinterpret_cast<cTransitionTimesCommand *>(command)->cTransitionTimesCommand::GetHelp(i); });
    compare(0xb3da70, [&](uint32_t i) { return reinterpret_cast<cUnlitRoomColorCommand *>(command)->cUnlitRoomColorCommand::GetHelp(i); });
}

// ---- nTSSG::cLightingParserState --------------------------------------------------------------------------------------------

namespace {

// The light settings (cILightSettings): AddRef 1, Release 2, Init 3, Shutdown 4, Clear 5, each logged (the fake's name and count);
// the one made by the stood-in constructor (0x3c6a30) is freed by the Release that drops its count to 0.
struct FakeSettings {
    void *const *vt;
    uint32_t id;
    int32_t refs;
    uint32_t heap;
};
FakeSettings gOld; // a settings object the parser already held
FakeSettings *gMade[8];
bool gAlive[8];
int gMadeCount = 0;
const uint8_t *gSettingsOwner = nullptr; // the derived object whose settings word (+0x404) every settings call logs

void LSettings(const FakeSettings *f)
{
    L(" settings");
    L(f->id);
    L(static_cast<uint32_t>(f->refs));
    if (gSettingsOwner) {
        // What the owner holds at the call (pointers compared, never read): none, the old one, a made one by index.
        const FakeSettings *held = *reinterpret_cast<FakeSettings *const *>(gSettingsOwner + 0x404);
        uint32_t which = held == nullptr ? 0u : held == &gOld ? 0x01du : 0xbadu;
        for (int i = 0; i < gMadeCount; ++i)
            if (held == gMade[i]) which = 0x5e770 + static_cast<uint32_t>(i);
        L(" owner holds");
        L(which);
    }
}
uint32_t __fastcall SettingsAddRef(FakeSettings *self, void *)
{
    Quiet q;
    ++self->refs;
    L("addref");
    LSettings(self);
    LBlocks();
    return static_cast<uint32_t>(self->refs);
}
uint32_t __fastcall SettingsRelease(FakeSettings *self, void *)
{
    Quiet q;
    const int32_t refs = --self->refs;
    L("release");
    LSettings(self);
    LBlocks();
    if (refs == 0 && self->heap) {
        for (int i = 0; i < gMadeCount; ++i)
            if (gMade[i] == self) gAlive[i] = false;
        ::operator delete(self);
    }
    return static_cast<uint32_t>(refs);
}
#define SETTINGS_SLOT(Name)                                                                                                        \
    void __fastcall Settings##Name(FakeSettings *self, void *)                                                                     \
    {                                                                                                                              \
        Quiet q;                                                                                                                   \
        L(#Name);                                                                                                                  \
        LSettings(self);                                                                                                           \
        LBlocks();                                                                                                                 \
        MaybeThrow(kThrowSettings);                                                                                                \
    }
SETTINGS_SLOT(Init)
SETTINGS_SLOT(Shutdown)
SETTINGS_SLOT(Clear)
#undef SETTINGS_SLOT
void *const gSettingsVt[6] = {nullptr, reinterpret_cast<void *>(&SettingsAddRef), reinterpret_cast<void *>(&SettingsRelease),
                              reinterpret_cast<void *>(&SettingsInit), reinterpret_cast<void *>(&SettingsShutdown),
                              reinterpret_cast<void *>(&SettingsClear)};

void *__fastcall SettingsConstruct(FakeSettings *self, void *)
{
    Quiet q;
    L("settings constructed, size");
    L(static_cast<uint32_t>(_msize(self)));
    LBlocks();
    MaybeThrow(kThrowSettingsCtor);
    self->vt = gSettingsVt;
    self->id = 0x5e770 + static_cast<uint32_t>(gMadeCount);
    self->refs = 0;
    self->heap = 1;
    if (gMadeCount < 8) {
        gMade[gMadeCount] = self;
        gAlive[gMadeCount++] = true;
    }
    return self;
}

void ResetSettings(int32_t oldRefs)
{
    gOld = FakeSettings{gSettingsVt, 0x01d, oldRefs, 0};
    gMadeCount = 0;
}
void FreeMadeSettings()
{
    for (int i = 0; i < gMadeCount; ++i)
        if (gAlive[i]) ::operator delete(gMade[i]);
    gMadeCount = 0;
}

std::string SettingsText(const void *p)
{
    if (!p) return "null";
    if (p == &gOld) return "old refs " + std::to_string(gOld.refs);
    for (int i = 0; i < gMadeCount; ++i)
        if (gMade[i] == p) return gAlive[i] ? "made " + std::to_string(i) + " refs " + std::to_string(gMade[i]->refs) : "made (freed)";
    return "other " + Hex(P(p));
}

// kSize + 0x80 bytes of junk (the base part stays junk: its calls are stood in for) with the game's vbtables, the vtordisps zero,
// the faces' tables, the light settings (none or gOld) and a random text.
Derived *NewDerived(std::mt19937 &g, const Faces &f, bool settings)
{
    auto *o = static_cast<Derived *>(::operator new(Derived::kSize + 0x80));
    Junk(g, o, Derived::kSize + 0x80);
    auto *b = reinterpret_cast<uint8_t *>(o);
    Store(b + 8, GameAddress<void>(Derived::kVbTable));
    Store(b + 0x438, GameAddress<void>(Derived::kParserFaceVbTable));
    Store<uint32_t>(b + 0x428, 0);
    Store<uint32_t>(b + 0x430, 0);
    Store<const void *>(b + 0x42c, f.unknown);
    Store<const void *>(b + 0x434, f.parser);
    Store<void *>(b + 0x404, settings ? &gOld : nullptr);
    o->mText.Construct();
    FillText(o->mText.mString, g);
    o->mText.mRefCount = g() % 4;
    return o;
}

std::string DescribeDerived(const Derived *o)
{
    std::string s = "words " + Raw(o, Derived::kSize, 0x404, 0x428) + "\nsettings " + SettingsText(Load<void *>(reinterpret_cast<const uint8_t *>(o) + 0x404)) + "\ntext";
    DescribeRZ(s, o->mText);
    return s + "\n";
}
void FreeDerived(Derived *o)
{
    o->mText.Destruct();
    ::operator delete(o);
}

// cTSLightingParserState's bodies the derived ones call, on both sides at the base's parser face (+0x410): our overrides
// take that face as `this`, as the image's do.
void LogTS(const char *what, const void *object)
{
    L("ts ");
    L(what);
    L(" this");
    LOffset(object);
}
bool __fastcall ImageTSInitialise(void *face, void *, uint32_t caseSensitive)
{
    Quiet q;
    LogTS("Initialise", static_cast<uint8_t *>(face) - 0x410);
    L(caseSensitive & 0xff);
    LBlocks();
    MaybeThrow(kThrowBase);
    return gBaseResult & 1;
}
void __fastcall ImageTSReset(void *face, void *)
{
    Quiet q;
    LogTS("Reset", static_cast<uint8_t *>(face) - 0x410);
    LBlocks();
    MaybeThrow(kThrowBase);
}
// The base destructor (0xb3d3e0, the object on both sides): the text as its destructor left it (vtable word, first character,
// size, capacity, count), the settings, the vtordisps.
void __fastcall TSDestruct(Base *self, void *)
{
    Quiet q;
    const uint8_t *b = reinterpret_cast<const uint8_t *>(self);
    LogTS("Destruct", self);
    L(" text");
    const uint32_t textWord = vtpair::ToGame(Load<uint32_t>(b + 0x408)); // a vtable pair's word as the game's (tests/vt_pairs.h)
    L(InImage(textWord) ? textWord - ImageBase() : textWord);
    L(b[0x40c]);
    L(Load<uint32_t>(b + 0x41c));
    L(Load<uint32_t>(b + 0x420));
    L(Load<uint32_t>(b + 0x424));
    L(" settings");
    const void *settings = Load<void *>(b + 0x404);
    L(settings == &gOld ? 0x01du : settings ? 0xaaaau : 0u);
    // NARROWING (a demand beyond what the game ensures): the vtable words at 0, 0x42c and 0x434 are not compared. On entry
    // here the game's derived destructor has left them as they were, and ours holds our derived tables (the compiler's own
    // stores). The base destructor stores its own tables into all three before anything reads them, so no caller can see
    // them. The vtordisps (0x428, 0x430) are still compared.
    L(" vtordisps");
    L(Load<uint32_t>(b + 0x428));
    L(Load<uint32_t>(b + 0x430));
    LBlocks();
}

} // namespace

// Primary slot 0 (0x2cbc70, ret 4): the text destroyed (inline), the settings released, cTSLightingParserState's destructor (0xb3d3e0,
// stood in for), the memory freed when bit 0 of the flags is set. The settings none, or held with counts 1 and 2; texts short and long.
DIFF_TEST(LightingParserState_DerivedDeletingDestructor, 0x2cbc70)
{
    Allocators allocators;
    Faces faces(ctx, Derived::kParserVTable);
    shape::StandIn base(0xb3d3e0u, const_cast<uint8_t *>(&AN_cTSLightingParserState_Destructor), &TSDestruct);
    using DeleteFn = void *(__thiscall *)(void *, uint32_t);
    auto orig = ctx.Original<DeleteFn>(0x2cbc70);
    const DeleteFn ours = reinterpret_cast<DeleteFn>(const_cast<void *>(OurSlot(Derived::kVTable, 0)));
    std::mt19937 g(0x2cbc70);
    for (int round = 0; round < 60; ++round) {
        const uint32_t flags = round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : g();
        const uint32_t seed = g();
        const bool settings = round % 4 != 0;
        const int32_t refs = 1 + round % 2;
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            ResetSettings(refs);
            std::mt19937 og(seed);
            Derived *o = NewDerived(og, faces, settings);
            gObj = reinterpret_cast<uint8_t *>(o);
            gSettingsOwner = gObj;
            void *r = nullptr;
            std::string s = Measured(-1, [&] { r = (side == 0 ? orig : ours)(o, flags); });
            const bool freed = s.find(" " + std::to_string(Derived::kSize + 0x80)) != std::string::npos;
            got[side] = s + "-> " + Offset(r) + " freed " + std::to_string(freed) + " old refs " + std::to_string(gOld.refs);
            gSettingsOwner = nullptr;
            if (!freed) ::operator delete(o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (flags %08x): %s", round, flags, Diff(got[0], got[1]).c_str());
    }
}

// The parser face's slot 0 (thunk 0x2da25d -> 0x2da270, ret 4): cTSLightingParserState's Initialise (0xb3eea0, stood in for; false
// returns false); a cLightSettings made (0x48 bytes; its constructor 0x3c6a30 stood in for) and held (AddRef, the old one Released),
// its Init; the lightAttribOverride (0x10 bytes) and lightAttributes (0x44) commands made and registered; true. Settings none or held;
// the base false or throwing; the settings' constructor or Init throwing; each allocation failing.
DIFF_TEST(LightingParserState_DerivedInitialise, 0x2da270)
{
    Allocators allocators;
    Faces faces(ctx, Derived::kParserVTable);
    BaseStandIn init(0xb3eea0u, const_cast<uint8_t *>(Follow(OurSlot(Base::kParserVTable, 0))), &ImageTSInitialise);
    shape::StandIn ctor(0x3c6a30u, &cLightSettings_Constructor, &SettingsConstruct);
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t);
    std::mt19937 g(0x2da270);
    for (int round = 0; round < 48; ++round) {
        const uint32_t seed = g();
        const uint32_t arg = (g() & 0xffffff00u) | (round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : (g() & 0xff));
        const int32_t vtordisp = Vtordisp(g, round);
        const bool settings = round % 2 == 1;
        const int32_t refs = 1 + (round / 2) % 2;
        gBaseResult = round % 5 == 4 ? 0 : 1;
        const int throws[] = {kThrowNone, kThrowNone, kThrowBase, kThrowSettingsCtor, kThrowSettings, kThrowNone};
        gThrow = round < 12 ? kThrowNone : throws[round % 6];
        EachFailure(ctx, "round " + std::to_string(round), [&](int side, int failAt) {
            ResetSettings(refs);
            std::mt19937 og(seed);
            Derived *o = NewDerived(og, faces, settings);
            gObj = reinterpret_cast<uint8_t *>(o);
            gSettingsOwner = gObj;
            uint32_t r = 0;
            std::string s;
            {
                FaceShift shift(o, 0x434, vtordisp);
                const Fn fn = SideFn<Fn>(ctx, side, 0x2da25d, OurSlot(Derived::kParserVTable, 0));
                s = Measured(failAt, [&] { r = fn(shift.face, nullptr, arg); });
            }
            s += "-> " + Hex(r & 0xff) + " old refs " + std::to_string(gOld.refs) + "\n" + DescribeDerived(o);
            gSettingsOwner = nullptr;
            FreeMadeSettings();
            FreeDerived(o);
            return s;
        });
    }
    gThrow = kThrowNone;
    gBaseResult = 1;
}

// The parser face's slots 1 (thunk 0x2e30d5 -> 0x2e30e0: the settings' Shutdown, the reference dropped, the parser's Shutdown 0xb06760
// with its result), 8 (0x2e02cd -> 0x2e02e0: the parser's RestartViaReset 0xb05ea0, then 0xb41a80 on the parser face, stood in for)
// and 9 (0x2d2805 -> 0x2d2810: cTSLightingParserState's Reset 0xb3d8a0, then the settings' Clear). Settings none or held (counts 1
// and 2); the calls throwing; vtordisps.
namespace {
void __cdecl FakeAppLighting(void *face)
{
    Quiet q;
    L("app lighting on");
    LOffset(face);
    LBlocks();
}
} // namespace

DIFF_TEST(LightingParserState_DerivedFaceBodies, 0x2e30e0)
{
    Allocators allocators;
    Faces faces(ctx, Derived::kParserVTable);
    BaseStandIn shutdown(0xb06760u, parserbodies::Shutdown(), &FaceParserShutdown);
    BaseStandIn restart(0xb05ea0u, parserbodies::RestartViaReset(), &FaceParserRestartViaReset);
    BaseStandIn reset(0xb3d8a0u, const_cast<uint8_t *>(Follow(OurSlot(Base::kParserVTable, 9))), &ImageTSReset);
    shape::StandIn app(0xb41a80u, &Derived::RunAppLightingOption, &FakeAppLighting);
    using Fn = uint32_t(__fastcall *)(void *, void *);
    std::mt19937 g(0x2e30e0);
    for (int round = 0; round < 48; ++round) {
        const uint32_t seed = g();
        const int32_t vtordisp = Vtordisp(g, round);
        const bool settings = round % 3 != 0;
        const int32_t refs = 1 + round % 2;
        gBaseResult = round % 5 == 1 ? 0 : 1;
        const int throws[] = {kThrowNone, kThrowNone, kThrowBase, kThrowSettings};
        gThrow = round < 8 ? kThrowNone : throws[round % 4];
        for (uint32_t thunk : {0x2e30d5u, 0x2e02cdu, 0x2d2805u}) {
            std::string got[2];
            for (int side = 0; side < 2; ++side) {
                ResetSettings(refs);
                std::mt19937 og(seed);
                Derived *o = NewDerived(og, faces, settings);
                gObj = reinterpret_cast<uint8_t *>(o);
                gSettingsOwner = gObj;
                uint32_t r = 0;
                std::string s;
                {
                    FaceShift shift(o, 0x434, vtordisp);
                    const Fn fn = SideFn<Fn>(ctx, side, thunk,
                                             OurSlot(Derived::kParserVTable, thunk == 0x2e30d5u ? 1 : thunk == 0x2e02cdu ? 8 : 9));
                    s = Measured(-1, [&] { r = fn(shift.face, nullptr); });
                }
                got[side] = s + "-> " + (thunk == 0x2e30d5u ? Hex(r & 0xff) : std::string("void")) + " old refs " +
                            std::to_string(gOld.refs) + "\n" + DescribeDerived(o);
                gSettingsOwner = nullptr;
                FreeDerived(o);
            }
            ++ctx.cases;
            if (got[0] != got[1]) ctx.Fail("%x round %d: %s", thunk, round, Diff(got[0], got[1]).c_str());
        }
    }
    gThrow = kThrowNone;
    gBaseResult = 1;
}

// ---- the faces' thunks ------------------------------------------------------------------------------------------------------

namespace {

alignas(16) uint8_t gBuffer[0x800];
std::string gSeen;
uint32_t gResult = 0;

template <class T> uint32_t WordOf(T v)
{
    if constexpr (std::is_pointer_v<T>) return P(v);
    else if constexpr (std::is_same_v<T, float>) {
        uint32_t bits;
        std::memcpy(&bits, &v, 4);
        return bits;
    } else return static_cast<uint32_t>(v);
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

template <class R> std::string ResultText(R r)
{
    if constexpr (std::is_same_v<R, float>) return "f" + Hex(WordOf(r));
    else if constexpr (std::is_same_v<R, bool>) return Hex(r ? 1u : 0u);
    else return Hex(WordOf(r));
}

const int32_t kFixedVtordisps[] = {0, 4, 8, 0x10, -8, -0x14, 0x1b8, -0x100};
int32_t ThunkVtordisp(std::mt19937 &g, int i) { return i < 8 ? kFixedVtordisps[i] : static_cast<int32_t>(g() % 129) * 4 - 0x100; }

// The bytes of a `sub ecx, [ecx-4]; sub ecx, Shift; jmp` thunk up to the jump's displacement.
std::vector<uint8_t> ShiftedPrefix(int32_t shift)
{
    std::vector<uint8_t> p = {0x2b, 0x49, 0xfc};
    if (shift < 0x80) {
        p.insert(p.end(), {0x83, 0xe9, static_cast<uint8_t>(shift)});
    } else {
        p.insert(p.end(), {0x81, 0xe9});
        for (int i = 0; i < 4; ++i) p.push_back(static_cast<uint8_t>(shift >> (8 * i)));
    }
    p.push_back(0xe9);
    return p;
}

// The code a thunk reaches: its `sub ecx, [ecx-4]` and `sub ecx, imm` skipped, then `jmp rel32`s followed.
// The image's face table (either class's cIGZUnknown or cIBaseParser table) and slot holding the image's thunk `thunk`.
bool SlotOf(uint32_t thunk, uint32_t &table, size_t &slot)
{
    const struct {
        uint32_t rva;
        size_t count;
    } faces[] = {{Base::kUnknownVTable, 3}, {Base::kParserVTable, 51}, {Derived::kUnknownVTable, 3}, {Derived::kParserVTable, 51}};
    for (const auto &f : faces)
        for (size_t i = 0; i < f.count; ++i)
            if (GameAddress<uint32_t>(f.rva)[i] - ImageBase() == thunk) {
                table = f.rva;
                slot = i;
                return true;
            }
    return false;
}

// The table whose slot holds the body a face thunk of `table` reaches: cBaseParser's for the shifted thunks of either class (0x258,
// 0x27c), cTSLightingParserState's for the derived class's 0x24 ones.
uint32_t BodyTable(uint32_t table, int32_t shift)
{
    const bool unknown = table == Base::kUnknownVTable || table == Derived::kUnknownVTable;
    if (shift == 0x24) return unknown ? Base::kUnknownVTable : Base::kParserVTable;
    return unknown ? cp::cBaseParser::kUnknownVTable : cp::cBaseParser::kParserVTable;
}

// A shifted thunk of the image (`sub ecx, [ecx-4]; sub ecx, Shift; jmp body`) and our table's slot (the compiler's thunk, reaching
// our body: the one BodyTable's slot reaches) called on a face with a vtordisp, the body stood in for on both sides. `Sig` gives the
// signature; the cBaseParser bodies are hooked to it (their adapters), cTSLightingParserState's are trapped (only the image's tables
// reach them). The image's thunk is no hook point (every live object has our tables).
template <int32_t Shift, auto Sig> struct Check;
template <int32_t Shift, class R, class... Args, R(__fastcall *Sig)(void *, void *, Args...)> struct Check<Shift, Sig> {
    static void Run(difftest::Context &ctx, uint32_t thunk, const char *name, std::mt19937 &g)
    {
        using Fn = R(__fastcall *)(void *, void *, Args...);
        const uint8_t *code = ctx.image.At<uint8_t>(thunk);
        const std::vector<uint8_t> prefix = ShiftedPrefix(Shift);
        if (std::memcmp(code, prefix.data(), prefix.size()) != 0) {
            ctx.Fail("%s %x: not a thunk shifted by %x", name, thunk, Shift);
            return;
        }
        const int32_t rel = Load<int32_t>(code + prefix.size());
        const uint32_t body = thunk + static_cast<uint32_t>(prefix.size()) + 4 + rel;
        uint32_t table = 0;
        size_t slot = 0;
        if (!SlotOf(thunk, table, slot)) {
            ctx.Fail("%s %x: in no face table", name, thunk);
            return;
        }
        const HookSpec *bodyHook = HookAt(body);
        if (Shift == 0x24 ? bodyHook != nullptr : (!bodyHook || bodyHook->replacement != reinterpret_cast<void *>(Sig))) {
            ctx.Fail("%s %x: the body %x is %s", name, thunk, body, Shift == 0x24 ? "hooked (it is trapped)" : "not hooked to its adapter");
            return;
        }
        ++ctx.cases;
        if (HookAt(thunk)) ctx.Fail("%s %x: the thunk is hooked (thunks are not hook points)", name, thunk);
        const void *ours = OurSlot(table, slot);
        const uint8_t *ourBody = Follow(OurSlot(BodyTable(table, Shift), slot));
        if (Follow(ours) != ourBody || InImage(P(ourBody))) {
            ctx.Fail("%s slot %zu: our thunk reaches %p, not our body %p", name, slot, static_cast<const void *>(Follow(ours)),
                     static_cast<const void *>(ourBody));
            return;
        }
        shape::StandIn stand(body, const_cast<uint8_t *>(ourBody), &Recorder<Sig>::Call);
        for (int i = 0; i < 24; ++i) {
            const int32_t d = ThunkVtordisp(g, i);
            uint8_t *face = gBuffer + 0x600;
            std::memcpy(face - 4, &d, 4);
            const std::tuple<Args...> args{Make<Args>(g)...};
            gResult = g();
            std::string got[2];
            for (int side = 0; side < 2; ++side) {
                gSeen = "not reached";
                const Fn fn = side == 0 ? ctx.Original<Fn>(thunk) : reinterpret_cast<Fn>(const_cast<void *>(ours));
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

// A `sub ecx, [ecx-4]; jmp body` thunk of the image at `table`'s `slot`: neither it nor its body hooked (only the image's tables reach
// them: the body trapped), and our table's slot the compiler's thunk of the same form into our code (the body tests run it).
void CheckOwnThunk(difftest::Context &ctx, uint32_t thunk, uint32_t body, uint32_t table, size_t slot, const char *name)
{
    const uint8_t *code = ctx.image.At<uint8_t>(thunk);
    ++ctx.cases;
    if (!(code[0] == 0x2b && code[1] == 0x49 && code[2] == 0xfc && code[3] == 0xe9)) {
        ctx.Fail("%s %x: not a vtordisp thunk", name, thunk);
        return;
    }
    const int32_t rel = Load<int32_t>(code + 4);
    if (thunk + 8 + rel != body) ctx.Fail("%s %x: the body is %x, not %x", name, thunk, thunk + 8 + rel, body);
    if (GameAddress<uint32_t>(table)[slot] - ImageBase() != thunk) ctx.Fail("%s: the image's slot %zu is not %x", name, slot, thunk);
    if (HookAt(thunk)) ctx.Fail("%s %x: the thunk is hooked (thunks are not hook points)", name, thunk);
    if (HookAt(body)) ctx.Fail("%s %x: the body %x is hooked (only the image's tables reach it: trapped)", name, thunk, body);
    const auto *ours = static_cast<const uint8_t *>(OurSlot(table, slot));
    if (!(ours[0] == 0x2b && ours[1] == 0x49 && ours[2] == 0xfc && ours[3] == 0xe9) || InImage(P(Follow(ours))))
        ctx.Fail("%s: our slot %zu is not a vtordisp thunk into our code", name, slot);
}

// Slots 11 and 45 of a cIBaseParser face table: the image's shifted thunks into folded bodies (not hookable) against our table's slots,
// run unstood on random buffers.
void CheckFolded(difftest::Context &ctx, uint32_t table, uint32_t noOpThunk, uint32_t versionThunk, int32_t shift, std::mt19937 &g)
{
    const std::vector<uint8_t> prefix = ShiftedPrefix(shift);
    const uint32_t *image = GameAddress<uint32_t>(table);
    ++ctx.cases;
    if (HookAt(noOpThunk) || HookAt(versionThunk) || image[11] - ImageBase() != noOpThunk || image[45] - ImageBase() != versionThunk ||
        std::memcmp(ctx.image.At<uint8_t>(noOpThunk), prefix.data(), prefix.size()) != 0 ||
        std::memcmp(ctx.image.At<uint8_t>(versionThunk), prefix.data(), prefix.size()) != 0) {
        ctx.Fail("slots 11 / 45 (%x %x): hooked, or not the image's shifted thunks", noOpThunk, versionThunk);
        return;
    }
    const void *noOp = OurSlot(table, 11), *version = OurSlot(table, 45);
    using VersionFn = int32_t(__fastcall *)(void *, void *);
    using NoOpFn = void(__fastcall *)(void *, void *);
    for (int i = 0; i < 48; ++i) {
        Junk(g, gBuffer, sizeof(gBuffer));
        const int32_t d = ThunkVtordisp(g, i % 24);
        uint8_t *face = gBuffer + 0x600;
        std::memcpy(face - 4, &d, 4);
        const int32_t a = ctx.Original<VersionFn>(versionThunk)(face, nullptr);
        const int32_t b = reinterpret_cast<VersionFn>(const_cast<void *>(version))(face, nullptr);
        std::vector<uint8_t> before(gBuffer, gBuffer + sizeof(gBuffer));
        ctx.Original<NoOpFn>(noOpThunk)(face, nullptr);
        reinterpret_cast<NoOpFn>(const_cast<void *>(noOp))(face, nullptr);
        ++ctx.cases;
        if (a != b) ctx.Fail("slot 45 %x vtordisp %d: %d / %d", versionThunk, d, a, b);
        if (std::memcmp(before.data(), gBuffer, sizeof(gBuffer)) != 0) ctx.Fail("slot 11 %x wrote to the buffer", noOpThunk);
    }
}

} // namespace

// Every thunk of both classes' faces: the shifted ones into cBaseParser's bodies (0x258 in cTSLightingParserState, 0x27c in the derived
// class), each with its cBaseParser body's adapter, and the derived class's 0x24 ones into cTSLightingParserState's bodies (our table's
// slot, no adapter since lane 261202a); the own ones (bodies and
// forwarders); the folded slots 11 and 45 run unstood.
DIFF_TEST(LightingParserState_Thunks, 0xb3d883)
{
    std::mt19937 g(0xb3d883);
#define X(base, derived, adapter)                                                                                                  \
    Check<0x258, &cBaseParserAdapters::adapter>::Run(ctx, base, #adapter, g);                                                     \
    Check<0x27c, &cBaseParserAdapters::adapter>::Run(ctx, derived, #adapter, g);
    X(0xb3d883, 0x2d023b, AddRef)
    X(0xb3f6a0, 0x2dfed0, Release)
    X(0xb3f6bc, 0x2e154f, SetVersionRange)
    X(0xb3f6d8, 0x2e29d4, SetContextState)
    X(0xb3f684, 0x2dfe00, RegisterCommand)
    X(0xb400ee, 0x2e36fb, UnregisterCommand)
    X(0xb400e0, 0x2e36ed, UnregisterCommandObject)
    X(0xb3f692, 0x2dfec2, RegisterMetaCommand)
    X(0xb3f552, 0x2dfbc6, RunFile)
    X(0xb3f58a, 0x2dfbfe, RunFiles)
    X(0xb3f57c, 0x2dfbf0, RunText)
    X(0xb3f544, 0x2df88a, RunLine)
    X(0xb3f739, 0x2e31a1, PushOpenBlock)
    X(0xb3f747, 0x2e31af, PushMetaBlock)
    X(0xb3da93, 0x2d4e10, PopMetaBlock)
    X(0xb3f702, 0x2e2a86, RunExpandedText)
    X(0xb3f624, 0x2dfd8a, PushNamespace)
    X(0xb3f608, 0x2dfd6e, PopNamespace)
    X(0xb3f616, 0x2dfd7c, PurgeNamespace)
    X(0xb3ed8e, 0x2d50d3, GetFunctions)
    X(0xb3f6e6, 0x2e29e2, SetOutput)
    X(0xb3f6f4, 0x2e2a78, SetHandler)
    X(0xb3f6ca, 0x2e29c6, SetSource)
    X(0xb400fc, 0x2e5689, FindVariable)
    X(0xb3d9d9, 0x2d3804, GetNamespacePath)
    X(0xb3f755, 0x2e31bd, ExpandVariables)
    X(0xb3f536, 0x2df87c, EvalBool)
    X(0xb3f598, 0x2dfc0c, EvalFloat)
    X(0xb3f5a6, 0x2dfc1a, EvalInt)
    X(0xb3f5de, 0x2dfc52, EvalVector2)
    X(0xb3f5ec, 0x2dfc60, EvalVector3)
    X(0xb3f5fa, 0x2dfc6e, EvalVector4)
    X(0xb3f5b4, 0x2dfc28, EvalColorRGBA)
    X(0xb3f5c2, 0x2dfc36, EvalColorARGB)
    X(0xb3f5d0, 0x2dfc44, EvalColorRGB)
    X(0xb3f0b6, 0x2df38b, CommandCount)
    X(0xb3d9af, 0x2d2a18, CommandAt)
    X(0xb3ef97, 0x2db041, IsInitialised)
    X(0xb3ef89, 0x2db033, IsCaseSensitive)
    X(0xb3efa5, 0x2db04f, GetText)
    X(0xb3f56e, 0x2dfbe2, GetFileName)
    X(0xb3f560, 0x2dfbd4, GetLine)
    X(0xb3d9e7, 0x2d3812, HasDefinition)
    X(0xb3d9bd, 0x2d2a26, HasCommand)
    X(0xb3f72b, 0x2e310e, GetSource)
#undef X
    Check<0x258, &cBaseParserAdapters::RestartViaReset>::Run(ctx, 0xb3f6ae, "RestartViaReset", g);
    // The derived class's 0x24 thunks into cTSLightingParserState's bodies (trapped; the signatures cBaseParser's).
    Check<0x24, &cBaseParserAdapters::QueryInterface>::Run(ctx, 0x2dfdf5, "QueryInterface (derived)", g);
    Check<0x24, &cBaseParserAdapters::ResetBlocks>::Run(ctx, 0x2df399, "ResetBlocks (derived)", g);

    CheckOwnThunk(ctx, 0xb3f632, 0xb3f640, Base::kUnknownVTable, 0, "QueryInterface");
    CheckOwnThunk(ctx, 0xb3ee93, 0xb3eea0, Base::kParserVTable, 0, "Initialise");
    CheckOwnThunk(ctx, 0xb3f710, 0xb3f720, Base::kParserVTable, 1, "Shutdown");
    CheckOwnThunk(ctx, 0xb3d891, 0xb3d8a0, Base::kParserVTable, 9, "Reset");
    CheckOwnThunk(ctx, 0xb3f130, 0xb3f140, Base::kParserVTable, 10, "ResetBlocks");
    CheckOwnThunk(ctx, 0x2da25d, 0x2da270, Derived::kParserVTable, 0, "Initialise (derived)");
    CheckOwnThunk(ctx, 0x2e30d5, 0x2e30e0, Derived::kParserVTable, 1, "Shutdown (derived)");
    CheckOwnThunk(ctx, 0x2e02cd, 0x2e02e0, Derived::kParserVTable, 8, "RestartViaReset (derived)");
    CheckOwnThunk(ctx, 0x2d2805, 0x2d2810, Derived::kParserVTable, 9, "Reset (derived)");

    CheckFolded(ctx, Base::kParserVTable, 0xb3d9cb, 0xb4010a, 0x258, g);
    CheckFolded(ctx, Derived::kParserVTable, 0x2d2a34, 0x2e5697, 0x27c, g);
}

// ---- both classes' vtables ----------------------------------------------------------------------------------------------------

namespace {

// Slots called on a whole, initialised object through its own tables: counts, commands, references, interfaces, resets, FindState,
// the folded setter and getter.
std::string Dispatch(void *object, uint32_t unknownOffset, uint32_t parserOffset, int round)
{
    using Fn0 = uint32_t(__thiscall *)(void *);
    using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);
    using QiFn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    using FindFn = uint32_t(__thiscall *)(void *, const char *, void *, uint32_t *);
    uint8_t *const o = static_cast<uint8_t *>(object);
    uint8_t *const unknown = o + unknownOffset, *const parser = o + parserOffset;
    auto **uv = *reinterpret_cast<void ***>(unknown);
    auto **pv = *reinterpret_cast<void ***>(parser);
    auto **vt = *reinterpret_cast<void ***>(o);
    std::string s;
    auto word = [&](uint32_t v) { s += " " + Hex(v); };
    word(reinterpret_cast<Fn0>(pv[40])(parser)); // CommandCount
    for (const char *name : {"lightingState", "timeOfDay", "LIGHTINGSTATE", "lightAttributes", "lightAttribOverride", ""})
        word(reinterpret_cast<Fn1>(pv[49])(parser, P(name)) & 0xff); // HasCommand
    word(reinterpret_cast<Fn0>(pv[42])(parser) & 0xff);           // IsInitialised
    word(reinterpret_cast<Fn0>(pv[43])(parser) & 0xff);           // IsCaseSensitive
    word(reinterpret_cast<Fn0>(uv[1])(unknown));                  // AddRef
    word(reinterpret_cast<Fn0>(uv[1])(unknown));
    word(reinterpret_cast<Fn0>(uv[2])(unknown)); // Release
    void *out = nullptr;
    word(reinterpret_cast<QiFn>(uv[0])(unknown, Base::kIID, &out) & 0xff);
    s += " qi " + Hex(P(out) - P(o));
    word(reinterpret_cast<Fn0>(uv[2])(unknown));
    out = nullptr;
    word(reinterpret_cast<QiFn>(uv[0])(unknown, 1, &out) & 0xff);
    s += " qi1 " + (out ? Hex(P(out) - P(o)) : std::string("null"));
    // ResetBlocks (slot 10) is not called: cBaseParser's needs the namespace stack a parse leaves (the thunk tests cover it).
    reinterpret_cast<Fn0>(pv[9])(parser); // Reset
    auto *b = reinterpret_cast<Base *>(o);
    s += " sizes " + std::to_string(b->mStates.size()) + " " + std::to_string(b->mRoomSettings.size()) + " " +
         std::to_string(b->mTimesOfDay.size());
    alignas(4) uint8_t raw[sizeof(LightingState)];
    auto *state = reinterpret_cast<LightingState *>(raw);
    state->Construct();
    uint32_t index = 0x77;
    word(reinterpret_cast<FindFn>(vt[5])(o, "day", state, &index) & 0xff);
    word(index);
    state->~LightingState();
    for (uint32_t value : {0x1234u + static_cast<uint32_t>(round), 0u, 0xffffffffu}) {
        reinterpret_cast<Fn1>(vt[2])(o, value);
        word(reinterpret_cast<Fn0>(vt[3])(o));
    }
    return s;
}

} // namespace

// Our tables against the image's: the virtual base tables' words are the image's; the primary tables' slots 1..4 are cBaseParser's
// own on both sides (the image's its image entries, ours our cBaseParser's); the faces' slots are checked by LightingParserState_Thunks
// and the body tests; and each side's whole object (the original's built by the image's code, ours by our constructors) holds its own
// side's tables and dispatches through them alike.
DIFF_TEST(LightingParserState_VTables, 0xe84200)
{
    struct Vb {
        const char *name;
        uint32_t image;
        size_t count;
    };
    for (const Vb &t : {Vb{"base vbtable", Base::kVbTable, 3}, Vb{"base cIBaseParser vbtable", Base::kParserFaceVbTable, 2},
                        Vb{"derived vbtable", Derived::kVbTable, 3}, Vb{"derived cIBaseParser vbtable", Derived::kParserFaceVbTable, 2}}) {
        ++ctx.cases;
        const void *ours = vtpair::OurTable(t.image);
        if (!ours) ctx.Fail("%s: no pair registered", t.name);
        else if (std::memcmp(GameAddress<int32_t>(t.image), ours, 4 * t.count) != 0) ctx.Fail("%s: differs from the image's", t.name);
    }
    for (uint32_t table : {Base::kVTable, Derived::kVTable}) {
        const uint32_t *image = GameAddress<uint32_t>(table), *imageBase = GameAddress<uint32_t>(cp::cBaseParser::kVTable);
        void **ours = vtpair::OurTable(table), **oursBase = vtpair::OurTable(cp::cBaseParser::kVTable);
        for (size_t i = 1; i <= 4; ++i) {
            ++ctx.cases;
            if (image[i] != imageBase[i]) ctx.Fail("%x primary slot %zu: the image's is not cBaseParser's", table, i);
            if (ours[i] != oursBase[i]) ctx.Fail("%x primary slot %zu: ours is not our cBaseParser's", table, i);
        }
    }

    Allocators allocators;
    shape::StandIn ctor(0x3c6a30u, &cLightSettings_Constructor, &SettingsConstruct);
    shape::StandIn app(0xb41a80u, &Derived::RunAppLightingOption, &FakeAppLighting); // cBaseParser's Initialise restarts through slot 8
    using InitFn = uint32_t(__thiscall *)(void *, uint32_t);
    using DeleteFn = void *(__thiscall *)(void *, uint32_t);
    using ConstructFn = void *(__thiscall *)(void *, uint32_t);
    for (int round = 0; round < 4; ++round) {
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            auto *o = static_cast<Base *>(::operator new(Base::kSize));
            uint8_t *const b = reinterpret_cast<uint8_t *>(o);
            std::memset(b, 0, Base::kSize); // cBaseParser's once flag (+0x10) is not the constructor's
            gObj = b;
            if (side == 0) ctx.Original<ConstructFn>(0xb3ce70)(o, 1);
            else ::new (o) Base();
            auto **pv = *reinterpret_cast<void ***>(b + 0x410);
            gLog.clear();
            got[side] = "init " + Hex(reinterpret_cast<InitFn>(pv[0])(b + 0x410, round & 1) & 0xff) + Dispatch(o, 0x408, 0x410, round);
            auto **vt = *reinterpret_cast<void ***>(o);
            if (side == 0) ctx.Original<DeleteFn>(0xb3d860)(o, 1);
            else reinterpret_cast<DeleteFn>(vt[0])(o, 1);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("base round %d: %s / %s", round, got[0].c_str(), got[1].c_str());
        // A whole cTSLightingParserState (never made by the game: only the derived class is) registers no commands on either side
        // (cBaseParser's Initialise finds its once flag set); only the agreement is checked here, the derived object's below.
    }
    for (int round = 0; round < 4; ++round) {
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            ResetSettings(1);
            auto *o = static_cast<Derived *>(::operator new(Derived::kSize));
            uint8_t *const b = reinterpret_cast<uint8_t *>(o);
            std::memset(b, 0, Derived::kSize);
            gObj = b;
            if (side == 0) {
                // The constructor as the manager's Init has it inline (src/sg/cLightingManagerInit.cpp).
                Store(b + 8, GameAddress<void>(Derived::kVbTable));
                Store(b + 0x438, GameAddress<void>(Derived::kParserFaceVbTable));
                ctx.Original<ConstructFn>(0xb3ce70)(o, 0);
                Store(b, GameAddress<void>(Derived::kVTable));
                Store(b + 0x42c, GameAddress<void>(Derived::kUnknownVTable));
                Store(b + 0x434, GameAddress<void>(Derived::kParserVTable));
                Store<uint32_t>(b + 0x428, 0);
                Store<uint32_t>(b + 0x430, 0);
                Store<uint32_t>(b + 0x404, 0);
                o->mText.Construct();
            } else {
                ::new (o) Derived();
            }
            auto **pv = *reinterpret_cast<void ***>(b + 0x434);
            gLog.clear();
            std::string s = "init " + Hex(reinterpret_cast<InitFn>(pv[0])(b + 0x434, round & 1) & 0xff);
            s += " settings " + SettingsText(Load<void *>(b + 0x404)) + Dispatch(o, 0x42c, 0x434, round);
            auto **vt = *reinterpret_cast<void ***>(o);
            if (side == 0) ctx.Original<DeleteFn>(0x2cbc70)(o, 1);
            else reinterpret_cast<DeleteFn>(vt[0])(o, 1);
            got[side] = s + " after " + SettingsText(gMadeCount ? gMade[0] : nullptr) + "\n" + gLog;
            FreeMadeSettings();
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("derived round %d: %s", round, Diff(got[0], got[1]).c_str());
        if (round == 0 && got[0].find("init 1 settings made 0 refs 1 28 1 1 1 1 1 0") != 0) ctx.Fail("the original derived parser: %s", got[0].c_str());
    }
}

// 0xb41a80 (RunAppLightingOption): the app option 0x2bcfce83 asked with (1, 0, -1) into a fresh string; when it answers true the
// parser face's slot 19 gets ("USER_DATA", the text). Stood in: GetAppOptionText (0x1d0c00) on both sides, answering from the
// round's table; a fake parser whose slot 19 records its arguments. The answer, the text (empty, short, longer than the small
// string buffer) and the call log are compared.
namespace {
std::string gAppLog;
bool gAppAnswer = false;
std::string gAppText;

uint32_t __cdecl StandAppOption(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    char buf[96];
    std::snprintf(buf, sizeof(buf), "option %x %u %u %d;", id, a, b, mask);
    gAppLog += buf;
    if (gAppAnswer) static_cast<cRZString *>(out)->mString = gAppText;
    return gAppAnswer ? 1 : 0;
}

void __fastcall StandRunExpanded(void *self, void *, const char *name, const char *text)
{
    gAppLog += "run " + std::to_string(reinterpret_cast<uintptr_t>(self) != 0) + " " + (name ? name : "(null)") + " [" +
               (text ? text : "(null)") + "];";
}
} // namespace

DIFF_TEST(LightingParserState_RunAppLightingOption, 0xb41a80)
{
    shape::StandIn option(0x1d0c00u, &appinit::GetAppOptionText, &StandAppOption);
    // A fake parser: only the vtable pointer at +0 is read, and only slot 19 is called.
    static void *fakeTable[51];
    for (void *&slot : fakeTable) slot = nullptr;
    fakeTable[19] = reinterpret_cast<void *>(&StandRunExpanded);
    alignas(8) static void *fakeParser[2] = {fakeTable, nullptr};
    auto *face = reinterpret_cast<cp::cIBaseParser *>(fakeParser);
    using Fn = void(__cdecl *)(void *);
    auto original = ctx.Original<Fn>(0xb41a80);
    const std::string texts[] = {"", "x", "lighting.cfg", "fifteen chars!!", "sixteen chars!!!", std::string(300, 'q') + "end"};
    for (bool answer : {false, true}) {
        for (const std::string &text : texts) {
            std::string logs[2];
            for (int side = 0; side < 2; ++side) {
                gAppLog.clear();
                gAppAnswer = answer;
                gAppText = text;
                if (side == 0) original(face);
                else Derived::RunAppLightingOption(face);
                logs[side] = gAppLog;
            }
            ++ctx.cases;
            if (logs[0] != logs[1]) ctx.Fail("answer %d, text '%.20s': %s", int(answer), text.c_str(), Diff(logs[0], logs[1]).c_str());
            if (answer && logs[0].find("run 1 USER_DATA [" + text + "]") == std::string::npos)
                ctx.Fail("the original's call is not as described: %s", logs[0].c_str());
        }
    }
}
