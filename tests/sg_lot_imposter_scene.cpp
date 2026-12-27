// Differential test for the lot imposter manager's slot 7, the lot's imposter scene loaded (lane 261112d, scenegraph row
// LT2b2c2; src/sg/cLotImposterManagerSetup.cpp, LoadImposterScene 0x364f40).
//
// LotImposterSetup_Scene: its callees stood in on both sides: OpenLotResource 0x368e20 (logs both strings it is given:
// the vtable, count, text, whether on the heap; writes the group and sometimes the opened resource, also on a no; its
// answer has junk upper bytes), the resource manager 0x20deb5 (slot 5 logs the list key and may write the list on a
// no; slot 3 logs the parsed key and the out cell, may write the scene on a no, and answers junk bytes that are the
// result), the list's keys (slot 7), LoadImposterResources 0xb40560 (logs the keys and the out cell; may write the
// scene), ResolveResourceName 0xae7340 (logs the string it fills and its arguments; writes a short or long name),
// ParseKey 0xae6e60 (logs the zeroed key and the text; writes a hash), cDesignModeNode::Set 0x3f7e90 (logs the object
// and the node's state, may set the node, counted, and modes) and ApplyDesignModesToTree 0x3f8990. The scene's slot 44
// probes each filter through its own slot 0 on a probe node (IsKindOf / GetTag answers drawn; the iid word logged) and
// hands out cursor / begin / end fakes over a cycle of positions (IsEqual answers junk upper bytes); the first range's
// nodes answer QueryInterface (written or not on a no) with shape reference faces that log AddLayer's text. Mutations
// at chosen calls move the ends or cursors, change answers and retarget the out cell to another scene. Compared: the
// ordered log, the answer byte, the out cell, every fake's count and position, the live heap blocks.
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "hook/hooks.h"
#include "rz/ServiceGetters.h" // GetCachedPersistResourceManager
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/cLotImposter.h"
#include "sg/cLotImposterDesignModes.h"
#include "sg/cLotImposterManager.h"
#include "sg/cTextureManager.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <random>
#include <string>

namespace lotimpscene_test {

using namespace svcfx;
using Mgr = nTSSG::cLotImposterManager;
using nTSSG::cDesignModeNode;
using nTSSG::ImposterKey;
using nTSSG::ImposterKeyRange;

uint32_t Live() { return uint32_t(normwords::gHeapLive); }

const char *const kTexts[] = {"", "lot", "Lot_0123456789abcdefg", "N001_Lot7", "0123456789abcde", "0123456789abcdef"};
constexpr unsigned kTextCount = 6;

void LogText(const char *text, uint32_t size)
{
    Ev(size);
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < size; ++i) h = (h ^ uint8_t(text[i])) * 16777619u;
    Ev(h);
}
const void *gStringVT;
void LogString(const void *p)
{
    const auto *s = static_cast<const cRZString *>(p);
    Ev(0x57a1), Ev(vtpair::IsTable(s->mVTable, 0xd9b470)), Ev(s->mRefCount);
    LogText(s->mString.data(), uint32_t(s->mString.size()));
    Ev(s->mString.capacity() > 15);
}

enum : unsigned {
    fRes = 0, fOpened, fList, fScene, fProbe,
    fC1, fB1, fE1, fC2, fB2, fE2,
    fNode0, fRef0 = fNode0 + 4, fObj0 = fRef0 + 4, fModel = fObj0 + 4,
};
static_assert(fModel < kFakes, "fakes");
constexpr uint32_t kPositions = 6;
constexpr uint32_t kMgrTag = 0x7a000000, kOutTag = 0x7b000000, kKeysTag = 0x7c000000;

struct Mutation {
    uint32_t at, kind, a, b;
};
struct Script {
    unsigned name, text;
    uint32_t openAnswer;
    bool openWrites;
    uint32_t group;
    uint32_t listAnswer;
    bool listWrites;
    uint32_t keyCount;
    bool loadAnswer, loadWrites;
    unsigned resolveKind;
    uint32_t getAnswer;
    bool getWrites;
    uint32_t outBefore; // 0: null, 1: the scene, 2: the list fake
    uint32_t at[2][3];  // cursor / begin / end positions per range
    uint32_t atJunk;
    uint32_t qiAnswer[4];
    bool qiWrites[4];
    uint32_t kindOf, tag;
    uint32_t setAnswer[8];
    bool setNode[8];
    unsigned setModes[8];
    Mutation m[3];
};
Script gS;
uint32_t gTick, gRangeCalls, gSetCalls, gHeapPairs;
alignas(16) uint8_t gMgr[Mgr::kSize];
uint32_t gOutCell;
ImposterKey gKeys[6];
ImposterKeyRange gKeyRange;

void Mutate(const Mutation &m);
void Tick()
{
    ++gTick;
    for (const Mutation &m : gS.m)
        if (m.kind && m.at == gTick) {
            difftest::NotCounted bookkeeping;
            Ev(0x3070), Ev(m.kind);
            Mutate(m);
        }
    if (gTick > 3000) {
        std::fprintf(stderr, "scene test: the loops do not end\n");
        std::abort();
    }
}

uint32_t &Pos(Obj *o) { return o->value[0]; }

// ---- stand-ins over the callees ----

uint32_t __stdcall StandOpen(void *name, void *text, uint32_t *group, void **out)
{
    Ev(0x8e20), Ev(Norm(P(out)));
    LogString(name), LogString(text);
    Ev(Live());
    { // which of two heap texts was allocated first (the text's string is made before the name's)
        const auto *n = normwords::HeapAt(uintptr_t(static_cast<const cRZString *>(name)->mString.data()));
        const auto *t = normwords::HeapAt(uintptr_t(static_cast<const cRZString *>(text)->mString.data()));
        Ev(0x0a11), Ev(n && t ? 1 + (n->ordinal > t->ordinal) : 0);
        gHeapPairs += n && t;
    }
    *group = gS.group;
    if (gS.openWrites) *out = &F(fOpened), ++F(fOpened).refs;
    Tick();
    return gS.openAnswer;
}
void *__cdecl StandResources()
{
    Ev(0xdeb5);
    Tick();
    return &F(fRes);
}
bool __cdecl StandLoad(const ImposterKeyRange *keys, void **out)
{
    Ev(0x0560), Ev(keys == &gKeyRange), Ev(uint32_t(keys->mEnd - keys->mBegin)), Ev(Norm(P(out))), Ev(Norm(P(*out)));
    if (gS.loadWrites) *out = &F(fScene), ++F(fScene).refs;
    Tick();
    return gS.loadAnswer;
}
bool __cdecl StandResolve(cIGZString *out, const char *text, uint32_t group, const char *groupName)
{
    Ev(0x7340), Ev(group), Ev(P(groupName));
    LogText(text, uint32_t(std::strlen(text)));
    auto *s = reinterpret_cast<cRZString *>(out);
    LogString(s);
    static const char *const kNames[] = {"x", "imposter_cres_0123456789", "#0x1234!imposter_cres", ""};
    s->mString.assign(kNames[gS.resolveKind % 4]);
    Ev(Live());
    Tick();
    return true;
}
bool __cdecl StandParse(StringKeyParser::Result *out, const char *key, uint32_t preset, const char *ext)
{
    Ev(0x6e60), Ev(preset), Ev(P(ext)), Ev(out->value), Ev(out->id), Ev(out->hash24), Ev(out->crc32);
    LogText(key, uint32_t(std::strlen(key)));
    uint32_t h = 2166136261u;
    for (const char *p = key; *p; ++p) h = (h ^ uint8_t(*p)) * 16777619u;
    *out = {preset ^ 0x80000000u, h, h >> 3, h ^ 0x5a5a5a5a};
    Tick();
    return true;
}
bool __fastcall StandSet(cDesignModeNode *self, void *, void *object)
{
    const unsigned call = gSetCalls++ % 8;
    Ev(0x7e90), Ev(Norm(P(object))), Ev(Norm(P(self->mNode.mNode))), Ev(uint32_t(self->mModes.mModes.size()));
    Ev(uint32_t(self->mModes.mName.mString.size())), Ev(Live());
    if (gS.setNode[call]) {
        self->mNode.mNode = reinterpret_cast<nGZSceneGraph::cIResourceNode *>(&F(fModel));
        ++F(fModel).refs;
    }
    static const char *const kModeKeys[] = {"subset_a", "Subset_B_with_a_long_name", "c"};
    for (unsigned i = 0; i < gS.setModes[call]; ++i) self->mModes.AddDesignMode(kModeKeys[i], "material_0123456789");
    Tick();
    return (gS.setAnswer[call] & 0xff) != 0;
}
void __fastcall StandTree(cDesignModeNode *self, void *)
{
    Ev(0x8990), Ev(Norm(P(self->mNode.mNode))), Ev(uint32_t(self->mModes.mModes.size())), Ev(Live());
    Tick();
}

// ---- the fakes' slots ----

uint32_t ListGet(Obj *, uint32_t *args)
{
    const auto *k = reinterpret_cast<const uint32_t *>(args[0]);
    for (int i = 0; i < 4; ++i) Ev(k[i]);
    auto *out = reinterpret_cast<uint32_t *>(args[2]);
    Ev(Norm(*out));
    if ((gS.listAnswer & 0xff) || gS.listWrites) *out = P(&F(fList)), ++F(fList).refs;
    Tick();
    return gS.listAnswer;
}
uint32_t SceneGet(Obj *, uint32_t *args)
{
    const auto *k = reinterpret_cast<const uint32_t *>(args[0]);
    for (int i = 0; i < 4; ++i) Ev(k[i]);
    auto *out = reinterpret_cast<uint32_t *>(args[2]);
    Ev(Norm(*out));
    if ((gS.getAnswer & 0xff) || gS.getWrites) *out = P(&F(fScene)), ++F(fScene).refs;
    Tick();
    return gS.getAnswer;
}
uint32_t KeysOf(Obj *, uint32_t *)
{
    Tick();
    return P(&gKeyRange);
}

// The range's filter probed through its own slot 0 on the probe node, then {cursor, begin, end} written.
uint32_t ChildRange(Obj *, uint32_t *args)
{
    const unsigned r = gRangeCalls++ % 2;
    void *const filter = reinterpret_cast<void *>(uintptr_t(args[2]));
    using Fn = uint32_t(__thiscall *)(void *, void *);
    const uint32_t included = reinterpret_cast<Fn>((*static_cast<void ***>(filter))[0])(filter, &F(fProbe)) & 0xff;
    Ev(0x4400), Ev(included), Ev(r == 0 ? static_cast<const uint32_t *>(filter)[1] : 0u);
    auto *range = reinterpret_cast<uint32_t *>(args[0]);
    const unsigned base = r ? fC2 : fC1;
    for (unsigned k = 0; k < 3; ++k) range[k] = P(&F(base + k)), ++F(base + k).refs;
    Tick();
    return args[0];
}
unsigned RangeOf(const Obj *o) { return (o->id - 200) >= fC2 ? 1 : 0; }
uint32_t IterAt(Obj *self, uint32_t *args)
{
    auto *other = reinterpret_cast<Obj *>(uintptr_t(args[0]));
    const bool at = Pos(self) == Pos(other);
    Tick();
    return (gS.atJunk & ~0xffu) | uint32_t(at);
}
uint32_t IterGet(Obj *self, uint32_t *)
{
    Tick();
    return P(&F((RangeOf(self) ? fObj0 : fNode0) + Pos(self) % 4));
}
uint32_t IterNext(Obj *self, uint32_t *)
{
    Pos(self) = (Pos(self) + 1) % kPositions;
    Tick();
    return 0x6e;
}
// A node's QueryInterface(iid, &face): the out cell as it was, then the shape reference face (counted) when written.
uint32_t NodeQuery(Obj *self, uint32_t *args)
{
    const unsigned k = self->id - 200 - fNode0;
    auto *out = reinterpret_cast<uint32_t *>(args[1]);
    Ev(Norm(*out));
    if ((gS.qiAnswer[k] & 0xff) || gS.qiWrites[k]) *out = P(&F(fRef0 + k)), ++F(fRef0 + k).refs;
    Tick();
    return gS.qiAnswer[k];
}
uint32_t AddLayer(Obj *, uint32_t *args)
{
    const char *text = reinterpret_cast<const char *>(args[0]);
    LogText(text, uint32_t(std::strlen(text)));
    Tick();
    return 0x77;
}

void Mutate(const Mutation &m)
{
    switch (m.kind) {
    case 1: Pos(&F(fE1)) = m.a % kPositions; break;
    case 2: Pos(&F(fE2)) = m.a % kPositions; break;
    case 3: gS.qiAnswer[m.a % 4] = m.b; break;
    case 4: gS.setAnswer[m.a % 8] = m.b; break;
    case 5: gOutCell = P(&F(fList)); break; // the scene the second range is asked of re-read
    case 6: Pos(&F(m.a % 2 ? fC2 : fC1)) = m.b % kPositions; break;
    default: break;
    }
}

void SetIterator(unsigned f, uint32_t at)
{
    Pos(&F(f)) = at;
    F(f).Values("d");
    F(f).Set(4, "p", 0, &IterAt);
    F(f).Set(5, "", 0, &IterGet);
    F(f).Set(6, "", 0, &IterNext);
}

void Build()
{
    F(fRes).Set(5, "xdpdd", 0, &ListGet);
    F(fRes).Set(3, "xdpdd", 0, &SceneGet);
    F(fList).Set(7, "", 0, &KeysOf);
    F(fScene).Set(44, "pdx", 0, &ChildRange);
    F(fList).Set(44, "pdx", 0, &ChildRange);
    F(fProbe).Set(25, "d", gS.kindOf);
    F(fProbe).Set(26, "", gS.tag);
    for (unsigned r = 0; r < 2; ++r)
        for (unsigned k = 0; k < 3; ++k) SetIterator((r ? fC2 : fC1) + k, gS.at[r][k]);
    for (unsigned k = 0; k < 4; ++k) {
        F(fNode0 + k).Set(0, "dp", 0, &NodeQuery);
        F(fRef0 + k).Set(77, "x", 0, &AddLayer);
    }
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

} // namespace lotimpscene_test

using namespace lotimpscene_test;

DIFF_TEST(LotImposterSetup_Scene, 0x364f40)
{
    AllocatorScope allocator;
    Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn resources(0x20deb5, &GetCachedPersistResourceManager, &StandResources);
    shape::StandIn open(0x368e20, &Mgr::OpenLotResource, &StandOpen);
    shape::StandIn load(0xb40560, &nTSSG::LoadImposterResources, &StandLoad);
    shape::StandIn resolve(0xae7340, &nGZSceneGraph::ResolveResourceName, &StandResolve);
    shape::StandIn parse(0xae6e60, &StringKeyParser::ParseKey, &StandParse);
    shape::StandIn set(0x3f7e90, &cDesignModeNode::Set, &StandSet);
    shape::StandIn tree(0x3f8990, &cDesignModeNode::ApplyDesignModesToTree, &StandTree);
    gStringVT = ctx.image.At(0xd9b470);

    using Fn = uint32_t(__thiscall *)(void *, const char *, const char *, void **);
    const Fn original = ctx.Original<Fn>(0x364f40), ours = reinterpret_cast<Fn>(vtpair::OurTable(Mgr::kVTable)[7]);

    static const uint32_t kYes[] = {1, 0xffffff01, 0x5a5a5a02, 0x80}, kNo[] = {0, 0x100, 0xffffff00};
    gHeapPairs = 0;
    int unopened = 0, listed = 0, parsed = 0, shapes = 0, designed = 0, mutated = 0, oddAnswer = 0, longNames = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x364f40u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        auto answer = [&](unsigned yesIn) { return draw(yesIn) ? kYes[draw(4)] : kNo[draw(3)]; };
        Script s{};
        s.name = draw(kTextCount), s.text = draw(kTextCount);
        s.openAnswer = answer(6), s.openWrites = draw(3) != 0, s.group = draw(4) ? gen() : 0x80000000u | draw(16);
        s.listAnswer = answer(2), s.listWrites = draw(4) == 0, s.keyCount = draw(7);
        s.loadAnswer = draw(4) != 0, s.loadWrites = draw(5) != 0;
        s.resolveKind = draw(4);
        s.getAnswer = answer(4), s.getWrites = draw(4) != 0;
        s.outBefore = draw(3);
        for (auto &r : s.at)
            for (uint32_t &p : r) p = draw(kPositions);
        s.atJunk = draw(2) ? 0 : gen();
        for (unsigned k = 0; k < 4; ++k) s.qiAnswer[k] = answer(2), s.qiWrites[k] = draw(3) == 0;
        s.kindOf = answer(2), s.tag = draw(2) ? 0 : 0x40;
        for (unsigned i = 0; i < 8; ++i) s.setAnswer[i] = answer(2), s.setNode[i] = draw(3) != 0, s.setModes[i] = draw(4);
        for (Mutation &m : s.m)
            if (draw(2)) m = {1 + draw(40), 1 + draw(6), gen(), answer(2)};

        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gS = s;
            ResetAll();
            gTick = 0, gRangeCalls = 0, gSetCalls = 0;
            {
                difftest::NotCounted bookkeeping;
                std::memset(gMgr, 0xc5, sizeof(gMgr));
                for (unsigned k = 0; k < 6; ++k) gKeys[k] = {0x49596978u + k, s.group ^ k, 0x486du + k, k};
                gKeyRange = {gKeys, gKeys + s.keyCount};
            }
            Build();
            gOutCell = s.outBefore == 0 ? 0 : s.outBefore == 1 ? P(&F(fScene)) : P(&F(fList));
            AddRange(gMgr, sizeof(gMgr), kMgrTag);
            AddRange(&gOutCell, sizeof(gOutCell), kOutTag);
            AddRange(gKeys, sizeof(gKeys) + 8, kKeysTag);
            uint32_t result;
            {
                difftest::AllocationCounter counter;
                result = (side ? ours : original)(gMgr, kTexts[s.name], kTexts[s.text],
                                                  reinterpret_cast<void **>(&gOutCell));
                blocks[side] = counter.Blocks();
            }
            difftest::NotCounted bookkeeping;
            Blob &b = outcome[side];
            b = gEv;
            gEv.clear();
            b.push_back(0xeeee), b.push_back(result & 0xff), b.push_back(Norm(gOutCell)), b.push_back(gTick);
            b.push_back(Live()), b.push_back(gRangeCalls), b.push_back(gSetCalls);
            for (uint32_t off = 0; off < Mgr::kSize; off += 4) {
                uint32_t w;
                std::memcpy(&w, gMgr + off, 4);
                b.push_back(w);
            }
            CaptureFakes(b);
            if (side) {
                unopened += !(s.openAnswer & 0xff);
                for (size_t k = 0; k + 2 < b.size(); ++k) {
                    if (b[k] == 0x3070) ++mutated;
                    if (b[k] == 0x0560) ++listed;
                    if (b[k] == 0x6e60) ++parsed;
                    if (b[k] == 0x8990) ++designed;
                    if (b[k] == evCall && b[k + 1] >= 200 + fRef0 && b[k + 1] < 204 + fRef0 && b[k + 2] == 77) ++shapes;
                }
                oddAnswer += (result & 0xff) > 1;
                longNames += std::strlen(kTexts[s.name]) > 15 || std::strlen(kTexts[s.text]) > 15;
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "scene", seed)) break;
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
    if (unopened < 300 || listed < 800 || parsed < 800 || shapes < 2000 || designed < 1000 || mutated < 1000 ||
        oddAnswer < 100 || longNames < 1000 || gHeapPairs < 300)
        ctx.Fail("coverage: not opened %d, listed %d, parsed %d, layers %d, designed %d, mutated %d, odd answers %d, long "
                 "names %d, two heap texts %u",
                 unopened, listed, parsed, shapes, designed, mutated, oddAnswer, longNames, gHeapPairs);
}
