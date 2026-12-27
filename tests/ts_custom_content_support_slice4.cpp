// Differential tests for preparing a lot for upload (src/ts/cTSCustomContentSupportSlice4.cpp): slot 13 of the +0x20 face
// (0x391c20) and what is below it; the family's and the people's part is in tests/ts_custom_content_support_slice3.cpp.
//
// Every case builds a service with the original constructor (0x38e0a0) or ours, gives both the same world
// (ts_custom_content_support_slice4_fx.h) and calls the slot through that side's own vtable, or the helper: the original at
// its RVA, ours through the hook's adapter. Compared: the result (the low byte of a bool), every call in order with its
// arguments (strings and keys by content), the XML file call by call, the service's strings and records with every field, the
// contents, records, keys and sizes handed back, the memory blocks left allocated (for the tests with CountBlocks), and every
// fake's count.
//
// Not compared (no caller can tell):
// - all nine: where AddRef and Release come among the other calls (the counts at the end are); e.g. slot 13 AddRefs the
//   lot's source package at 0x391d7d and releases it at 0x3923a9, while ours releases it when PackLot returns.
// - WriteLotMetadata (0x3931c0), so slot 13 too: where the XML writer's calls come among the others'. The original asks for
//   what goes in an element before or after it starts it (e.g. Age is started at 0x3941da before QueryNeighbor at 0x3941fa,
//   while ours queries first); the writer's own calls are compared in order, each with whether the file is open.
// - slot 13 (0x391c20): how often a file's length is read. The original reads the snapshot's again after comparing it with -1
//   (0x392319 and 0x392327), as CollectUpload (0x39bad0) does for the other files.
//
// Narrowings (what the original uses unchecked, or the game cannot reach):
// - Services that are always there: the persist system (0x391d1e in slot 13, 0x398b32 in CollectLotContents), the globals
//   (0x391cba, 0x3931fa), the world (0x398b53), the catalogue (0x398c7b), the content registry (0x399a3f, 0x38fa48), the
//   neighbourhood (0x391ccd, 0x39320f), its neighbour manager (0x393699) and its family manager (0x391d0c, 0x393241; at
//   0x393a63 too, where the check at 0x393a57 is for AddRef only).
// - Objects the framework makes: the simulator (used at 0x398b4c) and the XML writer (0x3932da). The lot's file may be refused.
// - The world's parts are there: its walls (0x398c4e), roofs (0x398fd3) and terrain (0x3990a8).
// - AddGroupPackages (0x38fb20): the persist system (0x38fb6f), the registry (0x38fbd5) and the packages listed (0x38fbbc) are
//   there.
// - AddResourcePackage (0x38f9a0), so AddObjectMaterials too: a package said to be found is there, as the resource manager
//   always gives it (used at 0x38fa3c).
// - AddObjectMaterials (0x39a100): the selector's master is there (used at 0x39a145).
// - AddLotObjects (0x399f20): loading the objects answers 0 or 1. The original tests the whole of eax (0x399f78), which the
//   function (0x4292d0) widens from a byte (0x4292fb). An object's name is not null (copied from at 0x399fd7).
// - WriteLotMetadata (0x3931c0): a member's definition is there (used at 0x393e53) and has a name (read at 0x393e80), whose
//   characters after the dash are ASCII (0x393f7b sign-extends them for isspace at 0x393f80). A record's type is not
//   negative: the original compares it signed (0x394998-0x39499b) and would read before its table of names.
// - Slot 13 (0x391c20): there is a name (0x391c48), the lot's group has a package (the first is used at 0x391d6a) and the
//   lot's copy opens (0x391e72).
// - Texts the game keeps in statics that its initialisers fill (0x13a760 in the first), which the harness does not
//   run, are built by the test: the package names (0x10d9ed8, read at 0x391d84; 0x10d9ef8, 0x10d9f18).
#include "ts_custom_content_support_slice4_fx.h"

#include "rz/ServiceGetters.h"

using namespace ccs4_test;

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

void AddRecords(ContentRecords &records, std::mt19937 &rng, bool packages)
{
    for (unsigned n = rng() % 4; n; --n) {
        ContentRecord &record = records.emplace_back();
        record.mType = rng() % Sys::kTypeCount;
        if (rng() % 6 == 0) record.mType = Sys::kTypeCount + rng() % 2; // no type of the table
        for (uint32_t &w : record.mKey) w = uint32_t(rng());
        record.mVersion.s.mString.assign(kVersions[rng() % 6]);
        record.mFileSize = uint32_t(rng());
        if (packages || rng() % 4) record.mResource.Assign(Package(mSource0 + rng() % 6));
    }
}
void DumpRecords(Blob &b, const ContentRecords &records)
{
    b.push_back(uint32_t(records.size()));
    b.push_back(uint32_t(records.capacity()));
    for (const ContentRecord &record : records) DumpRecord(b, record);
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

DIFF_TEST(CustomContent_QueryWebService, 0x38dde0)
{
    UploadFixture fixture(ctx);
    fixture.Run("CustomContent_QueryWebService", 100, [](Case &c, std::mt19937 &rng) {
        const UploadScope world(rng);
        if (rng() % 8 == 0) *GameAddress<void *>(kFrameworkCell) = nullptr;
        uint32_t stale = 1;
        void *web = &stale; // the holder is emptied before the framework is asked
        using Fetch = void **(__fastcall *)(void **);
        const Fetch fetch = c.ours ? &QueryServiceInto<0x8bfc2f67, 0x0bfc2ed0> : c.ctx.Original<Fetch>(0x38dde0);
        c.log.push_back(fetch(&web) == &web);
        c.log.push_back(svcfx::Norm(P(web)));
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_AddGroupPackages, 0x38fb20)
{
    LotFixture fixture(ctx);
    fixture.Run("CustomContent_AddGroupPackages", 2000, [](Case &c, std::mt19937 &rng) {
        const LotScope world(rng);
        ContentByPackage contents = SomeContents(rng);
        const uint32_t group = rng(), type = uint32_t(rng() % 30);
        CountBlocks(c, [&] { c.log.push_back(c.Call(0x38fb20, &Adapters::AddGroupPackages, group, type, &contents)); });
        DumpContents(c.log, contents);
        contents.clear();
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_AddResourcePackage, 0x38f9a0)
{
    LotFixture fixture(ctx);
    fixture.Run("CustomContent_AddResourcePackage", 1000, [](Case &c, std::mt19937 &rng) {
        const LotScope world(rng);
        ContentByPackage contents = SomeContents(rng);
        const Key key{0x5e6, uint32_t(rng() % 3), uint32_t(rng() % 6), 0};
        const uint32_t type = uint32_t(rng() % 30);
        CountBlocks(c, [&] { c.Call(0x38f9a0, &Adapters::AddResourcePackage, &key, type, &contents); });
        DumpContents(c.log, contents);
        contents.clear();
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_AddObjectMaterials, 0x39a100)
{
    LotFixture fixture(ctx);
    fixture.Run("CustomContent_AddObjectMaterials", 1500, [](Case &c, std::mt19937 &rng) {
        const LotScope world(rng);
        ContentByPackage contents = SomeContents(rng);
        auto *const object = static_cast<ifaces::cTSObject *>(static_cast<void *>(&gThings[rng() % kThings]));
        CountBlocks(c, [&] { c.Call(0x39a100, &Adapters::AddObjectMaterials, object, &contents); });
        DumpContents(c.log, contents);
        contents.clear();
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_AddLotObjects, 0x399f20)
{
    LotFixture fixture(ctx);
    fixture.Run("CustomContent_AddLotObjects", 3000, [](Case &c, std::mt19937 &rng) {
        const LotScope world(rng);
        ContentByPackage contents = SomeContents(rng);
        CountBlocks(c, [&] { c.Call(0x399f20, &Adapters::AddLotObjects, Fake<cITSObjectFileRef>(L(lFile)), &contents); });
        DumpContents(c.log, contents);
        contents.clear();
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_CollectLotContents, 0x398a30)
{
    LotFixture fixture(ctx);
    fixture.Run("CustomContent_CollectLotContents", 5000, [](Case &c, std::mt19937 &rng) {
        const LotScope world(rng);
        ContentRecords records;
        AddRecords(records, rng, true);
        auto *const lot = rng() % 20 ? Fake<cITSLotInfo>(M(mLot)) : nullptr;
        CountBlocks(c, [&] { c.Call(0x398a30, &Adapters::CollectLotContents, lot, &records); });
        DumpRecords(c.log, records);
        records.clear();
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_GetAspirationTexts, 0x39ac00)
{
    LotFixture fixture(ctx);
    fixture.Run("CustomContent_GetAspirationTexts", 5000, [](Case &c, std::mt19937 &rng) {
        const LotScope world(rng);
        cRZString aspiration("the aspiration before"), moniker("the moniker before");
        auto *const neighbor = rng() % 20 ? Fake<cITSNeighbor>(U(uNeighbor0 + rng() % kPeople)) : nullptr;
        cIGZString *const name = rng() % 20 ? &aspiration : nullptr, *const called = rng() % 20 ? &moniker : nullptr;
        c.log.push_back(CallFree(c, 0x39ac00, &custom_content::GetAspirationTexts, neighbor, name, called));
        DumpText(c.log, aspiration), DumpText(c.log, moniker);
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_WriteLotMetadata, 0x3931c0)
{
    LotFixture fixture(ctx);
    fixture.Run("CustomContent_WriteLotMetadata", 5000, [](Case &c, std::mt19937 &rng) {
        const LotScope world(rng);
        ContentRecords records;
        AddRecords(records, rng, false);
        for (unsigned i = 0, n = rng() % 4; i < n; ++i) c.service->mPackageFiles.emplace_back(kFiles[rng() % 5]);
        const cRZString lotName(kTexts[rng() % 3]), picture("family_0123.jpg");
        const cIGZString *const familyPicture = rng() % 3 ? &picture : nullptr;
        cRZFile file;
        CountBlocks(c, [&] {
            c.log.push_back(c.Call(0x3931c0, &Adapters::WriteLotMetadata, &file, &lotName, familyPicture, &records));
        });
        DumpRecords(c.log, records);
        records.clear();
        world.Log(c.log);
    });
}

// Slot 13 with all of its helpers.
DIFF_TEST(CustomContent_PrepareLot, 0x391c20)
{
    LotFixture fixture(ctx);
    fixture.Run("CustomContent_PrepareLot", 5000, [](Case &c, std::mt19937 &rng) {
        const LotScope world(rng);
        const cRZString lotName(kFiles[rng() % 5]), noName;
        AddRecords(c.service->mRecords, rng, true);
        c.service->mLot = nullptr;
        c.service->mSnapshotPath.s.mString.assign("the picture before");
        ServiceRefVector keys{};
        if (rng() % 20 == 0) keys.PushBack(new cRZString("a key before"));
        uint32_t size = 0x5a5a;
        ServiceRefVector *const wanted = rng() % 20 ? &keys : nullptr;
        uint32_t *const total = rng() % 20 ? &size : nullptr;
        const uint32_t prepared = Content<uint32_t>(c.service, 13, rng() % 20 ? &lotName : &noName, wanted, total);
        c.log.push_back(prepared & 0xff);
        c.log.push_back(svcfx::Norm(P(c.service->mLot)));
        DumpText(c.log, c.service->mSnapshotPath.s);
        DumpKeys(c.log, keys);
        c.log.push_back(size);
        world.Log(c.log);
    });
}
