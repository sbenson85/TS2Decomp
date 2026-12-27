// Differential tests for cTSObjectAssetCollector's walks (src/ts/cTSObjectAssetCollector.cpp): its destructor (0x37fcc0) and
// Clear (0x381410), and what gathers lights, shapes, animations, effects, sounds, materials and textures.
//
// Each case calls the original at its RVA on a collector of the game's constructor and ours on another, on the same drawn
// world (ts_object_asset_collector_fx.h). Compared: every call in order with its arguments, every member afterwards, the
// sets filled, the blocks the destructor frees and every count once the collector is destroyed.
//
// Narrowings:
// - 0x382f90 (CollectTextures): the material manager always has a material for the name (the original calls slot 25 of what it
//   answers unchecked, 0x3830a5).
#include "ts_object_asset_collector_fx.h"

using namespace oac_test;

DIFF_TEST(ObjectAssets_Destruct, 0x37fcc0)
{
    Fixture fixture(ctx);
    uint32_t filled = 0;
    fixture.Run("ObjectAssets_Destruct", 1500, [&](Case &c, std::mt19937 &) {
        filled += !c.collector->mObjects.empty() && !c.collector->mScenes.empty() && !c.collector->mIdentifiers.empty();
    });
    fuzz::RequireOccurred(ctx, "a collector with something of everything destroyed", filled, 100);
}

DIFF_TEST(ObjectAssets_Clear, 0x381410)
{
    Fixture fixture(ctx);
    uint32_t emptied = 0;
    fixture.Run("ObjectAssets_Clear", 1500, [&](Case &c, std::mt19937 &) {
        const bool any = !c.collector->mObjects.empty() && !c.collector->mAnimations.empty() && !c.collector->mPackages.empty();
        difftest::AllocationCounter counter;
        c.Call<void>(0x381410, MemberAddress<&Collector::Clear>());
        counter.Stop();
        c.log.push_back(uint32_t(counter.Blocks()));
        emptied += any && c.collector->mObjects.empty() && c.collector->mAnimations.empty() && c.collector->mPackages.empty();
    });
    fuzz::RequireOccurred(ctx, "filled lists emptied", emptied, 100);
}

DIFF_TEST(ObjectAssets_CollectLights, 0x380930)
{
    Fixture fixture(ctx);
    uint32_t found = 0;
    fixture.Run("ObjectAssets_CollectLights", 2000, [&](Case &c, std::mt19937 &) {
        LightSet *const lights = &c.collector->mLights;
        const size_t before = lights->size();
        c.Call<void>(0x380930, MemberAddress<&Collector::CollectLights>(), &M(mNode0), lights);
        found += lights->size() > before + 1;
    });
    fuzz::RequireOccurred(ctx, "several lights added", found, 50);
}

DIFF_TEST(ObjectAssets_CollectShapes, 0x380ae0)
{
    Fixture fixture(ctx);
    uint32_t found = 0;
    fixture.Run("ObjectAssets_CollectShapes", 2000, [&](Case &c, std::mt19937 &) {
        ShapeSet *const shapes = &c.collector->mShapes;
        const size_t before = shapes->size();
        c.Call<void>(0x380ae0, MemberAddress<&Collector::CollectShapes>(), &M(mNode0), shapes);
        found += shapes->size() > before + 1;
    });
    fuzz::RequireOccurred(ctx, "several shapes added", found, 50);
}

DIFF_TEST(ObjectAssets_AddSceneAnimations, 0x381960)
{
    Fixture fixture(ctx);
    uint32_t none = 0, takes = 0, listed = 0;
    fixture.Run("ObjectAssets_AddSceneAnimations", 3000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, true);
        const unsigned scene = rng() % kScenes;
        const bool missing = rng() % 10 == 0;
        const size_t before = c.collector->mAnimationNames.size();
        c.Call<void>(0x381960, MemberAddress<&Collector::AddSceneAnimations>(), &object, missing ? nullptr : Scene(scene));
        none += missing;
        takes += !missing && gScenes[scene].takes > 1;
        listed += !missing && c.collector->mAnimationNames.size() > before + gScenes[scene].takes;
    });
    fuzz::RequireOccurred(ctx, "no scene", none);
    fuzz::RequireOccurred(ctx, "a scene of several takes", takes);
    fuzz::RequireOccurred(ctx, "an actor's list with new names", listed);
}

DIFF_TEST(ObjectAssets_CollectEffects, 0x382410)
{
    Fixture fixture(ctx);
    uint32_t found = 0;
    fixture.Run("ObjectAssets_CollectEffects", 2000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, true);
        const size_t before = c.collector->mEffectNames.size();
        c.Call<void>(0x382410, MemberAddress<&Collector::CollectEffects>(), &object);
        found += c.collector->mEffectNames.size() > before;
    });
    fuzz::RequireOccurred(ctx, "an effect added", found, 50);
}

DIFF_TEST(ObjectAssets_CollectSounds, 0x382ca0)
{
    Fixture fixture(ctx);
    uint32_t found = 0;
    fixture.Run("ObjectAssets_CollectSounds", 2000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, true);
        const size_t before = c.collector->mSoundNames.size();
        c.Call<void>(0x382ca0, MemberAddress<&Collector::CollectSounds>(), &object);
        found += c.collector->mSoundNames.size() > before;
    });
    fuzz::RequireOccurred(ctx, "a sound added", found, 50);
}

DIFF_TEST(ObjectAssets_CollectObjectMaterials, 0x382680)
{
    Fixture fixture(ctx);
    uint32_t found = 0, noCatalogue = 0, noSelector = 0;
    fixture.Run("ObjectAssets_CollectObjectMaterials", 2000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, rng() % 6 != 0);
        const size_t before = c.collector->mMaterialEntries.size();
        c.Call<void>(0x382680, MemberAddress<&Collector::CollectObjectMaterials>(), &object);
        found += c.collector->mMaterialEntries.size() > before;
        noCatalogue += !c.collector->mMaterialCatalog;
        noSelector += !object.mSelector;
    });
    fuzz::RequireOccurred(ctx, "a material added", found, 50);
    fuzz::RequireOccurred(ctx, "no catalogue", noCatalogue);
    fuzz::RequireOccurred(ctx, "no selector", noSelector);
}

DIFF_TEST(ObjectAssets_CollectMaterials, 0x3829b0)
{
    Fixture fixture(ctx);
    uint32_t found = 0;
    fixture.Run("ObjectAssets_CollectMaterials", 2000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, true);
        const size_t before = c.collector->mMaterialNames.size();
        c.Call<void>(0x3829b0, MemberAddress<&Collector::CollectMaterials>(), &object);
        found += c.collector->mMaterialNames.size() > before;
    });
    fuzz::RequireOccurred(ctx, "a material added", found, 50);
}

DIFF_TEST(ObjectAssets_CollectTextures, 0x382f90)
{
    Fixture fixture(ctx);
    uint32_t effects = 0, others = 0;
    fixture.Run("ObjectAssets_CollectTextures", 3000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, true);
        const cRZString material(kNames[rng() % kNameCount]);
        const bool effect = rng() % 2 != 0;
        const size_t textures = c.collector->mTextureNames.size(), effectTextures = c.collector->mEffectTextures.size();
        c.Call<void>(0x382f90, MemberAddress<&Collector::CollectTextures>(), &object, &material, fuzz::DirtyBool(effect));
        others += c.collector->mTextureNames.size() > textures;
        effects += c.collector->mEffectTextures.size() > effectTextures;
    });
    fuzz::RequireOccurred(ctx, "an effect's texture added", effects, 50);
    fuzz::RequireOccurred(ctx, "another texture added", others, 50);
}

DIFF_TEST(ObjectAssets_ReportNames, 0x3872e0)
{
    Fixture fixture(ctx);
    uint32_t names = 0;
    fixture.Run("ObjectAssets_ReportNames", 100, [&](Case &c, std::mt19937 &) {
        c.Call<void>(0x3872e0, MemberAddress<&Collector::ReportNames>(), &c.collector->mModelNames);
        names += !c.collector->mModelNames.empty();
    });
    fuzz::RequireOccurred(ctx, "names walked", names);
}
