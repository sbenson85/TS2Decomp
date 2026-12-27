// Differential tests for what cTSObjectAssetCollector finds by name (src/ts/cTSObjectAssetCollector.cpp): 0x3853c0 (ReadStrings),
// 0x386020 (FindModel), 0x380700 (AddDistantModels), 0x3861d0 (CollectAttachedModels), 0x385c90 (CollectScenes), 0x385910
// (CollectAnimations) and 0x389050 (ReadEffectsConfiguration).
//
// Each case calls the original at its RVA on a collector of the game's constructor and ours on another, on the same drawn world
// (ts_object_asset_collector_fx.h and _save_fx.h): resources missing, or handed out by a call that answers false; names with and
// without their type's ending, in other cases and in a group. Compared: every call in order with its arguments, the results,
// every member and every count.
#include "ts_object_asset_collector_save_fx.h"

using namespace oac_test;

DIFF_TEST(ObjectAssets_ReadStrings, 0x3853c0)
{
    SaveFixture fixture(ctx);
    uint32_t read = 0;
    fixture.Run("ObjectAssets_ReadStrings", 1000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, rng() % 6 != 0);
        std::vector<cRZString> strings;
        if (rng() % 3 == 0) strings.emplace_back("already there");
        const size_t before = strings.size();
        c.Call<void>(0x3853c0, MemberAddress<&Collector::ReadStrings>(), &object, uint32_t(rng() % 0x5000), &strings);
        c.log.push_back(uint32_t(strings.size()));
        for (const cRZString &text : strings) DumpText(c.log, text);
        read += strings.size() > before + 1;
    });
    fuzz::RequireOccurred(ctx, "several strings read", read, 100);
}

DIFF_TEST(ObjectAssets_FindModel, 0x386020)
{
    SaveFixture fixture(ctx);
    uint32_t found = 0, missing = 0;
    fixture.Run("ObjectAssets_FindModel", 2000, [&](Case &c, std::mt19937 &rng) {
        const cRZString name(kResourceNames[rng() % kResourceNameCount]);
        void *model = nullptr;
        const bool answer = c.Test(0x386020, MemberAddress<&Collector::FindModel>(), &name, uint32_t(rng()), &model);
        c.log.push_back(svcfx::Norm(P(model)));
        (answer ? found : missing) += 1;
    });
    fuzz::RequireOccurred(ctx, "a model found", found, 100);
    fuzz::RequireOccurred(ctx, "none found", missing, 100);
}

DIFF_TEST(ObjectAssets_AddDistantModels, 0x380700)
{
    SaveFixture fixture(ctx);
    uint32_t added = 0;
    fixture.Run("ObjectAssets_AddDistantModels", 1000, [&](Case &c, std::mt19937 &) {
        const size_t before = c.collector->mModelNames.size();
        c.Call<void>(0x380700, MemberAddress<&Collector::AddDistantModels>(), nullptr);
        added += c.collector->mModelNames.size() > before + 1;
    });
    fuzz::RequireOccurred(ctx, "several models added", added, 100);
}

DIFF_TEST(ObjectAssets_CollectAttachedModels, 0x3861d0)
{
    SaveFixture fixture(ctx);
    uint32_t added = 0;
    fixture.Run("ObjectAssets_CollectAttachedModels", 3000, [&](Case &c, std::mt19937 &rng) {
        if (rng() % 10 == 0) c.collector->mResources = nullptr;
        const size_t before = c.collector->mAttachedModels.size();
        c.Call<void>(0x3861d0, MemberAddress<&Collector::CollectAttachedModels>(), nullptr);
        added += c.collector->mAttachedModels.size() > before;
    });
    fuzz::RequireOccurred(ctx, "a model added", added, 100);
}

DIFF_TEST(ObjectAssets_CollectScenes, 0x385c90)
{
    SaveFixture fixture(ctx);
    uint32_t added = 0;
    fixture.Run("ObjectAssets_CollectScenes", 1000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, true);
        const size_t scenes = c.collector->mScenes.size(), animations = c.collector->mAnimationNames.size();
        c.Call<void>(0x385c90, MemberAddress<&Collector::CollectScenes>(), &object);
        added += c.collector->mScenes.size() > scenes + 1 && c.collector->mAnimationNames.size() > animations;
    });
    fuzz::RequireOccurred(ctx, "several scenes with animations added", added, 50);
}

DIFF_TEST(ObjectAssets_CollectAnimations, 0x385910)
{
    SaveFixture fixture(ctx);
    uint32_t dropped = 0, jigs = 0;
    fixture.Run("ObjectAssets_CollectAnimations", 2000, [&](Case &c, std::mt19937 &rng) {
        if (rng() % 10 == 0) c.collector->mSceneSystem = nullptr;
        // A jig's own name may be listed: missing when it is looked up, found as the jig, it stays.
        if (rng() % 2) c.collector->mAnimationNames.insert(cRZString("chair-iktransjig"));
        if (rng() % 2) c.collector->mAnimationNames.insert(cRZString("chair"));
        const size_t names = c.collector->mAnimationNames.size(), animations = c.collector->mAnimations.size();
        c.Call<void>(0x385910, MemberAddress<&Collector::CollectAnimations>(), nullptr);
        dropped += c.collector->mAnimationNames.size() < names;
        jigs += c.collector->mAnimations.size() > animations + names;
    });
    fuzz::RequireOccurred(ctx, "names dropped", dropped, 100);
    fuzz::RequireOccurred(ctx, "more animations than names: a jig's", jigs, 50);
}

DIFF_TEST(ObjectAssets_ReadEffectsConfiguration, 0x389050)
{
    SaveFixture fixture(ctx);
    uint32_t read = 0;
    fixture.Run("ObjectAssets_ReadEffectsConfiguration", 500, [&](Case &c, std::mt19937 &rng) {
        const cRZString fileName(rng() % 2 ? "effects.ini" : "");
        const size_t before = c.collector->mAudioFiles.size();
        c.Call<void>(0x389050, MemberAddress<&Collector::ReadEffectsConfiguration>(), &fileName);
        read += c.collector->mAudioFiles.size() > before;
    });
    fuzz::RequireOccurred(ctx, "a configuration read", read, 50);
}
