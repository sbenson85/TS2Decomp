#pragma once
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/RZUnknownBase.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The lot catalogue and its entry class (docs/subsystems/world-lot.md, "Lot catalogue").

class cRZString;

namespace ifaces {
class cIGZPersistDBSegment;
class cITSLotInfo;
class cITSPersistDBSegmentWithRollback;
}

// cITSLotCatalogEntry: one lot the catalogue offers: its record, its place in the list, and the pictures shown for it.
// The slot order is the original's (vtable of cTSLotCatalogEntry at +8).
class cITSLotCatalogEntry : public cIGZUnknown {
public:
    virtual void SetIndex(int32_t index) = 0;                  // slot 3: the place in the catalogue's list
    virtual void SetBaseLotInfo(cITSBaseLotInfo *info) = 0;    // slot 4
    virtual void SetFamily(cITSFamily *family) = 0;            // slot 5: the family living on the lot, if any
    virtual void SetPicture(cIGZUnknown *picture) = 0;         // slot 6
    // slot 7: the lot's value, as the simulator reckons it from the lot's record (AddEntry, 0x4c46b0)
    virtual void SetValue(int32_t value) = 0;
    virtual void SetThumbnail(cIGZUnknown *thumbnail) = 0;     // slot 8
    // slot 9 (0x229fb0): the group word the lot package's packed files report (the persist system's
    // GetPackedFileGroup, 0xffff for none or several; AddEntry, 0x4c46b0). The catalogue's sort (EntryOrder, 0x4c7e80)
    // reads it as the primary key: 0 sorts first, 0xffff (the constructed value) last, the others from high to low.
    virtual void SetSortRank(uint16_t rank) = 0;
    virtual int32_t GetIndex() = 0;                            // slot 10
    virtual cITSBaseLotInfo *GetBaseLotInfo() = 0;             // slot 11
    virtual cITSFamily *GetFamily() = 0;                       // slot 12
    virtual cIGZUnknown *GetPicture() = 0;                     // slot 13
    virtual cIGZString *GetName() = 0;                         // slot 14: the lot record's name
    virtual int32_t GetValue() = 0;                            // slot 15
    virtual cIGZUnknown *GetThumbnail() = 0;                   // slot 16
    virtual uint16_t GetSortRank() = 0;                        // slot 17
    virtual void SetLotId(uint32_t lotId) = 0;                 // slot 18
    virtual uint32_t GetLotId() = 0;                           // slot 19
};

// cTSLotCatalogEntry (0x2c bytes; game vtables +0 0xdcc80c, +8 0xdcc828). The catalogue builds them (0x4c46b0).
class cTSLotCatalogEntry : public rz::cRZUnknown, public cITSLotCatalogEntry {
public:
    static constexpr uint32_t kOriginalVTable = 0xdcc80c;
    static constexpr uint32_t kOriginalEntryVTable = 0xdcc828;
    static constexpr uint32_t kInterfaceId = 0xecd73aa3; // cITSLotCatalogEntry
    static constexpr uint16_t kSortRankDefault = 0xffff;

    cTSLotCatalogEntry() = default;
    // 0x4c1190 (the scalar deleting destructor). noexcept as the base's: cRZAutoRefCount's destructor is noexcept(false)
    // for holders that need it, and a Release here does not throw.
    ~cTSLotCatalogEntry() noexcept override;
    cTSLotCatalogEntry(const cTSLotCatalogEntry &) = delete;
    cTSLotCatalogEntry &operator=(const cTSLotCatalogEntry &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // 0x4c66f0
    uint32_t AddRef() override;
    uint32_t Release() override;

    void SetIndex(int32_t index) override;
    void SetBaseLotInfo(cITSBaseLotInfo *info) override;
    void SetFamily(cITSFamily *family) override;
    void SetPicture(cIGZUnknown *picture) override;
    void SetValue(int32_t value) override;
    void SetThumbnail(cIGZUnknown *thumbnail) override;
    void SetSortRank(uint16_t rank) override;
    int32_t GetIndex() override;
    cITSBaseLotInfo *GetBaseLotInfo() override;
    cITSFamily *GetFamily() override;
    cIGZUnknown *GetPicture() override;
    cIGZString *GetName() override;
    int32_t GetValue() override;
    cIGZUnknown *GetThumbnail() override;
    uint16_t GetSortRank() override;
    void SetLotId(uint32_t lotId) override;
    uint32_t GetLotId() override;

    // The original leaves the index and the lot id unset until the catalogue writes them, which it always does.
    int32_t mIndex = 0;                          // +0x0c
    uint32_t mLotId = 0;                         // +0x10
    int32_t mValue = 0;                          // +0x14
    uint16_t mSortRank = kSortRankDefault;       // +0x18
    cRZAutoRefCount<cITSBaseLotInfo> mBaseInfo;  // +0x1c
    cRZAutoRefCount<cITSFamily> mFamily;         // +0x20
    cRZAutoRefCount<cIGZUnknown> mPicture;       // +0x24
    cRZAutoRefCount<cIGZUnknown> mThumbnail;     // +0x28
};

static_assert(sizeof(cTSLotCatalogEntry) == 0x2c);
static_assert(offsetof(cTSLotCatalogEntry, mIndex) == 0x0c);
static_assert(offsetof(cTSLotCatalogEntry, mLotId) == 0x10);
static_assert(offsetof(cTSLotCatalogEntry, mValue) == 0x14);
static_assert(offsetof(cTSLotCatalogEntry, mSortRank) == 0x18);
static_assert(offsetof(cTSLotCatalogEntry, mBaseInfo) == 0x1c);
static_assert(offsetof(cTSLotCatalogEntry, mFamily) == 0x20);
static_assert(offsetof(cTSLotCatalogEntry, mPicture) == 0x24);
static_assert(offsetof(cTSLotCatalogEntry, mThumbnail) == 0x28);

struct cTSLotCatalogEntryAdapters {
    using Self = cTSLotCatalogEntry;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static void __fastcall SetSortRank(cITSLotCatalogEntry *face, void *, uint16_t rank);
    static cIGZString *__fastcall GetName(cITSLotCatalogEntry *face, void *);
};

// cITSLotCatalog: the lots on offer, kept as two lists of entries. The slot order is the original's (vtable of
// cTSLotCatalog at +8).
class cITSLotCatalog : public cIGZUnknown {
public:
    // Neighbour ids, in the allocator service's memory.
    using IdList = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;

    virtual bool Init() = 0;                                                  // slot 3
    virtual bool Shutdown() = 0;                                              // slot 4
    // slot 5 (0x4c6750): lists the lot packages on disk: the numbered packages (cx_<8 digits>.package) of the user's
    // lots folder in the first list and the *_Permanent.package files of the configured folders in the second, then
    // sorts both when anything was added.
    virtual void ScanLotPackages() = 0;
    // slot 6: writes the neighbourhood's lot into a new package of the user's folder and lists it. False when there is
    // no such lot or the package does not list.
    virtual bool AddNeighborhoodLot(uint32_t lotNumber) = 0;
    // slot 7: makes a new lot of the neighbourhood from the listed lot `index`: `lot` gets its record, and its file is
    // filled from the lot's package (slot 16). Unless `temporary`, the file gets the save information, and a lot of the
    // first list, unless `keepListed`, has its family imported (`family` gets the new one) and leaves the catalogue.
    // False without a neighbourhood, a game state controller or such a lot; otherwise true, whatever the copy answers.
    virtual bool PlaceLot(bool secondList, bool keepListed, uint32_t index, bool temporary, ifaces::cITSLotInfo **lot,
                          cITSFamily **family) = 0;
    virtual uint32_t GetLotCount(bool secondList) = 0;                        // slot 8
    virtual cITSLotCatalogEntry *GetLot(bool secondList, uint32_t index) = 0; // slot 9: null past the end
    virtual void RemoveEntry(cITSLotCatalogEntry *entry) = 0;                 // slot 10
    // slot 11: `name` gets the first unused package name of the user's folder, `number` its number.
    virtual void GetFreePackageName(cIGZString *name, int32_t *number) = 0;
    // slot 12: the resource name of a character in a lot's package.
    virtual void GetCharacterName(cIGZString *character, uint32_t id, cIGZString *out) = 0;
    // slot 13: writes the neighbourhood's lot into the package: the files of its own group moved to `packageGroup`,
    // its record, its name and description, and its inventory.
    virtual bool CopyLotToPackage(uint32_t lotNumber, uint32_t sourceGroup, uint32_t packageGroup,
                                  ifaces::cIGZPersistDBSegment *package) = 0;
    // slot 14: writes the family into the package: its picture, and the export of its members and their data. `ids`
    // gets the neighbours the export holds, `resolved` those of them the export marks as resolved (the members).
    // `sourceGroup` is not used. False without a package, a neighbourhood or the family, or when either export fails.
    virtual bool CopyFamilyToPackage(uint32_t familyId, uint32_t sourceGroup, uint32_t packageGroup,
                                     ifaces::cIGZPersistDBSegment *package, IdList *ids, IdList *resolved) = 0;
    // slot 15 (0x4c2c30 -> 0x4c1330): copies numbered lot packages (and their matching character packages) from
    // `sourceDir` into the user's lots folder under newly allocated package names, flushing each copied lot segment.
    virtual bool ImportLotPackages(cIGZString *sourceDir) = 0;
    // slot 16: slot 13's opposite: replaces the contents of a lot's file with the resources of `packageGroup`, moved to
    // `lotGroup`, and moves the package's inventory into the neighbourhood's lot. False without a file or the group
    // translation, or when the inventory does not read.
    virtual bool CopyPackageToLot(uint32_t lotNumber, uint32_t packageGroup, uint32_t lotGroup,
                                  ifaces::cIGZPersistDBSegment *lotFile) = 0;
};

// cTSLotCatalog (0x24 bytes; game vtables +0 0xdcc7a4, +8 0xdcc7c4). Built by Create (0x4c3680).
class cTSLotCatalog : public rz::cRZUnknown, public cITSLotCatalog {
public:
    using EntryList = std::vector<cRZAutoRefCount<cITSLotCatalogEntry>>;
    static constexpr uint32_t kOriginalVTable = 0xdcc7a4;
    static constexpr uint32_t kOriginalCatalogVTable = 0xdcc7c4;
    static constexpr uint32_t kInterfaceId = 0x0c06b726; // cITSLotCatalog
    static constexpr uint32_t kClassId = 0x0c06b721;

    cTSLotCatalog() = default;
    // 0x4c1150 (the scalar deleting destructor). noexcept as the base's: the lists' cRZAutoRefCount destructors are
    // noexcept(false) for holders that need it, and a Release here does not throw.
    ~cTSLotCatalog() noexcept override;
    cTSLotCatalog(const cTSLotCatalog &) = delete;
    cTSLotCatalog &operator=(const cTSLotCatalog &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // 0x4c66a0
    uint32_t AddRef() override;
    uint32_t Release() override;
    virtual uint32_t GetClassID();                           // 0x4c3720

    bool Init() override;                                                  // 0x4c4520
    bool Shutdown() override;                                              // 0x4c7e60
    void ScanLotPackages() override;                                       // 0x4c6750
    uint32_t GetLotCount(bool secondList) override;                        // 0x4c3cd0
    cITSLotCatalogEntry *GetLot(bool secondList, uint32_t index) override; // 0x4c3cf0
    void RemoveEntry(cITSLotCatalogEntry *entry) override;                 // 0x4c71d0
    bool AddNeighborhoodLot(uint32_t lotNumber) override;                  // 0x4c1240
    bool PlaceLot(bool secondList, bool keepListed, uint32_t index, bool temporary, ifaces::cITSLotInfo **lot,
                  cITSFamily **family) override;                           // 0x4c7a60
    void GetFreePackageName(cIGZString *name, int32_t *number) override;   // 0x4c3d30
    void GetCharacterName(cIGZString *character, uint32_t id, cIGZString *out) override; // 0x4c3c60
    bool CopyLotToPackage(uint32_t lotNumber, uint32_t sourceGroup, uint32_t packageGroup,
                          ifaces::cIGZPersistDBSegment *package) override; // 0x4c31e0
    bool CopyFamilyToPackage(uint32_t familyId, uint32_t sourceGroup, uint32_t packageGroup,
                             ifaces::cIGZPersistDBSegment *package, IdList *ids,
                             IdList *resolved) override; // 0x4c2c40
    bool ImportLotPackages(cIGZString *sourceDir) override;                // 0x4c2c30
    bool CopyPackageToLot(uint32_t lotNumber, uint32_t packageGroup, uint32_t lotGroup,
                          ifaces::cIGZPersistDBSegment *lotFile) override; // 0x4c4020

    // 0x4c20e0: makes the package `packageName` in the user's folder from the neighbourhood's lot: the lot (slot 13) and
    // the save information; with a family living there, the family (slot 14) and a package per member's character, after
    // which the family and its members leave the neighbourhood.
    void WriteLotPackage(ifaces::cITSLotInfo *lot, cRZString *packageName);
    bool HasLot(uint32_t lotId);                       // 0x4c45e0: in either list
    void SortLists();                                  // 0x4c7e80: both lists sorted and their entries renumbered
    void RemoveLot(uint32_t lotId, bool deleteData);   // 0x4c71f0: from the first list only
    // 0x4c46b0: reads the lot record of the package `packageName` and adds an entry for it, with its family, picture,
    // value and thumbnail, to the first or the second list. False when the lot is already listed or its record does
    // not read.
    bool AddEntry(uint32_t lotId, const char *packageName, bool secondList, bool sort);
    // 0x4c4cd0: AddEntry for the lot's package in the user's folder (cx_<lotId>), the package opened first when no
    // segment of its group is open yet.
    bool AddLotPackage(uint32_t lotId, bool sort);
    // 0x4c73b0: deletes the files of the characters living in the lot's package (and of those the family's import
    // record names) and the family's resources.
    void DeleteLotData(uint32_t lotId);
    // 0x4c4ed0: brings the family that came with a placed lot into the neighbourhood. `lotFile` is the new lot's file
    // and `lotGroup` its group, under which the package's resources already are. `familyOut` gets a new family; each
    // character gets a neighbour (one the game shares keeps its own, the others are loaded from the entry's character
    // packages and cloned under a new name), the import records are applied, and the package's family resources leave
    // the lot's file. False without the neighbourhood, the family or neighbour manager, or the object table; true
    // otherwise, also when the lot has no family.
    bool ImportLotFamily(cITSLotCatalogEntry *entry, ifaces::cITSPersistDBSegmentWithRollback *lotFile,
                         uint32_t lotGroup, cITSFamily **familyOut);
    static cITSLotCatalog *__cdecl Create();                                     // 0x4c3680
    static bool __cdecl ImportLotPackagesFromDirectory(cIGZString *sourceDir);   // 0x4c1330
    static void __cdecl FindLotCharacterPackages(const cRZString *sourceDir, cIGZString *lotStem,
                                                 std::vector<cRZString> *outFiles,
                                                 std::vector<uint32_t> *outIds); // 0x4c3730
    static void __cdecl FindFreePackageName(cIGZString *name, int32_t *number); // 0x4c3d50
    static void __cdecl PostCatalogMessage(uint32_t type);       // 0x4c6600

    EntryList mLots;       // +0x0c
    EntryList mSecondLots; // +0x18: the permanent lot packages, numbered by their packages' group (ScanLotPackages)
};

static_assert(sizeof(cTSLotCatalog) == 0x24);
static_assert(offsetof(cTSLotCatalog, mLots) == 0x0c);
static_assert(offsetof(cTSLotCatalog, mSecondLots) == 0x18);

// Picks the keys ImportLotFamily takes out of a lot's file, by their resource type (a stack object; game vtable
// 0xdcc8ac).
class cTSLotResourceFilter : public cIGZPersistResourceKeyFilter {
public:
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;
    bool IsKeyIncluded(const uint32_t *key) override; // 0x4c4660

    uint32_t mRefCount = 0; // +0x04
};

struct cTSLotResourceFilterAdapters {
    static bool __fastcall IsKeyIncluded(cTSLotResourceFilter *self, void *, const uint32_t *key);
};

struct cTSLotCatalogAdapters {
    using Self = cTSLotCatalog;
    using Face = cITSLotCatalog;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall GetClassID(Self *self, void *);
    static bool __fastcall Init(Face *face, void *);
    static bool __fastcall Shutdown(Face *face, void *);
    static bool __fastcall CopyLotToPackage(Face *face, void *, uint32_t lotNumber, uint32_t sourceGroup,
                                            uint32_t packageGroup, ifaces::cIGZPersistDBSegment *package);
    static bool __fastcall CopyFamilyToPackage(Face *face, void *, uint32_t familyId, uint32_t sourceGroup,
                                               uint32_t packageGroup, ifaces::cIGZPersistDBSegment *package,
                                               Face::IdList *ids, Face::IdList *resolved);
    static bool __fastcall ImportLotPackages(Face *face, void *, cIGZString *sourceDir);
    static bool __fastcall CopyPackageToLot(Face *face, void *, uint32_t lotNumber, uint32_t packageGroup,
                                            uint32_t lotGroup, ifaces::cIGZPersistDBSegment *lotFile);
    static uint32_t __fastcall GetLotCount(Face *face, void *, bool secondList);
    static cITSLotCatalogEntry *__fastcall GetLot(Face *face, void *, bool secondList, uint32_t index);
    static void __fastcall RemoveEntry(Face *face, void *, cITSLotCatalogEntry *entry);
    static bool __fastcall AddNeighborhoodLot(Face *face, void *, uint32_t lotNumber);
    static void __fastcall WriteLotPackage(Self *self, void *, ifaces::cITSLotInfo *lot, cRZString *packageName);
    static void __fastcall GetFreePackageName(Face *face, void *, cIGZString *name, int32_t *number);
    static void __fastcall GetCharacterName(Face *face, void *, cIGZString *character, uint32_t id, cIGZString *out);
    static bool __fastcall HasLot(Self *self, void *, uint32_t lotId);
    static void __fastcall SortLists(Self *self, void *);
    static void __fastcall RemoveLot(Self *self, void *, uint32_t lotId, bool deleteData);
    static bool __fastcall PlaceLot(Face *face, void *, bool secondList, bool keepListed, uint32_t index,
                                    bool temporary, ifaces::cITSLotInfo **lot, cITSFamily **family);
    static bool __fastcall ImportLotFamily(Self *self, void *, cITSLotCatalogEntry *entry,
                                           ifaces::cITSPersistDBSegmentWithRollback *lotFile, uint32_t lotGroup,
                                           cITSFamily **familyOut);
    static bool __fastcall AddEntry(Self *self, void *, uint32_t lotId, const char *packageName, bool secondList,
                                    bool sort);
    static bool __fastcall AddLotPackage(Self *self, void *, uint32_t lotId, bool sort);
    static void __fastcall ScanLotPackages(Face *face, void *);
    static void __fastcall DeleteLotData(Self *self, void *, uint32_t lotId);
};
