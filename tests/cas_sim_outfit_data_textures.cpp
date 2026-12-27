// Differential tests for loading the textures of what a Sim wears ahead: PreloadMaterialTextures 0xb9bec0 and
// nTSCASCore::cTSSimOutfitData slot 106, PreloadPartTextures 0xba3490 (the world: tests/cas_sim_outfit_data_fixture.h).
//
// Services, skins, models, shapes and materials are fakes. PreloadPartTextures runs PreloadMaterialTextures (the image's and
// ours): the original has it written out in the loop over the skin's own materials (from 0xba3b40), so a stand-in would
// isolate only the calls. Material names are parsed by the image's parser and ours.
//
// Narrowed:
// - How often the objects are counted up and down while held is not compared, only what is left at the end.
// - The bool results are compared by al, the part of eax the originals set.
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"

#include "cas/OutfitHelpers.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cMaterialDefinition.h"

namespace {

using namespace outfitfx;
using namespace nGZSceneGraph;
using Fake = svcfx::Obj;

constexpr uint32_t kPersistCell = 0x10fc6bc, kCatalogCell = 0x10fc6c0, kMaterialManagerCell = 0x10f8fcc;

constexpr unsigned kPersist = 1, kCatalog = 2, kManager = 3, kMaterials = 4, kDefinitions = 5, kDefinitionCount = 2;
constexpr unsigned kSkins = 7, kSkinCount = 3, kModel = 10, kOverrides = 11, kOverrideCount = 4, kShapes = 15, kShapeCount = 2,
                   kMeshes = 17, kIterators = 19;

uint32_t gMissing; // one resource in so many is missing

uint32_t GetResource(Fake *, uint32_t *args)
{
    LogKey(Pointer<const Key>(args[0]));
    Ev(*Pointer<uint32_t>(args[2]));
    if (OneIn(gMissing)) return Al(false);
    unsigned fake = kDefinitions + gRng() % kDefinitionCount;
    if (args[1] == nTSCASCore::cITSSkinEntry::kInterfaceId) fake = kSkins + gRng() % kSkinCount;
    else if (args[1] == cIResourceNode::kIid) fake = kModel;
    GiveFake(args[2], fake);
    return Al(true);
}
uint32_t QueueResourceLoad(Fake *, uint32_t *args) { return LogKey(Pointer<const Key>(args[0])), Al(OneIn(2)); }

struct Property {
    const char *name;
    const char *value;
};
constexpr Property kProperties[] = {
    {"stdMatBaseTextureName", "face-texture"},
    {"STDMATENVCUBETEXTURENAME", "##0x1c0532fa!reflection"},
    {"stdMatNormalMapTextureName", "##0x5f123456!bumps"},
    {"textureName", ""},
    {"numTexturesToComposite", "2"},
    {"stdMatBaseTextureName", nullptr},
    {"stdMatDiffCoef", "1.0,1.0,1.0"},
    {"texturename.x", "Another_Texture"},
};

void SetMaterials(Rng &rng)
{
    F(kPersist).Set(5, "xdxdd", 0, &GetResource);
    F(kPersist).Set(6, "xdddd", 0, &QueueResourceLoad);
    for (unsigned i = 0; i < kDefinitionCount; ++i) {
        F(kDefinitions + i).Set(21, "", rng() % 16 ? rng() % 5 : 0xffffffff);
        F(kDefinitions + i).Set(22, "xd", 0, [](Fake *, uint32_t *args) -> uint32_t {
            const Property &property = kProperties[gRng() % std::size(kProperties)];
            *Pointer<MaterialPropertyText>(args[0]) = {property.name, property.value};
            return args[0];
        });
    }
}

} // namespace

DIFF_TEST(cTSSimOutfitData_PreloadMaterialTextures, 0xb9bec0)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    using Fn = bool(__cdecl *)(const Key *);
    for (uint32_t seed = 0; seed < 2000 && ctx.failures.size() < 5; ++seed) {
        svcfx::Blob logs[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::ResetAll();
            Rng rng(seed);
            gRng.seed(rng());
            gMissing = 6;
            QuietRefs();
            SetMaterials(rng);
            const Key key = RandomKey(rng);
            const Fn preload = side == 0 ? ctx.Original<Fn>(0xb9bec0) : &nTSCASCore::PreloadMaterialTextures;
            Ev(preload(&key));
            LogRefs();
            logs[side] = svcfx::gEv;
        }
        svcfx::Same(ctx, logs[0], logs[1], "PreloadMaterialTextures", seed);
    }
}

namespace {

void __cdecl StandCollectShapes(cICompositionTreeNode *node, std::vector<cIShape *> &out)
{
    Ev(0xc095);
    Ev(svcfx::Norm(Word(node)));
    Ev(uint32_t(out.size()));
    for (uint32_t n = gRng() % (kShapeCount + 1), i = 0; i < n; ++i) out.push_back(reinterpret_cast<cIShape *>(&F(kShapes + i)));
}
uint32_t KeyByValue(Fake *, uint32_t *args) { return *Pointer<Key>(args[0]) = RandomKey(gRng), args[0]; }

} // namespace

DIFF_TEST(cTSSimOutfitData_PreloadPartTextures, 0xba3490)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    globals.Set(kCatalogCell, &F(kCatalog));
    globals.Set(kMaterialManagerCell, &F(kMaterials));
    shape::StandIn collectShapes{0xaea9f0, &CollectShapes, &StandCollectShapes};
    using Fn = bool(__thiscall *)(void *, uint32_t, uint32_t);
    Check<Fn>(ctx, "PreloadPartTextures", 0xba3490, Body(&Obj::PreloadPartTextures), 6000, [](Rng &rng, auto call) {
        static const char *const kSubsets[] = {"top", "Top", "TOP", "bottom", "body", ""};
        gRng.seed(rng());
        gMissing = rng() % 2 ? 6 : 1000;
        QuietRefs();
        SetMaterials(rng);
        F(kPersist).Set(3, "", &F(kManager));
        F(kManager).Set(11, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { // IsResourceCached
            return LogKey(Pointer<const Key>(args[0])), Al(!OneIn(gMissing * 2));
        });
        F(kCatalog).Set(5, "d", rng() % 4 | rng() << 8);

        const uint32_t category = rng() % 2 ? 0x80 : 1u << rng() % 13;
        const uint32_t part = 1u << rng() % (rng() % 3 ? 5 : 14);
        for (unsigned i = 0; i < kSkinCount; ++i) {
            Fake &skin = F(kSkins + i);
            skin.Set(7, "", 0, [](Fake *, uint32_t *) -> uint32_t { // ax: any, all or some categories
                const uint32_t some = gRng() & 0xffff;
                return gRng() << 16 | std::array<uint32_t, 4>{0, 0xffff, 0x88, some}[gRng() % 4];
            });
            skin.Set(10, "x", 0, &KeyByValue);
            skin.Set(12, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
                auto &materials = *Pointer<nTSCASCore::MaterialOverrideList>(args[0]);
                Ev(uint32_t(materials.size()));
                for (uint32_t n = gRng() % 4; n != 0; --n) {
                    Fake &material = F(kOverrides + gRng() % kOverrideCount);
                    materials.push_back(reinterpret_cast<nTSCASCore::cITSSkinMaterialOverride *>(&material));
                }
                return 0;
            });
        }
        for (unsigned i = 0; i < kOverrideCount; ++i) {
            F(kOverrides + i).Set(4, "", kSubsets[rng() % 6]);
            F(kOverrides + i).Set(5, "x", 0, &KeyByValue);
        }
        for (unsigned i = 0; i < kShapeCount; ++i) {
            F(kShapes + i).Set(50, "", rng() % 5 ? &F(kMeshes + i) : nullptr);
            F(kShapes + i).Set(53, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
                static const char *const kNames[] = {"a-material", "##0x1c0532fa!face-material", nullptr};
                return LogText(Pointer<const char>(args[0])), Word(kNames[gRng() % 3]);
            });
            std::vector<const char *> names;
            for (uint32_t n = rng() % 4; n != 0; --n) names.push_back(kSubsets[rng() % 6]);
            SetSubsets(kMeshes + i, kIterators, std::move(names));
        }

        Outfit outfit(1, rng);
        for (uint32_t worn : {category, 8u})
            if (rng() % 6) outfit->mPartKeys[OutfitPartMapKey(part, worn)] = RandomKeys(rng, 3);
        for (uint32_t under : {part, 4u, 8u, 0x10u})
            if (rng() % 2) outfit->mPartKeys[OutfitPartMapKey(under, 0x80)] = RandomKeys(rng, 3);
        Ev(call(outfit, category, part));
        LogRefs();
        outfit.Capture();
    });
}
