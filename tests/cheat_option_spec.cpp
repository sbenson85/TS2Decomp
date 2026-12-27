// Differential tests for CheatOptionSpec (lane 261219am, src/ts/CheatOptionSpec.*): the cheat commands' option parser.
//   0xaf88a0 constructor, 0x2b3ef0 destructor, 0xaf90e0 Define, 0xafb500 Parse, 0xafa670 Help.
// The helpers under them (StoreValue 0xafb660, OptionParse 0xafbb40, VectorAppend 0xafbd40, Format 0xafa210, PrintArgs
// 0xaf8b80, TypeName 0xafa6b0, ParseType 0xaf8ea0, Split 0xafb260, PrintLines 0xaf8d50) are private to ours and are reached
// through these entry points; so are the two printf helpers under all of the texts, AssignFormat 0xafc240 (every error text
// of Parse) and AppendFormat 0xafc290 (every line of Help).
//
// Each case builds a spec on zero-prefilled memory with the image's constructor and one with ours, defines the same
// patterns on both (random picks from a pool of valid and malformed patterns, each with destinations in a per-side rig of
// typed slots), then runs random command lines through Parse against a fake parser (every parser call logged) and through
// Help in each mode. What is compared, per side: Define's result, every parser call, the thrown cError's text, the rig's
// slots after each command (vectors by their elements), the spec's bits and error text, Help's texts.
//
// Narrowings (docs/verification.md; 0xafc240 and 0xafc290 print into a buffer of 0x400, 0xafc24b and 0xafc29b): ours ends a help or error text of 0x400 characters or more where the buffer ends (the
// original leaves it unterminated and reads on; no case builds such a text), and the thrown text goes through "%s" where the
// original uses it as a format (a '%' in a parser's text would read the stack).
//
// Not compared: the allocation sequence of the containers (each side's STL grows them its own way); the destructor test
// checks that every block the spec took is given back. Stood in on both sides: the game's operator new/delete (by ours)
// and the RZ allocator (cArguments' buffers) by the process heap.
#define NOMINMAX
#include "code_patch.h"
#include "command_parser.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "test_helpers.h"
#include "game/game.h"
#include "gz/cArguments.h"
#include "hook/hooks.h"
#include "rz/RZMemory.h"
#include "ts/CheatOptionSpec.h"

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

using nGZCommandParser::cArguments;
using nGZCommandParser::cIBaseParser;
using Log = std::vector<std::string>;

Log *gLog = nullptr;
void L(const char *fmt, ...)
{
    if (!gLog) return;
    char buf[1500];
    va_list a;
    va_start(a, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, a);
    va_end(a);
    gLog->emplace_back(buf);
}
uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
std::string Str(const char *s)
{
    return s ? "'" + std::string(s) + "'" : std::string("null");
}

// ---- the fake parser ----

struct FakeParser {
    void *const *vt;
};
bool __fastcall CpBool(FakeParser *, void *, const char *text)
{
    L("parser.EvalBool %s", Str(text).c_str());
    return text && (std::atoi(text) != 0 || std::strcmp(text, "true") == 0 || std::strcmp(text, "on") == 0);
}
float __fastcall CpFloat(FakeParser *, void *, const char *text)
{
    L("parser.EvalFloat %s", Str(text).c_str());
    return text ? float(std::atof(text)) : 0.0f;
}
int32_t __fastcall CpInt(FakeParser *, void *, const char *text)
{
    L("parser.EvalInt %s", Str(text).c_str());
    return text ? int32_t(std::strtol(text, nullptr, 0)) : 0;
}
float *Numbers(float *out, const char *text, int count, const char *what, uint32_t minimum)
{
    L("parser.Eval%s %s minimum %u", what, Str(text).c_str(), minimum);
    float v[4] = {};
    if (text) std::sscanf(text, "%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3]);
    for (int i = 0; i < count; ++i) out[i] = v[i];
    return out;
}
float *__fastcall CpVector2(FakeParser *, void *, float *out, const char *text, uint32_t minimum)
{
    return Numbers(out, text, 2, "Vector2", minimum);
}
float *__fastcall CpVector3(FakeParser *, void *, float *out, const char *text, uint32_t minimum)
{
    return Numbers(out, text, 3, "Vector3", minimum);
}
float *__fastcall CpVector4(FakeParser *, void *, float *out, const char *text, uint32_t minimum)
{
    return Numbers(out, text, 4, "Vector4", minimum);
}
float *__fastcall CpRGBA(FakeParser *, void *, float *out, const char *text)
{
    return Numbers(out, text, 4, "ColorRGBA", 0);
}
float *__fastcall CpARGB(FakeParser *, void *, float *out, const char *text)
{
    return Numbers(out, text, 4, "ColorARGB", 0);
}
float *__fastcall CpRGB(FakeParser *, void *, float *out, const char *text)
{
    return Numbers(out, text, 3, "ColorRGB", 0);
}
template <int N> void __fastcall Trap(FakeParser *, void *)
{
    L("TRAP parser slot %d", N);
}
template <size_t... I> std::array<void *, sizeof...(I)> TrapTable(std::index_sequence<I...>)
{
    return {reinterpret_cast<void *>(&Trap<int(I)>)...};
}
std::array<void *, 64> MakeParserTable()
{
    std::array<void *, 64> t = TrapTable(std::make_index_sequence<64>());
    t[30] = reinterpret_cast<void *>(&CpBool);
    t[31] = reinterpret_cast<void *>(&CpFloat);
    t[32] = reinterpret_cast<void *>(&CpInt);
    t[33] = reinterpret_cast<void *>(&CpInt);
    t[34] = reinterpret_cast<void *>(&CpVector2);
    t[35] = reinterpret_cast<void *>(&CpVector3);
    t[36] = reinterpret_cast<void *>(&CpVector4);
    t[37] = reinterpret_cast<void *>(&CpRGBA);
    t[38] = reinterpret_cast<void *>(&CpARGB);
    t[39] = reinterpret_cast<void *>(&CpRGB);
    return t;
}
std::array<void *, 64> gParserTable;
FakeParser gParser{gParserTable.data()};

// ---- the game's allocator ----

void *__cdecl GameNew(size_t n)
{
    // ORIGINAL-BUG(0xafbcdb): CheatOptionSpec_OptionParse's missing-required-arg loop advances `eax += 0x28`
    // and reads `byte ptr [eax]` one element past the end of the Entry vector before checking `esi < ebp`.
    // Keep 0x28 bytes of mapped slack after the original's allocations so a vector ending at a page boundary
    // cannot fault in the original during full-suite runs.
    void *p = ::operator new(n + 0x28);
    std::memset(static_cast<uint8_t *>(p) + n, 0, 0x28);
    return p;
}
void __cdecl GameDelete(void *p, size_t)
{
    ::operator delete(p);
}
void __cdecl GameDeleteUnsized(void *p)
{
    ::operator delete(p);
}
void *__cdecl TestRzMalloc(uint32_t bytes)
{
    return std::malloc(bytes ? bytes : 1);
}
void __cdecl TestRzFree(void *p)
{
    std::free(p);
}

struct Env {
    // The option parser's code registers a static's exit handler on first use: the image's atexit works on an exit table
    // the harness never initialises.
    testhelp::AtexitRedirect atexit;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{0x82540fu, shape::CodeOf(&GameDeleteUnsized)};
    shape::StandIn rzMalloc{0x1be3b0u, &RZMemory::Malloc, &TestRzMalloc};
    shape::StandIn rzFree{0x1be3a1u, &RZMemory::Free, &TestRzFree};
    explicit Env(difftest::Context &ctx) : atexit(ctx) { gParserTable = MakeParserTable(); }
};

// ---- the destination rig ----

enum Slot : int {
    sB0, sB1, sI0, sI1, sF0, sF1, sF2, sD0, sC0, sC1, sS0, sS1, sV2, sV3, sV4, sRGB, sRGBA, sARGB, sE0, sE1,
    sVB, sVI, sVF, sVD, sVC, sVS, sVV2, sVV3, sVV4, sVRGB, sVRGBA, sVARGB, kSlots
};
enum Kind { kB, kI, kF, kD, kC, kS, kV2, kV3, kV4, kE, kVB, kVI, kVF, kVD, kVC, kVS, kVV2, kVV3, kVV4 };
const Kind kSlotKind[kSlots] = {kB,  kB,  kI,  kI,  kF,  kF,  kF,  kD,  kC,  kC,  kS,   kS,   kV2,  kV3, kV4, kV3,
                                kV4, kV4, kE,  kE,  kVB, kVI, kVF, kVD, kVC, kVS, kVV2, kVV3, kVV4, kVV3, kVV4, kVV4};
constexpr size_t kSlotBytes = 0x20;

struct Rig {
    alignas(16) uint8_t mem[kSlots][kSlotBytes];
    Rig()
    {
        std::memset(mem, 0, sizeof(mem));
        for (int i = 0; i < kSlots; ++i)
            if (kSlotKind[i] == kS) reinterpret_cast<uint32_t *>(mem[i])[5] = 15;
    }
    ~Rig()
    {
        for (int i = 0; i < kSlots; ++i) {
            uint32_t *w = reinterpret_cast<uint32_t *>(mem[i]);
            const Kind k = kSlotKind[i];
            if (k == kS && w[5] > 15) ::operator delete(reinterpret_cast<void *>(w[0]));
            if (k >= kVB && w[0]) {
                if (k == kVS)
                    for (uint32_t *s = reinterpret_cast<uint32_t *>(w[0]); s < reinterpret_cast<uint32_t *>(w[1]); s += 6)
                        if (s[5] > 15) ::operator delete(reinterpret_cast<void *>(s[0]));
                ::operator delete(reinterpret_cast<void *>(w[0]));
            }
        }
    }
    Rig(const Rig &) = delete;
    Rig &operator=(const Rig &) = delete;
    void *At(int slot) { return mem[slot]; }
};

std::string StringText(const uint32_t *w)
{
    const uint32_t size = w[4], cap = w[5];
    const char *s = cap > 15 ? reinterpret_cast<const char *>(w[0]) : reinterpret_cast<const char *>(w);
    return "'" + std::string(s, size) + "'";
}
std::string Floats(const float *f, int n)
{
    std::string s;
    for (int i = 0; i < n; ++i) {
        char b[16];
        std::snprintf(b, sizeof(b), "%08x ", Bits(f[i]));
        s += b;
    }
    return s;
}
// A text argument points into its command's words, which the test keeps; a value an array argument split out of its text
// points into a temporary that is gone (in the original as in ours), so only its presence is compared.
std::vector<std::pair<const char *, const char *>> gKeptWords;
std::set<const char *> gGone; // pointers seen outside the kept words: a later block may reuse their address
std::string TextAt(const char *p)
{
    if (!p) return "null";
    if (gGone.count(p) == 0)
        for (const auto &range : gKeptWords)
            if (p >= range.first && p < range.second) return Str(p);
    gGone.insert(p);
    return "(temporary)";
}
void DumpRig(Rig &rig)
{
    for (int i = 0; i < kSlots; ++i) {
        const uint8_t *m = rig.mem[i];
        const uint32_t *w = reinterpret_cast<const uint32_t *>(m);
        const float *f = reinterpret_cast<const float *>(m);
        switch (kSlotKind[i]) {
        case kB: L("slot %d bool %02x", i, m[0]); break;
        case kI:
        case kE: L("slot %d int %08x", i, w[0]); break;
        case kF: L("slot %d float %s", i, Floats(f, 1).c_str()); break;
        case kD: L("slot %d double %08x %08x", i, w[0], w[1]); break;
        case kC: L("slot %d cstr %s", i, TextAt(reinterpret_cast<const char *>(w[0])).c_str()); break;
        case kS: L("slot %d string %s", i, StringText(w).c_str()); break;
        case kV2: L("slot %d v2 %s", i, Floats(f, 2).c_str()); break;
        case kV3: L("slot %d v3 %s", i, Floats(f, 3).c_str()); break;
        case kV4: L("slot %d v4 %s", i, Floats(f, 4).c_str()); break;
        case kVB: {
            std::string bits;
            for (uint32_t b = 0; b < w[3]; ++b) bits += (reinterpret_cast<const uint32_t *>(w[0])[b >> 5] >> (b & 31)) & 1 ? '1' : '0';
            L("slot %d bools %u %s", i, w[3], bits.c_str());
            break;
        }
        case kVS: {
            std::string all;
            const uint32_t *s = reinterpret_cast<const uint32_t *>(w[0]);
            for (; w[0] && s < reinterpret_cast<const uint32_t *>(w[1]); s += 6) all += StringText(s) + " ";
            L("slot %d strings %s", i, all.c_str());
            break;
        }
        default: {
            const int elem = kSlotKind[i] == kVD ? 8 : kSlotKind[i] == kVV2 ? 8 : kSlotKind[i] == kVV3 ? 12 : kSlotKind[i] == kVV4 ? 16 : 4;
            std::string all;
            const uint8_t *p = reinterpret_cast<const uint8_t *>(w[0]);
            const size_t count = w[0] ? (w[1] - w[0]) / elem : 0;
            for (size_t e = 0; e < count; ++e) {
                for (int b = 0; b < elem; b += 4) {
                    uint32_t v;
                    std::memcpy(&v, p + e * elem + b, 4);
                    if (kSlotKind[i] == kVC) all += TextAt(reinterpret_cast<const char *>(v)) + " ";
                    else { char x[12]; std::snprintf(x, sizeof(x), "%08x ", v); all += x; }
                }
                all += "| ";
            }
            L("slot %d vector %u: %s", i, unsigned(count), all.c_str());
        }
        }
    }
}

// ---- the patterns ----

struct Arg {
    enum K { SlotArg, BitArg, TableArg } k;
    int v;
};
Arg S(int slot) { return {Arg::SlotArg, slot}; }
Arg Bt(int bit) { return {Arg::BitArg, bit}; }
Arg Tb(int table) { return {Arg::TableArg, table}; }

struct Frag {
    const char *text;
    std::vector<Arg> args;
    const char *help;                 // null for an enumeration (no help word)
    std::vector<const char *> good;   // command pieces that use it as it is meant
};

struct NamedValue {
    const char *name;
    uint32_t value;
};
const NamedValue kStates[] = {{"active", 0}, {"inactive", 1}, {"pause", 2}, {"hidden", 3}, {nullptr, 0}};
const NamedValue kOverlays[] = {{"terrain", 0}, {"water", 1}, {nullptr, 0}};
const NamedValue kEmpty[] = {{nullptr, 0}};
const NamedValue *const kTables[] = {kStates, kOverlays, kEmpty};

const std::vector<Frag> &Enums()
{
    static const std::vector<Frag> frags = {
        {":state", {Tb(0)}, nullptr, {}},
        {":overlay", {Tb(1)}, nullptr, {}},
        {":nothing", {Tb(2)}, nullptr, {}},
    };
    return frags;
}
const std::vector<Frag> &Positionals()
{
    static const std::vector<Frag> frags = {
        {"[<effectName:cstring>]", {S(sC0)}, "Set the current effect\nsecond line", {"glow", ""}},
        {"<type:overlay>", {S(sE0)}, "Type of overlay", {"water", "terrain", "bogus"}},
        {"<st:state> [<i:int>]", {S(sE1), S(sI0)}, "State and number\n\nafter a blank", {"pause 4", "hidden", "wrong 1"}},
        {"<a:int> <b:float> [<c:string> <d:bool>]", {S(sI0), S(sF0), S(sS0), S(sB0)}, "four", {"3 1.5", "-3 2.5 hello true", "0x10 1e2 text off"}},
        {"%d %f %g [%s] [%b]", {S(sI1), S(sF1), S(sF2), S(sC1), S(sB1)}, "short forms", {"1 2 3", "1 2 3 four on"}},
        {"<v:vector3> <c:colorRGBA> [<d:double>]", {S(sV3), S(sRGBA), S(sD0)}, "vectors", {"1,2,3 4,5,6,7", "1,2,3 0,0,0,1 2.5"}},
        {"  <a:int>\t<b:float>", {S(sI0), S(sF0)}, "blank and tab separated", {"4 2.5", "4"}},
        {"\t[<a:int>]", {S(sI1)}, "leading tab", {"", "7"}},
        {"<x:int> ...", {S(sVI)}, "ints", {"1 2 3", "\"4 5 6\" 7", "-1"}},
        {"<x:string> ...", {S(sVS)}, "strings", {"a bb ccc", "\"long string with many many words\" z"}},
        {"<x:vector2> ...", {S(sVV2)}, "pairs", {"1,2 3,4"}},
        {"<x:colorRGB> ...", {S(sVRGB)}, "colours", {"1,0,0 0,1,0"}},
        {"<x:float> [<y:float>] ...", {S(sF0), S(sVF)}, "floats", {"1 2 3 4"}},
        {"<x:bool> ...", {S(sVB)}, "bools", {"1 0 on off true", "1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 0"}},
        {"<x:double> ...", {S(sVD)}, "doubles", {"1.5 2.5"}},
        {"<x:cstr> ...", {S(sVC)}, "cstrs", {"p q r"}},
        {"<x:vector4> ...", {S(sVV4)}, "quads", {"1,2,3,4 5,6,7,8"}},
        {"<x:colorARGB> ...", {S(sVARGB)}, "argbs", {"1,0,0,1"}},
        {"<x:colorRGBA> ...", {S(sVRGBA)}, "rgbas", {"0,1,0,1"}},
        {"<x:vector3> ...", {S(sVV3)}, "triples", {"1,2,3"}},
        {"", {}, "No arguments", {}},
        {"<a:int>^ [<b:int>]", {S(sI0), Bt(5), S(sI1)}, "bit after an argument", {"1 2", "1"}},
        {"<a:colorRGB> <b:colorARGB> <c:vector2> <d:vector4>", {S(sRGB), S(sARGB), S(sV2), S(sV4)}, "more", {"1,2,3 1,2,3,4 5,6 1,2,3,4"}},
        // Malformed.
        {"[<a:int>", {S(sI0)}, "unbalanced", {}},
        {"... <a:int>", {S(sI0)}, "nothing to repeat", {}},
        {"<a:int> ... <b:int>", {S(sI0), S(sI1)}, "not last", {}},
        {"<a:wibble>", {S(sI0)}, "unknown type", {"1"}},
        {"<a:int[]>", {S(sI0)}, "array type", {"1"}},
        {"<a:overlay> <b:state>", {S(sE0), S(sE1)}, "two enums (maybe unknown)", {"water active"}},
        {"<a:nothing>", {S(sE0)}, "enum without values", {"x"}},
        {"<a:STATE> <b:Int> <c:FLOAT>", {S(sE0), S(sI0), S(sF0)}, "case", {"pause 3 4"}},
        {"[<a:int>] <b:int>", {S(sI0), S(sI1)}, "required after optional", {"1 2"}},
        {"[<a:int> [<b:int>]] <c:int>", {S(sI0), S(sI1), S(sI1)}, "nested", {"1 2 3"}},
    };
    return frags;
}
const std::vector<Frag> &Options()
{
    static const std::vector<Frag> frags = {
        {"-start^", {Bt(1)}, "(Re)start.\nline two", {"-start"}},
        {"-stop", {}, "no bit", {"-stop"}},
        {"-pos^ <x:float> <y:float> [<z:float>^]", {Bt(2), S(sF0), S(sF1), S(sF2), Bt(3)}, "Where", {"-pos 1 2", "-pos 1 2 3", "-pos 1"}},
        {"-id <n:int>", {S(sI0)}, "Slot 'n'.", {"-id 3", "-id"}},
        {"-texture^ <name:string>", {Bt(4), S(sS0)}, "Texture", {"-texture tex", "-texture \"two words and a lot more than fifteen\""}},
        {"-attract^ <s:float> [<p:vector3>^]", {Bt(6), S(sF0), S(sV3), Bt(7)}, "Attractor", {"-attract 1", "-attract 1 1,2,3"}},
        {"-paused^ <bool>", {Bt(8), S(sB0)}, "Paused", {"-paused true", "-paused 0"}},
        {"-state^ <st:state>", {Bt(9), S(sE0)}, "State", {"-state pause", "-state nope"}},
        {"-list^ [<pattern:cstring>]", {Bt(10), S(sC0)}, "List", {"-list", "-list *"}},
        {"-names^ <n:cstr> ...", {Bt(11), S(sVC)}, "Names", {"-names a b c", "-names"}},
        {"-vals^ <n:float> <m:int> ...", {Bt(12), S(sF1), S(sVI)}, "Values", {"-vals 1 2 3 4", "-vals 1", "-vals 1 2"}},
        {"-cols^ <c:colorRGB> <d:colorARGB> [<e:colorRGBA>]", {Bt(13), S(sRGB), S(sARGB), S(sRGBA)}, "Colours", {"-cols 1,2,3 1,2,3,4", "-cols 1,2,3 1,2,3,4 5,6,7,8"}},
        {"-vecs^ <a:vector2> <b:vector4> <c:double>", {Bt(14), S(sV2), S(sV4), S(sD0)}, "Vectors", {"-vecs 1,2 1,2,3,4 6.5"}},
        {"-flags^ <a:bool> ...", {Bt(15), S(sVB)}, "Flags", {"-flags 1 0 1 1 0", "-flags on"}},
        {"-strs^ <a:string> ...", {Bt(16), S(sVS)}, "Strings", {"-strs a bb ccc dddddddddddddddddddd"}},
        {"-dbl^ <d:double> <e:vector3> ...", {Bt(17), S(sD0), S(sVV3)}, "Doubles", {"-dbl 2.5 1,2,3 4,5,6"}},
        {"-quads^ <a:vector4> ...", {Bt(18), S(sVV4)}, "Quads", {"-quads 1,2,3,4"}},
        {"-v^", {Bt(19)}, "Shorthand", {"-v"}},
        {"-version^", {Bt(19)}, "Version", {"-version"}},
        {"-Weird^ <a:int>", {Bt(20), S(sI1)}, "Mixed case", {"-weird 5", "-WEIRD 6"}},
        {"-Z^ <a:int>", {Bt(25), S(sI0)}, "Upper bound", {"-Z 5", "-z 6"}},
        {"-a^ <a:int>", {Bt(26), S(sI1)}, "Lower bound", {"-a 5", "-A 6"}},
        {"-bad^ <a:blah>", {Bt(21), S(sI0)}, "Unknown type", {"-bad 1"}},
        {"-over^ <o:overlay> [<s:state>]", {Bt(22), S(sE0), S(sE1)}, "Enums", {"-over water", "-over water active", "-over lake"}},
        {"-twice^ <a:int>", {Bt(23), S(sI0)}, "Twice", {"-twice 1 -twice 2"}},
        {"-wide^ <a:int> <b:int> <c:int>", {Bt(31), S(sI0), S(sI1), S(sI1)}, "Bit 31", {"-wide 1 2 3"}},
        {"-multi^ [<a:int> <b:float>]", {Bt(24), S(sI0), S(sF0)}, "Optional pair", {"-multi", "-multi 1", "-multi 1 2"}},
        {"-badopt <a:int> ... <b:int>", {S(sI0), S(sI1)}, "malformed", {}},
    };
    return frags;
}

const char *const kDescriptions[] = {"Starts the named effect.", "", "Used to control the effect manager and global settings."};

struct Program {
    const char *description = "";
    std::vector<Frag> frags;
};

constexpr int kWords = 96;

// The words of a Define call: each fragment's text, its arguments (the rig's slots resolved), its help; a null at the end.
std::vector<uintptr_t> Words(const Program &p, Rig &rig)
{
    std::vector<uintptr_t> w;
    for (const Frag &f : p.frags) {
        w.push_back(reinterpret_cast<uintptr_t>(f.text));
        for (const Arg &a : f.args) {
            switch (a.k) {
            case Arg::SlotArg: w.push_back(reinterpret_cast<uintptr_t>(rig.At(a.v))); break;
            case Arg::BitArg: w.push_back(uintptr_t(a.v)); break;
            case Arg::TableArg: w.push_back(reinterpret_cast<uintptr_t>(kTables[a.v])); break;
            }
        }
        if (f.help) w.push_back(reinterpret_cast<uintptr_t>(f.help));
    }
    w.push_back(0);
    if (w.size() > kWords) std::abort();
    w.resize(kWords, 0);
    return w;
}

using DefineFn = int(__cdecl *)(void *, const char *, ...);
template <size_t... I>
int Invoke(DefineFn fn, void *self, const char *description, const uintptr_t *w, std::index_sequence<I...>)
{
    return fn(self, description, w[I]...);
}

// ---- the sides ----

struct SpecSide {
    alignas(16) uint8_t memory[0x8c];
    bool alive = false;
    CheatOptionSpec *Ours() { return reinterpret_cast<CheatOptionSpec *>(memory); }
};

void Construct(difftest::Context &ctx, int side, SpecSide &s, bool helpOption)
{
    std::memset(s.memory, 0x5a, sizeof(s.memory));
    if (side == 0) ctx.Original<void(__thiscall *)(void *, bool)>(0xaf88a0)(s.memory, helpOption);
    else new (s.memory) CheatOptionSpec(helpOption);
    s.alive = true;
}
void Destroy(difftest::Context &ctx, int side, SpecSide &s)
{
    if (!s.alive) return;
    if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0x2b3ef0)(s.memory);
    else s.Ours()->~CheatOptionSpec();
    s.alive = false;
}
int Define(difftest::Context &ctx, int side, SpecSide &s, const Program &p, Rig &rig)
{
    const std::vector<uintptr_t> w = Words(p, rig);
    DefineFn fn = side == 0 ? ctx.Original<DefineFn>(0xaf90e0) : reinterpret_cast<DefineFn>(MemberAddress<&CheatOptionSpec::Define>());
    return Invoke(fn, s.memory, p.description, w.data(), std::make_index_sequence<kWords>());
}
const char *Help(difftest::Context &ctx, int side, SpecSide &s, const char *name, uint32_t mode)
{
    if (side == 0) return ctx.Original<const char *(__thiscall *)(void *, const char *, uint32_t)>(0xafa670)(s.memory, name, mode);
    return s.Ours()->Help(name, mode);
}
std::string ErrorText(const SpecSide &s)
{
    return StringText(reinterpret_cast<const uint32_t *>(s.memory + 0x74));
}
void DumpSpec(SpecSide &s)
{
    uint32_t bits;
    std::memcpy(&bits, s.memory + 0x70, 4);
    L("spec help-option %02x bits %08x error %s", s.memory[0x6c], bits, ErrorText(s).c_str());
}

// ---- random programs and commands ----

template <class T> const T &Pick(std::mt19937 &r, const std::vector<T> &v)
{
    return v[r() % v.size()];
}
bool Chance(std::mt19937 &r, int percent)
{
    return int((r() >> 8) % 100) < percent;
}

struct Scenario {
    bool helpOption;
    bool nullParser;
    Program first, second;
    std::vector<std::string> commands;
};

Program RandomProgram(std::mt19937 &r, bool allowMalformed)
{
    Program p;
    p.description = kDescriptions[(r() >> 8) % 3];
    // The enumerations (usually before what uses them).
    for (const Frag &e : Enums())
        if (Chance(r, 45)) p.frags.push_back(e);
    // Positionals: at most two (a malformed one only now and then).
    const int positionals = Chance(r, 25) ? 0 : Chance(r, 80) ? 1 : 2;
    for (int i = 0; i < positionals; ++i) {
        const Frag &f = Pick(r, Positionals());
        const bool malformed = f.good.empty() && f.text[0] != '\0';
        if (malformed && !allowMalformed) { --i; continue; }
        p.frags.push_back(f);
    }
    const int options = int((r() >> 8) % 7);
    for (int i = 0; i < options; ++i) {
        const Frag &f = Pick(r, Options());
        if (f.good.empty() && !allowMalformed) continue;
        p.frags.push_back(f);
    }
    if (Chance(r, 20)) std::shuffle(p.frags.begin(), p.frags.end(), r);
    return p;
}

const char *const kJunk[] = {"0", "1", "7", "-3", "0x10", "2.5", "-1.25", "abc", "true", "false", "on", "hello", "1,2,3", "1,2,3,4",
                             "active", "pause", "water", "bogus", "3.5e1", "\"two words\"", "%d%s", "-weird", "-x"};

std::vector<std::string> Words(const std::string &s)
{
    std::vector<std::string> out;
    std::string cur;
    bool quoted = false;
    for (char c : s) {
        if (c == '"') { quoted = !quoted; cur += c; }
        else if (c == ' ' && !quoted) { if (!cur.empty()) out.push_back(cur); cur.clear(); }
        else cur += c;
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

std::vector<std::string> RandomCommands(std::mt19937 &r, const Program &p)
{
    std::vector<const char *> pieces;
    for (const Frag &f : p.frags)
        for (const char *g : f.good) pieces.push_back(g);
    std::vector<std::string> commands;
    const int count = 3 + int((r() >> 8) % 6);
    for (int c = 0; c < count; ++c) {
        std::vector<std::string> tokens;
        const int parts = Chance(r, 8) ? 0 : 1 + int((r() >> 8) % 4);
        for (int i = 0; i < parts && !pieces.empty(); ++i) {
            std::vector<std::string> piece = Words(pieces[(r() >> 8) % pieces.size()]);
            if (Chance(r, 20) && !piece.empty()) piece.pop_back();
            if (Chance(r, 12)) piece.push_back(kJunk[(r() >> 8) % (sizeof(kJunk) / sizeof(kJunk[0]))]);
            if (Chance(r, 8) && !piece.empty()) piece[(r() >> 8) % piece.size()] = kJunk[(r() >> 8) % (sizeof(kJunk) / sizeof(kJunk[0]))];
            tokens.insert(tokens.end(), piece.begin(), piece.end());
        }
        if (Chance(r, 6)) tokens.push_back(Chance(r, 50) ? "-help" : "-h");
        if (Chance(r, 5)) tokens.push_back("-bogus");
        if (Chance(r, 6)) tokens.insert(tokens.begin(), kJunk[(r() >> 8) % (sizeof(kJunk) / sizeof(kJunk[0]))]);
        std::string line = "cheat";
        for (const std::string &t : tokens) line += " " + t;
        commands.push_back(line);
    }
    return commands;
}

Scenario MakeScenario(uint32_t seed)
{
    std::mt19937 r(seed * 7919u + 13u);
    Scenario s;
    s.helpOption = Chance(r, 50);
    s.nullParser = Chance(r, 12);
    s.first = RandomProgram(r, true);
    s.second = RandomProgram(r, Chance(r, 20));
    s.commands = RandomCommands(r, s.second);
    return s;
}

// ---- running ----

void Compare(difftest::Context &ctx, const char *what, uint32_t seed, const Log &a, const Log &b)
{
    ++ctx.cases;
    const size_t n = std::max(a.size(), b.size());
    for (size_t i = 0; i < n; ++i) {
        const char *x = i < a.size() ? a[i].c_str() : "(end)";
        const char *y = i < b.size() ? b[i].c_str() : "(end)";
        if (std::strcmp(x, y) != 0) {
            std::string context;
            for (size_t j = i >= 2 ? i - 2 : 0; j < i; ++j) context += "\n      " + a[j];
            ctx.Fail("%s seed %u line %u:%s\n    original: %s\n    ours:     %s", what, seed, unsigned(i), context.c_str(), x, y);
            return;
        }
    }
    for (const std::string &line : a)
        if (line.compare(0, 4, "TRAP") == 0) {
            ctx.Fail("%s seed %u: an unexpected call: %s", what, seed, line.c_str());
            return;
        }
}

enum Focus { kDefine, kParse, kHelp };

void RunScenario(difftest::Context &ctx, int side, uint32_t seed, Focus focus, Log &log)
{
    const Scenario sc = MakeScenario(seed);
    gLog = &log;
    char mark[64];
    std::snprintf(mark, sizeof(mark), "%s seed %u", side ? "ours" : "original", seed);
    ctx.Mark(mark);
    Rig rig;
    SpecSide spec;
    Construct(ctx, side, spec, sc.helpOption);
    const bool logParser = focus == Focus::kParse;
    // The first program is replaced by the second: Define starts from nothing each time.
    Log scratch;
    gLog = (focus == Focus::kDefine || focus == Focus::kHelp) ? &log : &scratch;
    const int r1 = Define(ctx, side, spec, sc.first, rig);
    L("define 1 -> %d", r1);
    if (focus == Focus::kDefine) {
        for (uint32_t mode = 0; mode < 4; ++mode) L("help1 %u %s", mode, Str(Help(ctx, side, spec, "cheat", mode)).c_str());
    }
    gLog = focus == Focus::kParse ? &scratch : &log;
    const int r2 = Define(ctx, side, spec, sc.second, rig);
    L("define 2 -> %d", r2);
    DumpSpec(spec);
    if (focus == Focus::kDefine || focus == Focus::kHelp) {
        static const uint32_t modes[] = {0, 1, 2, 3, 7, 0x80000002u};
        static const char *const names[] = {"cheat", "a-much-longer-command-name", ""};
        for (uint32_t mode : modes)
            for (const char *name : names) L("help %u %s: %s", mode, Str(name).c_str(), Str(Help(ctx, side, spec, name, mode)).c_str());
        DumpSpec(spec);
    }
    if (focus == Focus::kParse) {
        gLog = &log;
        (void)logParser;
        cIBaseParser *parser = sc.nullParser ? nullptr : reinterpret_cast<cIBaseParser *>(&gParser);
        // A text argument stores a pointer into its command's words, so every command's words live to the end.
        std::vector<cArguments *> kept;
        for (const std::string &command : sc.commands) {
            L("> %s", command.c_str());
            cArguments *args = new cArguments();
            kept.push_back(args);
            args->Parse(command.c_str(), 1, 0);
            gKeptWords.emplace_back(args->mBuffer.data(), args->mBuffer.data() + args->mBuffer.size());
            cptest::Outcome o = cptest::RunGuarded([&] {
                if (side == 0) ctx.Original<void(__thiscall *)(void *, void *, void *)>(0xafb500)(spec.memory, args, parser);
                else spec.Ours()->Parse(args, parser);
            });
            if (o.threw) {
                const size_t text = o.detail.find(" size ");
                L("  threw%s", text == std::string::npos ? o.detail.c_str() : o.detail.c_str() + text);
            }
            DumpSpec(spec);
            DumpRig(rig);
        }
        for (cArguments *args : kept) delete args;
        gKeptWords.clear();
        gGone.clear();
    }
    gLog = &log;
    Destroy(ctx, side, spec);
    gLog = nullptr;
}

void RunBoth(difftest::Context &ctx, const char *what, Focus focus, uint32_t seeds)
{
    Env env(ctx);
    for (const uint32_t seed : fuzz::Seeds(seeds)) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) RunScenario(ctx, side, seed, focus, logs[side]);
        Compare(ctx, what, seed, logs[0], logs[1]);
    }
}

} // namespace

DIFF_TEST(CheatOptionSpec_Define, 0xaf90e0)
{
    RunBoth(ctx, "Define", Focus::kDefine, 400);
}

DIFF_TEST(CheatOptionSpec_Parse, 0xafb500)
{
    RunBoth(ctx, "Parse", Focus::kParse, 600);
}

DIFF_TEST(CheatOptionSpec_Help, 0xafa670)
{
    RunBoth(ctx, "Help", Focus::kHelp, 300);
}

// The constructor leaves a clean spec (empty strings and vectors, the option flag) on memory it does not clear.
DIFF_TEST(CheatOptionSpec_Construct, 0xaf88a0)
{
    Env env(ctx);
    for (int flag = 0; flag < 2; ++flag) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog = &logs[side];
            ctx.Mark(side ? "ours" : "original");
            SpecSide s;
            Construct(ctx, side, s, flag != 0);
            const uint32_t *w = reinterpret_cast<const uint32_t *>(s.memory);
            for (uint32_t at : {0x00u, 0x18u, 0x30u, 0x74u})
                L("string at %02x: size %u cap %u first %02x", at, w[(at >> 2) + 4], w[(at >> 2) + 5], s.memory[at]);
            for (uint32_t at : {0x48u, 0x54u, 0x60u}) L("vector at %02x: %08x %08x %08x", at, w[at >> 2], w[(at >> 2) + 1], w[(at >> 2) + 2]);
            L("help-option %02x bits %08x", s.memory[0x6c], w[0x70 >> 2]);
            // The empty spec's help.
            L("help0 %s", Str(Help(ctx, side, s, "cheat", 0)).c_str());
            L("help1 %s", Str(Help(ctx, side, s, "cheat", 1)).c_str());
            L("help2 %s", Str(Help(ctx, side, s, "cheat", 2)).c_str());
            Destroy(ctx, side, s);
            gLog = nullptr;
        }
        Compare(ctx, "Construct", uint32_t(flag), logs[0], logs[1]);
    }
}

// The destructor gives back every block the spec's strings and vectors took.
namespace {
// The watcher runs inside the allocator, so it must not allocate: a fixed table of the blocks held.
void *gHeld[8192];
size_t gHeldCount = 0;
int gAllocated = 0;
void Allocated(void *p, size_t)
{
    if (gHeldCount < 8192) gHeld[gHeldCount++] = p;
    ++gAllocated;
}
void Resized(void *, size_t) {}
void Freed(void *p)
{
    for (size_t i = 0; i < gHeldCount; ++i)
        if (gHeld[i] == p) {
            gHeld[i] = gHeld[--gHeldCount];
            return;
        }
}
const difftest::HeapWatcher kWatcher{&Allocated, &Resized, &Freed};
} // namespace

DIFF_TEST(CheatOptionSpec_Destroy, 0x2b3ef0)
{
    Env env(ctx);
    for (uint32_t seed = 0; seed < 60; ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            const Scenario sc = MakeScenario(seed);
            Rig rig;
            SpecSide s;
            gHeldCount = 0;
            gAllocated = 0;
            difftest::WatchHeap(&kWatcher);
            Construct(ctx, side, s, sc.helpOption);
            Define(ctx, side, s, sc.first, rig);
            Define(ctx, side, s, sc.second, rig);
            Destroy(ctx, side, s);
            difftest::WatchHeap(nullptr);
            gLog = &logs[side];
            L("took blocks %d, still held %u", int(gAllocated > 0), unsigned(gHeldCount));
            gLog = nullptr;
        }
        Compare(ctx, "Destroy", seed, logs[0], logs[1]);
    }
}
