// cTSNeighborhoodManager's file-system members: slot 3 (Load, 0x4a4160) and its package probe (0x4a6000), finding the
// neighbourhoods at start-up; the tutorial step (AddTutorial, 0x4a27a0) and the file deletion Remove does (DeleteFiles,
// 0x4a2950), lane FU.
#include "rz/PathFileOps.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cTSNeighborhoodManager.h"

#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZString.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/DirectoryScan.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistDBSegmentT.h"

#include <cstring>
#include <list>
#include <string.h>
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSPersistSystem.h"

// The directory scan object and the file name's name part (Load and DeleteFiles).
namespace hoodmgr {

// A directory scan on the caller's stack (our ::DirectoryScan, src/rz/DirectoryScan.h; lane LY switched it from the
// original callees): built on a directory, filled by a pattern, its entries each a kind (4 a directory, 8 a file) and a
// full path. Built and destroyed through the class's adapters, the addressable entry points tests stand in for.
struct FolderScan {
    alignas(::DirectoryScan) uint8_t bytes[sizeof(::DirectoryScan)];
    ::DirectoryScan *scan;

    explicit FolderScan(const cRZString *directory)
        : scan(DirectoryScanAdapters::Construct(bytes, nullptr, directory, false, false, false))
    {
    }
    FolderScan(const FolderScan &) = delete;
    FolderScan &operator=(const FolderScan &) = delete;
    ~FolderScan() { DirectoryScanAdapters::Destruct(scan, nullptr); }
    void Find(const char *pattern)
    {
        cRZString text(pattern);
        scan->SetPattern(&text, true);
    }
    uint32_t Count() const { return scan->mCount; }
    dscan::Entry *Entry(uint32_t index) { return scan->EntryAt(index); }
    static uint8_t Flags(const dscan::Entry *entry) { return static_cast<uint8_t>(entry->mKind); }
    // Assigns the entry's full path to `out` (a built string).
    static void Path(const dscan::Entry *entry, cRZString *out) { entry->FullPath(out); }
};

constexpr uint8_t kScanDirectory = 4;
constexpr uint8_t kScanFile = 8;

// 0x1c8674 (45 bytes, inline here): the name part of a file name, split off the full path first when it is still empty.
inline cRZString *NamePart(cRZFileName &fileName)
{
    if (fileName.mName.mString.empty() && !fileName.mFull.mString.empty())
        cRZFileName::SplitInto(&fileName.mFull, nullptr, nullptr, &fileName.mName, nullptr);
    return &fileName.mName;
}

} // namespace hoodmgr

namespace {
constexpr uint32_t kHoodRecordType = 0xac8a7a2e;  // resource type of a neighbourhood's record
constexpr uint32_t kHoodInterface = 0xac8a7a29;   // what the persist system is asked for
constexpr uint32_t kSegmentInterface = 0x3b2271bb;
constexpr uint32_t kRootQuery = 0x4c4324c5;       // the common implementation's neighbourhood root
constexpr uint32_t kDirectoriesQuery = 0xce9b3252; // its list of extra neighbourhood directories
constexpr char kSeparator[] = "/";
constexpr char kPackageSuffix[] = "_Neighborhood.package";

using hoodmgr::FolderScan;

// A node of the game's std::list<std::string> (allocator-service storage).
struct StringListNode {
    StringListNode *mNext;
    StringListNode *mPrev;
    std::string mText; // +0x08
};
static_assert(sizeof(StringListNode) == 0x20, "StringListNode layout");

// The text before the first "/" of `rest` (erased from it), upper case (0x1ad17a: _strupr), built in `out`.
void FirstPartUpper(cRZString *rest, cRZString *out)
{
    reinterpret_cast<cRZIniStringHelpers *>(rest)->SplitOff(out, kSeparator);
    _strupr(out->mString.data());
}
} // namespace

bool cTSNeighborhoodManager::HasPackage(void *hood)
{
    if (!hood) return false;
    cRZString path;
    path.Construct();
    BuildNeighborhoodPath(static_cast<const cIGZString *>(As<ifaces::cITSNeighborhoodInfo>(hood)->GetFilePrefix()),
                          path.AsInterface(), true, -1);
    path.Append(*reinterpret_cast<const cIGZString *>(As<ifaces::cITSNeighborhoodInfo>(hood)->GetFilePrefix()));
    path.mString.append(kPackageSuffix, sizeof(kPackageSuffix) - 1);
    const bool exists = cRZFile::PathExists(*path.AsInterface());
    path.Destruct();
    return exists;
}

void cTSNeighborhoodManager::Load()
{
    cRZString root;
    appinit::GetAppOptionText(kRootQuery, &root, 1, 0, 0xffffffffu);
    auto *const persist = As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());

    // 1. The neighbourhood records the persist system knows. A record in a directory under the root whose first part names
    //    another neighbourhood is renamed and kept for step 2; one whose directory is its own is added when its package exists.
    ServiceBlockVector keys{};
    const uint32_t count = As<ifaces::cIGZPersistResourceManager>(persist->GetResourceManager())->GetResourceKeyListOfType(&keys, kHoodRecordType);
    std::list<void *> renamed; // counted
    for (uint32_t i = 0; i < count; ++i) {
        void *hood = nullptr;
        // ORIGINAL-BUG: the keys are indexed up to the count the database returned, only checked for not being empty.
        if (keys.mFirst != keys.mLast &&
            persist->GetResource(reinterpret_cast<const ::Key16 *>(static_cast<uint8_t *>(keys.mFirst) + i * 16), kHoodInterface, &hood, 0u, 0u)) {
            auto *const hoodInfo = As<ifaces::cITSNeighborhoodInfo>(hood);
            hoodInfo->LoadTexts();
            ifaces::cIGZPersistResource *const resource = hoodInfo->AsPersistResource();
            auto *const database = As<ifaces::cIGZPersistResourceManager>(persist->GetResourceManager());
            void *record = nullptr;
            cGZPersistResourceKey key;
            const auto *found = reinterpret_cast<const cGZPersistResourceKey *>(resource->GetKey(&key));
            if (database->FindSegmentWithKey(found, &record)) {
                cRZString name(*reinterpret_cast<const cIGZString *>(hoodInfo->GetFilePrefix()));
                cRZString path;
                As<ifaces::cIGZPersistDBSegment>(record)->GetPath(&path);
                if (path.Find(*root.AsInterface(), 0, false) != -1) {
                    cRZString rest(*path.Erase(0, root.Strlen())->AsInterface());
                    cRZString first;
                    FirstPartUpper(&rest, &first);
                    if (!As<::cIGZString>(&first)->IsEqual(&name, true)) {
                        if (hood) As<::cIGZUnknown>(hood)->AddRef();
                        renamed.push_back(hood);
                        hoodInfo->SetFilePrefix(const_cast<char *>(first.ToChar()));
                    } else if (HasPackage(hood)) {
                        Add(hood);
                    }
                }
            }
            if (record) As<::cIGZUnknown>(record)->Release();
        }
        if (hood) As<::cIGZUnknown>(hood)->Release();
    }

    // 2. The renamed ones, when their package exists under the new name.
    for (void *hood : renamed) {
        if (hood) As<::cIGZUnknown>(hood)->AddRef();
        if (hood && HasPackage(hood)) Add(hood);
        if (hood) As<::cIGZUnknown>(hood)->Release();
    }

    // The tutorial neighbourhood (0x4a27a0, lane FU).
    AddTutorial();

    // 3. Every package one directory down in each extra neighbourhood directory: opened as a segment, its neighbourhood record
    //    joins this's list (renamed after the directory it sits in, when that differs).
    appdebugger::ListHeader directories{nullptr, 0};
    auto *sentinel = static_cast<StringListNode *>(appdebugger::AllocateListNodes(1, 0));
    sentinel->mNext = sentinel;
    sentinel->mPrev = sentinel;
    directories.mHead = sentinel;
    appinit::GetAppOptionList(kDirectoriesQuery, &directories, 1, 0, 0xffffffffu);
    for (auto *node = sentinel->mNext; node != sentinel; node = node->mNext) {
        cRZString directory(node->mText.c_str());
        FolderScan top(&directory);
        top.Find("*.*");
        for (uint32_t i = 0, n = top.Count(); i < n; ++i) {
            dscan::Entry *sub = top.Entry(i);
            if (!(FolderScan::Flags(sub) & hoodmgr::kScanDirectory)) continue;
            cRZString subPath;
            FolderScan::Path(sub, &subPath);
            {
                FolderScan packages(&subPath);
                packages.Find("*.package");
                for (uint32_t j = 0, m = packages.Count(); j < m; ++j) {
                    dscan::Entry *entry = packages.Entry(j);
                    if (!(FolderScan::Flags(entry) & hoodmgr::kScanFile)) continue;
                    cRZString file;
                    file.Construct();
                    FolderScan::Path(entry, &file);
                    cRZFileName fileName(file);
                    void *segment = nullptr;
                    cRZString drivePath;
                    cRZString *drive = fileName.GetDrivePath(&drivePath);
                    cRZString *filePart = hoodmgr::NamePart(fileName);
                    persist->OpenSegment(kSegmentInterface, &segment, 2, drive, filePart, 1, 1);
                    drivePath.Destruct();
                    void *hood = nullptr;
                    // ORIGINAL-BUG: asks the segment for its group without checking that it opened.
                    const cGZPersistResourceKey key = {kHoodRecordType, As<::cITSPersistDBSegment>(segment)->GetSegmentGroup(), 1, 0};
                    persist->GetResource(reinterpret_cast<const ::Key16 *>(&key), kHoodInterface, &hood, 0u, 0u);
                    if (hood) {
                        auto *const hoodInfo = As<ifaces::cITSNeighborhoodInfo>(hood);
                        hoodInfo->LoadTexts();
                        hoodInfo->SetFlags(2u, true);
                        const auto *nameText = As<::cIGZString>(hoodInfo->GetFilePrefix());
                        const uint32_t nameLength = nameText->Strlen();
                        const char *nameData = nameText->Data();
                        cRZString name;
                        name.mString.assign(nameData, nameLength);
                        cRZString path;
                        path.mString.assign(file.mString);
                        cRZFileName::NormaliseSeparators(&path, '/');
                        if (path.Find(*directory.AsInterface(), 0, false) != -1) {
                            cRZString *after = path.Erase(0, directory.Strlen());
                            const uint32_t restLength = after->Strlen();
                            const char *restData = after->Data();
                            cRZString rest;
                            rest.mString.assign(restData, restLength);
                            cRZString first;
                            FirstPartUpper(&rest, &first);
                            if (!As<::cIGZString>(&first)->IsEqual(&name, true))
                                hoodInfo->SetFilePrefix(const_cast<char *>(first.ToChar()));
                        }
                        mHoods.PushBack(hood);
                    }
                    if (hood) As<::cIGZUnknown>(hood)->Release();
                    if (segment) As<::cIGZUnknown>(segment)->Release();
                    file.Destruct();
                }
            }
        }
    }
    appdebugger::DestroyStringListNodes(&directories, directories.mHead);
    FreeThroughAllocatorService(directories.mHead, 1);

    for (void *hood : renamed)
        if (hood) As<::cIGZUnknown>(hood)->Release();
    renamed.clear();
    keys.FreeBlock();
}

namespace {
// ---- AddTutorial and DeleteFiles (lane FU) ----
ifaces::cITSPersistSystem *PersistSystem()
{
    return As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

constexpr int kMainNeighborhood = 1;
constexpr uint32_t kHoodClass = 0xac8a7a2e;      // the neighbourhood class, also its record's resource type

// Neighbourhood path helpers (TSNeighborhoodPaths.h) build the four directories of a main neighbourhood.

// Drops `name` from every "visited neighbourhoods" list: the plain one, NoCollege, NoDowntown, then NoNeighborhoodForEP1..31.
void ForgetEverywhere(const char *name)
{
    ForgetVisitedNeighborhood("visitedNeighborhoods", name);
    ForgetVisitedNeighborhood("visitedNeighborhoodsNoCollege", name);
    ForgetVisitedNeighborhood("visitedNeighborhoodsNoDowntown", name);
    for (uint32_t pack = 1; pack < 32; ++pack) {
        cRZString list;
        list.Sprintf("visitedNeighborhoodsNoNeighborhoodForEP%d", pack);
        ForgetVisitedNeighborhood(list.ToChar(), name);
    }
}

// The packages in `directory` (made by the path helper from `text`): each one's segments released with its full path (byPath)
// or its file name; with `forget` also its "visited" entries. Then the directory's tree is deleted. The scan lives on until
// `scan` is destroyed by the caller (the original keeps the first three until the end).
void ReleasePackages(ifaces::cITSPersistSystem *persist, hoodmgr::FolderScan &scan, cRZString *directory, bool byPath, bool forget)
{
    scan.Find("*.package");
    for (uint32_t i = 0; i < scan.Count(); ++i) {
        dscan::Entry *const entry = scan.Entry(i);
        if (!(hoodmgr::FolderScan::Flags(entry) & hoodmgr::kScanFile)) continue;
        cRZString path;
        hoodmgr::FolderScan::Path(entry, &path);
        if (byPath) {
            persist->ReleaseSegmentsForFile(&path, 1u);
        } else {
            cRZFileName fileName(path);
            if (forget) {
                cRZString name(*hoodmgr::NamePart(fileName));
                persist->ReleaseSegmentsForFile(&name, 1u);
                ForgetEverywhere(name.ToChar());
            } else {
                // (The original also copies the name part here and never uses the copy.)
                persist->ReleaseSegmentsForFile(hoodmgr::NamePart(fileName), 1u);
            }
        }
    }
    PrepareTreeForDelete(directory, 2, true);
    RemoveDirectoryPath(directory, true);
}

// Deletes <drive and directory of fileName><its name part><extension> when it exists.
void DeleteBeside(cRZFileName &fileName, const char *extension)
{
    cRZString drive;
    fileName.GetDrivePath(&drive);
    cRZString file;
    file.Construct();
    const cRZString *name = hoodmgr::NamePart(fileName);
    file.mString = drive.mString;
    file.mString.append(name->mString);
    file.mString.append(extension);
    drive.Destruct();
    if (cRZFile::PathExists(*file.AsInterface())) PathDelete(file.AsInterface());
    file.Destruct();
}
} // namespace

void cTSNeighborhoodManager::AddTutorial()
{
    void *hood = nullptr;
    GZCOM()->GetClassObject(kHoodClass, kHoodInterface, &hood);
    // ORIGINAL-BUG: uses the hood unchecked.
    auto *const hoodInfo = As<ifaces::cITSNeighborhoodInfo>(hood);
    hoodInfo->SetName(const_cast<char *>("Tutorial"));
    hoodInfo->SetFilePrefix(const_cast<char *>("Tutorial"));
    hoodInfo->SetNumber(0);
    hoodInfo->SetFlags(1u, true);
    const auto *nameText = As<::cIGZString>(hoodInfo->GetFilePrefix());
    const uint32_t length = nameText->Strlen();
    const char *data = nameText->Data();
    cRZString groupName;
    groupName.Construct();
    groupName.mString.assign(data, length);
    groupName.mString.append("_Neighborhood", 13);
    const uint32_t group = PersistSystem()->GetGroupIdForPath(&groupName);
    cGZPersistResourceKey key = {kHoodClass, group, 1, 0};
    hoodInfo->AsPersistResource()->SetKey(&key);
    Add(hood);
    groupName.Destruct();
    if (hood) As<::cIGZUnknown>(hood)->Release();
}

void cTSNeighborhoodManager::DeleteFiles(void *hood)
{
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    auto *const hoodInfo = As<ifaces::cITSNeighborhoodInfo>(hood);
    const int32_t kind = static_cast<int32_t>(hoodInfo->GetKind());
    const char *text = As<::cIGZString>(hoodInfo->GetFilePrefix())->ToChar();
    if (kind == kMainNeighborhood) {
        // The first three scans end together, last first, each before its directory string.
        cRZString first;
        first.Construct();
        BuildNeighborhoodLotsPathFromChars(text, first.AsInterface(), true, -1);
        {
            hoodmgr::FolderScan firstScan(&first);
            ReleasePackages(persist, firstScan, &first, true, false);
            cRZString second;
            BuildNeighborhoodCharactersPathFromChars(text, second.AsInterface(), true, -1);
            {
                hoodmgr::FolderScan secondScan(&second);
                ReleasePackages(persist, secondScan, &second, false, false);
                cRZString third;
                BuildNeighborhoodThumbnailsPathFromChars(text, third.AsInterface(), true, -1);
                {
                    hoodmgr::FolderScan thirdScan(&third);
                    ReleasePackages(persist, thirdScan, &third, false, false);
                }
            }
        }
        first.Destruct();
        cRZString fourth;
        fourth.Construct();
        BuildNeighborhoodPathFromChars(text, fourth.AsInterface(), true, -1);
        {
            hoodmgr::FolderScan fourthScan(&fourth);
            ReleasePackages(persist, fourthScan, &fourth, false, true);
        }
        fourth.Destruct();
        return;
    }

    // Any other neighbourhood: the file its record lives in.
    void *record = nullptr;
    ifaces::cIGZPersistResource *resource = hoodInfo->AsPersistResource();
    auto *database = As<ifaces::cIGZPersistResourceManager>(persist->GetResourceManager());
    cGZPersistResourceKey keyBuffer;
    database->FindSegmentWithKey(reinterpret_cast<const cGZPersistResourceKey *>(resource->GetKey(&keyBuffer)), &record);
    if (!record) return;
    cRZString path;
    path.Construct();
    As<ifaces::cIGZPersistDBSegment>(record)->GetPath(&path);
    {
        cRZFileName fileName(path);
        cRZString name(*hoodmgr::NamePart(fileName));
        persist->ReleaseSegmentsForFile(&name, 1u);
        ForgetEverywhere(name.ToChar());
        DeleteBeside(fileName, ".png");
        DeleteBeside(fileName, ".reia");
    }
    path.Destruct();
    As<::cIGZUnknown>(record)->Release();
}
