// Differential tests for the import, removal and lot-picture half of cTSCustomContentSupport
// (src/ts/cTSCustomContentSupportSlice1.cpp): the slots of the +0x20 face 8 (0x39f680), 11 (0x39cf70), 16 (0x39a2f0),
// 22 (0x390400), 24 (0x397730), 28 (0x396070) and 29 (0x398240), and the helpers below them.
//
// Every case builds a service with the original constructor (0x38e0a0) or ours, gives it the same state and calls the
// slot through that side's own vtable, or the helper: the original at its RVA, ours through the hook's adapter. The slots
// run their own side's helpers. Everything the service reaches is a recording fake (ts_custom_content_support_slice1_fx.h).
// Compared: the result (the low byte of a bool), every call in order with its arguments, the service's strings and records,
// the imports, the removed set, and every fake's count once the service is destroyed.
//
// Narrowings (all match original null-deref crashes on missing singletons/packages):
// - ImportFiles (0x39cf70): types > 3 skipped when no catalogue (original dereferences catalogue unchecked at 0x39f32f, 0x39f547).
// - AnnounceImport (0x39f080): type forced to lot when no catalogue (original dereferences catalogue unchecked at 0x39f325-0x39f331).
// - AddObjectsToCatalog (0x39f380): skipped when no catalogue (original dereferences catalogue unchecked at 0x39f52e-0x39f547).
// - CanRemove (0x390400): pattern/paint skipped when no world (original dereferences world unchecked at 0x3905e6, 0x39066f, 0x3908e8).
// - Remove (0x397730): object skipped when no definitions table (original dereferences definitions unchecked at 0x397cf6).
// - RemoveObject (0x397c50): skipped without definitions or catalogue (original dereferences unchecked at 0x397cf6, 0x397d8f, 0x398093).
// - KeepRecords (0x39f680): empty key always listed when a record has no package (original dereferences null package at 0x39f877-0x39f882).
#include "ts_custom_content_support_slice1_fx.h"

using namespace ccs1_test;

// Slot 11 with all of its helpers.
DIFF_TEST(CustomContent_ImportFiles, 0x39cf70)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_ImportFiles", 4000, [](Case &c, std::mt19937 &rng) {
        const bool lot = rng() % 2 == 0;
        ContentImportFiles files;
        for (const ContentImport &import : MakeImports(rng, lot)) {
            if (!gWorld.catalog && import.mType > kContentPerson) continue; // the catalogue is used unchecked
            ContentImportFile &file = files.emplace_back();
            file.mType = import.mType;
            file.mFileName = import.mSourceName;
            file.mVersion.s.mString.assign("a version not looked at");
        }
        c.service->mSimCatalogsChanged = rng() % 2 != 0;
        const uint32_t category = lot ? 3u : uint32_t(rng() % 13);
        c.log.push_back(Content<uint32_t>(c.service, 11, &files, category) & 0xff);
    });
}

DIFF_TEST(CustomContent_OpenSources, 0x395ec0)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_OpenSources", 1000, [](Case &c, std::mt19937 &rng) {
        ContentImports imports = MakeImports(rng, false);
        if (rng() % 3 == 0) OpenAll(imports, rng, false); // a package held already is let go
        c.log.push_back(c.Call(0x395ec0, &Adapters::OpenSources, &imports));
        DumpImports(c.log, imports);
    });
}

DIFF_TEST(CustomContent_CloseSources, 0x391310)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_CloseSources", 300, [](Case &c, std::mt19937 &rng) {
        ContentImports imports = MakeImports(rng, false);
        OpenAll(imports, rng, true);
        c.Call(0x391310, &Adapters::CloseSources, &imports);
        DumpImports(c.log, imports);
    });
}

DIFF_TEST(CustomContent_GetInstallDirectory, 0x39be90)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_GetInstallDirectory", 200, [](Case &c, std::mt19937 &rng) {
        ContentString directory("before");
        c.Call(0x39be90, &Adapters::GetInstallDirectory, uint32_t(rng() % 8), &directory.s);
        DumpText(c.log, directory.s);
    });
}

DIFF_TEST(CustomContent_InstallPackages, 0x392e70)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_InstallPackages", 1500, [](Case &c, std::mt19937 &rng) {
        ContentImports imports = MakeImports(rng, false);
        OpenAll(imports, rng, rng() % 4 == 0);
        c.log.push_back(c.Call(0x392e70, &Adapters::InstallPackages, &imports));
        DumpImports(c.log, imports);
    });
}

DIFF_TEST(CustomContent_InstallLot, 0x392880)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_InstallLot", 4000, [](Case &c, std::mt19937 &rng) {
        ContentImports imports = MakeImports(rng, true);
        for (unsigned i = 0; i < imports.size(); ++i) imports[i].mSource.Assign(Package(mSource0 + i % 6));
        c.log.push_back(c.Call(0x392880, &Adapters::InstallLot, &imports));
        DumpImports(c.log, imports);
    });
}

DIFF_TEST(CustomContent_CopySources, 0x393020)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_CopySources", 1000, [](Case &c, std::mt19937 &rng) {
        ContentImports imports = MakeImports(rng, false);
        OpenAll(imports, rng, true);
        c.log.push_back(c.Call(0x393020, &Adapters::CopySources, &imports));
        DumpImports(c.log, imports);
    });
}

DIFF_TEST(CustomContent_AnnounceImport, 0x39f080)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_AnnounceImport", 2500, [](Case &c, std::mt19937 &rng) {
        ContentImport import(ContentString(kFiles[rng() % 5]), uint32_t(rng() % 30));
        if (rng() % 10) import.mTarget.Assign(Package(mTarget0));
        if (!gWorld.catalog) import.mType = kContentLot; // the catalogue is used unchecked
        c.Call(0x39f080, &Adapters::AnnounceImport, &import);
    });
}

DIFF_TEST(CustomContent_AddObjectsToCatalog, 0x39f380)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_AddObjectsToCatalog", 1500, [](Case &c, std::mt19937 &rng) {
        if (!gWorld.catalog) return; // used unchecked
        ContentImport import(ContentString(kFiles[rng() % 5]), kContentObject);
        import.mTarget.Assign(Package(mTarget0));
        c.Call(0x39f380, &Adapters::AddObjectsToCatalog, &import);
    });
}

DIFF_TEST(CustomContent_KeepRecords, 0x39f680)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_KeepRecords", 3000, [](Case &c, std::mt19937 &rng) {
        const unsigned n = rng() % 5;
        std::vector<ContentString> names;
        bool withoutPackage = false;
        for (unsigned i = 0; i < n; ++i) {
            ContentRecord &record = c.service->mRecords.emplace_back();
            record.mType = uint32_t(rng() % 30);
            record.mFileSize = i;
            for (uint32_t &w : record.mKey) w = rng() % 3 ? uint32_t(rng()) : uint32_t(rng() % 32);
            record.mVersion.s.mString.assign(kFiles[rng() % 5]);
            if (rng() % 6) record.mResource.Assign(Package(mSource0 + i));
            else withoutPackage = true;
            if (rng() % 2) continue;
            char text[40];
            std::snprintf(text, sizeof(text), rng() % 2 ? "%08x%08x%08x%08x" : "%08X%08X%08X%08X", record.mKey[0], record.mKey[1],
                          record.mKey[2], record.mKey[3]);
            names.insert(names.begin() + rng() % (names.size() + 1), ContentString(text));
        }
        // A record without a package is looked for by an empty key; not finding that, the original reads the missing package.
        if (withoutPackage || rng() % 6 == 0) names.emplace_back("");
        if (rng() % 3 == 0) names.emplace_back("another");
        std::vector<void *> pointers;
        for (ContentString &name : names) pointers.push_back(&name.s);
        ServiceRefVector keys{};
        keys.mFirst = pointers.data();
        keys.mLast = keys.mEnd = pointers.data() + pointers.size();
        if (rng() % 3 == 0) c.service->mWrittenFiles.emplace_back("C:\\Downloads\\written.package");
        c.log.push_back(Content<uint32_t>(c.service, 8, rng() % 12 ? &keys : nullptr) & 0xff);
    });
}

DIFF_TEST(CustomContent_ExportLotPictures, 0x39a2f0)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_ExportLotPictures", 2000, [](Case &c, std::mt19937 &rng) {
        for (unsigned i = rng() % 3; i; --i) c.service->mPackageFiles.emplace_back("lot_1_0_0.jpg");
        if (rng() % 12 == 0) *GameAddress<void *>(kFrameworkCell) = nullptr;
        Content<void>(c.service, 16);
    });
}

DIFF_TEST(CustomContent_WriteFramedPicture, 0x396070)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_WriteFramedPicture", 1500, [](Case &c, std::mt19937 &rng) {
        ContentString path(kPaths[rng() % 7]);
        c.log.push_back(Content<uint32_t>(c.service, 28, rng() % 12 ? &M(mPicture) : nullptr, &path.s) & 0xff);
    });
}

DIFF_TEST(CustomContent_HasPackage, 0x397490)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_HasPackage", 1000, [](Case &c, std::mt19937 &rng) {
        const uint32_t key[4] = {uint32_t(rng()), 2, 3, 4};
        c.log.push_back(c.Call(0x397490, &Adapters::HasPackage, reinterpret_cast<const ContentKey *>(key)));
    });
}

DIFF_TEST(CustomContent_IsInstalled, 0x398240)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_IsInstalled", 4000, [](Case &c, std::mt19937 &rng) {
        const uint32_t key[4] = {uint32_t(rng()), 2, 3, 4};
        ContentString version(kVersions[rng() % 6]);
        c.log.push_back(Content<uint32_t>(c.service, 29, key, &version.s) & 0xff);
    });
}

// An object is slot 23's question (IsObjectProductUnused, tested by CustomContent_Run): stood in for here, on both sides.
namespace {
uint32_t __fastcall StandObjectsAllowed(void *, void *, void *object)
{
    Ev(0x390be0);
    Ev(svcfx::Norm(P(object)));
    return Bool();
}
} // namespace

DIFF_TEST(CustomContent_CanRemove, 0x390400)
{
    Fixture fixture(ctx);
    static const uint32_t kFaceOffsets[] = {0, 4, 0x1c, 0x20};
    void *const *const slots = shape::Ours<Sys>(kFaceOffsets).face[3];
    shape::StandIn allowed(0x390be0, shape::VirtualMemberCode(&cITSCustomContentSupport::IsObjectProductUnused, slots), &StandObjectsAllowed);
    fixture.Run("CustomContent_CanRemove", 6000, [](Case &c, std::mt19937 &rng) {
        const ProductKind kind = gProducts[0].kind;
        if (!gWorld.worldDb && (kind == kPatternProduct || kind == kPaintProduct)) return; // the world is used unchecked
        c.log.push_back(Content<uint32_t>(c.service, 22, rng() % 20 ? TheProduct() : nullptr) & 0xff);
    });
}

DIFF_TEST(CustomContent_Remove, 0x397730)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_Remove", 6000, [](Case &c, std::mt19937 &rng) {
        if (gProducts[0].kind == kObjectProduct && !gWorld.definitions) return; // the definitions are used unchecked
        ContentProductSet removed;
        if (rng() % 3 == 0) removed.insert(ContentProductRef(TheProduct(4)));
        c.log.push_back(Content<uint32_t>(c.service, 24, rng() % 20 ? TheProduct() : nullptr, &removed) & 0xff);
        for (const ContentProductRef &product : removed) c.log.push_back(svcfx::Norm(P(product.Get())));
    });
}

DIFF_TEST(CustomContent_RemoveObject, 0x397c50)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_RemoveObject", 3000, [](Case &c, std::mt19937 &rng) {
        if (!gWorld.definitions || !gWorld.catalog) return; // used unchecked
        gProducts[0].Reset(0, kObjectProduct, rng);
        ContentProductSet removed;
        auto *object = static_cast<cIObjectProduct *>(static_cast<void *>(&gProducts[0].own));
        c.log.push_back(c.Call(0x397c50, &Adapters::RemoveObject, rng() % 20 ? object : nullptr, &removed));
        for (const ContentProductRef &product : removed) c.log.push_back(svcfx::Norm(P(product.Get())));
    });
}

// On file names split already, with the drives, directories, names and extensions that matter to it.
DIFF_TEST(CustomContent_SameFile, 0x1c8850)
{
    const char *const drives[] = {"C:", "c", "D:", ""};
    const char *const directories[] = {"\\a\\b\\", "/a/b/", "\\A\\B", "\\a\\", ""};
    const char *const names[] = {"file", "FILE", "other", ""};
    const char *const extensions[] = {".package", "PACKAGE", ".txt", ""};
    using SameFn = bool(__fastcall *)(cRZFileName *, void *, cRZFileName *);
    const auto original = ctx.Original<SameFn>(0x1c8850);
    std::mt19937 rng(0x1c8850);
    for (int i = 0; i < 4000; ++i) {
        const auto pick = [&](const auto &list) { return list[rng() % 3 ? 0 : rng() % (sizeof(list) / sizeof(list[0]))]; };
        const char *parts[2][4];
        for (auto &p : parts) p[0] = pick(drives), p[1] = pick(directories), p[2] = pick(names), p[3] = pick(extensions);
        bool answers[2];
        std::string after[2];
        for (int side = 0; side < 2; ++side) {
            cRZFileName file[2];
            for (int f = 0; f < 2; ++f) {
                file[f].mDrive.mString = parts[f][0];
                file[f].mDir.mString = parts[f][1];
                file[f].mName.mString = parts[f][2];
                file[f].mExt.mString = parts[f][3];
            }
            answers[side] = (side ? &Adapters::SameFile : original)(&file[0], nullptr, &file[1]);
            for (cRZFileName &f : file)
                for (const cRZString *s : {&f.mDrive, &f.mDir, &f.mName, &f.mExt, &f.mFull}) after[side] += s->mString + "|";
        }
        ++ctx.cases;
        if (answers[0] != answers[1] || after[0] != after[1]) {
            ctx.Fail("case %d: original %d, ours %d (%s / %s)", i, answers[0], answers[1], after[0].c_str(), after[1].c_str());
            return;
        }
    }
}

// The skin catalogue into a holder.
DIFF_TEST(CustomContent_GetSkinCatalog, 0x38ddb0)
{
    Fixture fixture(ctx);
    fixture.Run("CustomContent_GetSkinCatalog", 50, [](Case &c, std::mt19937 &rng) {
        if (rng() % 3 == 0) *GameAddress<void *>(kFrameworkCell) = nullptr;
        void *holder = &holder;
        using Fn = void **(__fastcall *)(void **);
        const Fn get = c.ours ? &QueryServiceInto<0x4bcf1bb0, 0x0bcf1b58> : c.ctx.Original<Fn>(0x38ddb0);
        c.log.push_back(get(&holder) == &holder);
        c.log.push_back(svcfx::Norm(P(holder)));
    });
}
