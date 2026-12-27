// Differential tests for what cTSObjectAssetCollector reads from and writes to packages (src/ts/cTSObjectAssetCollector.cpp):
// 0x384530 (SetObject), 0x3834b0 (CopyTranslatedPackages), 0x380d90 (CopyObjectPackages), 0x384770 (FindLeadDefinition),
// 0x38b120 (SaveMaterials) and 0x384b50 (WritePicture).
//
// Each case calls the original at its RVA on a collector of the game's constructor and ours on another, on the same drawn
// world (ts_object_asset_collector_fx.h): packages with keys, records, reference lists of versions -1 to 3 (now and then with
// a wrong first word), queries that fail with or without filling their out pointer. Compared: every call in order with its
// arguments and the bytes written, the result, the out values, every member and every count.
//
// Narrowings:
// - 0x380d90 (CopyObjectPackages): an opened reference list always gives its serial record (the original calls slot 13 of the
//   query's answer unchecked, 0x380fd8), and the record is never shorter than its count says for the words the original reads.
#include "ts_object_asset_collector_fx.h"

using namespace oac_test;

DIFF_TEST(ObjectAssets_SetObject, 0x384530)
{
    Fixture fixture(ctx);
    uint32_t named = 0, noPackage = 0, same = 0;
    fixture.Run("ObjectAssets_SetObject", 3000, [&](Case &c, std::mt19937 &rng) {
        CollectedObject object = MakeObject(rng, rng() % 3 != 0);
        cITSObjectSelector *const selector = rng() % 8 ? As<cITSObjectSelector>(M(mSelector0 + rng() % kSelectors)) : nullptr;
        same += object.mSelector.Get() == selector;
        c.Call<void>(0x384530, MemberAddress<&Collector::SetObject>(), &object, selector);
        DumpObject(c.log, object);
        named += object.mNameGroup != -1;
        noPackage += object.mGroup == 0;
    });
    fuzz::RequireOccurred(ctx, "a group for the file's name", named, 100);
    fuzz::RequireOccurred(ctx, "an object without a package", noPackage);
    fuzz::RequireOccurred(ctx, "the selector it had", same);
}

DIFF_TEST(ObjectAssets_CopyTranslatedPackages, 0x3834b0)
{
    Fixture fixture(ctx);
    uint32_t packages = 0;
    fixture.Run("ObjectAssets_CopyTranslatedPackages", 1000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, true);
        c.Call<void>(0x3834b0, MemberAddress<&Collector::CopyTranslatedPackages>(), &object, &M(mTarget));
        packages += gWorld.segments;
    });
    fuzz::RequireOccurred(ctx, "a package to copy", packages, 100);
}

DIFF_TEST(ObjectAssets_CopyObjectPackages, 0x380d90)
{
    Fixture fixture(ctx);
    uint32_t copied = 0, failed = 0, lists = 0;
    fixture.Run("ObjectAssets_CopyObjectPackages", 6000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, true);
        gWorld.words.clear();
        const bool done = c.Test(0x380d90, MemberAddress<&Collector::CopyObjectPackages>(), &object, &M(mTarget));
        copied += done && gWorld.segments > 1;
        failed += !done && !gWorld.words.empty();
        lists += done && gWorld.words.size() > 3;
    });
    fuzz::RequireOccurred(ctx, "several packages copied", copied, 100);
    fuzz::RequireOccurred(ctx, "a reference list with keys copied", lists, 100);
    fuzz::RequireOccurred(ctx, "an unreadable reference list", failed, 20);
}

DIFF_TEST(ObjectAssets_FindLeadDefinition, 0x384770)
{
    Fixture fixture(ctx);
    uint32_t found = 0, missing = 0;
    fixture.Run("ObjectAssets_FindLeadDefinition", 4000, [&](Case &c, std::mt19937 &rng) {
        int32_t guid = 0x55555555;
        cGZPersistResourceKey key{1, 2, 3, 4};
        const bool wantGuid = rng() % 5 != 0, wantKey = rng() % 5 != 0;
        const bool answer = c.Test(0x384770, MemberAddress<&Collector::FindLeadDefinition>(), &M(mSegment0),
                                   wantGuid ? &guid : nullptr, wantKey ? &key : nullptr);
        for (uint32_t word : {uint32_t(guid), key.type, key.group, key.instance, key.resource}) c.log.push_back(word);
        (answer ? found : missing) += 1;
    });
    fuzz::RequireOccurred(ctx, "a definition found", found, 100);
    fuzz::RequireOccurred(ctx, "none found", missing, 100);
}

DIFF_TEST(ObjectAssets_SaveMaterials, 0x38b120)
{
    Fixture fixture(ctx);
    uint32_t saved = 0;
    fixture.Run("ObjectAssets_SaveMaterials", 1000, [&](Case &c, std::mt19937 &) {
        c.Call<void>(0x38b120, MemberAddress<&Collector::SaveMaterials>(), &M(mSegment0));
        saved += c.collector->mMaterialEntries.size() > 1;
    });
    fuzz::RequireOccurred(ctx, "several materials", saved, 50);
}

DIFF_TEST(ObjectAssets_WritePicture, 0x384b50)
{
    Fixture fixture(ctx);
    uint32_t written = 0, notWritten = 0;
    fixture.Run("ObjectAssets_WritePicture", 2000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, rng() % 6 != 0);
        const cRZString directory(rng() % 2 ? "C:\\Pictures of the collected objects\\" : "");
        const cRZString name(kNames[rng() % kNameCount]);
        (c.Test(0x384b50, MemberAddress<&Collector::WritePicture>(), &object, &directory, &name) ? written : notWritten) += 1;
    });
    fuzz::RequireOccurred(ctx, "a picture written", written, 100);
    fuzz::RequireOccurred(ctx, "none written", notWritten, 100);
}
