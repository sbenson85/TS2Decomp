// Differential tests for the composite materials of a part (src/cas/cTSCASBodyPartSystemPartMaterials.cpp, lane 261224s): the two
// filters' Accept, which textures a subset's material is stacked from (CollectMaterialLayers), and building it (BuildPartMaterial).
//
// The persist system, the skin catalog with its overlays and skins, the materials and their manager are fakes that log what is asked
// of them. Each side's functions run on their own callees; the catalog asks the filter it is given about every entry, so the filters
// and their tables are the ones the side made. Stand-ins on both sides: FindHairTone and BuildCompositeMaterialTextures, verified by
// their own tests. The layers are compared as in tests/cas_skin_texture_layers.cpp.
//
// Not compared: that the original looks up the persist system and the catalog before it needs them (0xcef2e0), and BuildPartMaterial
// also the texture manager, which it does nothing with (0xcfb1f3-0xcfb1fd); the caches are filled for it.
#include "cas/cTSCASBodyPartSystemFilters.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinMaterialOverride.h"
#include "cas_part_textures.h"
#include "hook/hooks.h"
#include "sg/CompositedTextureFactories.h"

#include <cstring>
#include <new>

using namespace partmesh;
using namespace partmesh::textures;

namespace {

template <class T, uint32_t kOffset, auto... kArgs> const void *TableOf()
{
    static T probe{kArgs...};
    const void *table;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + kOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cSkinWithMaterialFilter", 0xeba33c, &TableOf<cSkinWithMaterialFilter, 0, 0u>},
    {"cSkinWithMaterialFilter+84", 0xeba360, &TableOf<cSkinWithMaterialFilter, 0x54, 0u>},
    {"cTextureOverlayFilter", 0xeba378, &TableOf<cTextureOverlayFilter, 0>},
    {"cTextureOverlayFilter+84", 0xeba39c, &TableOf<cTextureOverlayFilter, 0x54>},
};
REGISTER_VT_PAIRS(kPairs);

// ---- The skins ----

struct Override : Fake {
    const char *subset;
    Key key;
};
struct Skin : Fake {
    Entry entry;
    Key tones[2];
    uint32_t category;
    std::vector<Override> overrides;
};
std::vector<std::unique_ptr<Skin>> gSkins;

Fake *__fastcall SkinEntryBase(Skin *self, void *) { return &self->entry; }
template <int kTone> const Key *__fastcall SkinTone(Skin *self, void *) { return &self->tones[kTone]; }
uint32_t __fastcall SkinCategory(Skin *self, void *) { return 0xabcd0000 | self->category; } // a uint16_t in ax
void __fastcall SkinOverrides(Skin *self, void *, MaterialOverrideList *out)
{
    Log({0x62, self->id, uint32_t(out->size())});
    for (Override &each : self->overrides) out->push_back(reinterpret_cast<cITSSkinMaterialOverride *>(&each));
}
uint32_t __fastcall SkinHasOverrides(Skin *self, void *) { return Log({0x63, self->id}), 0xabcdef00 | !self->overrides.empty(); }
const char *__fastcall OverrideSubset(Override *self, void *) { return self->subset; }
Key *__fastcall OverrideMaterial(Override *self, void *, Key *out) { return *out = self->key, out; }

void BuildSkins(uint32_t seed)
{
    static const Table table = MakeTable({{3, Slot(SkinEntryBase)}, {5, Slot(SkinTone<0>)}, {6, Slot(SkinTone<1>)}, {7, Slot(SkinCategory)},
                                          {12, Slot(SkinOverrides)}, {13, Slot(SkinHasOverrides)}});
    static const Table overrideTable = MakeTable({{4, Slot(OverrideSubset)}, {5, Slot(OverrideMaterial)}});
    Rng rng(seed);
    gSkins.clear();
    for (uint32_t i = 0; i < 6; ++i) {
        Skin &skin = *gSkins.emplace_back(std::make_unique<Skin>());
        skin.table = table.data();
        skin.id = 300 + i;
        FillEntry(rng, skin.entry, 400 + i);
        skin.entry.parts = rng() % 4 ? 2 : skin.entry.parts;
        for (Key &tone : skin.tones) tone = SomeTone(rng);
        if (rng() % 3 == 0) skin.tones[0] = {2, 0, 0, 0}; // the default skin tone
        skin.category = rng() % 4 ? 0x80 : 0x1;
        skin.overrides.resize(rng() % 4);
        for (Override &each : skin.overrides) {
            each.table = overrideTable.data();
            each.subset = Pick(rng, {0, 0, 1}) ? "body" : rng() % 2 ? "face" : "FACE";
            each.key = SomeKey(rng);
        }
    }
}

// ---- What the catalog is asked for ----

void LogCommon(const cTSCommonSkinFilterBase &filter)
{
    Log({filter.mCriteria, filter.mSpecies, filter.mAges, filter.mGenders, filter.mParts, filter.mRequiredFlags, filter.mExcludedFlags,
         uint32_t(filter.mName.mString.size())});
    LogKey(filter.mFamily);
}
void __fastcall FindSkins(Fake *, void *, SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    auto *const face = static_cast<cITSSkinFilter *>(predicate);
    const auto &filter = *static_cast<cTSSkinFilter *>(face);
    Log({0x112, uint32_t(out->size()), append, uint32_t(max), filter.mCategory});
    LogCommon(filter);
    LogKey(filter.mSkinTone);
    LogKey(filter.mHairTone);
    for (const auto &skin : gSkins) {
        const bool accepted = face->Accept(reinterpret_cast<cISkinPartFull *>(skin.get()));
        Log({skin->id, accepted});
        if (accepted && int32_t(out->size()) < max) out->push_back(skin.get());
    }
}
void __fastcall FindMatchingOverlays(Fake *, void *, SkinPtrVector *out, void *predicate, bool append, int32_t max)
{
    auto *const face = static_cast<cITSSkinBaseFilter *>(predicate);
    const auto &filter = static_cast<const cTextureOverlayFilter &>(*static_cast<cTSSkinBaseFilter *>(face));
    Log({0x126, uint32_t(out->size()), append, uint32_t(max), filter.mCoats, filter.mGroup});
    LogCommon(filter);
    LogKey(filter.mSkinTone);
    LogKey(filter.mHairTone);
    for (const auto &overlay : gOverlays) {
        const bool accepted = face->Accept(reinterpret_cast<cITSSkinEntryBase *>(&overlay->entry));
        Log({overlay->id, accepted});
        if (accepted && int32_t(out->size()) < max) out->push_back(overlay.get());
    }
}

// ---- The hair tone and the composite ----

struct HairTone : Fake {
    Key proxy;
} gHairTone;
bool gHasHairTone;
const Key *__fastcall HairToneProxy(HairTone *self, void *) { return &self->proxy; }
HairTone *__fastcall FoundHairTone(void *, void *)
{
    Log({0xceefb0});
    return gHasHairTone ? &gHairTone : nullptr;
}

Material gBuilt;
bool gHasBuilt;
uint32_t __cdecl BuiltTextures(const NameList *names, const NameList *masks, const AmountList *amounts, cIGZString *out, uint8_t reload,
                               uint8_t force, uint8_t hair, uint8_t rgba, const char *templateMaterial)
{
    Log({0xbab290, uint32_t(names->size()), uint32_t(masks->size()), uint32_t(amounts->size()), uint32_t(std::strlen(out->ToChar())), reload,
         force, hair, rgba, templateMaterial != nullptr});
    if (templateMaterial != nullptr) LogText(templateMaterial);
    for (size_t i = 0; i < names->size(); ++i) {
        LogText((*names)[i]->ToChar());
        Log({(*masks)[i] != nullptr, (*amounts)[i]});
        if ((*masks)[i] != nullptr) LogText((*masks)[i]->ToChar());
    }
    return 0x4711;
}
void *__fastcall BuiltInfo(Fake *, void *, nGZSceneGraph::MaterialInfo *out, int32_t index)
{
    Log({0x33, uint32_t(index)});
    *out = {"not this name", gHasBuilt ? &gBuilt : nullptr, nullptr, 7, 8};
    return out;
}

// ---- The world ----

constexpr const char *kOverlayNames[] = {"00000002-0000-0000-0000-000000000000", "00000003-0000-0000-0000-000000000000",
                                         "00000003-0000-0000-0000-00000000000A", "00000003-0000-0000-0000-00000000000a", "not a GUID", ""};
constexpr const char *kFamilies[] = {"4d7b1f8e-0d23-4f13-b5d3-343f2dc9f1ee", "00000002-0000-0000-0000-000000000000", "not a GUID", ""};

struct MaterialsWorld : TextureWorld {
    MaterialsWorld()
    {
        static const Table catalogTable =
            MakeTable({{12, Slot(FindSkins)}, {25, Slot(FindOverlays)}, {26, Slot(FindMatchingOverlays)}});
        static const Table managerTable = MakeTable({{33, Slot(BuiltInfo)}});
        static const Table hairTable = MakeTable({{5, Slot(HairToneProxy)}});
        static const Table builtTable = MakeTable({{13, Slot(SetProperty)}, {19, Slot(NameOf)}});
        catalog.table = catalogTable.data();
        materialManager.table = managerTable.data();
        gHairTone.table = hairTable.data();
        gBuilt.table = builtTable.data();
        gBuilt.id = 77;
        gBuilt.name = "the composite";
    }
};

// One call's circumstances; the system's are set for both sides.
struct Case {
    PartMaterial material;
    BodyPartEntryVector records;
    uint32_t kind, key;

    Case(Rng &rng, TextureWorld &world, System &system)
    {
        world.Build(rng);
        BuildSkins(rng());
        gHasHairTone = rng() % 3 != 0;
        gHairTone.proxy = SomeTone(rng);
        kind = rng() % 8;
        key = rng() % 3;
        material.mRebuildable = rng() % 8 ? 1 + rng() % 4 : rng() % 7;
        material.mLayer = int32_t(rng() % 8) - 1;
        if (rng() % 3) material.mShapeMaterial.mString = "the shape's own material";
        cTSCASBodyPartSystem &of = *system.Get();
        of.mStack = &records;
        of.mAge = rng() % 2 ? 0 : rng() % 5;
        of.mCategoryMask = rng() % 3 ? 0x3fff : rng();
        of.mCoatFlags = SomeCoats(rng);
        of.mUsesPlainCoat = rng() % 2;
        for (auto &guid : of.mGuids) {
            const Key tone = SomeTone(rng);
            std::memcpy(guid, &tone, sizeof tone);
        }
        for (uint32_t i = rng() % 10; i > 0; --i) {
            const uint32_t draw = rng() % 8;
            const int32_t recordKind = draw == 0 ? int32_t(rng() % 9) : draw < 3 ? 5 : 3;
            const float weight = Pick(rng, {0, 1, 2}) == 0 ? 0.5f : rng() % 4 ? 1.0f : 0.0f;
            BodyPartEntry &record = records.emplace_back(kOverlayNames[rng() % std::size(kOverlayNames)], recordKind, weight);
            if (recordKind != 5) continue;
            for (uint32_t genes = rng() % 3; genes > 0; --genes) {
                BodyPartItem &gene = record.mItems.emplace_back();
                gene.mFirst.mString = kFamilies[rng() % std::size(kFamilies)];
                gene.mSecond.mString = kFamilies[rng() % std::size(kFamilies)];
                gene.mValue = rng() % 256;
            }
        }
    }
};
void ClearSkinRefs()
{
    gHairTone.refs = gBuilt.refs = 0;
    for (const auto &skin : gSkins) {
        skin->refs = skin->entry.refs = 0;
        for (Override &each : skin->overrides) each.refs = 0;
    }
}
void AddSkinRefs(Dump &dump)
{
    std::vector<uint32_t> &refs = dump.Part("the skins' references");
    refs = {uint32_t(gHairTone.refs), uint32_t(gBuilt.refs)};
    for (const auto &skin : gSkins) {
        refs.insert(refs.end(), {uint32_t(skin->refs), uint32_t(skin->entry.refs)});
        for (const Override &each : skin->overrides) refs.push_back(uint32_t(each.refs));
    }
}

} // namespace

DIFF_TEST(CASMaterials_SkinWithMaterialFilter_Accept, 0xce9360)
{
    const auto original = ctx.Original<uint8_t(__thiscall *)(void *, Skin *)>(0xce9360);
    LoggedAllocator allocator(ctx);
    TextureWorld world;
    Rng rng(0xce9360);
    int taken = 0, without = 0;
    for (int run = 0; run < 2000; ++run) {
        BuildSkins(rng());
        cSkinWithMaterialFilter filter(2);
        filter.SetAges(0x7f), filter.SetSpecies(0xf), filter.SetGenders(3);
        if (rng() % 2) filter.SetSkinTone(SomeTone(rng));
        for (const auto &skin : gSkins) {
            Dump dumps[2];
            bool accepted = false;
            for (int side = 0; side < 2; ++side) {
                RunTextures(world, dumps[side], [&] {
                    accepted = side == 0 ? original(static_cast<cITSSkinFilter *>(&filter), skin.get()) != 0
                                         : filter.cSkinWithMaterialFilter::Accept(reinterpret_cast<cISkinPartFull *>(skin.get()));
                });
                dumps[side].Part("accepted") = {accepted};
            }
            if (!Same(ctx, "Accept", dumps[0], dumps[1])) return;
            taken += accepted;
            without += !accepted && !gLog.empty();
        }
    }
    if (taken < 500 || without < 500) ctx.Fail("%d accepted, %d without materials", taken, without);
}

DIFF_TEST(CASMaterials_TextureOverlayFilter_Accept, 0xce9390)
{
    const auto original = ctx.Original<uint8_t(__thiscall *)(void *, Entry *)>(0xce9390);
    LoggedAllocator allocator(ctx);
    TextureWorld world;
    Rng rng(0xce9390);
    int taken[8] = {}, refused = 0;
    for (int run = 0; run < 6000; ++run) {
        BuildOverlays(rng());
        cTextureOverlayFilter filter;
        filter.SetAges(0x7f), filter.SetGenders(3);
        filter.SetSpecies(1u << rng() % 4);
        filter.mSkinTone = SomeTone(rng);
        filter.mHairTone = SomeTone(rng);
        filter.mCoats = SomeCoats(rng);
        filter.mGroup = rng() % 6;
        for (const auto &overlay : gOverlays) {
            Dump dumps[2];
            bool accepted = false;
            for (int side = 0; side < 2; ++side) {
                RunTextures(world, dumps[side], [&] {
                    accepted = side == 0 ? original(static_cast<cITSSkinBaseFilter *>(&filter), &overlay->entry) != 0
                                         : filter.cTextureOverlayFilter::Accept(reinterpret_cast<cITSSkinEntryBase *>(&overlay->entry));
                });
                dumps[side].Part("accepted") = {accepted};
            }
            if (!Same(ctx, "Accept", dumps[0], dumps[1])) return;
            if (accepted) ++taken[filter.mSpecies == 1 ? 0 : filter.mGroup];
            else ++refused;
        }
    }
    if (taken[0] < 1000 || taken[1] < 100 || taken[2] < 100 || refused < 1000)
        ctx.Fail("accepted: %d for humans, %d on faces, %d on bodies; %d refused", taken[0], taken[1], taken[2], refused);
}

// Subsets of every group and layer, for humans and pets, with 0 to 9 records: overlays on, off and back on (one name in two cases), furs
// with up to two genes; the lists hold something from before.
DIFF_TEST(CASMaterials_CollectMaterialLayers, 0xcef2e0)
{
    using StringList = std::vector<std::string, GZServiceAllocator<std::string>>;
    const auto original = ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t, const PartMaterial *, NameList *, NameList *, AmountList *,
                                                          StringList *, uint32_t)>(0xcef2e0);
    LoggedAllocator allocator(ctx);
    const shape::StandIn hair(0xceefb0, &cTSCASBodyPartSystem::FindHairTone, &FoundHairTone);
    MaterialsWorld world;
    System system(1);
    Rng rng(0xcef2e0);
    int layered[3][4] = {}, byTone = 0; // humans, pets, eyes; by the number of layers
    for (int run = 0; run < 12000; ++run) {
        const Case of(rng, world, system);
        world.cached = world.catalogCached = true;
        const TextureLayers start = SomeLayers(rng);
        const std::vector<std::string> before(rng() % 3, "an overlay from before, with a long name");
        const auto addOverlays = [](Dump &dump, const auto &overlays) {
            const difftest::NotCounted quiet;
            for (const std::string &name : overlays) dump.Part("an overlay").assign(name.begin(), name.end());
        };
        Dump dumps[2];
        ClearSkinRefs();
        RunTextures(world, dumps[0], [&] {
            Lists lists(start);
            StringList overlays(before.begin(), before.end());
            original(system.Get(), of.kind, of.key, &of.material, &lists.names, &lists.masks, &lists.amounts, &overlays, 0);
            AddLayers(dumps[0], lists);
            addOverlays(dumps[0], overlays);
        });
        AddSkinRefs(dumps[0]);
        ClearSkinRefs();
        RunTextures(world, dumps[1], [&] {
            TextureLayers layers = start;
            std::vector<std::string> overlays = before;
            system.Get()->CollectMaterialLayers(of.kind, of.key, &of.material, &layers, &overlays);
            AddLayers(dumps[1], layers);
            addOverlays(dumps[1], overlays);
            ++layered[of.material.mRebuildable == 4 ? 2 : system.Get()->mAge != 0][(std::min)(layers.size(), size_t(3))];
        });
        AddSkinRefs(dumps[1]);
        byTone += std::count(gLog.begin(), gLog.end(), 0xceefb0u) != 0;
        if (!Same(ctx, "CollectMaterialLayers", dumps[0], dumps[1])) break;
    }
    if (layered[0][2] < 100 || layered[0][3] < 20 || layered[1][1] < 100 || layered[1][2] < 100 || layered[1][3] < 20 || layered[2][1] < 100 ||
        byTone < 1000)
        ctx.Fail("humans %d / %d, pets %d / %d / %d, eyes %d, %d by the hair tone", layered[0][2], layered[0][3], layered[1][1], layered[1][2],
                 layered[1][3], layered[2][1], byTone);
}

DIFF_TEST(CASMaterials_BuildPartMaterial, 0xcfb1d0)
{
    using Build = const char *(__thiscall *)(void *, const PartMaterial *, uint32_t, uint32_t, uint32_t, uint32_t);
    const Build functions[2] = {ctx.Original<Build>(0xcfb1d0), reinterpret_cast<Build>(MemberAddress<&cTSCASBodyPartSystem::BuildPartMaterial>())};
    LoggedAllocator allocator(ctx);
    const shape::StandIn hair(0xceefb0, &cTSCASBodyPartSystem::FindHairTone, &FoundHairTone);
    const shape::StandIn textures(0xbab290, &nTSSG::BuildCompositeMaterialTextures, &BuiltTextures);
    const shape::CodePatch textureManager(0xae8750, reinterpret_cast<const void *>(static_cast<void *(__cdecl *)()>([]() -> void * { return nullptr; })));
    MaterialsWorld world;
    System system(1);
    Rng rng(0xcfb1d0);
    int none = 0, failed = 0, built = 0, furs = 0;
    for (int run = 0; run < 8000; ++run) {
        const Case of(rng, world, system);
        world.cached = world.catalogCached = true;
        gHasBuilt = rng() % 5 != 0;
        const uint32_t age = rng() % 6, reload = rng() << 8 | rng() % 2;
        Dump dumps[2];
        const char *result = nullptr;
        for (int side = 0; side < 2; ++side) {
            ClearSkinRefs();
            RunTextures(world, dumps[side], [&] { result = functions[side](system.Get(), &of.material, of.kind, of.key, age, reload); });
            dumps[side].Part("result") = {uint32_t(reinterpret_cast<uintptr_t>(result))};
            AddSkinRefs(dumps[side]);
        }
        if (!Same(ctx, "BuildPartMaterial", dumps[0], dumps[1])) break;
        const bool asked = std::count(gLog.begin(), gLog.end(), 0xbab290u) != 0;
        none += !asked;
        failed += asked && result == nullptr;
        built += result != nullptr;
        furs += asked && of.material.mLayer >= 4 && !of.material.mShapeMaterial.IsEmpty();
    }
    if (none < 300 || failed < 300 || built < 2000 || furs < 500)
        ctx.Fail("%d without textures, %d not built, %d built, %d on the shape's own material", none, failed, built, furs);
}
