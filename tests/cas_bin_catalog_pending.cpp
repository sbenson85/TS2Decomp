// Differential test for the pending outfits' worker, nTSCASCore::cTSBinCatalog::WorkPending 0xb8cbe0
// (src/cas/cTSBinCatalogPending.cpp).
//
// BinCatalog_Pending: an original catalogue and one of ours (cas_bin_catalog_fixture.h) with the same outfits pending run the
// worker on entries of every step (and past the last), try and category, with textures that load early, late or never; and the
// slots over it (OnTick, TakePending, TakeFinished, IsPendingDone, QueuePending) with nothing stood in for but the walk that
// collects a model's shapes (nGZSceneGraph::CollectShapes 0xaea9f0). Compared: the entry, every call on the outfits, shapes,
// geometry and name iterators with its arguments, the shapes kept, the catalogue's state and the patience cell 0x107c3e0.
#include "cas_bin_catalog_fixture.h"

#include "sg/SGUtilities.h"

namespace bincat_test {
namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIShape;

enum : unsigned { kModel = 0, kShape0 = 1, kShape1 = 2, kGeometry = 3, kCursor = 4, kBegin = 5, kEnd = 6 };
constexpr svcfx::ValueKinds kPendingKinds[] = {{kGeometry, "d"}, {kCursor, "d"}};

// An outfit: cITSSimOutfitData's slots the worker calls (its table is longer than a svcfx fake's).
constexpr uint32_t kOutfitTag = 0x6e000000;
struct FakeOutfit {
    void **vt;
    int32_t refs;
    uint32_t species, allowedParts;
    void *model;
    uint32_t readyAfter; // how many texture questions are answered no (~0: all of them)
};
FakeOutfit gOutfits[2];
void *gOutfitTable[112];
uint32_t gHasModel, gAsked;

void LogOutfit(const FakeOutfit *self, uint32_t slot, std::initializer_list<uint32_t> args = {})
{
    Ev(0x0f170000u | slot);
    Ev(uint32_t(self - gOutfits));
    for (uint32_t a : args) Ev(a);
}
[[noreturn]] void __fastcall OutfitTrap(FakeOutfit *, void *)
{
    std::fprintf(stderr, "cas_bin_catalog_pending: an outfit slot the worker should not call\n");
    std::abort();
}
uint32_t __fastcall OutfitAddRef(FakeOutfit *self, void *) { return uint32_t(++self->refs); }
uint32_t __fastcall OutfitRelease(FakeOutfit *self, void *) { return uint32_t(--self->refs); }
uint32_t __fastcall GetSpecies(FakeOutfit *self, void *)
{
    LogOutfit(self, 24);
    return self->species;
}
uint32_t __fastcall GetAllowedParts(FakeOutfit *self, void *)
{
    LogOutfit(self, 25);
    return self->allowedParts;
}
void *__fastcall GetModel(FakeOutfit *self, void *)
{
    LogOutfit(self, 45);
    return self->model;
}
void __fastcall LoadModel(FakeOutfit *self, void *, void **out)
{
    LogOutfit(self, 88, {Self(*out)});
    if (!gHasModel) return;
    ++F(kModel).refs;
    *out = &F(kModel);
}
void __fastcall ApplyParts(FakeOutfit *self, void *, void *model, uint32_t category, uint32_t parts, uint32_t undoFirst, uint32_t last)
{
    LogOutfit(self, 90, {Self(model), category, parts, undoFirst & 0xff, last & 0xff});
}
void __fastcall SetModel(FakeOutfit *self, void *, void *model)
{
    LogOutfit(self, 103, {Self(model)});
    self->model = model;
}
void __fastcall Preload(FakeOutfit *self, void *, uint32_t category, uint32_t parts) { LogOutfit(self, 104, {category, parts}); }
uint32_t __fastcall PreloadTextures(FakeOutfit *self, void *, uint32_t category, uint32_t part)
{
    LogOutfit(self, 106, {category, part});
    return gAsked++ >= self->readyAfter ? 1 : 0x500;
}

void MakeOutfits(uint32_t seed)
{
    for (void *&slot : gOutfitTable) slot = reinterpret_cast<void *>(&OutfitTrap);
    gOutfitTable[1] = reinterpret_cast<void *>(&OutfitAddRef);
    gOutfitTable[2] = reinterpret_cast<void *>(&OutfitRelease);
    gOutfitTable[24] = reinterpret_cast<void *>(&GetSpecies);
    gOutfitTable[25] = reinterpret_cast<void *>(&GetAllowedParts);
    gOutfitTable[45] = reinterpret_cast<void *>(&GetModel);
    gOutfitTable[88] = reinterpret_cast<void *>(&LoadModel);
    gOutfitTable[90] = reinterpret_cast<void *>(&ApplyParts);
    gOutfitTable[103] = reinterpret_cast<void *>(&SetModel);
    gOutfitTable[104] = reinterpret_cast<void *>(&Preload);
    gOutfitTable[106] = reinterpret_cast<void *>(&PreloadTextures);
    std::mt19937 r(seed * 41 + 5);
    for (FakeOutfit &o : gOutfits) {
        static const uint32_t kReady[] = {0, 0, 1, 2, 3, 7, 20, ~0u};
        o = {gOutfitTable, 100, uint32_t(1u << (r() % 4)), uint32_t(r()) & 0x3fff, r() % 4 ? &F(kModel) : nullptr, kReady[r() % 8]};
    }
    gHasModel = r() % 4 != 0;
    gAsked = 0;
}

// ---- a model's shapes ----

const char *const kNames[] = {"body", "hair_alpha3", ""};
uint32_t gNameCount;

void __cdecl StandCollectShapes(cICompositionTreeNode *node, std::vector<cIShape *> &out)
{
    Ev(0xaea9f0);
    Ev(Self(node));
    Ev(uint32_t(out.size()));
    const unsigned n = Draw(4);
    for (unsigned i = 0; i < n; ++i) out.push_back(reinterpret_cast<cIShape *>(&F(kShape0 + Draw(2))));
}
uint32_t GetSubsets(Obj *self, uint32_t *a) // the geometry's slot 42: the range of its subset names
{
    F(kCursor).value[0] = 0;
    void **const out = &PointerAt<>(a[0]);
    out[0] = &F(kCursor);
    out[1] = self->value[0] & 1 ? &F(kBegin) : nullptr;
    out[2] = self->value[0] & 2 ? &F(kEnd) : nullptr;
    return a[0];
}

void ConfigureShapes(uint32_t seed)
{
    std::mt19937 r(seed * 43 + 17);
    svcfx::ResetAll();
    F(kShape0).Set(50, 0, r() % 4 ? static_cast<void *>(&F(kGeometry)) : nullptr);
    F(kShape1).Set(50, 0, r() % 4 ? static_cast<void *>(&F(kGeometry)) : nullptr);
    for (unsigned i : {kShape0, kShape1}) {
        F(i).Set(45, "x", 0, [](Obj *, uint32_t *a) {
            for (const char *c = reinterpret_cast<const char *>(uintptr_t(a[0])); *c; ++c) Ev(uint8_t(*c));
            return 0u;
        });
    }
    F(kGeometry).value[0] = r() % 4;
    F(kGeometry).Set(42, "x", 0, &GetSubsets); // a stack range
    gNameCount = r() % 4;
    F(kCursor).Set(4, "p", 0, [](Obj *self, uint32_t *) { return 0x700u | uint32_t(self->value[0] >= gNameCount); });
    F(kCursor).Set(5, 0, 0, [](Obj *self, uint32_t *) { return P(kNames[self->value[0]]); });
    F(kCursor).Set(6, 0, 0, [](Obj *self, uint32_t *) { return ++self->value[0]; });
    MakeOutfits(seed);
    svcfx::AddRange(gOutfits, sizeof(gOutfits), kOutfitTag);
}

Blob RunPending(difftest::Context &ctx, uint32_t seed, bool ours, svcfx::Globals &globals)
{
    ConfigureShapes(seed);
    gDraw.seed(seed * 7 + 2);
    std::mt19937 r(seed * 47 + 3);
    globals.SetWord(0x107c3e0, r() % 3 ? 9 : r() % 4);
    Blob b;
    Sys *const s = Build(ctx, b, ours);
    svcfx::AddRange(s, Sys::kSize, kTag);
    for (unsigned id = 1; id <= 2; ++id)
        if (r() % 6) s->mPendingObjects[id].Assign(reinterpret_cast<cIGZUnknown *>(&gOutfits[id - 1]));
    if (r() % 2) s->mPendingShapes[1].assign(1 + r() % 3, reinterpret_cast<cIShape *>(&F(kShape0 + r() % 2)));
    // (never past the last step: the worker leaves such an entry as it is, and TakeFinished would wait for it for good)
    if (r() % 2) s->mPending.push_back({1 + uint32_t(r() % 2), uint32_t(r() % 22) | uint32_t(r() % 5) << 8});
    void *const face = reinterpret_cast<uint8_t *>(s) + 0x1c;
    const unsigned ops = 3 + unsigned(r() % 6);
    for (unsigned i = 0; i < ops; ++i) {
        const unsigned what = r() % 8;
        const uint32_t id = 1 + r() % 3;
        char label[64];
        std::snprintf(label, sizeof(label), "seed %u %s op %u kind %u", seed, ours ? "ours" : "orig", i, what);
        ctx.Mark(label);
        b.push_back(0xa0000000u | what);
        void *got = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        switch (what) {
        default: { // the worker on an entry, as often as it takes to see a step repeat and move on
            static const uint32_t kCategories[] = {0, 1, 0x20, 0xffff};
            PendingEntry entry = {id, uint32_t(r() % 23) | kCategories[r() % 4] << 8 | uint32_t(r() % 4 ? r() % 12 : 0x7f + r() % 0x81) << 24};
            const unsigned times = 1 + unsigned(r() % 12);
            for (unsigned k = 0; k < times; ++k) {
                if (ours) s->WorkPending(&entry);
                else ctx.Original<void(__thiscall *)(Sys *, PendingEntry *)>(0xb8cbe0)(s, &entry);
                b.push_back(entry.id);
                b.push_back(entry.state);
            }
            break;
        }
        case 3: b.push_back(Slot<uint32_t>(s, 10, uint32_t(r())) & 0xff); break; // OnTick
        case 4:
        case 5:
            b.push_back(Slot<uint32_t>(face, what == 4 ? 42 : 43, id, &got, uint32_t(r() % 4 != 0)) & 0xff);
            b.push_back(Self(got));
            break;
        case 6: Slot<void>(face, 45, id, static_cast<void *>(&gOutfits[r() % 2]), uint32_t(r() % 5)); break;
        case 7: b.push_back(Slot<uint32_t>(face, 44, id) & 0xff); break;
        }
        b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        svcfx::gEv.clear();
        Dump(b, s, ours);
        svcfx::CaptureFakes(b, kPendingKinds);
        for (const FakeOutfit &o : gOutfits) b.insert(b.end(), {uint32_t(o.refs), Self(o.model)});
        b.push_back(*GameAddress<uint32_t>(0x107c3e0));
    }
    Slot<uint32_t>(s, 1);
    while (Word(s, 8) > 1) Slot<uint32_t>(s, 2);
    Slot<uint32_t>(s, 2);
    for (const FakeOutfit &o : gOutfits) b.push_back(uint32_t(o.refs));
    return b;
}

} // namespace
} // namespace bincat_test

DIFF_TEST(BinCatalog_Pending, 0xb8cbe0)
{
    using namespace bincat_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(0x10fc684, &F(7)); // asked for by the original's worker, for nothing
    globals.Set(0x10c9378, &F(7));
    globals.Set(0x10f5194, &F(7));
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::StandIn collect(0xaea9f0, &nGZSceneGraph::CollectShapes, &StandCollectShapes);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        const Blob original = RunPending(ctx, seed, false, globals);
        const Blob ours = RunPending(ctx, seed, true, globals);
        svcfx::Same(ctx, original, ours, "pending", seed);
    }
}
