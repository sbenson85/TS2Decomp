// Differential tests for the packing of a Sim and the import of downloads (src/ts/cTSCustomContentSupportSlice2.cpp): the
// slots of the +0x20 face 4 (0x39eb80) and 12 (0x39d400), and what is below them.
//
// Every case builds a service with the original constructor (0x38e0a0) or ours, gives both the same world
// (ts_custom_content_support_slice2_fx.h) and calls the slot through that side's own vtable, or the helper: the original at
// its RVA, ours through the hook's adapter. Compared: the result (the low byte of a bool), every call in order with its
// arguments (strings and keys by content), the service's strings and records with every field, the packages, products,
// files and versions handed back, the memory blocks left allocated, and every fake's count.
//
// Narrowings (cases the original cannot survive, or the game cannot reach):
// - ContentTypeOf (0x39b200): a part always gives the interface its skin type stands for (used unchecked at
//   0x39b251-0x39b256, 0x39b308-0x39b30d and 0x39b382-0x39b387); so in CollectParts and InstallSim, which call it.
// - ProductOfResource (0xb61290): the registry and the persist system are there (unchecked at 0xb612c2 and 0xb612e0).
// - AddPackageOf (0x398600), CollectOutfitPackages (0x39c580): the persist system is there (unchecked at 0x398660, 0x39c8cd
//   and the other loads); so in CollectRequirements (0x39bf30).
// - CollectParts (0x391350): FindBestSegment gives a package for every part and node (unchecked at 0x3917fc and 0x3919d7);
//   only the outfit's own may be missing.
// - CollectRequirements (0x39bf30): no null among the packages (unchecked at 0x39bfb1).
// - InstallSim (0x39eb80): the outfit's own package, the registry and the archive writer are there (unchecked at 0x39ecc5,
//   0x39ec8a and 0x39ed17). The type name "sim" (a static at 0x100a5b4 that the game's initialiser fills, which the harness
//   does not run) is built by the test.
// - ImportDownloads (0x39d400): the archive reader is there (unchecked at 0x39d719), and the character after a name's last
//   '_' is ASCII (0x39d640-0x39d646 hands isdigit a sign-extended one, undefined for the others).
#include "ts_custom_content_support_slice2_fx.h"

#include "cas/cTSSimOutfitData.h"

using namespace ccs2_test;

namespace {

// A function of its own (__cdecl) on either side.
template <class R, class... Args, class... A> R CallFree(Case &c, uint32_t rva, R(__cdecl *ours)(Args...), A... a)
{
    return (c.ours ? ours : c.ctx.Original<R(__cdecl *)(Args...)>(rva))(a...);
}
nTSCASCore::cITSSkinEntryBase *Part(unsigned i)
{
    return static_cast<nTSCASCore::cITSSkinEntryBase *>(static_cast<void *>(&S(sPart0 + i)));
}
// Runs the call and logs how many blocks it left allocated (what it hands back is the same on both sides).
template <class Call> void CountBlocks(Case &c, Call call)
{
    difftest::AllocationCounter counter;
    call();
    counter.Stop();
    c.log.push_back(uint32_t(counter.Blocks()));
}
cIGZUnknown *Outfit() { return static_cast<cIGZUnknown *>(static_cast<void *>(&S(sOutfit))); }

} // namespace

DIFF_TEST(CustomContent_FormatKey, 0x393190)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_FormatKey", 300, [](Case &c, std::mt19937 &rng) {
        uint32_t key[4];
        for (uint32_t &w : key) w = rng() % 3 ? uint32_t(rng()) : uint32_t(rng() % 32);
        cRZString text(rng() % 2 ? "the text before" : "");
        c.log.push_back(CallFree(c, 0x393190, &custom_content::FormatKey, key, &text) == &text);
        DumpText(c.log, text);
    });
}

DIFF_TEST(CustomContent_ProductOfResource, 0xb61290)
{
    SimFixture fixture(ctx);
    fixture.Run("CustomContent_ProductOfResource", 3000, [](Case &c, std::mt19937 &rng) {
        const SimScope world(rng);
        const Key key{0x5e6, uint32_t(rng() % 3), uint32_t(rng() % 6), 0};
        c.log.push_back(CallFree(c, 0xb61290, &custom_content::ProductOfResource, &key));
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_AddPackageOf, 0x398600)
{
    SimFixture fixture(ctx);
    fixture.Run("CustomContent_AddPackageOf", 1000, [](Case &c, std::mt19937 &rng) {
        const SimScope world(rng);
        ContentPackages packages = SomePackages(rng);
        const Key key{0x5e6, uint32_t(rng() % 3), uint32_t(rng() % 6), 0};
        CallFree(c, 0x398600, &custom_content::AddPackageOf, &key, &packages);
        DumpPackages(c.log, packages);
    });
}

DIFF_TEST(CustomContent_ContentTypeOf, 0x39b200)
{
    SimFixture fixture(ctx);
    fixture.Run("CustomContent_ContentTypeOf", 3000, [](Case &c, std::mt19937 &rng) {
        const SimScope world(rng);
        c.log.push_back(CallFree(c, 0x39b200, &custom_content::ContentTypeOf, Part(0)));
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_CollectOutfitPackages, 0x39c580)
{
    SimFixture fixture(ctx);
    fixture.Run("CustomContent_CollectOutfitPackages", 3000, [](Case &c, std::mt19937 &rng) {
        const SimScope world(rng);
        ContentPackages packages = SomePackages(rng);
        void *const outfit = rng() % 20 ? Outfit() : nullptr;
        CountBlocks(c, [&] { CallFree(c, 0x39c580, &custom_content::CollectOutfitPackages, outfit, &packages); });
        DumpPackages(c.log, packages);
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_CollectParts, 0x391350)
{
    SimFixture fixture(ctx);
    fixture.Run("CustomContent_CollectParts", 6000, [](Case &c, std::mt19937 &rng) {
        const SimScope world(rng, {true, true});
        ContentPackages packages = SomePackages(rng);
        ContentProductIds products;
        if (rng() % 3 == 0) products.insert(uint16_t(rng() % 9));
        if (rng() % 3 == 0) c.service->mRecords.emplace_back().mResource.Assign(Package(mSource0 + rng() % 6));
        c.service->mCurrent = static_cast<nTSCASCore::cITSSimOutfitData *>(rng() % 20 ? Outfit() : nullptr);
        CountBlocks(c, [&] { c.Call(0x391350, &Adapters::CollectParts, &packages, &products); });
        DumpPackages(c.log, packages);
        DumpProducts(c.log, products);
        world.Log(c.log);
    });
}

DIFF_TEST(CustomContent_CollectRequirements, 0x39bf30)
{
    SimFixture fixture(ctx);
    fixture.Run("CustomContent_CollectRequirements", 3000, [](Case &c, std::mt19937 &rng) {
        SimScope world(rng, {true, true});
        world.sim.persist = true; // used unchecked
        const ContentPackages packages = SomePackages(rng);
        ContentProductIds products;
        for (unsigned n = rng() % 3; n; --n) products.insert(uint16_t(rng() % 9));
        ContentStrings files;
        if (rng() % 3 == 0) files.emplace_back("a file before");
        cRZString versions(rng() % 4 ? "" : "9.9.9");
        c.service->mCurrent = static_cast<nTSCASCore::cITSSimOutfitData *>(rng() % 20 ? Outfit() : nullptr);
        CountBlocks(c, [&] { c.Call(0x39bf30, &Adapters::CollectRequirements, &packages, &products, &files, &versions); });
        DumpProducts(c.log, products);
        DumpTexts(c.log, files);
        DumpText(c.log, versions);
        world.Log(c.log);
    });
}

// Slot 4 with all of its helpers.
DIFF_TEST(CustomContent_InstallSim, 0x39eb80)
{
    SimFixture fixture(ctx);
    const SimTypeName simName;
    fixture.Run("CustomContent_InstallSim", 4000, [](Case &c, std::mt19937 &rng) {
        const SimScope world(rng);
        const ContentString target(kPaths[rng() % 7]), description(kTexts[rng() % 3]);
        if (rng() % 3 == 0) c.service->mRecords.emplace_back().mResource.Assign(Package(mSource0 + rng() % 6));
        cIGZUnknown *const outfit = rng() % 20 ? Outfit() : nullptr;
        uint32_t packed = 0;
        CountBlocks(c, [&] { packed = Content<uint32_t>(c.service, 4, outfit, &target.s, &description.s); });
        c.log.push_back(packed & 0xff);
        world.Log(c.log);
    });
}

// Slots 11 and 29, tested by CustomContent_ImportFiles and CustomContent_IsInstalled: stood in for here, on both sides.
namespace {
uint32_t __fastcall StandImportFiles(void *self, void *, const ContentImportFiles *files, uint32_t category)
{
    Ev(0x39cf70);
    Ev(svcfx::Norm(P(self)));
    Ev(category);
    Ev(uint32_t(files->size()));
    Ev(uint32_t(files->capacity()));
    for (const ContentImportFile &file : *files) DumpFile(svcfx::gEv, file);
    return Bool();
}
uint32_t __fastcall StandIsInstalled(void *self, void *, const uint32_t *key, const cRZString *version)
{
    Ev(0x398240);
    Ev(svcfx::Norm(P(self)));
    LogKey(P(key)), LogString(P(version));
    return Bool();
}
} // namespace

DIFF_TEST(CustomContent_ImportDownloads, 0x39d400)
{
    static const char *const kArchives[] = {
        "a Sim_0001.Sims2Import", "a Sim.Sims2Import",      "a_Sim_1xyz.Sims2Import", "a Sim_x123.Sims2Import", "a Sim_12.Sims2Import",
        "_1234.Sims2Import",      "a Sim_12345.Sims2Import", "_Sims2",                 "a_1234b.Sims2Import",    "1234_.Sims2Import",
    };
    SimFixture fixture(ctx);
    static const uint32_t kFaceOffsets[] = {0, 4, 0x1c, 0x20};
    void *const *const slots = shape::Ours<Sys>(kFaceOffsets).face[3];
    shape::StandIn import(0x39cf70, shape::VirtualMemberCode(&cITSCustomContentSupport::ImportFiles, slots), &StandImportFiles);
    shape::StandIn installed(0x398240, shape::VirtualMemberCode(&cITSCustomContentSupport::IsInstalled, slots), &StandIsInstalled);
    fixture.Run("CustomContent_ImportDownloads", 4000, [](Case &c, std::mt19937 &rng) {
        SimScope world(rng);
        for (unsigned n = rng() % 4; n; --n) world.sim.archives.emplace_back(kArchives[rng() % std::size(kArchives)]);
        uint32_t imported = 0;
        CountBlocks(c, [&] { imported = Content<uint32_t>(c.service, 12); });
        c.log.push_back(imported & 0xff);
        world.Log(c.log);
    });
}

// ---- the elements' special members ----

namespace {

const char *const kLongTexts[] = {"", "short", "a text that is longer than fifteen characters"};

void FillRecord(ContentRecord &record, std::mt19937 &rng)
{
    record.mType = uint32_t(rng());
    for (uint32_t &w : record.mKey) w = uint32_t(rng());
    if (rng() % 3) record.mResource.Assign(Package(mSource0 + rng() % 6));
    record.mFileSize = uint32_t(rng());
    for (ContentString *text : {&record.mVersion, &record.mText38, &record.mDescription, &record.mPackagePath})
        text->s.mString.assign(kLongTexts[rng() % 3]);
    record.mPartKey = {uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
}
void FillFile(ContentImportFile &file, std::mt19937 &rng)
{
    file.mType = uint32_t(rng());
    for (uint32_t &w : file.mKey) w = uint32_t(rng());
    for (ContentString *text : {&file.mVersion, &file.mSourceName, &file.mFileName}) text->s.mString.assign(kLongTexts[rng() % 3]);
    file.mLength = uint32_t(rng());
}

// An element destroyed by either side: how many blocks were freed, and their sizes.
template <class Element, class Fill> void DestroyCase(Case &c, uint32_t rva, void(__fastcall *ours)(Element *, void *), Fill fill)
{
    alignas(Element) uint8_t memory[sizeof(Element)];
    auto *const element = ::new (static_cast<void *>(memory)) Element;
    fill(*element);
    shape::DeleteRecorder deletes;
    deletes.Begin();
    (c.ours ? ours : c.ctx.Original<void(__fastcall *)(Element *, void *)>(rva))(element, nullptr);
    deletes.End();
    c.log.push_back(uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) c.log.push_back(deletes.At(i).size);
}
// A copy made by either side on dirty memory.
template <class Element, class Fill, class Dump>
void CopyCase(Case &c, uint32_t rva, Element *(__fastcall *ours)(void *, void *, const Element *), Fill fill, Dump dump)
{
    alignas(Element) uint8_t memory[sizeof(Element)];
    std::memset(memory, 0xc5, sizeof(memory));
    Element source;
    fill(source);
    Element *const copy = (c.ours ? ours : c.ctx.Original<Element *(__fastcall *)(void *, void *, const Element *)>(rva))(memory, nullptr, &source);
    c.log.push_back(static_cast<void *>(copy) == memory);
    dump(*copy);
    dump(source);
    copy->~Element();
}

} // namespace

DIFF_TEST(CustomContent_ContentRecord_Construct, 0x38ec20)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_ContentRecord_Construct", 20, [](Case &c, std::mt19937 &) {
        alignas(ContentRecord) uint8_t memory[sizeof(ContentRecord)];
        std::memset(memory, 0xc5, sizeof(memory));
        const auto construct = c.ours ? &Adapters::ConstructRecord : c.ctx.Original<ContentRecord *(__fastcall *)(void *, void *)>(0x38ec20);
        ContentRecord *const record = construct(memory, nullptr);
        c.log.push_back(static_cast<void *>(record) == memory);
        DumpRecord(c.log, *record);
        record->~ContentRecord();
    });
}

DIFF_TEST(CustomContent_ContentRecord_Copy, 0x38ea40)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_ContentRecord_Copy", 500, [](Case &c, std::mt19937 &rng) {
        CopyCase<ContentRecord>(c, 0x38ea40, &Adapters::CopyRecord, [&](ContentRecord &r) { FillRecord(r, rng); },
                                [&](const ContentRecord &r) { DumpRecord(c.log, r); });
    });
}

DIFF_TEST(CustomContent_ContentRecord_Destroy, 0x38f6f0)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_ContentRecord_Destroy", 500, [](Case &c, std::mt19937 &rng) {
        DestroyCase<ContentRecord>(c, 0x38f6f0, &Adapters::DestroyRecord, [&](ContentRecord &r) { FillRecord(r, rng); });
    });
}

DIFF_TEST(CustomContent_ContentImportFile_Copy, 0x38df40)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_ContentImportFile_Copy", 500, [](Case &c, std::mt19937 &rng) {
        CopyCase<ContentImportFile>(c, 0x38df40, &Adapters::CopyImportFile, [&](ContentImportFile &f) { FillFile(f, rng); },
                                    [&](const ContentImportFile &f) { DumpFile(c.log, f); });
    });
}

DIFF_TEST(CustomContent_ContentImportFile_Destroy, 0x38f2e0)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_ContentImportFile_Destroy", 500, [](Case &c, std::mt19937 &rng) {
        DestroyCase<ContentImportFile>(c, 0x38f2e0, &Adapters::DestroyImportFile, [&](ContentImportFile &f) { FillFile(f, rng); });
    });
}
