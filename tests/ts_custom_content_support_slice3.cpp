// Differential tests for preparing a Sim for upload and packing a lot's family and people
// (src/ts/cTSCustomContentSupportSlice3.cpp): slot 14 of the +0x20 face (0x3923f0) and what is below it, and the helpers of
// slot 13 (0x391c20, tests/ts_custom_content_support_slice4.cpp) with what they call.
//
// Every case builds a service with the original constructor (0x38e0a0) or ours, gives both the same world
// (ts_custom_content_support_slice3_fx.h) and calls the slot through that side's own vtable, or the helper: the original at
// its RVA, ours through the hook's adapter. Compared: the result (the low byte of a bool), every call in order with its
// arguments (strings and keys by content), the XML file call by call, the service's strings and records with every field, the
// packages, records, ids, keys and sizes handed back, the memory blocks left allocated (for the five CountBlocks tests),
// and every fake's count.
//
// ORIGINAL-BUG: CollectUpload (0x39bad0) reads a record's package without a check at 0x39bc62, right after checking it for
// another use, and CollectParts (0x391350) never gives its records one: preparing a Sim that wears a listed part ends the
// game. Kept as it is. CollectUpload gets records with packages only; slot 14 (0x3923f0) gets a Sim with listed parts only
// when the web service is missing, so that WriteSimMetadata (0x394dd0) fails before.
//
// Not compared (no caller can tell):
// - all twelve: where AddRef and Release come among the other calls (the counts at the end are). The original keeps a
//   temporary a little longer or shorter: ExportSimPictures (0x39a730) lets the first picture go at 0x39aad0, after the
//   second is chosen.
// - WriteSimMetadata (0x394dd0), so slot 14 too: where the XML writer's calls come among the others'. The original starts an
//   element before or after it asks for what goes in it (GetPath, ComputeKey, GetAges); the writer's own calls are compared
//   in order.
// - CollectUpload (0x39bad0), so slot 14 too: how often a file's length is read. The original reads it again after comparing
//   it with -1 (0x39bd4e and 0x39bd5c, 0x39be02 and 0x39be13).
// - AddCustomPackageOf (0x398720), so all that call it: the entry's value before the registry is asked (0x398815 passes a word
//   the original never set); the registry leaves it alone when it knows none.
//
// Narrowings (what the original uses unchecked, or the game cannot reach):
// - The persist system is there: AddCustomPackageOf (0x3987a6), CollectCustomOutfitPackages (0x39b4f1), GetBreedName
//   (0xb5ceee), PackFamily (0x3964f5), PackPeople (0x39682e) and slot 14 (0x3924f6). So are the content registry (0x39881f, and
//   0x39567b in WriteSimMetadata), the skin catalogue (0x38ffda in AddOverlayPackages, 0x38ff60) and the globals (0x396436 in
//   PackFamily, 0x39673e in PackPeople).
// - Objects the framework makes: the picture context (0x39a870), the XML writer (0x39502b, 0x39504e) and the package's
//   description (0x3925c5). Only the group translation may be refused (0x396cf4).
// - WriteSimMetadata (0x394dd0): there is a package; the last is read at 0x395680. The name (0x394e57) and description
//   (0x395543) are not null. Record types are within the static type-name table (0x100a888, indexed unchecked at
//   0x3958e0-0x3958e5; ours clamps out-of-range indices via GetTypeName).
// - AddOverlayPackages (0x38ff60): a family's text has at most 32 digits; more overrun the original's stack
//   (0x390174-0x390181 store every eighth digit's word).
// - PrepareSim (0x3923f0): the first search for the Sim's own package finds it, or CollectRequirements (0x39bf30) uses none at
//   0x39bfb1, and the opened copy is present (used unchecked at 0x39265c). A pet's second search (0x3924f6) may find none,
//   which the original checks (0x3924ff).
// - PackFamily and PackPeople: the new package opens (used at 0x396584 and 0x396e78).
// - PackPeople: a package said to be found is there, as the resource manager always gives it (used at 0x396baa).
// - Two texts the game keeps in statics that its initialisers fill (0x13a6f6 in the first), which the harness does not
//   run, are built by the test: the package names (0x10d9ef8, 0x10d9f18: read at 0x396c7a).
#include "ts_custom_content_support_slice3_fx.h"

#include "rz/ServiceGetters.h"

using namespace ccs3_test;

namespace {

// A function of its own (__cdecl) on either side.
template <class R, class... Args, class... A> R CallFree(Case &c, uint32_t rva, R(__cdecl *ours)(Args...), A... a)
{
    return (c.ours ? ours : c.ctx.Original<R(__cdecl *)(Args...)>(rva))(a...);
}
// Runs the call and logs how many blocks it left allocated (what it hands back is the same on both sides).
template <class Call> void CountBlocks(Case &c, Call call)
{
    difftest::AllocationCounter counter;
    call();
    counter.Stop();
    c.log.push_back(uint32_t(counter.Blocks()));
}
template <class Interface> Interface *Fake(Obj &object) { return static_cast<Interface *>(static_cast<void *>(&object)); }
nTSCASCore::cITSSimOutfitData *OutfitData() { return Fake<nTSCASCore::cITSSimOutfitData>(S(sOutfit)); }
// The outfit's package, or none.
cIGZPersistDBSegment *OwnPackage(std::mt19937 &rng) { return rng() % 3 ? Package(mSource0 + rng() % 6) : nullptr; }

// Records as the steps before leave them. A record without a package cannot be uploaded (ORIGINAL-BUG, above).
void AddRecords(ContentRecords &records, std::mt19937 &rng, bool packages)
{
    static const char *const kPartFiles[] = {"", "C:\\Downloads\\skins.package", "a long package name.package"};
    for (unsigned n = rng() % 4; n; --n) {
        ContentRecord &record = records.emplace_back();
        record.mType = rng() % 3 ? rng() % Sys::kTypeCount : uint32_t(kContentHairtone);
        for (uint32_t &w : record.mKey) w = uint32_t(rng());
        record.mVersion.s.mString.assign(kVersions[rng() % 6]);
        record.mDescription.s.mString.assign(kTexts[rng() % 3]);
        record.mPackagePath.s.mString.assign(kPartFiles[rng() % 3]);
        if (packages) record.mResource.Assign(Package(mSource0 + rng() % 6));
    }
}
void DumpRecords(Blob &b, const ContentRecords &records)
{
    b.push_back(uint32_t(records.size()));
    b.push_back(uint32_t(records.capacity()));
    for (const ContentRecord &record : records) DumpRecord(b, record);
}
ContentNeighborIds SomeIds(std::mt19937 &rng, unsigned most)
{
    ContentNeighborIds ids;
    for (unsigned n = rng() % (most + 1); n; --n) ids.push_back(uint32_t(rng() % 6));
    return ids;
}
void DumpIds(Blob &b, const ContentNeighborIds &ids)
{
    b.push_back(uint32_t(ids.size()));
    b.insert(b.end(), ids.begin(), ids.end());
}
// The keys handed back, given up afterwards.
void DumpKeys(Blob &b, ServiceRefVector &keys)
{
    b.push_back(keys.Size());
    b.push_back(uint32_t(keys.mEnd - keys.mFirst));
    for (void **key = keys.mFirst; key != keys.mLast; ++key) {
        const auto *const text = static_cast<const cRZString *>(*key);
        b.push_back(text->mRefCount);
        DumpText(b, *text);
    }
    keys.ReleaseAndFree();
}

} // namespace

DIFF_TEST(CustomContent_QueryPersistSystem, 0x22b0d7)
{
    SimFixture fixture(ctx);
    fixture.Run("CustomContent_QueryPersistSystem", 100, [](Case &c, std::mt19937 &rng) {
        const SimScope world(rng, {true, true});
        if (rng() % 8 == 0) *GameAddress<void *>(kFrameworkCell) = nullptr;
        void *persist = nullptr;
        using Fetch = void **(__fastcall *)(void **);
        const Fetch fetch = c.ours ? &QueryServiceInto<0x056b906e, 0x9af5e924> : c.ctx.Original<Fetch>(0x22b0d7);
        c.log.push_back(fetch(&persist) == &persist);
        c.log.push_back(svcfx::Norm(P(persist)));
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_BreedNamesKey, 0xb5e0c0)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_BreedNamesKey", 100, [](Case &c, std::mt19937 &rng) {
        const Key key = CallFree(c, 0xb5e0c0, &custom_content::BreedNamesKey, uint32_t(rng()));
        for (const uint32_t word : {key.type, key.group, key.instance, key.resource}) c.log.push_back(word);
    });
}

DIFF_TEST(CustomContent_GetBreedName, 0xb5ce90)
{
    UploadFixture fixture(ctx);
    fixture.Run("CustomContent_GetBreedName", 500, [](Case &c, std::mt19937 &rng) {
        const UploadScope world(rng);
        cRZString name(rng() % 2 ? "the name before" : "");
        auto *const outfit = rng() % 12 ? OutfitData() : nullptr;
        c.log.push_back(CallFree(c, 0xb5ce90, &custom_content::GetBreedName, outfit, &name));
        DumpText(c.log, name);
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_AddCustomPackageOf, 0x398720)
{
    UploadFixture fixture(ctx);
    fixture.Run("CustomContent_AddCustomPackageOf", 3000, [](Case &c, std::mt19937 &rng) {
        const UploadScope world(rng);
        ContentPackages packages = SomePackages(rng);
        const cIGZPersistDBSegment *const own = OwnPackage(rng);
        const Key key{0x5e6, uint32_t(rng() % 3), uint32_t(rng() % 6), 0};
        CountBlocks(c, [&] { CallFree(c, 0x398720, &custom_content::AddCustomPackageOf, &key, &packages, own); });
        DumpPackages(c.log, packages);
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_AddOverlayPackages, 0x38ff60)
{
    UploadFixture fixture(ctx);
    fixture.Run("CustomContent_AddOverlayPackages", 3000, [](Case &c, std::mt19937 &rng) {
        const UploadScope world(rng);
        ContentPackages packages = SomePackages(rng);
        const cIGZPersistDBSegment *const own = OwnPackage(rng);
        auto *const face = rng() % 12 ? Fake<nGZSceneGraph::cIMaterialDefinition>(S(sDefinition)) : nullptr;
        CountBlocks(c, [&] { CallFree(c, 0x38ff60, &custom_content::AddOverlayPackages, face, &packages, own); });
        DumpPackages(c.log, packages);
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_CollectCustomOutfitPackages, 0x39b480)
{
    UploadFixture fixture(ctx);
    fixture.Run("CustomContent_CollectCustomOutfitPackages", 3000, [](Case &c, std::mt19937 &rng) {
        const UploadScope world(rng);
        ContentPackages packages = SomePackages(rng);
        auto *const outfit = rng() % 20 ? OutfitData() : nullptr;
        CountBlocks(c, [&] { CallFree(c, 0x39b480, &custom_content::CollectCustomOutfitPackages, outfit, &packages); });
        DumpPackages(c.log, packages);
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_ExportSimPictures, 0x39a730)
{
    UploadFixture fixture(ctx);
    fixture.Run("CustomContent_ExportSimPictures", 1500, [](Case &c, std::mt19937 &rng) {
        const UploadScope world(rng);
        c.service->mCurrent = rng() % 12 ? OutfitData() : nullptr;
        for (unsigned n = rng() % 3; n; --n) c.service->mPackageFiles.emplace_back("PetFace.jpg");
        for (unsigned n = rng() % 3; n; --n) c.service->mWrittenFiles.emplace_back("C:\\Downloads\\written.package");
        c.Call(0x39a730, &Adapters::ExportSimPictures);
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_WriteSimMetadata, 0x394dd0)
{
    static const char *const kFileNames[] = {"PetFace.jpg", "PetBody.jpg", "a third picture.jpg"};
    UploadFixture fixture(ctx);
    fixture.Run("CustomContent_WriteSimMetadata", 4000, [](Case &c, std::mt19937 &rng) {
        const UploadScope world(rng);
        ContentPackages packages = SomePackages(rng);
        if (packages.empty()) packages.emplace_back(Package(mSource0 + rng() % 6)); // the last one is used unchecked
        const cRZString versions(kVersions[rng() % 6]), name(kFiles[rng() % 5]), description(kTexts[rng() % 3]);
        c.service->mCurrent = rng() % 20 ? OutfitData() : nullptr;
        c.service->mXmlPath.s.mString.assign("the file before");
        for (unsigned i = 0, n = rng() % 4; i < n; ++i) c.service->mPackageFiles.emplace_back(kFileNames[i]);
        AddRecords(c.service->mRecords, rng, false);
        CountBlocks(c, [&] {
            c.log.push_back(c.Call(0x394dd0, &Adapters::WriteSimMetadata, &versions, &packages, &name, &description));
        });
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_CollectUpload, 0x39bad0)
{
    UploadFixture fixture(ctx);
    fixture.Run("CustomContent_CollectUpload", 1500, [](Case &c, std::mt19937 &rng) {
        const UploadScope world(rng);
        AddRecords(c.service->mRecords, rng, true);
        c.service->mXmlPath.s.mString.assign(kPaths[rng() % 7]);
        for (unsigned n = rng() % 4; n; --n) c.service->mPackageFiles.emplace_back(kFiles[rng() % 5]);
        ServiceRefVector keys{};
        uint32_t size = rng() % 2 ? uint32_t(rng()) : 0;
        c.Call(0x39bad0, &Adapters::CollectUpload, &keys, &size);
        DumpKeys(c.log, keys);
        c.log.push_back(size);
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_PackFamily, 0x3963a0)
{
    UploadFixture fixture(ctx);
    fixture.Run("CustomContent_PackFamily", 1000, [](Case &c, std::mt19937 &rng) {
        const UploadScope world(rng);
        ContentRecords records;
        AddRecords(records, rng, true);
        ContentNeighborIds ids = SomeIds(rng, 2), resolved = SomeIds(rng, 2);
        auto *const family = rng() % 12 ? Fake<cITSFamily>(U(uFamily)) : nullptr;
        c.Call(0x3963a0, &Adapters::PackFamily, family, &records, &ids, &resolved);
        DumpRecords(c.log, records);
        DumpIds(c.log, ids), DumpIds(c.log, resolved);
        c.log.push_back(world.upload.uniqueId);
        records.clear();
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_PackPeople, 0x3966b0)
{
    UploadFixture fixture(ctx);
    fixture.Run("CustomContent_PackPeople", 4000, [](Case &c, std::mt19937 &rng) {
        UploadScope world(rng);
        world.upload.findsNone = false;
        ContentRecords records;
        AddRecords(records, rng, true);
        const ContentNeighborIds ids = SomeIds(rng, 4), resolved = SomeIds(rng, 3);
        CountBlocks(c, [&] { c.Call(0x3966b0, &Adapters::PackPeople, &ids, &resolved, &records); });
        DumpRecords(c.log, records);
        records.clear();
        world.Log(c.log);
    });
}

// Slot 14 with all of its helpers.
DIFF_TEST(CustomContent_PrepareSim, 0x3923f0)
{
    UploadFixture fixture(ctx);
    fixture.Run("CustomContent_PrepareSim", 4000, [](Case &c, std::mt19937 &rng) {
        UploadScope world(rng);
        world.upload.web = rng() % 4 != 0;
        world.upload.losesPackage = rng() % 6 == 0;
        // Uploading a Sim with a listed part ends the original (ORIGINAL-BUG, above): only without the web service, when
        // the call fails before that, does this one have some.
        if (world.upload.web) world.sim.sim.fragments.clear();
        const cRZString name(kFiles[rng() % 5]), description(kTexts[rng() % 3]);
        AddRecords(c.service->mRecords, rng, true);
        auto *const outfit = rng() % 20 ? Fake<cIGZUnknown>(S(sOutfit)) : nullptr;
        ServiceRefVector keys{};
        uint32_t size = 0x5a5a;
        ServiceRefVector *const wanted = rng() % 20 ? &keys : nullptr;
        uint32_t *const total = rng() % 20 ? &size : nullptr;
        const uint32_t prepared = Content<uint32_t>(c.service, 14, outfit, &name, &description, wanted, total);
        c.log.push_back(prepared & 0xff);
        DumpKeys(c.log, keys);
        c.log.push_back(size);
        world.Log(c.log);
    });
}
