// Differential tests for what cTSObjectAssetCollector saves to an object's package (src/ts/cTSObjectAssetCollectorSave.cpp):
// 0x38a5c0 (SaveObjects), 0x386680 (SaveAudioFiles), 0x38a0f0 (SaveAudioDirectories), 0x38aa40 (SaveLightingFiles), 0x383670
// (WriteEffectsScript), 0x3802f0 (SaveEffects), 0x38ae60 (SaveLights), 0x38b730 (SaveShape), 0x38a7a0 (SaveGeometry), 0x38ba40
// (SaveTextures) and 0x38b490 (SaveResource); then what each list of the collector is saved with: 0x38b2e0 (SaveModels), 0x38bc00
// (SaveAttachedModels), 0x38b9d0 (SaveShapes), 0x38b220 (SaveMaterialDefinitions), 0x389b20 (SaveAnimations) and 0x38a560 (SaveScenes).
//
// Each case calls the original at its RVA on a collector of the game's constructor and ours on another, on the same drawn world
// (ts_object_asset_collector_fx.h and _save_fx.h). Compared: every call in order with its arguments (keys, paths, lines and
// bytes by content), the results, every member and every count.
//
// Narrowings:
// - 0x38ae60 (SaveLights) and 0x38b730 (SaveShape): a resource always has a private copy, and the copy its resource face (called
//   unchecked, 0x38afb4 and 0x38afda; 0x38b8bd and 0x38b8da).
// - 0x38a7a0 (SaveGeometry): the same (0x38a852 and 0x38a932), and a geometry always has its container (0x38a844).
// - 0x3802f0 (SaveEffects): the framework always makes the effects parser (called unchecked, 0x3804f7).
// - 0x38a5c0 (SaveObjects): the target always has its segment face (called unchecked, 0x38a67c).
#include "ts_object_asset_collector_save_fx.h"

using namespace oac_test;

DIFF_TEST(ObjectAssets_SaveObjects, 0x38a5c0)
{
    SaveFixture fixture(ctx);
    uint32_t one = 0, several = 0, moved = 0;
    fixture.Run("ObjectAssets_SaveObjects", 6000, [&](Case &c, std::mt19937 &rng) {
        for (CollectedObject &object : c.collector->mObjects)
            if (rng() % 6 == 0) object.mGroup = 0;
        const size_t objects = c.collector->mObjects.size();
        c.Call<void>(0x38a5c0, MemberAddress<&Collector::SaveObjects>(), &M(mTarget));
        const bool saved = CallsOf(M(mTargetDb), 10) != 0;
        one += objects == 1 && saved;
        several += objects > 1 && saved;
        moved += CallsOf(M(mTargetDb), 28);
    });
    fuzz::RequireOccurred(ctx, "one object", one, 100);
    fuzz::RequireOccurred(ctx, "several objects", several, 100);
    fuzz::RequireOccurred(ctx, "a definition moved to the end", moved, 100);
}

DIFF_TEST(ObjectAssets_SaveAudioFiles, 0x386680)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0;
    fixture.Run("ObjectAssets_SaveAudioFiles", 1000, [&](Case &c, std::mt19937 &rng) {
        for (uint32_t n = rng() % 5; n; --n) c.collector->mAudioFiles.insert(cRZString(kSoundFiles[rng() % 7]));
        c.Call<void>(0x386680, MemberAddress<&Collector::SaveAudioFiles>(), &M(mTarget));
        several += CallsOf(M(mTargetFile), 21) > 1;
    });
    fuzz::RequireOccurred(ctx, "several files", several, 100);
}

DIFF_TEST(ObjectAssets_SaveAudioDirectories, 0x38a0f0)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0;
    fixture.Run("ObjectAssets_SaveAudioDirectories", 1000, [&](Case &c, std::mt19937 &) {
        c.Call<void>(0x38a0f0, MemberAddress<&Collector::SaveAudioDirectories>(), &M(mTarget));
        several += c.collector->mFoundAudioDirectories.size() > 1 && CallsOf(M(mTargetFile), 21) > 3;
    });
    fuzz::RequireOccurred(ctx, "files of several directories", several, 100);
}

DIFF_TEST(ObjectAssets_SaveLightingFiles, 0x38aa40)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0;
    fixture.Run("ObjectAssets_SaveLightingFiles", 1000, [&](Case &c, std::mt19937 &) {
        c.Call<void>(0x38aa40, MemberAddress<&Collector::SaveLightingFiles>(), &M(mTarget));
        several += c.collector->mFoundLightingDirectories.size() > 1 && CallsOf(M(mTargetFile), 21) > 1;
    });
    fuzz::RequireOccurred(ctx, "files for several models", several, 100);
}

DIFF_TEST(ObjectAssets_WriteEffectsScript, 0x383670)
{
    SaveFixture fixture(ctx);
    uint32_t written = 0, notWritten = 0;
    fixture.Run("ObjectAssets_WriteEffectsScript", 500, [&](Case &c, std::mt19937 &rng) {
        const cRZString path(rng() % 2 ? "C:\\Pack\\_temp_1" : "script");
        const bool answer = c.Test(0x383670, MemberAddress<&Collector::WriteEffectsScript>(), &path);
        written += answer && c.collector->mEffectFiles.size() > 1;
        notWritten += !answer;
    });
    fuzz::RequireOccurred(ctx, "a script of several files", written, 50);
    fuzz::RequireOccurred(ctx, "no script", notWritten, 50);
}

DIFF_TEST(ObjectAssets_SaveEffects, 0x3802f0)
{
    SaveFixture fixture(ctx);
    uint32_t saved = 0;
    fixture.Run("ObjectAssets_SaveEffects", 1500, [&](Case &c, std::mt19937 &rng) {
        if (rng() % 100 == 0) gFilesExist = 10; // no name left for a temporary file
        c.Call<void>(0x3802f0, MemberAddress<&Collector::SaveEffects>(), &M(mTarget));
        saved += CallsOf(M(mPersist), 38) && CallsOf(M(mTargetFile), 34);
    });
    fuzz::RequireOccurred(ctx, "effects saved", saved, 100);
}

DIFF_TEST(ObjectAssets_SaveLights, 0x38ae60)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0;
    fixture.Run("ObjectAssets_SaveLights", 1000, [&](Case &c, std::mt19937 &) {
        c.Call<void>(0x38ae60, MemberAddress<&Collector::SaveLights>(), &M(mTarget));
        several += CallsOf(X(xCopyResource), 12) > 1;
    });
    fuzz::RequireOccurred(ctx, "several lights", several, 100);
}

DIFF_TEST(ObjectAssets_SaveShape, 0x38b730)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0;
    fixture.Run("ObjectAssets_SaveShape", 1000, [&](Case &c, std::mt19937 &rng) {
        c.Call<void>(0x38b730, MemberAddress<&Collector::SaveShape>(), &M(mShape0 + rng() % kShapes), &M(mTarget));
        several += CallsOf(X(xMesh), 56) > 1;
    });
    fuzz::RequireOccurred(ctx, "several geometries", several, 100);
}

DIFF_TEST(ObjectAssets_SaveGeometry, 0x38a7a0)
{
    SaveFixture fixture(ctx);
    fixture.Run("ObjectAssets_SaveGeometry", 500, [&](Case &c, std::mt19937 &rng) {
        c.Call<void>(0x38a7a0, MemberAddress<&Collector::SaveGeometry>(), &X(xGeometry0 + rng() % kGeometries), &M(mTarget));
    });
}

DIFF_TEST(ObjectAssets_SaveTextures, 0x38ba40)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0;
    fixture.Run("ObjectAssets_SaveTextures", 1000, [&](Case &c, std::mt19937 &rng) {
        const uint32_t group = 0x1c050000;
        const uint32_t *const inGroup = rng() % 2 ? &group : nullptr;
        c.Call<void>(0x38ba40, MemberAddress<&Collector::SaveTextures>(), &c.collector->mTextureNames, &M(mTarget), inGroup);
        several += CallsOf(X(xImage), 5) > 1;
    });
    fuzz::RequireOccurred(ctx, "several textures", several, 100);
}

DIFF_TEST(ObjectAssets_SaveResource, 0x38b490)
{
    SaveFixture fixture(ctx);
    fixture.Run("ObjectAssets_SaveResource", 1000, [&](Case &c, std::mt19937 &rng) {
        const uint32_t group = rng() % 3 ? 0x7f000000 + rng() % 5 : 0;
        const uint32_t *const inGroup = rng() % 2 ? &group : nullptr;
        const char *const suffix = rng() % 2 ? "_txtr" : "_a_longer_suffix_than_most";
        c.Call<void>(0x38b490, MemberAddress<&Collector::SaveResource>(), &X(xResource0 + rng() % kResources), &M(mTarget), suffix, inGroup);
    });
}

DIFF_TEST(ObjectAssets_SaveModels, 0x38b2e0)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0;
    fixture.Run("ObjectAssets_SaveModels", 1000, [&](Case &c, std::mt19937 &rng) {
        const uint32_t group = 0x1c050000;
        const uint32_t *const inGroup = rng() % 2 ? &group : nullptr;
        c.Call<void>(0x38b2e0, MemberAddress<&Collector::SaveModels>(), &M(mTarget), inGroup);
        several += c.collector->mModels.size() > 1;
    });
    fuzz::RequireOccurred(ctx, "several models", several, 100);
}

DIFF_TEST(ObjectAssets_SaveAttachedModels, 0x38bc00)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0;
    fixture.Run("ObjectAssets_SaveAttachedModels", 1000, [&](Case &c, std::mt19937 &rng) {
        const uint32_t group = 0x1c050000;
        const uint32_t *const inGroup = rng() % 2 ? &group : nullptr;
        c.Call<void>(0x38bc00, MemberAddress<&Collector::SaveAttachedModels>(), &M(mTarget), inGroup);
        several += c.collector->mAttachedModels.size() > 1;
    });
    fuzz::RequireOccurred(ctx, "several models", several, 100);
}

DIFF_TEST(ObjectAssets_SaveShapes, 0x38b9d0)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0;
    fixture.Run("ObjectAssets_SaveShapes", 1000, [&](Case &c, std::mt19937 &) {
        c.Call<void>(0x38b9d0, MemberAddress<&Collector::SaveShapes>(), &M(mTarget));
        several += c.collector->mShapes.size() > 1;
    });
    fuzz::RequireOccurred(ctx, "several shapes", several, 100);
}

DIFF_TEST(ObjectAssets_SaveMaterialDefinitions, 0x38b220)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0, noManager = 0;
    fixture.Run("ObjectAssets_SaveMaterialDefinitions", 1000, [&](Case &c, std::mt19937 &rng) {
        const uint32_t group = 0x1c050000;
        const uint32_t *const inGroup = rng() % 2 ? &group : nullptr;
        if (rng() % 8 == 0) c.collector->mMaterials = nullptr;
        c.Call<void>(0x38b220, MemberAddress<&Collector::SaveMaterialDefinitions>(), &c.collector->mMaterialNames, &M(mTarget), inGroup);
        several += c.collector->mMaterials && c.collector->mMaterialNames.size() > 1;
        noManager += !c.collector->mMaterials;
    });
    fuzz::RequireOccurred(ctx, "several materials", several, 100);
    fuzz::RequireOccurred(ctx, "no material manager", noManager, 50);
}

DIFF_TEST(ObjectAssets_SaveAnimations, 0x389b20)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0;
    fixture.Run("ObjectAssets_SaveAnimations", 1000, [&](Case &c, std::mt19937 &rng) {
        if (rng() % 3 == 0) c.collector->mAnimations.emplace_back();
        c.Call<void>(0x389b20, MemberAddress<&Collector::SaveAnimations>(), &M(mTarget));
        several += c.collector->mAnimations.size() > 1;
    });
    fuzz::RequireOccurred(ctx, "several animations", several, 100);
}

DIFF_TEST(ObjectAssets_SaveScenes, 0x38a560)
{
    SaveFixture fixture(ctx);
    uint32_t several = 0;
    fixture.Run("ObjectAssets_SaveScenes", 1000, [&](Case &c, std::mt19937 &rng) {
        if (rng() % 3 == 0) c.collector->mScenes.emplace_back();
        c.Call<void>(0x38a560, MemberAddress<&Collector::SaveScenes>(), &M(mTarget));
        several += c.collector->mScenes.size() > 1;
    });
    fuzz::RequireOccurred(ctx, "several scenes", several, 100);
}
