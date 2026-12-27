// Differential tests for the command parser's own expression functions (src/gz/ParserFunctions.h, lane NV): the slot-0
// bodies (Evaluate) of minVersion, maxVersion, varExists, commandExists, definitionExists, match and propExists, and
// ReadName (0xb0a600), each through its hook's adapter (ParserFunctionAdapters). The name and help getters are byte
// matches (tools/matchcheck.py). ParserFunctions_Slots: the six classes Initialise makes, every slot through the game's
// vtables and through ours (the base's folded bodies included: 0x148fb0, 0x24c860, 0x142700, 0x247a80).
//
// Every Evaluate case runs both sides from the same state on a function object (the parser function's 0x10 bytes or
// propExists' 0x14) and compares: the result buffer (all 0x14 bytes, pre-filled with the same random bytes, so a partial
// write before an error shows), the cursor's offset, the returned pointer, what was thrown (RunGuarded: the cError's
// vtable word, message and type list), the calls the fakes logged and the names they were given (by content).
//
// The parser is a block of random bytes: its versions (+0x60, +0x64) and, at +8, a vbtable whose third entry leads to
// the parser face (a fake object: slots 27 FindVariable, 48 HasDefinition, 49 HasCommand log the name and answer the
// case's word, sometimes with only bits above the low byte set). propExists' property set is a fake whose slot 10 logs
// the key (a std::string layout: its size, capacity and bytes). The texts after the function's name are made of the
// grammar's pieces (parentheses, blanks, names of letters, digits and '_', quoted texts, a comma) and sometimes broken.
//
// Allocation: the names are std::strings on both sides (the image's through the game's operator new / delete, patched
// to the CRT's here as in gz_parser_run_text.cpp; propExists' key through the allocator service, a counting fake that
// must end each side with nothing live).
#define NOMINMAX
#include "code_patch.h"
#include "slot_call.h"
#include "command_parser.h"
#include "gz/ExpressionEvaluator.h"
#include "gz/ParserFunctions.h"

#include <cstdlib>
#include <cstring>
#include <vector>
#include <random>
#include <string>

namespace cp = nGZCommandParser;
using namespace cptest;

namespace {

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Allocators {
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
};

// The allocator service (cache 0x10c95d4, guard 0x10c95d8 as after its first use): slot 3 allocates, slot 4 frees.
int gServiceLive = 0;
uint32_t __fastcall ServiceNop(void *, void *) { return 0; }
void *__fastcall ServiceAlloc(void *, void *, uint32_t n)
{
    ++gServiceLive;
    return std::malloc(n ? n : 1);
}
void __fastcall ServiceFree(void *, void *, void *p)
{
    if (p) --gServiceLive;
    std::free(p);
}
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

void PushWord(uint32_t w) { gExtra.insert(gExtra.end(), reinterpret_cast<uint8_t *>(&w), reinterpret_cast<uint8_t *>(&w) + 4); }

void PushText(const char *s, size_t n)
{
    PushWord(static_cast<uint32_t>(n));
    gExtra.insert(gExtra.end(), s, s + n);
}

// The parser face's answers, per slot.
uint32_t gFaceRet[64];
constexpr int kFaceId = 20, kSetId = 21;

template <int S> uint32_t __fastcall FaceTakesName(void *self, void *, const char *name)
{
    difftest::NotCounted bookkeeping;
    gLog.push_back({kFaceId, S, reinterpret_cast<uint32_t>(self), {0, 0, 0, 0}});
    PushText(name, std::strlen(name));
    return gFaceRet[S];
}

void *gFaceVTable[64];

// The property set: slot 10 (HasProperty) reads the key as a std::string (size +0x10, capacity +0x14, the bytes inline
// below 16 or through +0).
uint32_t gSetRet = 0;
uint32_t __fastcall SetHasProperty(void *self, void *, const uint8_t *key)
{
    difftest::NotCounted bookkeeping;
    gLog.push_back({kSetId, 10, reinterpret_cast<uint32_t>(self), {0, 0, 0, 0}});
    const uint32_t size = *reinterpret_cast<const uint32_t *>(key + 0x10);
    const uint32_t capacity = *reinterpret_cast<const uint32_t *>(key + 0x14);
    const char *text = capacity >= 16 ? *reinterpret_cast<const char *const *>(key) : reinterpret_cast<const char *>(key);
    PushWord(capacity);
    PushText(text, size);
    return gSetRet;
}
void *gSetVTable[16];

// ---- texts ------------------------------------------------------------------------------------------------------------

const char *const kNames[] = {"x", "abc", "Name1", "a_b", "_x", "9lives", "camelCase", "averyveryverylongname0123", "q", ""};
const char *const kBlanks[] = {"", " ", "\t", " \r\n ", "  "};

std::string Pick(std::mt19937 &g, const char *const *list, size_t n) { return list[g() % n]; }
#define PICK(g, list) Pick(g, list, sizeof(list) / sizeof(list[0]))

// Breaks a text now and then: a character replaced, inserted or removed.
void Break(std::mt19937 &g, std::string &s)
{
    static const char kChars[] = "() ,\"x_9\xe9\t&";
    if (g() % 4 != 0) return;
    const size_t at = s.empty() ? 0 : g() % (s.size() + 1);
    const char c = kChars[g() % (sizeof(kChars) - 1)];
    switch (g() % 3) {
    case 0:
        if (at < s.size()) s[at] = c;
        break;
    case 1: s.insert(s.begin() + at, c); break;
    default:
        if (at < s.size()) s.erase(at, 1);
        break;
    }
}

// "(name)" with blanks around the pieces; sometimes a name with a character outside the name class inside it.
std::string NameCall(std::mt19937 &g)
{
    std::string s = PICK(g, kBlanks) + "(" + PICK(g, kBlanks) + PICK(g, kNames);
    if (g() % 6 == 0) s += g() % 2 ? "_tail" : "-x";
    s += PICK(g, kBlanks) + ")" + (g() % 2 ? " + 1" : "");
    Break(g, s);
    return s;
}

std::string EmptyCall(std::mt19937 &g)
{
    std::string s = PICK(g, kBlanks) + "(" + PICK(g, kBlanks) + ")" + (g() % 3 == 0 ? "*2" : "");
    Break(g, s);
    return s;
}

const char *const kMatchTexts[] = {"abc", "ABC", "a*", "*", "?b?", "", "hello world", "h*o w?rld", "x*y*z", "xyz", "*c", "a\xe9", "A\xc9", "[ab]"};

std::string MatchCall(std::mt19937 &g)
{
    std::string s = PICK(g, kBlanks) + "(" + PICK(g, kBlanks) + "\"" + PICK(g, kMatchTexts) + "\"" + PICK(g, kBlanks) + "," +
                    PICK(g, kBlanks) + "\"" + PICK(g, kMatchTexts) + "\"" + PICK(g, kBlanks) + ")";
    Break(g, s);
    return s;
}

// ---- the cases --------------------------------------------------------------------------------------------------------

constexpr size_t kParserSize = 0x100;

struct World {
    alignas(8) uint8_t object[0x14] = {};
    alignas(8) uint8_t parser[kParserSize] = {};
    alignas(8) uint8_t face[16] = {};
    alignas(8) uint8_t set[16] = {};
    alignas(8) uint8_t evaluator[16] = {};
    int32_t vbtable[4] = {};
};

uint32_t RandomAnswer(std::mt19937 &g)
{
    switch (g() % 4) {
    case 0: return 0;
    case 1: return g() & 0xffffff00u;
    default: return g();
    }
}

void SetUpWorld(World &w, std::mt19937 &g, bool propertySet)
{
    for (auto &b : w.parser) b = static_cast<uint8_t>(g());
    for (auto &b : w.object) b = static_cast<uint8_t>(g());
    *reinterpret_cast<int32_t *>(w.parser + 0x60) = g() % 3 == 0 ? -1 : static_cast<int32_t>(g() % 5 == 0 ? g() : g() % 40);
    *reinterpret_cast<int32_t *>(w.parser + 0x64) = g() % 3 == 0 ? -1 : static_cast<int32_t>(g() % 5 == 0 ? g() : g() % 40);
    w.vbtable[0] = 0;
    w.vbtable[1] = static_cast<int32_t>(g() % 0x40);
    w.vbtable[2] = static_cast<int32_t>(w.face - (w.parser + 8));
    w.vbtable[3] = 0;
    *reinterpret_cast<int32_t **>(w.parser + 8) = w.vbtable;
    *reinterpret_cast<void **>(w.face) = gFaceVTable;
    *reinterpret_cast<void **>(w.set) = gSetVTable;
    if (propertySet) *reinterpret_cast<void **>(w.object + 0x10) = g() % 6 == 0 ? nullptr : w.set;
    else *reinterpret_cast<void **>(w.object + 0xc) = w.parser;
    for (int s : {27, 48, 49}) gFaceRet[s] = RandomAnswer(g);
    gSetRet = RandomAnswer(g);
}


template <class C>
void EvaluateTest(difftest::Context &ctx, uint32_t rva, const char *name,
                  std::string (*text)(std::mt19937 &), bool propertySet, int cases)
{
    Allocators allocators;
    ServiceFake service(ctx);
    for (auto &s : gFaceVTable) s = nullptr;
    gFaceVTable[27] = reinterpret_cast<void *>(&FaceTakesName<27>);
    gFaceVTable[48] = reinterpret_cast<void *>(&FaceTakesName<48>);
    gFaceVTable[49] = reinterpret_cast<void *>(&FaceTakesName<49>);
    for (auto &s : gSetVTable) s = nullptr;
    gSetVTable[10] = reinterpret_cast<void *>(&SetHasProperty);
    auto orig = ctx.Original<cp::Value *(__thiscall *)(void *, cp::Value *, const char **, void *)>(rva);
    std::mt19937 g(rva);
    static World w;
    for (int i = 0; i < cases; ++i) {
        SetUpWorld(w, g, propertySet);
        const std::string input = text(g);
        alignas(8) uint8_t out[sizeof(cp::Value)];
        for (auto &b : out) b = static_cast<uint8_t>(g());
        const char *cursor = input.c_str();
        int liveA = 0, liveB = 0;
        auto run = [&](bool original) {
            cursor = input.c_str();
            gServiceLive = 0;
            Outcome o = RunGuarded([&] {
                cp::Value *r = original ? orig(w.object, reinterpret_cast<cp::Value *>(out), &cursor, w.evaluator)
                                    : cp::ParserFunctionAdapters::Evaluate<C>(reinterpret_cast<C *>(w.object), nullptr,
                                                                              reinterpret_cast<cp::Value *>(out), &cursor, w.evaluator);
                return reinterpret_cast<uint32_t>(r) - reinterpret_cast<uint32_t>(out);
            });
            PushWord(static_cast<uint32_t>(cursor - input.c_str()));
            (original ? liveA : liveB) = gServiceLive;
            return o;
        };
        char what[160];
        std::snprintf(what, sizeof(what), "%s case %d text '%s'", name, i, Printable(input).c_str());
        Differential(ctx, what, {{out, sizeof(out)}, {w.object, sizeof(w.object)}, {w.parser, kParserSize}},
                     [&] { return run(true); }, [&] { return run(false); });
        if (liveA != 0 || liveB != 0) ctx.Fail("%s: allocator service blocks left live: %d vs %d", what, liveA, liveB);
    }
}

} // namespace

DIFF_TEST(cMinVersionFunction_Evaluate, 0xafeeb0)
{
    EvaluateTest<cp::cMinVersionFunction>(ctx, 0xafeeb0, "minVersion", &EmptyCall, false, 600);
}

DIFF_TEST(cMaxVersionFunction_Evaluate, 0xafee50)
{
    EvaluateTest<cp::cMaxVersionFunction>(ctx, 0xafee50, "maxVersion", &EmptyCall, false, 600);
}

DIFF_TEST(cVarExistsFunction_Evaluate, 0xafef10)
{
    EvaluateTest<cp::cVarExistsFunction>(ctx, 0xafef10, "varExists", &NameCall, false, 1000);
}

DIFF_TEST(cCommandExistsFunction_Evaluate, 0xafe850)
{
    EvaluateTest<cp::cCommandExistsFunction>(ctx, 0xafe850, "commandExists", &NameCall, false, 1000);
}

DIFF_TEST(cDefinitionExistsFunction_Evaluate, 0xafe970)
{
    EvaluateTest<cp::cDefinitionExistsFunction>(ctx, 0xafe970, "definitionExists", &NameCall, false, 1000);
}

DIFF_TEST(cMatchFunction_Evaluate, 0xafeb90)
{
    EvaluateTest<cp::cMatchFunction>(ctx, 0xafeb90, "match", &MatchCall, false, 3000);
}

DIFF_TEST(cPropExistsFunction_Evaluate, 0xb3b1e0)
{
    EvaluateTest<cp::cPropExistsFunction>(ctx, 0xb3b1e0, "propExists", &NameCall, true, 1000);
}

DIFF_TEST(ParserFunctions_ReadName, 0xb0a600)
{
    auto orig = ctx.Original<cp::NameToken *(__thiscall *)(void *, cp::NameToken *, const char **)>(0xb0a600);
    std::mt19937 g(0xb0a600);
    for (int i = 0; i < 4000; ++i) {
        std::string s = PICK(g, kBlanks) + PICK(g, kNames) + (g() % 2 ? ")" : " x");
        Break(g, s);
        if (g() % 10 == 0) s = std::string(1, static_cast<char>(g() % 256)) + s;
        cp::NameToken a{reinterpret_cast<const char *>(0x11111111), 0x22222222}, b = a;
        const char *ca = s.c_str(), *cb = s.c_str();
        uint8_t evaluator[8] = {};
        cp::NameToken *ra = orig(evaluator, &a, &ca);
        cp::NameToken *rb = cp::ParserFunctionsAdapters::ReadName(reinterpret_cast<cp::ExpressionEvaluator *>(evaluator), nullptr, &b, &cb);
        ++ctx.cases;
        if (ra != &a || rb != &b || a.text != b.text || a.length != b.length || ca != cb)
            ctx.Fail("ReadName '%s': returned %d/%d, text +%d/+%d, length %u/%u, cursor +%d/+%d", Printable(s).c_str(), ra == &a, rb == &b,
                     static_cast<int>(a.text - s.c_str()), static_cast<int>(b.text - s.c_str()), a.length, b.length,
                     static_cast<int>(ca - s.c_str()), static_cast<int>(cb - s.c_str()));
    }
}

namespace {

struct SlotsCase {
    const char *name;
    uint32_t gameVt;     // the cFunction table
    uint32_t gameFaceVt; // the cIExpressionFunction face's
    void *(*make)();
};

template <class C> void *MakeOurs() { return new C; }

const SlotsCase kSlotsCases[] = {
    {"varExists", 0xe7ef1c, 0xe7ef28, &MakeOurs<cp::cVarExistsFunction>},
    {"definitionExists", 0xe7ef90, 0xe7ef9c, &MakeOurs<cp::cDefinitionExistsFunction>},
    {"commandExists", 0xe7f000, 0xe7f00c, &MakeOurs<cp::cCommandExistsFunction>},
    {"minVersion", 0xe7f068, 0xe7f074, &MakeOurs<cp::cMinVersionFunction>},
    {"maxVersion", 0xe7f0dc, 0xe7f0e8, &MakeOurs<cp::cMaxVersionFunction>},
    {"match", 0xe7f150, 0xe7f15c, &MakeOurs<cp::cMatchFunction>},
};

// The object as the original Initialise's new left it: the class's two tables, the base constructor's zero count, the
// parser word not yet written.
void *MakeGameFunction(difftest::Context &ctx, const SlotsCase &f, uint32_t junk)
{
    auto *p = static_cast<uint32_t *>(::operator new(0x10));
    p[0] = reinterpret_cast<uint32_t>(ctx.image.At<uint8_t>(f.gameVt));
    p[1] = reinterpret_cast<uint32_t>(ctx.image.At<uint8_t>(f.gameFaceVt));
    p[2] = 0;
    p[3] = junk;
    return p;
}

void PushText(std::vector<uint32_t> &b, const char *s)
{
    if (!s) {
        b.push_back(0xdead0000u);
        return;
    }
    const size_t n = std::strlen(s);
    b.push_back(0x7e470000u | uint32_t(n));
    for (size_t i = 0; i < n; ++i) b.push_back(static_cast<uint8_t>(s[i]));
}

// One side: every slot in a fixed order, what each answers and what the object holds after, into `b`. Words that are
// the side's own object, its two tables or the parser block read as codes.
void RunFunctionSlots(std::vector<uint32_t> &b, void *object, uint8_t *parser, bool nullState, std::mt19937 &gen,
                      shape::DeleteRecorder &deletes)
{
    using slotcall::Slot;
    auto word = [&](uint32_t offset) { return *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(object) + offset); };
    const uint32_t self = reinterpret_cast<uint32_t>(object), vt = word(0), faceVt = word(4);
    const uint32_t parserAt = reinterpret_cast<uint32_t>(parser);
    auto norm = [&](uint32_t v) -> uint32_t {
        if (v == vt) return 0x7ab10000u;
        if (v == faceVt) return 0x7ab10004u;
        if (v - self < 0x10) return 0x0b1e0000u + (v - self);
        if (v - parserAt < 0x10) return 0x9a500000u + (v - parserAt);
        return v;
    };
    void *const face = static_cast<uint8_t *>(object) + 4;
    slotcall::gStackSkew = 0;
    b.push_back(word(8));
    // Face 0 QueryInterface: the face's id, the unknown id 1, others; the out-parameter preset, or null.
    static const uint32_t kIids[] = {1, gzexpr::cIExpressionFunction::kIid, 0, 0x12345678u, 0xcc1d5da1u, 0x4c1d5da0u};
    for (uint32_t iid : kIids) {
        uint32_t out = 0x5e5e5e5eu;
        const bool none = gen() % 5 == 0;
        b.push_back(Slot(face, 0, iid, none ? nullptr : &out) & 0xff);
        b.push_back(norm(out));
        b.push_back(word(8));
    }
    // Face 1 AddRef, 2 Release (not the last reference).
    b.push_back(Slot(face, 1));
    b.push_back(Slot(face, 1));
    b.push_back(Slot(face, 2));
    // Face 3 SetContext: the parser and its state (the parser's cState face, 4 bytes in), or no state.
    Slot(face, 3, parser, nullState ? nullptr : parser + 4);
    for (uint32_t offset = 0; offset < 0x10; offset += 4) b.push_back(norm(word(offset)));
    // Face 4 GetFunction, 5 GetName, 6 GetHelp.
    b.push_back(norm(Slot(face, 4)));
    PushText(b, reinterpret_cast<const char *>(Slot(face, 5)));
    for (uint32_t i = 0; i < 3; ++i) PushText(b, reinterpret_cast<const char *>(Slot(face, 6, i * 0x40000001u)));
    b.push_back(uint32_t(slotcall::gStackSkew));
    // The last references released: the deleting destructor (the function's slot 1).
    uint32_t counts[16] = {};
    int n = 0;
    deletes.Begin();
    for (; n < 16; ++n)
        if ((counts[n] = Slot(face, 2)) == 0) break;
    deletes.End();
    for (int i = 0; i <= n && i < 16; ++i) b.push_back(counts[i]);
    b.push_back(uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) {
        const auto &d = deletes.At(i);
        // The image's unsized delete or ours sized (the image's sized delete ignores the size).
        b.push_back(d.block == object ? 0x5e1f0000u | (d.size == 0 || d.size == 0x10 ? 1u : d.size) : 0u);
    }
    deletes.Release();
}

} // namespace

DIFF_TEST(ParserFunctions_Slots, 0x24c860)
{
    shape::DeleteRecorder deletes;
    alignas(8) static uint8_t parser[0x10];
    for (const SlotsCase &f : kSlotsCases) {
        for (uint32_t seed = 1; seed <= 24; ++seed) {
            std::mt19937 gen(seed * 131 + f.gameVt);
            const uint32_t junk = gen();
            const bool nullState = seed % 4 == 0;
            std::vector<uint32_t> r[2];
            for (int side = 0; side < 2; ++side) {
                std::mt19937 sideGen(seed);
                void *object = side == 0 ? MakeGameFunction(ctx, f, junk) : f.make();
                RunFunctionSlots(r[side], object, parser, nullState, sideGen, deletes);
            }
            ++ctx.cases;
            if (r[0] != r[1]) {
                size_t i = 0;
                while (i < r[0].size() && i < r[1].size() && r[0][i] == r[1][i]) ++i;
                ctx.Fail("%s seed %u: word %u differs (original %08x, ours %08x; sizes %u / %u)", f.name, seed, unsigned(i),
                         i < r[0].size() ? r[0][i] : 0u, i < r[1].size() ? r[1][i] : 0u, unsigned(r[0].size()), unsigned(r[1].size()));
                break;
            }
        }
    }
}
