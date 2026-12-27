// Differential test for the lot imposter's materials (lane 261112d, scenegraph row LT2b2c2;
// src/sg/cLotImposterManagerSetup.cpp, BuildMaterials 0x364170).
//
// LotImposterSetup_Materials: the manager image is junk but for m068 (prior materials, a drawn spare capacity), m074
// (prior handles, a drawn spare capacity), m080 (the lot's name: a test vtable no slot of which may be called; short,
// 15 / 16 characters, long), the atlases' vector words (only its size is read: 0..4 atlases of 32 bytes) and m170's
// two flags (any byte). Stood in on both sides: 0x400fb0 (a greenhouse kind's name: logs the kind, gives
// a drawn name), 0x7df930 (the tint test: an answer with junk upper bytes) and 0xb51c40 (the slice creator: logs the
// creator and the vector, adds 0..2 fakes). The director framework's Create hands out definition fakes (logging the
// out cell and the live heap blocks); their SetMaterialName / SetMaterialType / SetProperty log the texts. The material
// manager (the 0x10f8fcc cache) answers FindOrLoad (logging the text), GetInfo (the material a source fake whose Clone
// answers a clone fake), AddMaterial (drawn indices, -1 among them) and the handles' counting slots 20 / 21.
// Mutations at chosen calls change the atlas count, m080's text, or swap the cached manager for a second one (the
// original asks for it once). Compared: the ordered log, m068's and m074's sizes, capacities and contents, the rest of
// the manager's words, every fake's count, the live heap blocks.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "hook/hooks.h"
#include "rz/cRZString.h"
#include "sg/RoofFaces.h"
#include "sg/cLotImposterManager.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "world/WorldLotQueries.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace lotimpmat_test {

using namespace svcfx;
using Mgr = nTSSG::cLotImposterManager;
using Handle = nGZSceneGraph::ShapeMaterialHandle;
using Materials = std::vector<fx::CountedRef<cIGZUnknown>>;
using Handles = std::vector<Handle>;

void PutW(void *o, uint32_t off, uint32_t v) { std::memcpy(static_cast<uint8_t *>(o) + off, &v, 4); }
uint32_t W(const void *o, uint32_t off)
{
    uint32_t v;
    std::memcpy(&v, static_cast<const uint8_t *>(o) + off, 4);
    return v;
}
uint32_t Live() { return uint32_t(normwords::gHeapLive); }

const char *const kTexts[] = {"", "lot", "Lot_0123456789abcdefg", "N001_Lot7", "0123456789abcde", "0123456789abcdef"};
constexpr unsigned kTextCount = 6;
const char *const kNames[] = {"greenhouse_glass", "gh", "", "greenhouse_frame_material_long", "0123456789abcde"};
constexpr unsigned kNameCount = 5;

void LogText(const char *text)
{
    const uint32_t size = uint32_t(std::strlen(text));
    Ev(size);
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < size; ++i) h = (h ^ uint8_t(text[i])) * 16777619u;
    Ev(h);
}

enum : unsigned {
    fDirector = 0, fManager, fManager2,
    fDef0, fSrc0 = fDef0 + 6, fClone0 = fSrc0 + 3, fSlice0 = fClone0 + 3, fOld0 = fSlice0 + 2, fEnd = fOld0 + 2,
};
static_assert(fEnd <= kFakes, "fakes");
constexpr uint32_t kMgrTag = 0x7a000000;
constexpr uint32_t kCacheCell = 0x10f8fcc;
constexpr unsigned kMaxAtlases = 4;

struct Mutation {
    uint32_t at, kind, a, b;
};
struct Script {
    unsigned name;
    uint8_t canvas, lightMap;
    uint32_t tint;
    unsigned atlases;
    unsigned oldMaterials, materialSpare, oldHandles, handleSpare;
    int32_t oldIndex[3];
    unsigned slices;
    unsigned greenNames[6];
    uint32_t findAnswer[6];
    unsigned source[3];
    int32_t addAnswer[16];
    Mutation m[3];
};
Script gS;
uint32_t gTick, gCreates, gAdds, gFinds, gNameCalls;
alignas(16) uint8_t gMgr[Mgr::kSize];
alignas(16) uint8_t gAtlases[32 * (kMaxAtlases + 1)];
void *gNameVT[34];
void *gCache; // the 0x10f8fcc cell

void __fastcall NameBadSlot(void *, void *)
{
    std::fprintf(stderr, "materials test: an unexpected string slot\n");
    std::abort();
}
cRZString *Name() { return reinterpret_cast<cRZString *>(gMgr + 0x80); }
Materials &Mats() { return *reinterpret_cast<Materials *>(gMgr + 0x68); }
Handles &Hands() { return *reinterpret_cast<Handles *>(gMgr + 0x74); }
void SetAtlases(unsigned n)
{
    PutW(gMgr, 0x154, P(gAtlases)), PutW(gMgr, 0x158, P(gAtlases + 32 * n)), PutW(gMgr, 0x15c, P(gAtlases + 32 * n));
}

void Mutate(const Mutation &m)
{
    switch (m.kind) {
    case 1: SetAtlases(m.a % (kMaxAtlases + 1)); break;
    case 2: Name()->mString.assign(kTexts[m.a % kTextCount]); break;
    case 3: *static_cast<void **>(gCache) = &F(fManager2); break;
    default: break;
    }
}
void Tick()
{
    ++gTick;
    for (const Mutation &m : gS.m)
        if (m.kind && m.at == gTick) {
            difftest::NotCounted bookkeeping;
            Ev(0x3070), Ev(m.kind);
            Mutate(m);
        }
    if (gTick > 1000) {
        std::fprintf(stderr, "materials test: the loops do not end\n");
        std::abort();
    }
}

// ---- stand-ins over the callees not ours yet ----

const char *__cdecl StandGreenhouseName(int32_t kind)
{
    Ev(0x0fb0), Ev(uint32_t(kind)), Ev(Live());
    const char *name = kNames[gS.greenNames[gNameCalls++ % 6] % kNameCount];
    Tick();
    return name;
}
uint32_t __cdecl StandTint()
{
    Ev(0xf930);
    Tick();
    return gS.tint;
}
void __fastcall StandSliceMaterials(void *creator, void *, Materials *materials)
{
    Ev(0x1c40), Ev(Norm(P(creator))), Ev(Norm(P(materials))), Ev(uint32_t(materials->size())), Ev(Live());
    for (unsigned i = 0; i < gS.slices; ++i) materials->emplace_back(reinterpret_cast<cIGZUnknown *>(&F(fSlice0 + i)));
    Tick();
}

// ---- the fakes' slots ----

uint32_t DirectorCreate(Obj *, uint32_t *args)
{
    auto *out = reinterpret_cast<uint32_t *>(args[2]);
    Ev(Norm(*out)), Ev(Live());
    if (gCreates >= 6) {
        std::fprintf(stderr, "materials test: too many definitions made\n");
        std::abort();
    }
    *out = P(&F(fDef0 + gCreates++));
    ++F(fDef0 + gCreates - 1).refs;
    Tick();
    return 1;
}
uint32_t OneText(Obj *, uint32_t *args)
{
    LogText(reinterpret_cast<const char *>(args[0]));
    Ev(Live());
    Tick();
    return 0x10;
}
uint32_t TwoTexts(Obj *, uint32_t *args)
{
    LogText(reinterpret_cast<const char *>(args[0]));
    LogText(reinterpret_cast<const char *>(args[1]));
    Tick();
    return 0x13;
}
uint32_t FindOrLoad(Obj *, uint32_t *args)
{
    LogText(reinterpret_cast<const char *>(args[0]));
    const uint32_t answer = gS.findAnswer[gFinds++ % 6];
    Tick();
    return answer;
}
// GetInfo(hidden result, index): the material a source fake, the other words drawn from the index.
uint32_t GetInfo(Obj *, uint32_t *args)
{
    const uint32_t index = args[1];
    Ev(index);
    auto *info = reinterpret_cast<nGZSceneGraph::MaterialInfo *>(uintptr_t(args[0]));
    info->name = std::bit_cast<const char *>(index * 2654435761u);
    info->material = &F(fSrc0 + gS.source[index % 3] % 3);
    info->parsed = nullptr;
    info->references = int32_t(index & 7);
    info->variants = index >> 3;
    Tick();
    return args[0];
}
uint32_t AddMaterial(Obj *, uint32_t *)
{
    const int32_t answer = gS.addAnswer[gAdds++ % 16];
    Tick();
    return uint32_t(answer);
}
uint32_t Counted(Obj *, uint32_t *)
{
    Tick();
    return 0x20;
}

void BuildFakes()
{
    F(fDirector).Set(3, "ddx", 0, &DirectorCreate);
    for (unsigned k = 0; k < 6; ++k) {
        F(fDef0 + k).Set(10, "x", 0, &OneText);
        F(fDef0 + k).Set(12, "x", 0, &OneText);
        F(fDef0 + k).Set(13, "xx", 0, &TwoTexts);
    }
    for (unsigned k = 0; k < 3; ++k) {
        F(fSrc0 + k).Set(7, "", &F(fClone0 + k));
        F(fClone0 + k).Set(10, "x", 0, &OneText);
    }
    for (unsigned m : {unsigned(fManager), unsigned(fManager2)}) {
        F(m).Set(19, "x", 0, &FindOrLoad);
        F(m).Set(20, "d", 0, &Counted);
        F(m).Set(21, "d", 0, &Counted);
        F(m).Set(23, "pd", 0, &AddMaterial);
        F(m).Set(33, "xd", 0, &GetInfo);
    }
}

// The manager's fields this function reads or writes, built on the junk image (outside the counted heap).
void BuildManager(const Script &s)
{
    difftest::NotCounted bookkeeping;
    std::memset(gMgr, 0xc5, sizeof(gMgr));
    auto *mats = std::construct_at(&Mats());
    mats->reserve(s.oldMaterials + s.materialSpare);
    for (unsigned i = 0; i < s.oldMaterials; ++i) mats->emplace_back(reinterpret_cast<cIGZUnknown *>(&F(fOld0 + i % 2)));
    auto *hands = std::construct_at(&Hands());
    hands->reserve(s.oldHandles + s.handleSpare);
    hands->resize(s.oldHandles);
    for (unsigned i = 0; i < s.oldHandles; ++i) (*hands)[i].mIndex = s.oldIndex[i];
    Name()->mVTable = gNameVT;
    std::construct_at(&Name()->mString, kTexts[s.name]);
    Name()->mRefCount = 0x31;
    SetAtlases(s.atlases);
    gMgr[0x171] = s.canvas, gMgr[0x172] = s.lightMap;
}
// After the capture: the vectors emptied without the handles' counting (their fakes' counts are already logged).
void TearDownManager()
{
    difftest::NotCounted bookkeeping;
    for (Handle &h : Hands()) h.mIndex = -1;
    std::destroy_at(&Hands());
    std::destroy_at(&Mats());
    std::destroy_at(&Name()->mString);
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

} // namespace lotimpmat_test

using namespace lotimpmat_test;

DIFF_TEST(LotImposterSetup_Materials, 0x364170)
{
    AllocatorScope allocator;
    Globals globals;
    globals.Set(kCacheCell, &F(fManager));
    gCache = ctx.image.At<void *>(kCacheCell);
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn greenhouse(0x400fb0, &nTSSG::GreenhousePreviewMaterialName, &StandGreenhouseName);
    shape::StandIn tint(0x7df930, &worldlot::HasLotArchitecture, &StandTint);
    shape::StandIn slices(0xb51c40, &::cTSSliceImposterCreator::AddMaterials, &StandSliceMaterials);
    gFrameworkIndex = fDirector;
    for (void *&s : gNameVT) s = reinterpret_cast<void *>(&NameBadSlot);

    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x364170), ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::BuildMaterials>());

    static const uint32_t kYes[] = {1, 0xffffff01, 0x5a5a5a02, 0x80}, kNo[] = {0, 0x100, 0xffffff00};
    static const uint8_t kFlags[] = {0, 1, 0x80, 0xff};
    int walls = 0, grown = 0, prior = 0, priorHandles = 0, mutated = 0, swapped = 0, none = 0, longNames = 0, tints = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x364170u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        Script s{};
        s.name = draw(kTextCount);
        s.canvas = kFlags[draw(4)], s.lightMap = kFlags[draw(4)];
        s.tint = draw(2) ? kYes[draw(4)] : kNo[draw(3)];
        s.atlases = draw(kMaxAtlases + 1);
        s.oldMaterials = draw(3), s.materialSpare = draw(3) ? 0 : draw(12);
        s.oldHandles = draw(4), s.handleSpare = draw(3) ? 0 : draw(14);
        for (int32_t &i : s.oldIndex) i = draw(4) ? int32_t(draw(50)) : -1;
        s.slices = draw(3);
        for (unsigned &n : s.greenNames) n = draw(kNameCount);
        for (uint32_t &a : s.findAnswer) a = draw(5) ? draw(40) : 0xffffffffu;
        for (unsigned &k : s.source) k = draw(3);
        for (int32_t &a : s.addAnswer) a = draw(6) ? int32_t(draw(200)) : -1;
        for (Mutation &m : s.m)
            if (draw(2)) m = {1 + draw(60), 1 + draw(3), gen(), 0};

        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gS = s;
            ResetAll();
            gTick = 0, gCreates = 0, gAdds = 0, gFinds = 0, gNameCalls = 0;
            *static_cast<void **>(gCache) = &F(fManager);
            BuildFakes();
            BuildManager(s);
            AddRange(gMgr, sizeof(gMgr), kMgrTag);
            {
                difftest::AllocationCounter counter;
                (side ? ours : original)(gMgr);
                blocks[side] = counter.Blocks();
            }
            difftest::NotCounted bookkeeping;
            Blob &b = outcome[side];
            b = gEv;
            gEv.clear();
            b.push_back(0xeeee), b.push_back(gTick), b.push_back(Live()), b.push_back(gCreates), b.push_back(gAdds);
            b.push_back(Norm(P(*static_cast<void **>(gCache))));
            b.push_back(uint32_t(Mats().size())), b.push_back(uint32_t(Mats().capacity()));
            for (const auto &m : Mats()) b.push_back(Norm(P(m.Get())));
            b.push_back(uint32_t(Hands().size())), b.push_back(uint32_t(Hands().capacity()));
            for (const Handle &h : Hands()) b.push_back(uint32_t(h.mIndex));
            b.push_back(Name()->mVTable == gNameVT), b.push_back(Name()->mRefCount);
            gEv.clear();
            LogText(Name()->mString.c_str());
            b.insert(b.end(), gEv.begin(), gEv.end());
            gEv.clear();
            for (uint32_t off = 0; off < Mgr::kSize; off += 4)
                if ((off < 0x68 || off >= 0x80) && (off < 0x84 || off >= 0x9c)) b.push_back(W(gMgr, off));
            CaptureFakes(b);
            TearDownManager();
            if (side) {
                walls += s.atlases > 0, prior += s.oldMaterials > 0, priorHandles += s.oldHandles > 0;
                for (size_t k = 0; k < b.size(); ++k) mutated += b[k] == 0x3070;
                swapped += P(*static_cast<void **>(gCache)) == P(&F(fManager2));
                none += s.atlases == 0 && s.slices == 0;
                longNames += std::strlen(kTexts[s.name]) > 15;
                tints += (s.tint & 0xff) != 0 && (s.tint >> 8) != 0;
                grown += s.materialSpare == 0 && s.handleSpare == 0;
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "materials", seed)) break;
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
    if (walls < 2000 || prior < 1500 || priorHandles < 1800 || mutated < 1500 || swapped < 400 || none < 150 ||
        longNames < 900 || tints < 200 || grown < 900)
        ctx.Fail("coverage: walls %d, prior materials %d, prior handles %d, mutated %d, manager swapped %d, no walls or "
                 "slices %d, long names %d, junk tints %d, grown %d",
                 walls, prior, priorHandles, mutated, swapped, none, longNames, tints, grown);
}
