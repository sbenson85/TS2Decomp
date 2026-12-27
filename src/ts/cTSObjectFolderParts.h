#pragma once
// The pieces cTSObjectFolder.cpp and cTSObjectFolderLoad.cpp share: resource types and ids, the setting and format texts, the
// message and scan helpers, and the small interfaces of the resources the loaders read. Internal to the folder's two TUs.
#include "rz/RZMessageServer.h"
#include "rz/PathFileOps.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cTSObjectFolder.h"
#include "ts/ObjectSaveTypeTable.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cEdithObjectDefinition.h"
#include "simantics/cTSBehavior.h"
#include "app/SpecialFolders.h"

#include "app/AppInit.h"
#include "app/ReportFinish.h"
#include "rz/cRZStringSub.h"
#include "rz/cRZMessage2Standard.h"
#include "game/vtable.h"
#include "ifaces/cIEdithLanguage.h"
#include "ifaces/cITSTreeResource.h"
#include "gz/cGZAny.h"
#include "gz/cGZPersistResourceKeyFilter.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSPersistSystem.h"
#include "world/PersistService.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZIStream.h"
#include "rz/cIGZVariant.h"
#include "rz/cRZCmdLine.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSSimSystem.h"
#include "ts/cEdithObjectTypeAttribute.h"
#include "ts/cTSObjectTypeAttributeManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/DirectoryScan.h"
#include "rz/cRZFileName.h"
#include "rz/PathAttributes.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSProductInfo.h"

#include <cstring>
#include <list>
#include <new>
#include <set>
#include <utility>

namespace objectfolder {

// A file reference as a behaviour's tree source (the same COM object; the generated file-reference interface does not
// spell out its cIGZUnknown base).
inline cTSBehaviorSource *Source(void *fileRef) { return static_cast<cTSBehaviorSource *>(fileRef); }

inline constexpr uint32_t kTypeObjd = 0x4f424a44; // 'OBJD' resource type
inline constexpr uint32_t kTypeObjf = 0x4f424a66; // 'OBJf' resource type
inline constexpr uint32_t kTypeGlob = 0x474c4f42; // 'GLOB' resource type
inline constexpr uint32_t kTypeTree = 0x54524545; // 'TREE' resource type
inline constexpr uint32_t kTypeFern = 0x4e524546; // 'FERN': an object's display name
inline constexpr uint32_t kTypeBhav = 0x42484156; // 'BHAV' behaviour tree
inline constexpr uint32_t kTypeBcon = 0x42434f4e; // 'BCON' constants
inline constexpr uint32_t kTypeTtab = 0x54544142; // 'TTAB' tree table
inline constexpr uint32_t kTypeTtas = 0x54544173; // 'TTAs' tree table strings
inline constexpr uint32_t kTypeSlot = 0x534c4f54; // 'SLOT' routing slots
inline constexpr uint32_t kTypeBehavior = 0x1b269450; // the behaviour class id, listed as a type by the custom scan
inline constexpr uint32_t kSelectorType = 0x5b12bf90; // the object selector class: its cached resources' key type
inline constexpr uint32_t kResourceIid = 0x3b4b7a05;  // an object resource (catalogue slot 5 / QI)
inline constexpr uint32_t kPersistIid = 0x456b8f1d;   // a persistent resource (key slot 4)
inline constexpr uint32_t kPackageType = 0x3b2271bb;  // the lot package segment
inline constexpr uint32_t kStringIid = 0x089b7dc8;    // cIGZString
inline constexpr uint32_t kMessage2Iid = 0x65297976;  // cIGZMessage2
inline constexpr uint32_t kSegmentIid = 0x656b8f0c;   // a database segment
inline constexpr uint32_t kDefaultGroup = 0x7fd46cd0; // the shipped objects' group

inline constexpr uint32_t kMsgObjectsChanged = 0x8e;
inline constexpr uint32_t kMsgObjectRemoved = 0xa8;
inline constexpr uint32_t kMsgResourcesUnloaded = 0xab;
inline constexpr uint32_t kMsgResourcesReloaded = 0xac;

inline constexpr char kGlobalText[] = "global";
inline constexpr char kPreloadSettingText[] = "preloadSimResources"; // the Init setting name
inline constexpr char kCustomSettingText[] = "disableCustomObjects"; // the LoadGlobals setting name
inline constexpr char kScanSettingText[] = "noStupidIFFUnlocking";   // the neighbourhood-select setting name (20 chars)
inline constexpr char kPackagePatternText[] = "*.package";           // the package file pattern (9 chars)
inline constexpr char kSuffixSeparatorText[] = ".";                  // what the import looks for in a package file name
inline constexpr char kCopyNumberFormat[] = ".%d";                   // the import's copy number format
inline constexpr char kTileFormat[] = " - %i, %i";                   // the import's multi-tile suffix format
inline constexpr char kLeadText[] = " - Lead";                       // the multi-tile lead suffix (7 characters)

// App options (appinit::GetAppOptionText ids).
inline constexpr uint32_t kDownloadsOption = 0x91ec9a5a;     // the downloads directory ImportPackages scans
inline constexpr uint32_t kNeighborhoodsOption = 0x4c4324c5; // the neighbourhoods directory a portal's path starts with
inline constexpr uint32_t kUserDataOption = 0x8c5aedd5;      // looked up (unused) for a duplicate object's report

static_assert(sizeof(cIGZPersistResourceKeyList) == 12);

// The catalogue's resource manager (its slot 3) as its interface.
inline cIGZPersistResourceManager *ResourceManager(cITSPersistSystem *catalog)
{
    return static_cast<cIGZPersistResourceManager *>(catalog->GetResourceManager());
}
// A resource key as the four words the catalogue's GetResource takes.
inline const uint32_t *KeyWords(const cGZPersistResourceKey &key) { return &key.type; }
// The sim system singleton as its interface.
inline cITSSimSystem *SimSystem() { return static_cast<cITSSimSystem *>(GetCachedSingletonC()); }
// A database segment held untyped (the catalogue's segment lists) as its interface.
inline cIGZPersistDBSegment *Segment(void *segment) { return static_cast<cIGZPersistDBSegment *>(segment); }
// The settings service (0x0ac1887e, iid 0x4bb0d269) as its string-keyed property set.
inline cIGZPropertySetString *Settings(void *service) { return static_cast<cIGZPropertySetString *>(service); }

// The message server and a standard message made the way the game does: the server first (0x9c5a89), then 0x2c bytes
// (RZMalloc) and the constructor 0x1c033d; counted when the allocation worked, used untested (a failed allocation faults on the
// first call, as in the original), released when the scope ends.
struct StandardMessage {
    cIGZMessageServer2 *mServer;
    cIGZMessage2Standard *mMessage = nullptr;

    StandardMessage() : mServer(static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()))
    {
        mMessage = new cRZMessage2Standard;
        if (mMessage) mMessage->AddRef();
    }
    StandardMessage(const StandardMessage &) = delete;
    StandardMessage &operator=(const StandardMessage &) = delete;
    ~StandardMessage() noexcept(false)
    {
        if (mMessage) mMessage->Release();
    }
    // SetType, then MessageSend.
    void Post(uint32_t id)
    {
        mMessage->SetType(id);
        mServer->MessageSend(mMessage);
    }
    // SetType, SetData1, then MessageSend.
    void Post(uint32_t id, uint32_t value)
    {
        mMessage->SetType(id);
        mMessage->SetData1(value);
        mServer->MessageSend(mMessage);
    }
};

// A local counted pointer as the original's frames hold one: released (when set) at the end of the scope.
struct LocalRef {
    void *p = nullptr;
    LocalRef() = default;
    explicit LocalRef(void *object) : p(object) {}
    LocalRef(const LocalRef &) = delete;
    LocalRef &operator=(const LocalRef &) = delete;
    ~LocalRef() noexcept(false)
    {
        if (p) static_cast<cIGZUnknown *>(p)->Release();
    }
    // The original's reset before a getter fills the pointer: null first, then the old one released.
    void **Reset()
    {
        if (void *old = p) {
            p = nullptr;
            static_cast<cIGZUnknown *>(old)->Release();
        }
        return &p;
    }
};

// The id map's value for `id`, or null.
inline void *FindIn(FolderIdMap &map, uint32_t id)
{
    auto it = map.find(id);
    return it == map.end() ? nullptr : it->second.Get();
}

// An OBJD resource fetched or queried for kResourceIid is an object definition.
inline ifaces::cITSObjectDefinition *Definition(void *resource)
{
    return static_cast<ifaces::cITSObjectDefinition *>(resource);
}

// The original's setup of a loaded object's ownership data (Import / AddLotObjectCopy): 9 is 0x10 -> 2; 2 and 0x11 stay;
// anything else gets 0xd2 = the running product's mask.
inline void FixObjectKind(ifaces::cITSObjectDefinition *definition)
{
    int32_t kind = definition->GetField(9);
    if (kind == 0x10) {
        definition->SetField(9, 2);
    } else if (kind != 2 && kind != 0x11) {
        definition->SetField(0xd2, static_cast<int32_t>(cTSProductInfo::RunningProductMask()));
    }
}

// The framework's object (GZCOM) slot 7: fills the default owner value.
inline void DefaultOwner(uint32_t *out) { GZCOM()->CreateGuid(out); }

// A directory scan on the caller's stack, as the neighbourhood code uses it: our ::DirectoryScan (src/rz/DirectoryScan.h;
// lane LY switched it from the original callees), built and destroyed through its adapters, the addressable entry points
// tests stand in for.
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
    void Find(cRZString *pattern) { scan->SetPattern(pattern, true); }
    uint32_t Count() const { return scan->mCount; }
    void EntryPath(uint32_t index, cRZString *out) { scan->EntryAt(index)->FullPath(out); }
};

// 0x1c8674 (45 bytes, as cTSNeighborhoodManagerLoad has it inline): the name part of a file name, split off the full path first
// when it is still empty.
inline cRZString *NamePart(cRZFileName &fileName)
{
    if (fileName.mName.mString.empty() && !fileName.mFull.mString.empty())
        cRZFileName::SplitInto(&fileName.mFull, nullptr, nullptr, &fileName.mName, nullptr);
    return &fileName.mName;
}

// The custom-object scan's key filter (the game's vtable 0xdcd07c, 0x10 bytes): accepts keys whose type is in the set.
// IsKeyIncluded is 0x4d40a0, the deleting destructor 0x4cfbc0; the rest is the counted base's.
class PackageKeyFilter : public cGZPersistResourceKeyFilter {
public:
    bool IsKeyIncluded(const uint32_t *key) override { return mTypes.find(key[0]) != mTypes.end(); }

    std::set<uint32_t> mTypes; // +0x08
};
static_assert(sizeof(PackageKeyFilter) == 0x10, "package key filter layout");

// A behaviour tree resource (BHAV) asked for its tree interface (iid 0x5b267c7c): slot 32 answers the tree's name.
class cITSBehaviorTreeName : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x5b267c7c;
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual void UnidentifiedSlot13() = 0;
    virtual void UnidentifiedSlot14() = 0;
    virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0;
    virtual void UnidentifiedSlot17() = 0;
    virtual void UnidentifiedSlot18() = 0;
    virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0;
    virtual void UnidentifiedSlot21() = 0;
    virtual void UnidentifiedSlot22() = 0;
    virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0;
    virtual void UnidentifiedSlot25() = 0;
    virtual void UnidentifiedSlot26() = 0;
    virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0;
    virtual void UnidentifiedSlot29() = 0;
    virtual void UnidentifiedSlot30() = 0;
    virtual void UnidentifiedSlot31() = 0;
    virtual cIGZString *GetName() = 0; // slot 32
};

// A constants resource (BCON) asked for its table interface (iid 0x5b267c89): slot 13 copies its name.
class cITSConstantsName : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x5b267c89;
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual bool GetName(cIGZString *out) = 0; // slot 13
};

} // namespace objectfolder
