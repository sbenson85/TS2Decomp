// nTSCASCore::cTSSkinCatalog loading helpers (lane 261221u):
//   0xb7ae10  IsSourceOpenAt
//   0xb81820  SelectSourceAt
//   0xb81d30  ConfigureDirectorySegment
//   0xb741a0  LoadDirectorySource
//   0xb7a160  CollectSkinDirectories
//   0xb74910  EnsureLoaded
#include "cas/cTSSkinCatalog.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "cas/cTSSkinFactory.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZPersistResourceFactory.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/DirectoryScan.h"
#include "rz/RZRefCountedLayout.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"
#include "rz/cRZStringSub.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPersistSystem.h"

#include <bit>
#include <cstdint>

namespace nTSCASCore {

namespace {

constexpr uint32_t kPersistServiceId = 0x056b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924;
constexpr uint32_t kDirectorySegmentClassId = 0xa079ce1b;
constexpr uint32_t kDefaultGroup = 0x2c17b74a;
constexpr uint32_t kSkinToneType = 0x4c158081;

constexpr uint32_t kOptSkinCatalogDirs = 0xcbe2f142;
constexpr uint32_t kOptSkinPackages = 0x8ded6288;
constexpr uint32_t kOptDownloadsDir = 0x4e36c5a3;
constexpr uint32_t kOptMountedSkinsDir = 0x2c900c4c;
constexpr uint32_t kOptOverrideSkinDir = 0xf431eeea;
constexpr uint32_t kOptExactSkinDir = 0xad58ce39;

struct ExtensionEntry {
    uint32_t type;
    const char *ext;
};

constexpr ExtensionEntry kSkinExtensions[] = {
    {0x4c158081, "stone"},   {0x8c1580b5, "htone"},   {0x2c1fd8a1, "tover"},   {0x0c1fe246, "mover"},
    {0xebcf3e27, "skine"},   {0x6c93b566, "facen"},   {0x8c93bf6c, "facer"},   {0x8c93e35c, "facea"},
    {0x0c93e3de, "facem"},   {0xd1954460, "faceo"},   {0xac506764, "reskeys"},
};

cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(
        CachedServiceGetter<ts2_rva_10faf6c, kPersistServiceId, kPersistSystemIid>());
}

cIGZPersistResourceManager *PersistResourceManager(cITSPersistSystem *persist)
{
    return static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
}

} // namespace

// 0xb81d30 (__cdecl): configures a directory-files segment for skin catalog resources.
void __cdecl ConfigureDirectorySegment(cIGZPersistDBSegmentDirectoryFiles *segment)
{
    if (!segment) return;
    segment->SetHexInstanceDigits(true, true);
    segment->SetHashNameInstances(true);
    segment->SetMatchResourceZero(true);
    segment->SetMatchInstanceOnly(true);
    cIGZPersistRESIDtoExtensionMap *extMap = segment->GetExtensionMap();
    for (const ExtensionEntry &entry : kSkinExtensions) {
        cRZString ext(entry.ext);
        extMap->AddExtension(entry.type, *ext.AsInterface());
    }
    segment->SetGroupID(kDefaultGroup);
}

// 0xb7a160 (__cdecl): recursively finds subdirectories under rootDir whose normalized path ends with "Skins/".
void __cdecl CollectSkinDirectories(const cRZString *rootDir, SkinStringSet *out, bool stripSuffix)
{
    constexpr const char kSuffix[] = "Skins/";
    const cRZString suffix(kSuffix);
    const uint32_t suffixLen = suffix.Strlen();

    const cRZString empty;
    DirectoryScan scan(&empty, false, false, false);
    dscan::PathList files;
    if (!scan.ListFilesBelow(rootDir, &files, true)) return;

    for (const dscan::Path &file : files) {
        cRZFileName fileName(file.s);
        cRZString dirPath;
        fileName.GetDrivePath(&dirPath);
        cRZFileName::NormaliseSeparators(&dirPath, '/');
        if (rzstring::EndsWith(dirPath, suffix.ToChar(), suffixLen, true)) {
            if (stripSuffix) {
                cRZString trimmed;
                Sub(dirPath).Left(&trimmed, dirPath.Strlen() - suffixLen);
                dirPath.mString.assign(trimmed.mString);
            }
            out->emplace(dirPath);
        }
    }
}

// 0xb7ae10 (__thiscall, ret 4): whether the source at `index` is writable/open according to cITSPersistSystem.
__declspec(noinline) bool cTSSkinCatalog::IsSourceOpenAt(int32_t index)
{
    if (index < 0 || static_cast<uint32_t>(index) >= mSources.size()) return false;
    cITSPersistSystem *persist = PersistSystem();
    return persist->IsSegmentWritable(mSources[static_cast<size_t>(index)].Get()) != 0;
}

// 0xb81820 (__thiscall, ret 8): selects source at `index` (optionally verifying it is open) and updates the skin tone
// entry factory flag (+0xc) with whether that source exposes cIGZPersistDBSegmentDirectoryFiles.
__declspec(noinline) bool cTSSkinCatalog::SelectSourceAt(int32_t index, bool checkOpen)
{
    mCurrent = -1;
    if (index >= 0 && static_cast<uint32_t>(index) < mSources.size()) {
        if (!checkOpen || IsSourceOpenAt(index)) mCurrent = index;
    }
    if (mCurrent < 0) return false;

    cIGZPersistResourceManager *manager = PersistResourceManager(PersistSystem());
    cIGZPersistResourceFactory *factory = nullptr;
    if (static_cast<uint8_t>(manager->FindFactoryByType(kSkinToneType, &factory)) != 0) {
        cRZAutoRefCount<cIGZUnknown> dirSeg;
        const bool isDirSeg = mSources[static_cast<size_t>(mCurrent)]->QueryInterface(
            cIGZPersistDBSegmentDirectoryFiles::kIid, dirSeg.AsPPVoid());
        static_cast<cTSSkinEntryFactory *>(factory)->mWriteXml = isDirSeg;
        factory->Release();
    }
    return true;
}

// 0xb741a0 (__thiscall, ret 4): opens a directory-files segment for `directory`, adds it as a source, and registers
// it with the persist resource manager.
__declspec(noinline) void cTSSkinCatalog::LoadDirectorySource(const cRZString *directory)
{
    cIGZCOM *com = GZCOM();
    cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> dirSeg;
    if (static_cast<uint8_t>(com->GetClassObject(
            kDirectorySegmentClassId, cIGZPersistDBSegmentDirectoryFiles::kIid, dirSeg.AsPPVoid())) == 0) {
        return;
    }
    ConfigureDirectorySegment(dirSeg.Get());
    dirSeg->Init();
    dirSeg->SetPath(*directory->AsInterface());
    dirSeg->AsPersistDBSegment()->AutoOpen(true, true);

    cRZAutoRefCount<cIGZPersistDBSegment> dbSeg;
    dirSeg->QueryInterface(cIGZPersistDBSegment::kIID, dbSeg.AsPPVoid());
    static_cast<cITSSkinCatalog *>(this)->AddSource(dbSeg.Get(), false);
    PersistResourceManager(PersistSystem())->AddSegment(dbSeg.Get());
}

// 0xb74910 (__thiscall): populates id maps and discovers/registers all skin catalog sources once (guarded by mLoaded).
__declspec(noinline) void cTSSkinCatalog::EnsureLoaded()
{
    if (mLoaded) return;
    mLoaded = true;

    GZCOM()->CreateGuid(&mNextInstance);
    mIds1.clear();
    mIds2.clear();
    mIds1[1] = 1;
    mIds1[2] = 1;
    mIds2[8] = 1;
    mIds2[0x10] = 1;
    mIds2[0x40] = 1;
    mIds2[0x80] = 1;
    mIds2[0x200] = 1;
    mIds2[0x400] = 2;
    mIds2[0x800] = 3;

    cITSPersistSystem *persist = PersistSystem();
    (void)persist->GetResourceManager();
    cIGZCmdLine *cmdLine = RZFramework()->CommandLine();

    bool usePacked = true;
    cRZString downloadsOpt;
    {
        const cRZString sw("TS2Downloads");
        if (cmdLine->IsSwitchPresent(*sw.AsInterface(), *downloadsOpt.AsInterface(), true)) {
            usePacked = !downloadsOpt.IsEqual("unpacked", false);
        }
    }

    cRZString skinCatDir;
    {
        const cRZString sw("skincatdir");
        if (cmdLine->IsSwitchPresent(*sw.AsInterface(), *skinCatDir.AsInterface(), true)) {
            LoadDirectorySource(&skinCatDir);
        }
    }

    cITSSkinCatalog *const catalog = static_cast<cITSSkinCatalog *>(this);
    GZStringList dirs;
    appinit::GetAppOptionList(kOptSkinCatalogDirs, &dirs, 1, 1, -1);
    bool pickedFirst = false;
    int32_t selectIndex = static_cast<int32_t>(mSources.size()) - 1;
    for (const GZString &entry : dirs) {
        GZString copy(entry);
        cRZAutoRefCount<cITSPersistDBSegment> tsSeg;
        persist->OpenSegmentFromValues(
            cITSPersistDBSegment::kIid, tsSeg.AsPPVoid(), 2, copy.c_str(), "Skins", 1, 1);
        if (tsSeg) {
            catalog->AddSource(tsSeg->GetPersistDBSegment(), false);
            if (!pickedFirst) {
                pickedFirst = true;
                selectIndex = static_cast<int32_t>(mSources.size()) - 1;
            }
        }
    }
    if (selectIndex >= 0) SelectSourceAt(selectIndex, true);

    appinit::GetAppOptionList(kOptSkinPackages, &dirs, 1, 1, -1);
    for (const GZString &entry : dirs) {
        cRZString path(entry.c_str());
        cRZAutoRefCount<cITSPersistDBSegment> tsSeg;
        if (cRZFile::PathExists(*path.AsInterface())) {
            cRZFileName fileName(path);
            cRZString drivePath;
            fileName.GetDrivePath(&drivePath);
            cRZString name(*fileName.GetName());
            persist->OpenSegmentFromValues(
                cITSPersistDBSegment::kIid, tsSeg.AsPPVoid(), 2, drivePath.ToChar(),
                name.ToChar(), 1, 1);
        }
        if (tsSeg) catalog->AddSource(tsSeg->GetPersistDBSegment(), false);
    }

    cIGZPersistResourceManager *manager = PersistResourceManager(PersistSystem());
    const uint32_t segCount = manager->GetSegmentCount();

    cRZString downloadsPath;
    appinit::GetAppOptionText(kOptDownloadsDir, downloadsPath.AsInterface(), 1, 0, -1);
    if (as2::DirectoryExists(&downloadsPath)) {
        SkinStringSet skinDirs;
        CollectSkinDirectories(&downloadsPath, &skinDirs, false);
        cRZString pattern;
        pattern.Sprintf("*%s", ".package");
        for (const ContentString &dir : skinDirs) {
            if (!usePacked) {
                LoadDirectorySource(&dir.s);
                continue;
            }
            DirectoryScan scan(&dir.s, false, false, false);
            scan.SetPattern(&pattern, false);
            dscan::PathList files;
            scan.ListFiles(&files);
            for (const dscan::Path &file : files) {
                cRZFileName fileName(file.s);
                cRZAutoRefCount<cITSPersistDBSegment> tsSeg;
                persist->OpenSegmentFromValues(
                    cITSPersistDBSegment::kIid, tsSeg.AsPPVoid(), 2, dir.s.ToChar(),
                    fileName.GetName()->ToChar(), 1, 1);
                if (tsSeg) catalog->AddSource(tsSeg->GetPersistDBSegment(), false);
            }
        }
    }

    cRZString optDir;
    appinit::GetAppOptionText(kOptMountedSkinsDir, optDir.AsInterface(), 1, 0, -1);
    if (as2::DirectoryExists(&optDir)) {
        const uint32_t prefixLen = optDir.Strlen();
        cRZAutoRefCount<cITSPersistDBSegment> tsSeg;
        for (uint32_t i = 0; i < segCount; ++i) {
            cIGZPersistDBSegment *seg = manager->GetSegmentAt(i);
            if (!seg) continue;
            if (seg->QueryInterface(cITSPersistDBSegment::kIid, tsSeg.AsPPVoid()) && tsSeg->GetKind() == 1) {
                cRZString segPath;
                seg->GetPath(*segPath.AsInterface());
                if (segPath.StartsWith(optDir.ToChar(), prefixLen, true)) catalog->AddSource(seg, false);
            }
        }
    }

    appinit::GetAppOptionText(kOptOverrideSkinDir, optDir.AsInterface(), 1, 0, -1);
    if (as2::DirectoryExists(&optDir)) LoadDirectorySource(&optDir);

    appinit::GetAppOptionText(kOptExactSkinDir, optDir.AsInterface(), 1, 0, -1);
    if (as2::DirectoryExists(&optDir)) {
        cRZFileName target(optDir);
        cRZAutoRefCount<cITSPersistDBSegment> tsSeg;
        for (uint32_t i = 0; i < segCount; ++i) {
            cIGZPersistDBSegment *seg = manager->GetSegmentAt(i);
            if (!seg) continue;
            if (seg->QueryInterface(cITSPersistDBSegment::kIid, tsSeg.AsPPVoid()) && tsSeg->GetKind() == 1) {
                cRZString segPath;
                seg->GetPath(*segPath.AsInterface());
                cRZFileName segFile(segPath);
                if (segFile.CompareDrivePath(&target, false) == 0) catalog->AddSource(seg, false);
            }
        }
    }

    if (PersistHasAppOption(kOptSkinCatalogDirs)) {
        GZStringList packDirs;
        appinit::GetAppOptionList(kOptSkinCatalogDirs, &packDirs, 1, 0, -1);
        cRZAutoRefCount<cITSPersistDBSegment> tsSeg;
        for (auto it = packDirs.rbegin(); it != packDirs.rend(); ++it) {
            cRZFileName fileName;
            cRZString dir(it->c_str());
            DirectoryScan scan(&dir, true, false, false);
            for (uint32_t i = scan.mCount; i != 0; --i) {
                dscan::Entry *item = scan.EntryAt(i - 1);
                if (!item || item->mKind != dscan::kFile) continue;
                item->FullPath(&dir);
                fileName.Init(&dir);
                cRZString drivePath;
                fileName.GetDrivePath(&drivePath);
                cRZString name(*fileName.GetName());
                persist->OpenSegmentFromValues(
                    cITSPersistDBSegment::kIid, tsSeg.AsPPVoid(), 2, drivePath.ToChar(),
                    name.ToChar(), 1, 1);
                if (tsSeg) catalog->AddSource(tsSeg->GetPersistDBSegment(), false);
            }
        }
    }

    catalog->Reload();
}

// ---- hook adapters ----

bool __fastcall cTSSkinCatalogAdapters::IsSourceOpenAt(cTSSkinCatalog *self, void *, int32_t index)
{
    return self->IsSourceOpenAt(index);
}

bool __fastcall cTSSkinCatalogAdapters::SelectSourceAt(cTSSkinCatalog *self, void *, int32_t index, bool checkOpen)
{
    return self->SelectSourceAt(index, checkOpen);
}

void __fastcall cTSSkinCatalogAdapters::LoadDirectorySource(cTSSkinCatalog *self, void *, const cRZString *directory)
{
    self->LoadDirectorySource(directory);
}

void __fastcall cTSSkinCatalogAdapters::EnsureLoaded(cTSSkinCatalog *self, void *) { self->EnsureLoaded(); }

} // namespace nTSCASCore
