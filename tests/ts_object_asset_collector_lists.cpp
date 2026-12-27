// Differential tests for what cTSObjectAssetCollector lists from an object's string tables and finds by the lists
// (src/ts/cTSObjectAssetCollector.cpp): 0x385190 (AddStrings), 0x384d30 (AddStringLists), 0x382c80 (ListModels), 0x382660
// (ListEffects), 0x3823f0 (ListScenes), 0x382ef0 (ListSounds), 0x3817a0 (ListAnimations), 0x385e90 (CollectModels), 0x382f10
// (CollectAllTextures); and for helpers that need the same world: 0x284a10 (AppendWalkAnimationNames), 0x1c858d
// (IsExistingDirectory) and 0x1c85f3 (IsExistingPath).
//
// Each case calls the original at its RVA on a collector of the game's constructor and ours on one of ours, on the same drawn world
// (ts_object_asset_collector_pack_fx.h): string tables missing, or handed out by a call that answers false. Compared: every call
// in order with its arguments, the results, every member and every count.
#include "ts_object_asset_collector_pack_fx.h"

using namespace oac_test;

namespace {

// A member that adds the names of one of the object's string tables to one set of the collector.
template <auto Member> void CompareList(difftest::Context &ctx, const char *name, uint32_t rva, NameSet Collector::*set)
{
    PackFixture fixture(ctx);
    uint32_t added = 0;
    fixture.Run(name, 300, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, rng() % 8 != 0);
        const size_t before = (c.collector->*set).size();
        c.Call<void>(rva, MemberAddress<Member>(), &object);
        added += (c.collector->*set).size() > before;
    });
    fuzz::RequireOccurred(ctx, "a name added", added, 50);
}

} // namespace

DIFF_TEST(ObjectAssets_AddStrings, 0x385190)
{
    PackFixture fixture(ctx);
    uint32_t added = 0;
    fixture.Run("ObjectAssets_AddStrings", 500, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, rng() % 8 != 0);
        const size_t before = c.collector->mModelNames.size();
        c.Call<void>(0x385190, MemberAddress<&Collector::AddStrings>(), &object, uint32_t(rng() % 0x5000), &c.collector->mModelNames);
        added += c.collector->mModelNames.size() > before + 1;
    });
    fuzz::RequireOccurred(ctx, "several names added", added, 50);
}

DIFF_TEST(ObjectAssets_AddStringLists, 0x384d30)
{
    PackFixture fixture(ctx);
    uint32_t added = 0;
    fixture.Run("ObjectAssets_AddStringLists", 500, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, rng() % 8 != 0);
        const size_t before = c.collector->mAnimationNames.size();
        c.Call<void>(0x384d30, MemberAddress<&Collector::AddStringLists>(), &object, uint32_t(rng() % 0x5000), &c.collector->mAnimationNames);
        added += c.collector->mAnimationNames.size() > before + 1;
    });
    fuzz::RequireOccurred(ctx, "several names added", added, 50);
}

DIFF_TEST(ObjectAssets_ListModels, 0x382c80) { CompareList<&Collector::ListModels>(ctx, "ObjectAssets_ListModels", 0x382c80, &Collector::mModelNames); }
DIFF_TEST(ObjectAssets_ListEffects, 0x382660) { CompareList<&Collector::ListEffects>(ctx, "ObjectAssets_ListEffects", 0x382660, &Collector::mEffectNames); }
DIFF_TEST(ObjectAssets_ListScenes, 0x3823f0) { CompareList<&Collector::ListScenes>(ctx, "ObjectAssets_ListScenes", 0x3823f0, &Collector::mSceneNames); }
DIFF_TEST(ObjectAssets_ListSounds, 0x382ef0) { CompareList<&Collector::ListSounds>(ctx, "ObjectAssets_ListSounds", 0x382ef0, &Collector::mListedSoundNames); }
DIFF_TEST(ObjectAssets_ListAnimations, 0x3817a0)
{
    CompareList<&Collector::ListAnimations>(ctx, "ObjectAssets_ListAnimations", 0x3817a0, &Collector::mAnimationNames);
}

DIFF_TEST(ObjectAssets_AppendWalkAnimationNames, 0x284a10)
{
    PackFixture fixture(ctx);
    uint32_t several = 0, noNames = 0;
    fixture.Run("ObjectAssets_AppendWalkAnimationNames", 300, [&](Case &c, std::mt19937 &rng) {
        std::vector<cRZString> names;
        if (rng() % 2) names.emplace_back("already there");
        const bool wanted = rng() % 4 != 0;
        void *const set = rng() % 2 ? &K(pDefinitionFile) : nullptr; // passed on only
        c.CallFree<void>(0x284a10, reinterpret_cast<void *>(&AppendWalkAnimationNames), uint32_t(0x7f000000 + rng() % 5),
                         wanted ? &names : nullptr, set);
        for (const cRZString &name : names) DumpText(c.log, name);
        several += names.size() > 2;
        noNames += !wanted;
    });
    fuzz::RequireOccurred(ctx, "several names", several, 100);
    fuzz::RequireOccurred(ctx, "no list of names", noNames, 50);
}

DIFF_TEST(ObjectAssets_CollectModels, 0x385e90)
{
    PackFixture fixture(ctx);
    uint32_t added = 0, shapes = 0, lights = 0;
    fixture.Run("ObjectAssets_CollectModels", 3000, [&](Case &c, std::mt19937 &) {
        const Collector &collector = *c.collector;
        const size_t modelsBefore = collector.mModels.size(), shapesBefore = collector.mShapes.size(), lightsBefore = collector.mLights.size();
        c.Call<void>(0x385e90, MemberAddress<&Collector::CollectModels>(), nullptr);
        added += collector.mModels.size() > modelsBefore + 1;
        shapes += collector.mShapes.size() > shapesBefore;
        lights += collector.mLights.size() > lightsBefore;
    });
    fuzz::RequireOccurred(ctx, "several models added", added, 50);
    fuzz::RequireOccurred(ctx, "a shape added", shapes, 100);
    fuzz::RequireOccurred(ctx, "a light added", lights, 100);
}

DIFF_TEST(ObjectAssets_CollectAllTextures, 0x382f10)
{
    PackFixture fixture(ctx);
    uint32_t effects = 0, others = 0;
    fixture.Run("ObjectAssets_CollectAllTextures", 1000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, true);
        const size_t textures = c.collector->mTextureNames.size(), effectTextures = c.collector->mEffectTextures.size();
        c.Call<void>(0x382f10, MemberAddress<&Collector::CollectAllTextures>(), &object);
        others += c.collector->mTextureNames.size() > textures;
        effects += c.collector->mEffectTextures.size() > effectTextures;
    });
    fuzz::RequireOccurred(ctx, "an effect's texture added", effects, 50);
    fuzz::RequireOccurred(ctx, "another texture added", others, 50);
}

DIFF_TEST(ObjectAssets_IsExistingDirectory, 0x1c858d)
{
    PackFixture fixture(ctx);
    uint32_t existing = 0;
    fixture.Run("ObjectAssets_IsExistingDirectory", 200, [&](Case &c, std::mt19937 &rng) {
        cRZFileName path((cRZString(kFilePaths[rng() % 8])));
        using Fn = uint32_t(__thiscall *)(cRZFileName *);
        const Fn function = c.ours ? reinterpret_cast<Fn>(&IsExistingDirectory) : ctx.Original<Fn>(0x1c858d);
        const uint32_t answer = function(&path) & 0xff;
        c.log.push_back(answer);
        existing += answer;
    });
    fuzz::RequireOccurred(ctx, "a directory", existing, 50);
}

DIFF_TEST(ObjectAssets_IsExistingPath, 0x1c85f3)
{
    PackFixture fixture(ctx);
    uint32_t files = 0, directories = 0;
    fixture.Run("ObjectAssets_IsExistingPath", 400, [&](Case &c, std::mt19937 &rng) {
        const char *const text = kFilePaths[rng() % 8];
        cRZFileName path((cRZString(text)));
        gFilesExist = 5;
        using Fn = uint32_t(__thiscall *)(cRZFileName *);
        const Fn function = c.ours ? reinterpret_cast<Fn>(&IsExistingPath) : ctx.Original<Fn>(0x1c85f3);
        const uint32_t answer = function(&path) & 0xff;
        c.log.push_back(answer);
        (text[0] == 'C' ? files : directories) += answer;
    });
    fuzz::RequireOccurred(ctx, "a file", files, 20);
    fuzz::RequireOccurred(ctx, "a directory", directories, 50);
}
