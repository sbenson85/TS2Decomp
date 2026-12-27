// Differential test for row LT2b2f of the lot imposter manager (lane 261112e, scenegraph; src/sg/cLotImposterManager.h):
// the generation (0x367800, slot 5, Generate).
//
// The manager is a junk-filled static block (0xc5) with the members the body reads set by hand: its own vtable (a test
// table whose slot 9 logs; the others fail), the world (+0x18: slot 36 the roofs), m038 (+0x38) and m138 (+0x138),
// handed to the slice creator's two originals, m170[0] / m174 / m198[0] (the save, the images, the snapshot) and the
// heights map (+0x1bc, 0 to 3 entries: Generate empties it). Patched on both sides: the scene graph system 0x20defb
// (slot 49 the view: slot 23 its name from a test buffer, 19 / 20 set and refresh; slot 34 the scale part: 18 a float,
// 23; slot 32: 3), the level service 0x20df51 (slot 20), the slice creator's 0xb52300 / 0xb51ed0 (this and argument
// logged); stood in: GetCachedSingletonB (the settings, slots 26-29), CurrentLotName (a scripted name, a scripted
// answer) and every manager step Generate calls (each logs its this, SetImposterName / SaveImposter their text, Snapshot
// its flag and the empty string's words). Every call ticks a counter; at scripted ticks a mutation changes what the body
// may re-read (m170[0], m174, m198[0], m138, m038, the view's name buffer after it was copied). Compared per seed: the
// ordered log, the manager's bytes, the map's size, the fakes' counts and words, the heap blocks left.
#include "sg/RoofFaces.h"
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "hook/hooks.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "sg/cLotImposterManager.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <random>

namespace lotimprender_test {
uint32_t W(const void *o, uint32_t off);
void PutW(void *o, uint32_t off, uint32_t v);
void *__cdecl GameNew(size_t n);
void __cdecl GameDelete(void *p, size_t);
} // namespace lotimprender_test

namespace lotimpgen_test {

using namespace svcfx;
using lotimprender_test::PutW;
using lotimprender_test::W;
using Mgr = nTSSG::cLotImposterManager;
using Heights = std::map<nTSSG::cHeightKey, float, nTSSG::cHeightKeyLess>;

enum : unsigned { fWorld = 0, fRoofs, fSystem, fView, fScale, fPart, fLevels, fSettings };

const char *const kViewNames[] = {"neighbourhoodImposter", "", "neighbourhood", "neighbourhoodImposterX",
                                  "lotView", "a_long_view_name_for_the_lot_camera", "neighbourhoodImposteR"};
const char *const kNames[] = {"", "Lot7", "N001_Lot_Seventeen", "0123456789abcdef_ab"};

struct Mutation {
    unsigned kind; // 0 none; see Mutate
    uint32_t at;
    uint32_t a;
};
struct Script {
    uint8_t m170, m174, m198;
    uint32_t m138, m038;
    unsigned heights;
    unsigned viewName;
    uint32_t walls, level, levels, roofs;
    bool nameOk;
    unsigned name;
    Mutation mut[3];
};
Script gS;
alignas(16) uint8_t gMgr[Mgr::kSize];
void *gMgrVT[10];
char gViewText[64];
uint32_t gTick;
int gSide;
struct Coverage {
    int mutated, generated, saved, written, snapped, renamed;
} gCov;

void Count(int &c)
{
    if (gSide) ++c;
}
void LogText(const char *text)
{
    const uint32_t size = uint32_t(std::strlen(text));
    Ev(size);
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < size; ++i) h = (h ^ uint8_t(text[i])) * 16777619u;
    Ev(h);
}
Heights &MgrHeights() { return *reinterpret_cast<Heights *>(gMgr + 0x1bc); }

void Mutate(const Mutation &m)
{
    Count(gCov.mutated);
    Ev(0x3070), Ev(m.kind);
    switch (m.kind) {
    case 1: gMgr[0x170] ^= 1; break;
    case 2: gMgr[0x174] ^= 1; break;
    case 3: gMgr[0x198] ^= 1; break;
    case 4: PutW(gMgr, 0x138, m.a); break;
    case 5: PutW(gMgr, 0x38, m.a); break;
    case 6: std::strcpy(gViewText, kViewNames[m.a % 7]); break;
    default: break;
    }
}
void Tick()
{
    ++gTick;
    for (const Mutation &m : gS.mut)
        if (m.kind && m.at == gTick) Mutate(m);
}
void Step(uint32_t tag, const void *self)
{
    Tick();
    Ev(tag), Ev(uint32_t(reinterpret_cast<uintptr_t>(self) - reinterpret_cast<uintptr_t>(gMgr)));
}

// ---- the manager's own vtable ----

void __fastcall MgrBadSlot(void *, void *)
{
    Ev(0xbad0);
    std::abort();
}
void __fastcall MgrSlot9(void *self, void *) { Step(0x9009, self); }

// ---- the fakes' slots ----

uint32_t Ret0(Obj *self, uint32_t *) { return Tick(), self->value[0]; }
uint32_t Ret1(Obj *self, uint32_t *) { return Tick(), self->value[1]; }
uint32_t TickOnly(Obj *, uint32_t *) { return Tick(), 0x7a7au; }
uint32_t ViewName(Obj *, uint32_t *) { return Tick(), uint32_t(reinterpret_cast<uintptr_t>(gViewText)); }
uint32_t ViewSetName(Obj *, uint32_t *args)
{
    Tick();
    LogText(reinterpret_cast<const char *>(uintptr_t(args[0])));
    Count(gCov.renamed);
    return 0;
}
uint32_t RoofsSet(Obj *, uint32_t *args)
{
    Tick();
    Ev(args[0] & 0xff); // a byte: the original pushes a word whose upper bytes are stale
    return 0;
}

// ---- the patched callees ----

void *__cdecl StandSystem()
{
    Tick();
    Ev(0x20de);
    return &F(fSystem);
}
void *__cdecl StandLevels()
{
    Tick();
    Ev(0x20df);
    return &F(fLevels);
}
void *__cdecl StandSettings()
{
    Tick();
    Ev(0x20d5);
    return &F(fSettings);
}
void __fastcall StandCreatorSize(void *self, void *, uint32_t value)
{
    Step(0xb523, self);
    Ev(value);
}
void __fastcall StandCreatorTarget(void *self, void *, uint32_t ref)
{
    Step(0xb51e, self);
    Ev(ref);
}
bool __stdcall StandLotName(void *out)
{
    Tick();
    Ev(0x368d);
    static_cast<cRZString *>(out)->mString.assign(kNames[gS.name]);
    return gS.nameOk;
}
void __fastcall StandSetName(void *self, void *, const char *text)
{
    Step(0x36c5, self);
    LogText(text);
}
void __fastcall StandSave(void *self, void *, const char *text)
{
    Step(0x369a, self);
    LogText(text);
    Count(gCov.saved);
}
void __fastcall StandSnapshot(void *self, void *, uint32_t writeFiles, const cRZString *dir)
{
    Step(0x36b3, self);
    Ev(writeFiles & 0xff); // a bool: only its byte is the argument
    Ev(vtpair::IsTable(W(dir, 0), 0xd9b470));
    Ev(W(dir, 0x14)), Ev(W(dir, 0x18)), Ev(W(dir, 0x1c));
    LogText(dir->ToChar());
    Count(gCov.snapped);
}
void __fastcall StandWriteImages(void *self, void *)
{
    Step(0x3669, self);
    Count(gCov.written);
}
template <uint32_t Tag> void __fastcall StandStep(void *self, void *) { Step(Tag, self); }

void BeginSide()
{
    ResetAll();
    gTick = 0;
    std::strcpy(gViewText, kViewNames[gS.viewName]);
    for (void *&s : gMgrVT) s = reinterpret_cast<void *>(&MgrBadSlot);
    gMgrVT[9] = reinterpret_cast<void *>(&MgrSlot9);

    F(fWorld).Set(36, "", &F(fRoofs));
    F(fRoofs).Set(20, "", 0, &Ret0);
    F(fRoofs).Set(19, "x", 0, &RoofsSet);
    F(fRoofs).value[0] = gS.roofs;
    F(fRoofs).Values("d");
    F(fSystem).Set(49, "", &F(fView));
    F(fSystem).Set(34, "", &F(fScale));
    F(fSystem).Set(32, "", &F(fPart));
    F(fView).Set(23, "", 0, &ViewName);
    F(fView).Set(19, "x", 0, &ViewSetName);
    F(fView).Set(20, "", 0, &TickOnly);
    F(fScale).Set(18, "d", 0, &TickOnly);
    F(fScale).Set(23, "", 0, &TickOnly);
    F(fPart).Set(3, "", 0, &TickOnly);
    F(fLevels).Set(20, "", 0, &Ret0);
    F(fLevels).value[0] = gS.levels;
    F(fLevels).Values("d");
    F(fSettings).Set(26, "", 0, &Ret1);
    F(fSettings).Set(28, "", 0, &Ret0);
    F(fSettings).Set(27, "d", 0, &TickOnly);
    F(fSettings).Set(29, "d", 0, &TickOnly);
    F(fSettings).value[0] = gS.walls, F(fSettings).value[1] = gS.level;
    F(fSettings).Values("dd");
}

void BuildManager()
{
    std::memset(gMgr, 0xc5, sizeof(gMgr));
    PutW(gMgr, 0, uint32_t(reinterpret_cast<uintptr_t>(gMgrVT)));
    PutW(gMgr, 0x18, P(&F(fWorld)));
    PutW(gMgr, 0x38, gS.m038);
    PutW(gMgr, 0x138, gS.m138);
    gMgr[0x170] = gS.m170, gMgr[0x174] = gS.m174, gMgr[0x198] = gS.m198;
    Heights *heights = std::construct_at(&MgrHeights());
    for (unsigned i = 0; i < gS.heights; ++i) heights->emplace(nTSSG::cHeightKey{float(i), 0.5f * float(i)}, 2.0f);
}
void CaptureManager(Blob &b)
{
    for (uint32_t off = 0; off < 0x1bc; off += 4) b.push_back(W(gMgr, off));
    b.push_back(uint32_t(MgrHeights().size()));
}

Script Draw(uint32_t seed)
{
    std::mt19937 gen(seed * 2654435761u + 0x367800);
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    auto flag = [&] { return uint8_t(draw(3) ? draw(2) : 1 + draw(255)); };
    Script s{};
    s.m170 = flag(), s.m174 = flag(), s.m198 = flag();
    s.m138 = gen(), s.m038 = gen();
    s.heights = draw(4);
    s.viewName = draw(3) ? 0 : draw(7);
    s.walls = gen(), s.level = gen(), s.levels = draw(3) ? draw(4) : gen();
    s.roofs = draw(2) ? draw(2) : gen();
    s.nameOk = draw(8) != 0;
    s.name = draw(4);
    for (Mutation &m : s.mut) {
        m.kind = draw(3) ? 1 + draw(6) : 0;
        m.at = 1 + draw(40);
        m.a = gen();
    }
    return s;
}

template <class Call> void RunSide(Blob &b, long long &blocks, Call &&call)
{
    BeginSide();
    {
        difftest::NotCounted bookkeeping;
        BuildManager();
    }
    {
        difftest::AllocationCounter counter;
        call(gMgr);
        difftest::NotCounted bookkeeping;
        b = gEv;
        b.push_back(0xeeee), b.push_back(gTick);
        CaptureManager(b);
        CaptureFakes(b);
        blocks = counter.Blocks();
    }
    difftest::NotCounted bookkeeping;
    std::destroy_at(&MgrHeights());
}

} // namespace lotimpgen_test

DIFF_TEST(LotImposter_Generate, 0x367800)
{
    using namespace lotimpgen_test;
    AllocatorScope allocator;
    gCov = {};
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&lotimprender_test::GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&lotimprender_test::GameDelete)};
    shape::StandIn system{0x20defb, &nTSSG::GetCachedSgSystem, shape::CodeOf(&StandSystem)};
    shape::StandIn levels{0x20df51, &nTSSG::GetCachedLevelService, shape::CodeOf(&StandLevels)};
    shape::StandIn creatorSize{0xb52300, &::cTSSliceImposterCreator::SetSize, &StandCreatorSize};
    shape::StandIn creatorTarget{0xb51ed0, &::cTSSliceImposterCreator::SetTarget, &StandCreatorTarget};
    shape::StandIn settings{0x20de51, &GetCachedSingletonB, &StandSettings};
    shape::StandIn lotName{0x368de0, &Mgr::CurrentLotName, &StandLotName};
    shape::StandIn setName{0x36c510, &Mgr::SetImposterName, &StandSetName};
    shape::StandIn save{0x369ae0, &Mgr::SaveImposter, &StandSave};
    shape::StandIn snapshot{0x36b3e0, &Mgr::Snapshot, &StandSnapshot};
    shape::StandIn writeImages{0x366980, &Mgr::WriteImages, &StandWriteImages};
    shape::StandIn loadImages{0x366670, &Mgr::LoadLotImages, &StandStep<0x3666>};
    shape::StandIn loadDefinitions{0x369590, &Mgr::LoadDefinitions, &StandStep<0x3695>};
    shape::StandIn bounds{0x36c7a0, &Mgr::ComputeLotBounds, &StandStep<0x36c7>};
    shape::StandIn services{0x364940, &Mgr::CreateGenerationServices, &StandStep<0x3649>};
    shape::StandIn wallMesh{0x3661a0, &Mgr::BuildWallMesh, &StandStep<0x3661>};
    shape::StandIn slices{0x3691a0, &Mgr::PrepareSliceHeights, &StandStep<0x3691>};
    shape::StandIn terrain{0x366180, &Mgr::BuildTerrain, &StandStep<0x3662>};
    shape::StandIn roofs{0x3654d0, &Mgr::DrawRoofs, &StandStep<0x3654>};
    shape::StandIn textures{0x367c20, &Mgr::RenderTextures, &StandStep<0x367c>};
    shape::StandIn materials{0x364170, &Mgr::BuildMaterials, &StandStep<0x3641>};
    shape::StandIn assign{0x3672e0, &Mgr::AssignMaterials, &StandStep<0x3672>};
    shape::StandIn definitions{0x364cd0, &Mgr::ApplyDefinitionsToObjects, &StandStep<0x364c>};
    shape::StandIn place{0x364b60, &Mgr::PlaceObjectImposters, &StandStep<0x364b>};
    shape::StandIn releaseServices{0x3698f0, &Mgr::ReleaseGenerationServices, &StandStep<0x3698>};
    shape::StandIn releaseState{0x369800, &Mgr::ReleaseGenerationState, &StandStep<0x3697>};
    using Fn = void(__thiscall *)(void *);
    const Fn orig = ctx.Original<Fn>(0x367800), ours = reinterpret_cast<Fn>(vtpair::OurTable(Mgr::kVTable)[5]);
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        const Script script = Draw(seed);
        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gS = script, gSide = side;
            RunSide(outcome[side], blocks[side], [&](uint8_t *o) { (side ? ours : orig)(o); });
            if (side && script.nameOk) Count(gCov.generated);
        }
        Same(ctx, outcome[0], outcome[1], "generate", seed);
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
    if (gCov.mutated < 500 || gCov.generated < 1500 || gCov.saved < 500 || gCov.written < 500 || gCov.snapped < 500 ||
        gCov.renamed < 500)
        ctx.Fail("coverage: mutated %d generated %d saved %d written %d snapped %d renamed %d", gCov.mutated,
                 gCov.generated, gCov.saved, gCov.written, gCov.snapped, gCov.renamed);
}
