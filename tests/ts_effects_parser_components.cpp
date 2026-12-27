// Differential tests for the effects parser's component handling (lane 261219ak): ParseComponent 0xbd0820, AddGroupEffect
// 0xbcd940, AddGroupObject 0xbcd810, the EffectComponent constructor 0xbccd70 and ParseEffectCurve 0xbd1a50.
//
// Two real parsers (our class, built by Create) are given the same state (select word, the flag bytes, a fake effect collection
// that logs its calls) and the same argument text (a real cArguments each); the image's body runs on one and ours on the other.
// Compared: what was thrown, the component (or the group list the component went into), the parser's own words, the fakes' log
// and the switches left unused. The seeds draw every switch, wrong argument counts, valid and invalid numbers and flag numbers.
#define NOMINMAX
#include "code_patch.h"
#include "command_parser.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <windows.h>

#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "gz/cBaseParser.h"
#include "ts/cTSEffectCurve.h"
#include "ts/cTSEffectsCollection.h"
#include "ts/cTSEffectsParser.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace cp = nGZCommandParser;
using cp::cArguments;
using cp::cIArguments;

namespace {

void *__cdecl GameNew(size_t n)
{
    void *p = ::operator new(n);
    std::memset(p, 0xa5, n);
    return p;
}
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// The RZ allocator stand-ins (cArguments' vectors) on the process heap.
void *__cdecl TestMalloc(uint32_t bytes) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, bytes ? bytes : 1); }
void __cdecl TestFree(void *p)
{
    if (p) HeapFree(GetProcessHeap(), 0, p);
}

struct Allocators {
    svcfx::AllocatorScope services;
    shape::StandIn malloc_{0x1be3b0, &RZMemory::Malloc, &TestMalloc};
    shape::StandIn free_{0x1be3a1, &RZMemory::Free, &TestFree};
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
};

std::string gLog;
std::string Hex(uint32_t v)
{
    char b[16];
    std::snprintf(b, sizeof(b), "%x", v);
    return b;
}

// A collection that logs what the parser asks of it.
class FakeCollection : public cITSEffectsCollection {
public:
    bool has = true;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { gLog += "col addref\n"; return ++mRefs; }
    uint32_t Release() override { gLog += "col release\n"; return --mRefs; }
    void Clear() override {}
    void Link() override {}
    void AddEffect(const char *, const EffectEntry *) override {}
    bool GetEffect(const char *, EffectEntry *) override { return false; }
    uint32_t AddDescription(const char *name, cITSComponentDescription *d) override
    {
        gLog += std::string("col AddDescription ") + (name ? name : "null") + " type " + Hex(d ? static_cast<uint32_t>(d->GetType()) : 0xffffu) + "\n";
        return 7;
    }
    bool GetDescription(const char *name, int32_t type, cITSComponentDescription **out) override
    {
        gLog += std::string("col GetDescription ") + (name ? name : "null") + " " + Hex(type) + (out ? " out" : " null") + "\n";
        return has;
    }
    void AddMessageAlias(const char *, uint32_t, uint32_t) override {}
    void AddMessageTrigger(const EffectMessageTrigger &) override {}
    bool SetEffectVariant(const char *, uint32_t, const char *) override { return false; }
    ~FakeCollection() override = default;
    uint32_t mRefs = 1;
};

class FakeDescription : public cITSComponentDescription {
public:
    int32_t type = 3;
    int32_t GetType() override { gLog += "desc GetType\n"; return type; }
    cITSComponentEffect *CreateEffect() override { return nullptr; }
    void CopyTo(cITSComponentDescription *) override {}
    void *GetDescription() override { return nullptr; }
    void Read(cIGZIStream *) override {}
    void Write(cIGZOStream *) override {}
    uint32_t GetSize() override { return 0; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
};

using DeleteFn = void *(__thiscall *)(void *, uint32_t);

struct Parser {
    cTSEffectsParser *p;
    FakeCollection col;
    Parser()
    {
        cIGZUnknown *face = cTSEffectsParser::Create();
        p = reinterpret_cast<cTSEffectsParser *>(reinterpret_cast<uint8_t *>(face) - 0x2a4);
    }
    ~Parser()
    {
        p->SetDescriptions(nullptr);
        void **vt = nullptr;
        std::memcpy(&vt, p, sizeof(vt));
        reinterpret_cast<DeleteFn>(vt[0])(p, 1);
    }
    Parser(const Parser &) = delete;
};

void Junk(std::mt19937 &g, void *p, size_t n)
{
    auto *b = static_cast<uint8_t *>(p);
    for (size_t i = 0; i < n; ++i) b[i] = static_cast<uint8_t>(g());
}

// The state of a component, the padding a copy leaves unwritten masked.
std::string Dump(const EffectComponent &c)
{
    std::string s = "name '" + c.mName + "' size " + std::to_string(c.mName.size()) + " bytes";
    const auto *raw = reinterpret_cast<const uint8_t *>(&c);
    for (size_t i = sizeof(std::string); i < sizeof(c); ++i) s += " " + Hex(i == 0x21 || i == 0x5a || i == 0x5b ? 0 : raw[i]);
    return s;
}

std::string DumpParser(cTSEffectsParser *p)
{
    std::string s = "parser zero21c[0] " + Hex(p->mEffect.mParams[0]) + " list " + std::to_string(p->mEffect.mComponents.size());
    for (const EffectComponent &c : p->mEffect.mComponents) s += "\n  " + Dump(c);
    return s;
}

std::string DumpArgs(cIArguments *a)
{
    std::string s = "unused " + std::to_string(a->UnusedSwitchCount());
    cp::NameVector names;
    a->GetUnusedSwitches(&names);
    for (const char *n : names) s += std::string(" ") + n;
    return s;
}

const char *const kNumbers[] = {"0", "1", "0.25", "-0.5", "0.5", "2", "-7.75", "0.333", "100", "-1", "3.5", "1e3", "0.9999", "0.00001"};
const char *const kInts[] = {"0", "1", "2", "3", "5", "15", "31", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "31", "32", "40", "-1", "200", "255", "256"};
const char *const kBools[] = {"true", "false", "1", "0", "yes", "no"};
const char *const kVectors[] = {"1,2,3", "0,0,0", "(1,2,3)", "5", "1,2", "-1.5,0.25,8"};

// A pick from `list`; now and then text no evaluator takes, so a switch fails after the ones before it have been applied.
std::string Pick(std::mt19937 &g, const char *const *list, size_t n)
{
    if (g() % 90 == 0) return "bogus";
    return list[g() % n];
}
#define PICK(g, arr) Pick(g, arr, sizeof(arr) / sizeof(arr[0]))

// One switch with `n` arguments (usually the count the command wants; now and then one more or less).
std::string Switch(std::mt19937 &g, const char *name, int n, const char *const *pool, size_t poolSize)
{
    if (g() % 60 == 0) n += (g() & 1) ? 1 : -1;
    std::string s = std::string(" -") + name;
    for (int i = 0; i < n; ++i) s += " " + Pick(g, pool, poolSize);
    return s;
}

std::string RandomComponentText(std::mt19937 &g)
{
    std::string t;
    auto maybe = [&](unsigned oneIn) { return g() % (oneIn + 2) == 0; };
#define NUM kNumbers, sizeof(kNumbers) / sizeof(kNumbers[0])
    std::vector<std::string> parts;
    if (maybe(3)) parts.push_back(Switch(g, "offset", 1, kVectors, sizeof(kVectors) / sizeof(kVectors[0])));
    if (maybe(3)) parts.push_back(Switch(g, "rotateZ", 1, NUM));
    if (maybe(3)) parts.push_back(Switch(g, "rotateY", 1, NUM));
    if (maybe(3)) parts.push_back(Switch(g, "rotateX", 1, NUM));
    if (maybe(4)) parts.push_back(Switch(g, "rotateXYZ", 3, NUM));
    if (maybe(4)) parts.push_back(Switch(g, "rotateZXY", 3, NUM));
    if (maybe(3)) parts.push_back(Switch(g, "scale", 1, NUM));
    if (maybe(4)) parts.push_back(Switch(g, "lodRange", 2, kInts, sizeof(kInts) / sizeof(kInts[0])));
    if (maybe(4)) parts.push_back(Switch(g, "lod", 1, kInts, sizeof(kInts) / sizeof(kInts[0])));
    if (maybe(3)) parts.push_back(Switch(g, "emitScale", 1 + g() % 2, NUM));
    if (maybe(3)) parts.push_back(Switch(g, "sizeScale", 1 + g() % 2, NUM));
    if (maybe(3)) parts.push_back(Switch(g, "alphaScale", 1 + g() % 2, NUM));
    if (maybe(3)) parts.push_back(Switch(g, "prob", 1, NUM));
    if (maybe(3)) parts.push_back(Switch(g, "timeScale", 1, NUM));
    if (maybe(4)) parts.push_back(" -ignoreLength");
    if (maybe(4)) parts.push_back(" -respectLength");
    if (maybe(4)) parts.push_back(" -ignoreParams");
    if (maybe(5)) parts.push_back(" -unknownSwitch 1");
    for (unsigned flags = g() % 8 == 0 ? g() % 4 : 0; flags > 0; --flags) {
        std::string f = " -flag " + PICK(g, kInts) + " " + PICK(g, kBools);
        if (g() % 12 == 0) f = " -flag " + PICK(g, kInts);
        parts.push_back(f);
    }
    for (size_t i = parts.size(); i > 1; --i) std::swap(parts[i - 1], parts[g() % i]);
    for (const std::string &p : parts) t += p;
    return t;
}

struct Counters {
    unsigned ran = 0, threw = 0;
};

// Both sides of one case on parsers of the same state; `run` does the call on side `side` and describes what it left.
template <class Setup, class Run>
void Compare(difftest::Context &ctx, const char *what, uint32_t seed, Counters &counters, Setup setup, Run run)
{
    std::string got[2];
    cptest::Outcome out[2];
    for (int side = 0; side < 2; ++side) {
        std::mt19937 g(seed);
        Parser parser;
        gLog.clear();
        setup(g, parser);
        std::string detail;
        out[side] = run(side, g, parser, detail);
        got[side] = std::string("threw ") + (out[side].threw ? "1 " + out[side].detail : "0") + "\n" + detail + "\nlog:\n" + gLog;
    }
    ++ctx.cases;
    ++counters.ran;
    counters.threw += out[0].threw;
    if (got[0] != got[1]) {
        size_t i = 0;
        while (i < got[0].size() && i < got[1].size() && got[0][i] == got[1][i]) ++i;
        const size_t from = i > 80 ? i - 80 : 0;
        ctx.Fail("%s seed %u: differ at %zu\n  orig: %s\n  ours: %s", what, seed, i, got[0].substr(from, 200).c_str(), got[1].substr(from, 200).c_str());
    }
}

void SetupState(std::mt19937 &g, Parser &parser)
{
    cTSEffectsParser *p = parser.p;
    parser.col.has = g() % 5 != 0;
    if (g() % 6 != 0) p->SetDescriptions(&parser.col);
    p->mSelectGroup = g() % 3 == 0 ? 0 : (g() % 2 ? 1 + g() % 5 : g());
    if (g() % 3 == 0) {
        p->Reset();
        p->PushNamespace("ns");
    }
    p->mChainFollowers = static_cast<uint8_t>(g() % 3);
    p->mAttachEvents = static_cast<uint8_t>(g() % 3);
    p->mEffect.mParams[0] = g();
    for (unsigned n = g() % 3; n > 0; --n) {
        EffectComponent c;
        c.mName = "old";
        p->mEffect.mComponents.push_back(c);
    }
}

void SetupComponent(std::mt19937 &g, EffectComponent &c)
{
    if (g() % 2) c.mName = "seed";
    Junk(g, reinterpret_cast<uint8_t *>(&c) + sizeof(std::string), sizeof(c) - sizeof(std::string));
    if (g() % 3 == 0) {
        c.mMinDetail = 9;
        c.mMaxDetail = 9;
    }
}

} // namespace

// 0xbd0820 (__thiscall, ret 8): the component's switches.
DIFF_TEST(EffectsParser_ParseComponent, 0xbd0820)
{
    Allocators allocators;
    using Fn = void(__fastcall *)(cTSEffectsParser *, void *, cIArguments *, EffectComponent *);
    const Fn orig = ctx.Original<Fn>(0xbd0820);
    Counters counters;
    for (uint32_t seed = 1; seed <= 3000; ++seed) {
        Compare(ctx, "ParseComponent", seed, counters, SetupState, [&](int side, std::mt19937 &g, Parser &parser, std::string &detail) {
            EffectComponent c;
            SetupComponent(g, c);
            const std::string text = RandomComponentText(g);
            cArguments args;
            args.Parse(text.c_str(), 0, g() & 1);
            const cptest::Outcome o = cptest::RunGuarded([&] {
                if (side == 0) orig(parser.p, nullptr, &args, &c);
                else parser.p->ParseComponent(&args, c);
            });
            detail = Dump(c) + "\n" + DumpArgs(&args) + "\n" + DumpParser(parser.p);
            return o;
        });
    }
    if (counters.threw == 0 || counters.threw * 10 > counters.ran * 7) ctx.Fail("ParseComponent: %u of %u cases threw", counters.threw, counters.ran);
}

// 0xbcd940 (__thiscall, ret 0x10): a group component by description name.
DIFF_TEST(EffectsParser_AddGroupEffect, 0xbcd940)
{
    Allocators allocators;
    using Fn = void(__fastcall *)(cTSEffectsParser *, void *, cIArguments *, const char *, int32_t, uint32_t);
    const Fn orig = ctx.Original<Fn>(0xbcd940);
    Counters counters;
    static const char *const kNames[] = {"fire", "Water", "", "a-very-long-description-name-over-sixteen"};
    for (uint32_t seed = 1; seed <= 1500; ++seed) {
        Compare(ctx, "AddGroupEffect", seed, counters, SetupState, [&](int side, std::mt19937 &g, Parser &parser, std::string &detail) {
            const std::string text = RandomComponentText(g);
            cArguments args;
            args.Parse(text.c_str(), 0, 0);
            const char *name = kNames[g() % 4];
            const int32_t kind = static_cast<int32_t>(g() % 16) - 1;
            const bool ignoreLength = g() & 1;
            const cptest::Outcome o = cptest::RunGuarded([&] {
                if (side == 0) orig(parser.p, nullptr, &args, name, kind, ignoreLength);
                else parser.p->AddGroupEffect(&args, name, kind, ignoreLength);
            });
            detail = DumpArgs(&args) + "\n" + DumpParser(parser.p);
            return o;
        });
    }
    if (counters.threw == 0 || counters.threw * 10 > counters.ran * 7) ctx.Fail("AddGroupEffect: %u of %u cases threw", counters.threw, counters.ran);
}

// 0xbcd810 (__thiscall, ret 0xc): a group component by description object.
DIFF_TEST(EffectsParser_AddGroupObject, 0xbcd810)
{
    Allocators allocators;
    using Fn = void(__fastcall *)(cTSEffectsParser *, void *, cIArguments *, cITSComponentDescription *, uint32_t);
    const Fn orig = ctx.Original<Fn>(0xbcd810);
    Counters counters;
    for (uint32_t seed = 1; seed <= 1500; ++seed) {
        Compare(ctx, "AddGroupObject", seed, counters, SetupState, [&](int side, std::mt19937 &g, Parser &parser, std::string &detail) {
            const std::string text = RandomComponentText(g);
            cArguments args;
            args.Parse(text.c_str(), 0, 0);
            FakeDescription desc;
            desc.type = static_cast<int32_t>(g() % 16);
            const bool ignoreLength = g() & 1;
            const cptest::Outcome o = cptest::RunGuarded([&] {
                if (side == 0) orig(parser.p, nullptr, &args, &desc, ignoreLength);
                else parser.p->AddGroupObject(&args, &desc, ignoreLength);
            });
            detail = DumpArgs(&args) + "\n" + DumpParser(parser.p);
            return o;
        });
    }
    if (counters.threw == 0 || counters.threw * 10 > counters.ran * 7) ctx.Fail("AddGroupObject: %u of %u cases threw", counters.threw, counters.ran);
}

// 0xbccd70 (__thiscall): the component's default state.
DIFF_TEST(EffectsComponent_Construct, 0xbccd70)
{
    Allocators allocators;
    using Fn = EffectComponent *(__fastcall *)(void *, void *);
    const Fn orig = ctx.Original<Fn>(0xbccd70);
    for (uint32_t seed = 1; seed <= 50; ++seed) {
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 g(seed);
            alignas(8) uint8_t memory[sizeof(EffectComponent)];
            Junk(g, memory, sizeof(memory));
            EffectComponent *c = side == 0 ? orig(memory, nullptr) : ::new (memory) EffectComponent();
            got[side] = (c == reinterpret_cast<EffectComponent *>(memory) ? "same " : "other ") + Dump(*c);
            c->~EffectComponent();
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("construct seed %u:\n  orig: %s\n  ours: %s", seed, got[0].c_str(), got[1].c_str());
    }
}

// 0xbd1a50 (__cdecl): a curve from the positional arguments or -sin.
DIFF_TEST(EffectsParser_ParseEffectCurve, 0xbd1a50)
{
    Allocators allocators;
    using Fn = void(__cdecl *)(cTSEffectCurve *, cIArguments *, cp::cIBaseParser *, uint32_t);
    const Fn orig = ctx.Original<Fn>(0xbd1a50);
    Counters counters;
    for (uint32_t seed = 1; seed <= 2500; ++seed) {
        Compare(ctx, "ParseEffectCurve", seed, counters, SetupState, [&](int side, std::mt19937 &g, Parser &parser, std::string &detail) {
            std::string text;
            const unsigned n = g() % 7;
            const bool sin = g() % 3 == 0;
            if (sin) text += " -sin";
            for (unsigned i = 0; i < n; ++i) text += " " + PICK(g, kNumbers);
            if (g() % 10 == 0) text += " -other 1";
            cArguments args;
            args.Parse(text.c_str(), 0, 0);
            const uint32_t least = g() % 4;
            cTSEffectCurve curve;
            if (g() & 1) curve.SetKind(cTSEffectCurve::kWave);
            cp::cIBaseParser *face = parser.p;
            const cptest::Outcome o = cptest::RunGuarded([&] {
                if (side == 0) orig(&curve, &args, face, least);
                else ParseEffectCurve(&curve, &args, face, least);
            });
            detail = "curve " + Hex(curve.mKind) + " " + std::to_string(curve.mValues.size()) + ":";
            for (float v : curve.mValues) {
                uint32_t bits;
                std::memcpy(&bits, &v, 4);
                detail += " " + Hex(bits);
            }
            detail += "\n" + DumpArgs(&args);
            return o;
        });
    }
    if (counters.threw == 0 || counters.threw * 10 > counters.ran * 7) ctx.Fail("ParseEffectCurve: %u of %u cases threw", counters.threw, counters.ran);
}
