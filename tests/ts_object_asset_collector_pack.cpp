// Differential tests for cTSObjectAssetCollector's jobs (src/ts/cTSObjectAssetCollectorPack.cpp): 0x381ea0 (Collect), 0x386b30
// (Update), 0x387680 (PackConfiguration), 0x389b80 (WritePackage) and 0x383b10 (WriteDescription).
//
// Each case calls the original at its RVA on a collector of the game's constructor and ours on one of ours, on the same drawn world
// (ts_object_asset_collector_pack_fx.h). All they call of the collector runs for real, so a case is a whole job: the
// configuration read, the packages opened, the assets listed and found, the package, picture and description written. Compared:
// every call in order with its arguments, the results, every member and every count.
//
// Narrowings:
// - 0x387680 (PackConfiguration): of the objects of the packages, one is always known. With none the original describes and
//   pictures the object at the start of an empty vector (0x388d5f, 0x388e30).
// - the same: a package or source directory that exists has a segment (used unchecked, 0x38815e), and there is a
//   material catalogue (used unchecked, 0x388993 and 0x3889d8).
// - 0x383b10 (WriteDescription): the framework gives the common system (used unchecked, 0x383f7c), and the file writer is an
//   XML writer (used unchecked, 0x383c0f).
// - 0x389b80 (WritePackage): the package opened always has its segment (used unchecked, 0x389c4a).
// - all but 0x383b10: the texts of the string pool have 32 digits or more (GuidDigits prints an address for a shorter one), and its
//   counting is compared as a net count (ts_object_asset_collector_pack_fx.h).
#include "ts_object_asset_collector_pack_fx.h"

using namespace oac_test;

DIFF_TEST(ObjectAssets_WriteDescription, 0x383b10)
{
    PackFixture fixture(ctx);
    uint32_t written = 0, notWritten = 0;
    fixture.Run("ObjectAssets_WriteDescription", 1000, [&](Case &c, std::mt19937 &rng) {
        const CollectedObject object = MakeObject(rng, rng() % 8 != 0);
        PackedObject packed;
        packed.mSize = rng() % 3 ? uint32_t(rng()) : 0;
        if (rng() % 8) packed.mSegment.Assign(As<cIGZPersistDBSegment>(M(mTargetDb)));
        const bool answer = c.Test(0x383b10, MemberAddress<&Collector::WriteDescription>(), &object, &K(pDefinitionFile), &packed);
        written += answer && c.collector->mIdentifiers.size() > 1;
        notWritten += !answer;
    });
    fuzz::RequireOccurred(ctx, "a description with several identifiers", written, 100);
    fuzz::RequireOccurred(ctx, "none written", notWritten, 100);
}

DIFF_TEST(ObjectAssets_WritePackage, 0x389b80)
{
    PackFixture fixture(ctx);
    uint32_t packed = 0, notOpened = 0, properties = 0, computed = 0;
    fixture.Run("ObjectAssets_WritePackage", 1500, [&](Case &c, std::mt19937 &rng) {
        const cRZString directory(kDirectories[rng() % 3]), name(rng() % 4 ? "lamp.package" : "");
        IdentifierMap &identifiers = c.collector->mIdentifiers;
        for (const uint32_t handle : {0x1003u, 0x1007u}) // "crc" and "version"
            if (rng() % 2) identifiers.emplace(nGZSceneGraph::OwnedCell(handle), nGZSceneGraph::OwnedCell(0x3000 + rng() % 5));
        PackedObject result;
        result.mSize = 0x55;
        c.Call<void>(0x389b80, MemberAddress<&Collector::WritePackage>(), &directory, &name, &result);
        c.log.push_back(result.mSize);
        c.log.push_back(svcfx::Norm(P(result.mSegment.Get())));
        (result.mSegment ? packed : notOpened) += 1;
        properties += gPropertiesWritten > 1;
        computed += result.mSegment && gPropertiesWritten == 0;
    });
    fuzz::RequireOccurred(ctx, "a package written", packed, 100);
    fuzz::RequireOccurred(ctx, "one that cannot be opened", notOpened, 50);
    fuzz::RequireOccurred(ctx, "several properties written", properties, 100);
    fuzz::RequireOccurred(ctx, "a key computed", computed, 100);
}

DIFF_TEST(ObjectAssets_Collect, 0x381ea0)
{
    PackFixture fixture(ctx);
    uint32_t collected = 0, notCollected = 0;
    fixture.Run("ObjectAssets_Collect", 600, [&](Case &c, std::mt19937 &rng) {
        const cRZString name(rng() % 8 ? "lamp" : "");
        gObjectsFound = rng() % 2; // the object may be unknown here
        void *const face = static_cast<cITSObjectAssetCollector *>(c.collector);
        const auto collect = reinterpret_cast<uint32_t(__thiscall *)(void *, uint32_t, const cRZString *)>((*static_cast<void ***>(face))[5]);
        const uint32_t answer = collect(face, uint32_t(rng()), &name) & 0xff;
        c.log.push_back(answer);
        (answer ? collected : notCollected) += 1;
    });
    fuzz::RequireOccurred(ctx, "an object collected", collected, 100);
    fuzz::RequireOccurred(ctx, "none", notCollected, 50);
}

DIFF_TEST(ObjectAssets_PackConfiguration, 0x387680)
{
    PackFixture fixture(ctx);
    uint32_t several = 0, none = 0;
    fixture.Run("ObjectAssets_PackConfiguration", 1500, [&](Case &c, std::mt19937 &rng) {
        c.collector->mMaterialCatalog.Assign(As<cITSMaterialCatalog>(M(mCatalog)));
        if (rng() % 4) gFilesExist = 9;
        cRZFileName configuration((cRZString("C:\\Watched\\lamp.ini")));
        const cRZString directory("C:\\Watched\\Output\\lamp/");
        c.Call<void>(0x387680, MemberAddress<&Collector::PackConfiguration>(), &configuration, &directory);
        (c.collector->mObjects.size() > 1 ? several : none) += c.collector->mObjects.size() != 1;
    });
    fuzz::RequireOccurred(ctx, "several objects packed", several, 100);
    fuzz::RequireOccurred(ctx, "no objects", none, 100);
}

DIFF_TEST(ObjectAssets_Update, 0x386b30)
{
    PackFixture fixture(ctx);
    uint32_t packed = 0, skipped = 0;
    fixture.Run("ObjectAssets_Update", 800, [&](Case &c, std::mt19937 &rng) {
        c.collector->mUpdateRequested = rng() % 6 != 0;
        c.collector->mUpdating = rng() % 6 == 0;
        if (rng() % 4) gFilesExist = 9;
        void *const face = static_cast<cITSObjectAssetCollector *>(c.collector);
        reinterpret_cast<void(__thiscall *)(void *)>((*static_cast<void ***>(face))[8])(face);
        packed += gObjectsFound != 0;
        skipped += c.collector->mUpdateRequested;
    });
    fuzz::RequireOccurred(ctx, "an object packed", packed, 100);
    fuzz::RequireOccurred(ctx, "no update", skipped, 50);
}
