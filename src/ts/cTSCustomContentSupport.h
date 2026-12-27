#pragma once
// cTSCustomContentSupport (lane JB): the custom content service (system service id 0xac59cfaf, priority -1,000,000; class id
// 0xec59ab08, cITSCustomContentSupport iid 0xec59ab01). 0xcc bytes, /O2. It keeps the downloads directory (the app's path
// 0xece41771, made when missing), the name tables of the content categories (13) and types (30) as lower-case maps, the
// files an import wrote (snapshots, package files) and the records of the import in progress; DoMessage 0xc5 runs the
// import of the downloads directory (slot 12).
//
// Faces (RTTI order): +0 cRZSystemService / cIGZSystemService (vtable 0xdbc854, 14 slots: slot 13 is the class's own),
// +4 cRZUnknownMT (0xdbc890, 6), +0x1c cIGZMessageTarget2 (0xdbc8ac), +0x20 cITSCustomContentSupport (0xdbc8c0, 30 slots).
// The original's slot bodies take `this` as their face and reach the fields at face-relative offsets; ours are members.
//
// Standalone shape (docs/standalone-shape.md): the factory 0x3989c0 (hooked: `new` of ours, the ITS face returned) is
// registered by address with nTSSG::cDllCOMDirector (class 0xec59ab08) and is the only caller of the constructor 0x38e0a0
// (hooked too: placement new); the vtables are referenced only by the constructor and the destructor 0x38f420, so every
// object carries ours. The import, removal and lot-picture slots are in cTSCustomContentSupportSlice1.cpp, packing a Sim (4)
// and importing the downloads directory (12) in cTSCustomContentSupportSlice2.cpp, preparing a Sim for upload (14) and packing
// a lot's family and people in cTSCustomContentSupportSlice3.cpp, preparing a lot (13) in cTSCustomContentSupportSlice4.cpp.
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZString.h"
#include "ts/cTSCustomContentSupportProducts.h" // cIContentProduct, ContentProductSet
#include "ts/cTSFamilyRelationshipArray.h"      // cRZAutoRefCount

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

class cIGZBuffer;
class cIGZString;
class cITSContentRegistry;
class cITSFamily;
class cITSModelMaterialEntry;
class cITSObjectSelector;
class cITSLotCatalog;
class cITSLotInfo;
class cITSNeighbor;
class cITSNeighborhood;
class cITSNeighborManager;
class cITSObjectFileRef;
class cITSPersistSystem;
class cITSArchiveReader;
class cIGZXmlWriter;
class cRZFile;
class cRZFileName;
struct ContentKey; // ts/cTSContentRegistry.h
struct ServiceRefVector;

namespace ifaces {
class cTSObject;
}
namespace nGZSceneGraph {
class cIMaterialDefinition;
}
namespace nTSCASCore {
class cITSSimOutfitData;
class cITSSkinEntryBase;
}

using ContentPackageRef = cRZAutoRefCount<cIGZPersistDBSegment>;
using ContentRef = cRZAutoRefCount<cIGZUnknown>;
// Packages, each counted (operator new; growth 0x18c0c0, cleared by 0x176f00, destroyed by 0x14c060).
using ContentPackages = std::vector<ContentPackageRef>;
// The game products (the content registry's entries: 0 custom content, 0xffff none) some content needs (insert 0x38d940).
using ContentProductIds = std::set<uint16_t>;

// A cRZString as a value (members, container elements, locals): built and destroyed by the hook-shaped string's own bodies;
// copies are the (string, 0, npos) constructor 0x141eb3 as the original's containers use, assignment the std::string's.
// No move: the original's containers copy (the game's cRZString has none).
struct ContentString {
    union {
        cRZString s;
    };
    ContentString() { s.Construct(); }
    explicit ContentString(const char *text) { s.Construct(text); }
    ContentString(const ContentString &other) { s.Construct(other.s, 0, 0xffffffffu); }
    explicit ContentString(const cRZString &other) { s.Construct(other, 0, 0xffffffffu); }
    ContentString &operator=(const ContentString &other)
    {
        s.mString.assign(other.s.mString);
        return *this;
    }
    ~ContentString() { s.Destruct(); }
    cIGZString *Interface() { return reinterpret_cast<cIGZString *>(&s); }
};
static_assert(sizeof(ContentString) == 0x20, "cRZString");

// The maps' order: the strings' characters (std::operator< on the std::string at +4, 0x144a19).
struct ContentStringLess {
    bool operator()(const ContentString &a, const ContentString &b) const { return a.s.mString < b.s.mString; }
};
// lower-case name -> index: MSVC 14.40 std::map as in the game (node 0x34: links, colour / nil bytes, the key cRZString at
// +0x10, the index at +0x30; insert 0x38dc80, lower_bound 0x37eeb0, _Erase_tree 0x38cbc0).
using ContentNameMap = std::map<ContentString, uint32_t, ContentStringLess>;
static_assert(sizeof(ContentNameMap) == 8, "MSVC 14.40 map");

// The files written by snapshots (+0x4c): elements 0x20 bytes from the allocator service (push_back 0x3a05e0, growth
// 0x38c670, destroyed through the elements' slot 33 with 0 and freed by 0x38f1d0).
using ContentServiceStrings = std::vector<ContentString, GZServiceAllocator<ContentString>>;
// The package files of an import (+0x78), relative to the downloads directory (operator new; tidy 0x1441eb).
using ContentStrings = std::vector<ContentString>;
static_assert(sizeof(ContentServiceStrings) == 0xc && sizeof(ContentStrings) == 0xc, "MSVC 14.40 vector");

// Neighbours by id (cITSLotCatalog::IdList).
using ContentNeighborIds = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;

// What a piece of content is: an index into the type names (slot 19, kTypeNames). Those this code tells apart.
enum ContentType : uint32_t {
    kContentLot = 1,
    kContentFamily = 2, // comes with a lot and lives in the lot's package
    kContentPerson = 3, // comes with a family
    kContentSimSkin = 4,
    kContentObject = 5,
    kContentWallPattern = 6,
    kContentRoofPattern = 7,
    kContentFloorPattern = 8,
    kContentTerrainPaint = 9,
    kContentFence = 10,
    kContentFenceArch = 11,
    kContentDesignModeResource = 12,
    kContentNeighborhoodObject = 13,
    kContentSkintone = 14,
    kContentHairtone = 15,
    kContentTop = 16,
    kContentFullbody = 17,
    kContentBottom = 18,
    kContentAccessory = 19,
    kContentFacialhair = 20, // the first of the eight face overlays, in the order of the overlays' subtypes
    kContentEyeMakeup = 27,  // the last
    kContentBreed = 28,
    kContentMisc = 29,
};
// The category (slot 18, kCategoryNames) whose files belong together as one lot.
constexpr uint32_t kContentLotCategory = 3;

// One piece of the content being packed or imported (+0xac; 0xac bytes). The compiler's special members are the original's
// constructor 0x38ec20, copy constructor 0x38ea40 and destructor 0x38f6f0; the vector's destructor is 0x38f0b0.
struct ContentRecord {
    uint32_t mType = 0;          // +0x00 a ContentType: index into the type names (slot 19)
    uint32_t mKey[4]{};          // +0x04 the package's content key
    ContentString mVersion{"0"}; // +0x14
    ContentPackageRef mResource; // +0x34 the package it was read from (slot 10 deletes its file)
    ContentString mText38;       // +0x38 UNKNOWN: copied (0x38ea40) and destroyed (0x38f6f0) only; nothing found gives it a value
    uint32_t mFileSize = 0;      // +0x58 as slot 13's XML file tells it. UNKNOWN: read only there (0x394a45); nothing found sets it
    ContentString mDescription;   // +0x5c the catalogue's text for a Sim's part
    ContentString mPackagePath;   // +0x7c the file a Sim's part comes from
    cGZPersistResourceKey mPartKey{}; // +0x9c a Sim's part
};
static_assert(sizeof(ContentRecord) == 0xac, "ContentRecord");
static_assert(offsetof(ContentRecord, mVersion) == 0x14 && offsetof(ContentRecord, mResource) == 0x34 &&
                  offsetof(ContentRecord, mText38) == 0x38 && offsetof(ContentRecord, mFileSize) == 0x58 &&
                  offsetof(ContentRecord, mDescription) == 0x5c && offsetof(ContentRecord, mPackagePath) == 0x7c &&
                  offsetof(ContentRecord, mPartKey) == 0x9c,
              "ContentRecord layout");
using ContentRecords = std::vector<ContentRecord>;
// The custom content a lot uses, by its packages' addresses (insert 0x38db80, _Erase_tree 0x38cc10).
using ContentByPackage = std::map<cIGZPersistDBSegment *, ContentRecord>;
static_assert(sizeof(ContentByPackage) == 8, "MSVC 14.40 map");

// A file slot 12 found in an archive and hands to slot 11, which reads only its type and file name (0x78 bytes; the
// compiler's copy constructor is 0x38df40, its destructor 0x38f2e0).
struct ContentImportFile {
    uint32_t mType = 0;          // +0x00 a ContentType
    uint32_t mKey[4]{};          // +0x04 the content key
    ContentString mVersion{"0"}; // +0x14
    ContentString mSourceName;   // +0x34 the file's name in the archive
    ContentString mFileName;     // +0x54 in the downloads directory
    uint32_t mLength = 0;        // +0x74 in bytes
};
static_assert(sizeof(ContentImportFile) == 0x78 && offsetof(ContentImportFile, mVersion) == 0x14 &&
                  offsetof(ContentImportFile, mSourceName) == 0x34 && offsetof(ContentImportFile, mFileName) == 0x54 &&
                  offsetof(ContentImportFile, mLength) == 0x74,
              "ContentImportFile layout");
// In the allocator service's memory (growth 0x38c250, destroyed by 0x38f020).
using ContentImportFiles = std::vector<ContentImportFile, GZServiceAllocator<ContentImportFile>>;

// The same file while slot 11 installs it (0x5c bytes; vector resize 0x38cf70, destructor 0x38f600).
struct ContentImport {
    ContentString mSourceName;       // +0x00 the package in the downloads directory
    ContentString mTargetName;       // +0x20 the package it is installed as (the same name but for lots and people)
    // UNKNOWN: four words slot 11 (0x39cf70) zeroes and copies; none of the import functions reads them.
    uint32_t mUnidentified40[4]{};   // +0x40
    ContentPackageRef mSource;       // +0x50
    ContentPackageRef mTarget;       // +0x54
    uint32_t mType = 0;              // +0x58 a ContentType

    ContentImport() = default;
    ContentImport(const ContentString &name, uint32_t type) : mSourceName(name), mTargetName(name), mType(type) {}
};
static_assert(sizeof(ContentImport) == 0x5c && offsetof(ContentImport, mTargetName) == 0x20 &&
                  offsetof(ContentImport, mUnidentified40) == 0x40 && offsetof(ContentImport, mSource) == 0x50 &&
                  offsetof(ContentImport, mTarget) == 0x54 && offsetof(ContentImport, mType) == 0x58,
              "ContentImport layout");
using ContentImports = std::vector<ContentImport>;

// What the steps of an import answer.
enum ContentImportResult : uint32_t {
    kContentImported = 0,
    kContentSourceUnreadable = 0x4d883b7f, // a package in the downloads directory does not open
    kContentLotIncomplete = 0x4d8991b2,    // not exactly one lot, two families, or a person without a family
    kContentInstallFailed = 0xad89921b,    // the installed package cannot be opened or filled
};

// cITSCustomContentSupport (iid 0xec59ab01): slots 3-29.
class cITSCustomContentSupport : public cIGZUnknown {
public:
    // 3 (0x39eaa0): the lot of this name prepared (slot 13), then slot 5 (target) and slot 6; the keys released (slot 15 first).
    virtual bool InstallFile(void *lotName, void *target) = 0;
    // 4 (0x39eb80): the Sim's outfit and the custom parts it wears packed into the archive `target`, described by
    // `description`; false when there is nothing to pack.
    virtual bool InstallSim(cIGZUnknown *outfit, cIGZString *target, cIGZString *description) = 0;
    // 5 (0x39e820): the packages of the records written to the archive `target` (a cIGZString), of the type category name 3
    // tells, with the content versions of this game. False when the archive cannot be made or written.
    virtual bool Install(void *target) = 0;
    virtual void Reset() = 0;                                              // 6 (folded 0x1ae2f0): slot 10 tail-called
    // 7 (0x39cd10): the records' keys as hex names handed to the web service (0x8bfc2f67, slot 11, with the state code); the
    // state dropped (slot 10) when it refuses.
    virtual bool Commit() = 0;
    // 8 (0x39f680): keeps the records whose key is among `keys` (cIGZStrings in Commit's form): the others are dropped and
    // their files deleted, the files of those kept added to the written files. With no records or no `keys` everything is
    // cleaned up (slot 10) and the answer is false.
    virtual bool KeepRecords(const ServiceRefVector *keys) = 0;
    // 9 (0x39faf0): the written files that exist and the XML file handed to the web service (slot 9); its result. 0 without
    // written files or an XML file.
    virtual uint32_t SubmitWrittenFiles(uint32_t unused, uint32_t value) = 0;
    // 10 (0x39fd30): the import's files deleted, its state dropped. No result (eax is left over; no caller reads it).
    virtual void Cleanup() = 0;
    // 11 (0x39cf70): installs files of the downloads directory, one category's at a time, and tells the running game.
    virtual bool ImportFiles(const ContentImportFiles *files, uint32_t category) = 0;
    // 12 (0x39d400): installs what the archives of the downloads directory say was downloaded and deletes the archives;
    // false when a file could not be installed. DoMessage 0xc5.
    virtual bool ImportDownloads() = 0;
    // 13 (0x391c20): the neighbourhood's lot called `lotName` readied for upload: the lot, its family and each of its people
    // packed in packages of their own, its pictures, and an XML file describing it all, in the downloads directory. `keys` (empty
    // before) and `size` get what slot 14's do. False when there is no such lot, or, the state dropped, when the XML file fails.
    virtual bool PrepareLot(const cIGZString *lotName, ServiceRefVector *keys, uint32_t *size) = 0;
    // 14 (0x3923f0): the Sim's outfit readied for upload: its pictures and an XML file describing it, called `name` and
    // `description`, written to the downloads directory. `keys` gets the content key of every package to send (a counted
    // cIGZString each), `size` the bytes of all the files. False, and the state dropped (slot 10), when that fails.
    virtual bool PrepareSim(cIGZUnknown *outfit, const cIGZString *name, const cIGZString *description, ServiceRefVector *keys,
                            uint32_t *size) = 0;
    // 15 (0x391040): `files` (a ServiceRefVector of counted cIGZStrings): each outside the downloads directory deleted, each
    // inside it closed where the resource manager has it open (slot 9, then slot 5); the files released, the vector emptied.
    virtual void ClosePackages(void *files) = 0;
    // 16 (0x39a2f0): the pictures of the lot being packaged written to the downloads directory as "lot_N_A_B.jpg".
    virtual void ExportLotPictures() = 0;
    virtual uint32_t WrittenFilesSize() = 0;                               // 17 (0x39cb10)
    virtual void GetCategoryName(uint32_t index, cIGZString *out) = 0;     // 18 (0x39bed0): index 0 past 12
    virtual void GetTypeName(uint32_t index, cIGZString *out) = 0;         // 19 (0x39bf00): index 0 past 29
    virtual void FindCategory(const cIGZString *name, uint32_t *out) = 0;  // 20 (0x39b0f0): 0 when unknown
    virtual void FindType(const cIGZString *name, uint32_t *out) = 0;      // 21 (0x39c470): 0 when unknown
    // 22 (0x390400): whether the player may remove the product: custom content nothing on the lot uses.
    virtual bool CanRemove(cIContentProduct *product) = 0;
    // 23 (0x390be0): whether no object of the product's definitions is in the game.
    virtual bool IsObjectProductUnused(cIObjectProduct *product) = 0;
    // 24 (0x397730): removes the product's package from the registry and the product from the game; `removed` gets every
    // product that went with it.
    virtual bool Remove(cIContentProduct *product, ContentProductSet *removed) = 0;
    // 25 (0x39e6e0): whether the package the material is in is known as custom content.
    virtual bool IsRegistered(cITSModelMaterialEntry *material) = 0;
    // 26 (0x390d80): of a registered material, whether an object in the game wears it (*byObject), and whether it comes
    // in the same package as the object `selector` stands for (*inOwnPackage).
    virtual void MaterialInUse(cITSObjectSelector *selector, cITSModelMaterialEntry *material, bool *byObject,
                               bool *inOwnPackage) = 0;
    // 27 (0x3975d0): the material out of the catalogue and its package out of the registry; false when it isn't registered.
    virtual bool RemoveMaterial(cITSModelMaterialEntry *material) = 0;
    // 28 (0x396070): `picture` drawn over the package-picture frame and written to `path` as a JPEG.
    virtual bool WriteFramedPicture(cIGZBuffer *picture, const cIGZString *path) = 0;
    // 29 (0x398240): whether the package with this key is installed in at least this version (compared as text).
    virtual bool IsInstalled(const ContentKey *key, const cIGZString *version) = 0;
};

class cTSCustomContentSupport : public rz::cRZSystemService, public cIGZMessageTarget2, public cITSCustomContentSupport {
public:
    static constexpr uint32_t kVTable = 0xdbc854;
    static constexpr uint32_t kVTable4 = 0xdbc890;
    static constexpr uint32_t kMessageVTable = 0xdbc8ac;
    static constexpr uint32_t kContentVTable = 0xdbc8c0;
    static constexpr uint32_t kSize = 0xcc;
    static constexpr uint32_t kServiceId = 0xac59cfaf;
    static constexpr int32_t kPriority = int32_t(0xfff0bdc0);
    static constexpr uint32_t kIid = 0xec59ab01;     // cITSCustomContentSupport
    static constexpr uint32_t kImportMessage = 0xc5; // DoMessage: run the import
    static constexpr uint32_t kCategoryCount = 13;
    static constexpr uint32_t kTypeCount = 30;

    cTSCustomContentSupport();                  // 0x38e0a0
    ~cTSCustomContentSupport() noexcept override; // 0x38f420; deleting 0x38f970 (+4 thunk 0x38f95b)
    cTSCustomContentSupport(const cTSCustomContentSupport &) = delete;
    cTSCustomContentSupport &operator=(const cTSCustomContentSupport &) = delete;

    // 0x3989c0 (__cdecl): the COM director's factory: a new service, its cITSCustomContentSupport face (null when new failed).
    static cITSCustomContentSupport *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x39f030; thunks 0x39f061 (+4), 0x39f069 (+0x1c), 0x39f071 (+0x20)
    uint32_t AddRef() override;                              // folded 0x1cc320; thunks folded
    uint32_t Release() override;                             // folded 0x1cd7a0; thunks folded

    // ---- cIGZSystemService ----
    bool Init() override;     // 0x39cbb0
    bool Shutdown() override; // 0x39fac0

    // ---- the primary face's own slot 13 ----
    // 0x39a1d0: with a snapshot path set, the image service's picture of `source` (300 x 300) written there (slot 28); the
    // path is then remembered as written.
    virtual void SaveSnapshot(cITSFamily *family);

    // ---- cIGZMessageTarget2 (+0x1c) ----
    bool DoMessage(void *message) override; // 0x398210

    // ---- cITSCustomContentSupport (+0x20) ----
    bool InstallFile(void *lotName, void *target) override;
    bool InstallSim(cIGZUnknown *outfit, cIGZString *target, cIGZString *description) override;
    bool Install(void *target) override;
    void Reset() override;
    bool Commit() override;
    bool KeepRecords(const ServiceRefVector *keys) override;
    uint32_t SubmitWrittenFiles(uint32_t unused, uint32_t value) override;
    void Cleanup() override;
    bool ImportFiles(const ContentImportFiles *files, uint32_t category) override;
    bool ImportDownloads() override;
    bool PrepareLot(const cIGZString *lotName, ServiceRefVector *keys, uint32_t *size) override;
    bool PrepareSim(cIGZUnknown *outfit, const cIGZString *name, const cIGZString *description, ServiceRefVector *keys,
                    uint32_t *size) override;
    void ClosePackages(void *files) override;
    // 0x39cb80: the code Commit hands over: with a current object 0 when its slot 24 is 1, else 4; without, 1 for a lot,
    // else 3.
    uint32_t StateCode() const;
    void ExportLotPictures() override;
    uint32_t WrittenFilesSize() override;
    void GetCategoryName(uint32_t index, cIGZString *out) override;
    void GetTypeName(uint32_t index, cIGZString *out) override;
    void FindCategory(const cIGZString *name, uint32_t *out) override;
    void FindType(const cIGZString *name, uint32_t *out) override;
    bool CanRemove(cIContentProduct *product) override;
    bool IsObjectProductUnused(cIObjectProduct *product) override;
    bool Remove(cIContentProduct *product, ContentProductSet *removed) override;
    bool IsRegistered(cITSModelMaterialEntry *material) override;
    void MaterialInUse(cITSObjectSelector *selector, cITSModelMaterialEntry *material, bool *byObject, bool *inOwnPackage) override;
    bool RemoveMaterial(cITSModelMaterialEntry *material) override;
    bool WriteFramedPicture(cIGZBuffer *picture, const cIGZString *path) override;
    bool IsInstalled(const ContentKey *key, const cIGZString *version) override;

    cITSCustomContentSupport *Content() { return this; }
    cIGZMessageTarget2 *MessageTarget() { return this; }

    // +0x00 .. +0x1b: cRZSystemService; +0x1c, +0x20: the faces' vtables
    ContentString mDownloadsPath;          // 0x24 the app's path 0xece41771 (Init, when the app has the option object)
    cRZAutoRefCount<cITSContentRegistry> mRegistry; // 0x44 framework system service 0x0dc7057a (Init)
    cRZAutoRefCount<cITSPersistSystem> mPersist;    // 0x48 the persist system (Init)
    ContentServiceStrings mWrittenFiles;   // 0x4c snapshots written (vf13); slot 17 adds their sizes, slot 10 deletes them
    ContentString mXmlPath;                // 0x58 the XML file slots 13 and 14 write; slot 9 hands it over, slot 10 deletes it
    ContentStrings mPackageFiles;          // 0x78 names under the downloads directory slot 10 deletes
    ContentString mSnapshotPath;           // 0x84 where vf13 writes
    cITSLotInfo *mLot;                     // 0xa4 the lot being packaged, not counted (slot 13: the neighbourhood's by name)
    nTSCASCore::cITSSimOutfitData *mCurrent; // 0xa8 the Sim's outfit being packed, not counted (slots 4 and 14)
    ContentRecords mRecords;               // 0xac
    ContentNameMap mCategories;            // 0xb8 lower-case category name -> index (13 names, "assets" -> 2)
    ContentNameMap mTypes;                 // 0xc0 lower-case type name -> index (30 names, "pet" -> 0x1c, "sim", "part" -> 4)
    // 0xc8 the import in progress added clothes, Sims or breeds and the catalogues were told (+0xc9..+0xcb never written).
    // Cleared as an import succeeds; nothing found reads it.
    bool mSimCatalogsChanged;

private:
    friend struct cTSCustomContentSupportAdapters;

    // The steps of ImportFiles, each over all the files.
    ContentImportResult OpenSources(ContentImports &imports);                       // 0x395ec0
    ContentImportResult InstallLot(ContentImports &imports);                        // 0x392880
    ContentImportResult InstallPackages(ContentImports &imports);                   // 0x392e70
    ContentImportResult CopySources(ContentImports &imports);                       // 0x393020
    static void CloseSources(ContentImports &imports);                              // 0x391310
    static void GetInstallDirectory(uint32_t type, cRZString *directory);           // 0x39be90
    // Tells the running game about an installed package.
    void AnnounceImport(const ContentImport &import);                               // 0x39f080
    static void AddObjectsToCatalog(const ContentImport &import);                   // 0x39f380

    // The key is registered and its package is there; a registered key whose package is gone is unregistered.
    bool HasPackage(const ContentKey *key);                                         // 0x397490
    static bool RemoveObject(cIObjectProduct *object, ContentProductSet *removed);  // 0x397c50

    // The steps of InstallSim.
    void CollectParts(ContentPackages *packages, ContentProductIds *products);      // 0x391350
    void CollectRequirements(const ContentPackages &packages, ContentProductIds *products, ContentStrings *files,
                             cRZString *versions);                                  // 0x39bf30

    // The steps of PrepareSim.
    void AddBreedRecord(); // inlined in it
    // 0x39a730: a head and a body shot of the Sim written to the downloads directory.
    void ExportSimPictures();
    // 0x394dd0: the XML file (mXmlPath) that tells the web site what the Sim is and what it needs. False without an outfit,
    // without the web service or when the file cannot be made.
    bool WriteSimMetadata(const cRZString &versions, const ContentPackages &packages, const cIGZString *name,
                          const cIGZString *description);
    // 0x39bad0: what slots 13 and 14 answer in their last two arguments.
    void CollectUpload(ServiceRefVector *keys, uint32_t *size);

    // The steps of PrepareLot.
    // The lot copied to a package of its own in the downloads directory; inlined in it, as is DropRepeatedRecords.
    ContentRecord PackLot(cITSLotInfo *lot, cITSLotCatalog *lots, cITSPersistSystem *persist);
    void DropRepeatedRecords();
    // 0x398a30: a record for every registered package the lot's building and objects come from.
    void CollectLotContents(cITSLotInfo *lot, ContentRecords *records);
    // 0x399f20: the packages of the objects in the lot's file added to `contents`.
    void AddLotObjects(cITSObjectFileRef *lotFile, ContentByPackage *contents);
    // 0x39a100: those of the materials made for the object.
    void AddObjectMaterials(ifaces::cTSObject *object, ContentByPackage *contents);
    // 0x38fb20: the registered packages of the group; false when it has none. A package listed before keeps its record.
    bool AddGroupPackages(uint32_t group, uint32_t type, ContentByPackage *contents);
    // 0x38f9a0: the package the resource is in, when it is registered.
    void AddResourcePackage(const cGZPersistResourceKey *key, uint32_t type, ContentByPackage *contents);
    bool AddRegisteredPackage(const ContentPackageRef &package, uint32_t type, ContentByPackage *contents); // inlined in both
    // 0x3931c0: the XML file that tells the web site what the lot is, who lives there and what it needs. False without the lot,
    // without the web service or when the file cannot be made. `familyPicture` is null for a lot without a family.
    bool WriteLotMetadata(cRZFile *file, const cIGZString *lotName, const cIGZString *familyPicture, const ContentRecords &records);
    void WriteLot(cIGZXmlWriter *xml, cITSLotInfo *lot, const cIGZString *familyPicture, cITSPersistSystem *persist,
                  cITSNeighborhood *neighborhood, cITSNeighborManager *neighbors); // inlined in it, as is WritePartsList
    void WritePartsList(cIGZXmlWriter *xml, const ContentRecords &records);
    // 0x3963a0: the family copied to a package of its own in the downloads directory, and recorded. `ids` and `resolved` are
    // the lot catalogue's CopyFamilyToPackage's.
    void PackFamily(cITSFamily *family, ContentRecords *records, ContentNeighborIds *ids, ContentNeighborIds *resolved);
    // 0x3966b0: the same for each of the neighbours `ids`, after the custom content each wears. Those not among `resolved`
    // lose their neighbour resources in the copy.
    void PackPeople(const ContentNeighborIds &ids, const ContentNeighborIds &resolved, ContentRecords *records);

    // Inlined in ImportDownloads.
    bool ImportArchive(const cRZString &name);
    bool ImportArchiveFiles(cITSArchiveReader *archive, const cRZString &suffix);
};

static_assert(sizeof(cTSCustomContentSupport) == cTSCustomContentSupport::kSize, "cTSCustomContentSupport size");
static_assert(offsetof(cTSCustomContentSupport, mDownloadsPath) == 0x24, "mDownloadsPath");
static_assert(offsetof(cTSCustomContentSupport, mRegistry) == 0x44, "mRegistry");
static_assert(offsetof(cTSCustomContentSupport, mPersist) == 0x48, "mPersist");
static_assert(offsetof(cTSCustomContentSupport, mWrittenFiles) == 0x4c, "mWrittenFiles");
static_assert(offsetof(cTSCustomContentSupport, mXmlPath) == 0x58, "mXmlPath");
static_assert(offsetof(cTSCustomContentSupport, mPackageFiles) == 0x78, "mPackageFiles");
static_assert(offsetof(cTSCustomContentSupport, mSnapshotPath) == 0x84, "mSnapshotPath");
static_assert(offsetof(cTSCustomContentSupport, mLot) == 0xa4, "mLot");
static_assert(offsetof(cTSCustomContentSupport, mCurrent) == 0xa8, "mCurrent");
static_assert(offsetof(cTSCustomContentSupport, mRecords) == 0xac, "mRecords");
static_assert(offsetof(cTSCustomContentSupport, mCategories) == 0xb8, "mCategories");
static_assert(offsetof(cTSCustomContentSupport, mTypes) == 0xc0, "mTypes");
static_assert(offsetof(cTSCustomContentSupport, mSimCatalogsChanged) == 0xc8, "mSimCatalogsChanged");

// The hooks' entry points: the factory (Create), the constructor (placement new of ours), the helpers of the slots, which
// only slots that are ours call. `self` is the primary face; the static members' originals are __thiscall too and ignore it.
struct cTSCustomContentSupportAdapters {
    using Self = cTSCustomContentSupport;
    static cTSCustomContentSupport *__fastcall Construct(void *memory, void *edx);       // 0x38e0a0
    static uint32_t __fastcall StateCode(const cTSCustomContentSupport *self, void *edx); // 0x39cb80
    static uint32_t __fastcall OpenSources(Self *self, void *, ContentImports *imports);      // 0x395ec0
    static uint32_t __fastcall InstallLot(Self *self, void *, ContentImports *imports);       // 0x392880
    static uint32_t __fastcall InstallPackages(Self *self, void *, ContentImports *imports);  // 0x392e70
    static uint32_t __fastcall CopySources(Self *self, void *, ContentImports *imports);      // 0x393020
    static void __fastcall CloseSources(Self *, void *, ContentImports *imports);             // 0x391310
    static void __fastcall GetInstallDirectory(Self *, void *, uint32_t type, cRZString *directory); // 0x39be90
    static void __fastcall AnnounceImport(Self *self, void *, const ContentImport *import);   // 0x39f080
    static void __fastcall AddObjectsToCatalog(Self *, void *, const ContentImport *import);  // 0x39f380
    static bool __fastcall HasPackage(Self *self, void *, const ContentKey *key);             // 0x397490
    static bool __fastcall RemoveObject(Self *, void *, cIObjectProduct *object, ContentProductSet *removed); // 0x397c50
    static bool __fastcall SameFile(cRZFileName *name, void *, cRZFileName *other); // 0x1c8850
    static void __fastcall CollectParts(Self *self, void *, ContentPackages *packages, ContentProductIds *products); // 0x391350
    static void __fastcall CollectRequirements(Self *self, void *, const ContentPackages *packages, ContentProductIds *products,
                                               ContentStrings *files, cRZString *versions); // 0x39bf30
    static void __fastcall ExportSimPictures(Self *self, void *); // 0x39a730
    static bool __fastcall WriteSimMetadata(Self *self, void *, const cRZString *versions, const ContentPackages *packages,
                                            const cIGZString *name, const cIGZString *description); // 0x394dd0
    static void __fastcall CollectUpload(Self *self, void *, ServiceRefVector *keys, uint32_t *size); // 0x39bad0
    static void __fastcall PackFamily(Self *self, void *, cITSFamily *family, ContentRecords *records, ContentNeighborIds *ids,
                                      ContentNeighborIds *resolved);                              // 0x3963a0
    static void __fastcall PackPeople(Self *self, void *, const ContentNeighborIds *ids,
                                      const ContentNeighborIds *resolved, ContentRecords *records); // 0x3966b0
    static void __fastcall CollectLotContents(Self *self, void *, cITSLotInfo *lot, ContentRecords *records); // 0x398a30
    static void __fastcall AddLotObjects(Self *self, void *, cITSObjectFileRef *lotFile, ContentByPackage *contents); // 0x399f20
    static void __fastcall AddObjectMaterials(Self *self, void *, ifaces::cTSObject *object, ContentByPackage *contents); // 0x39a100
    static bool __fastcall AddGroupPackages(Self *self, void *, uint32_t group, uint32_t type, ContentByPackage *contents); // 0x38fb20
    static void __fastcall AddResourcePackage(Self *self, void *, const cGZPersistResourceKey *key, uint32_t type,
                                              ContentByPackage *contents); // 0x38f9a0
    static bool __fastcall WriteLotMetadata(Self *self, void *, cRZFile *file, const cIGZString *lotName,
                                            const cIGZString *familyPicture, const ContentRecords *records); // 0x3931c0
    // The special members of the two elements.
    static ContentRecord *__fastcall ConstructRecord(void *memory, void *);                             // 0x38ec20
    static ContentRecord *__fastcall CopyRecord(void *memory, void *, const ContentRecord *other);      // 0x38ea40
    static void __fastcall DestroyRecord(ContentRecord *self, void *);                                  // 0x38f6f0
    static ContentImportFile *__fastcall CopyImportFile(void *memory, void *, const ContentImportFile *other); // 0x38df40
    static void __fastcall DestroyImportFile(ContentImportFile *self, void *);                                // 0x38f2e0
};

namespace custom_content {

// 0x1c8850: the same drive, directory, name and extension, whatever the case (0x7c4aa1, 0x7c5104 and 0x7c51ff call it too).
bool SameFile(cRZFileName &name, cRZFileName &other);

// 0x393190 (__cdecl): `key` as 32 hex digits, the name an imported file is downloaded under. Returns `out`.
cRZString *__cdecl FormatKey(const uint32_t *key, cRZString *out);

// 0x39b200 (__cdecl): what a Sim's part is.
uint32_t __cdecl ContentTypeOf(nTSCASCore::cITSSkinEntryBase *part);

// 0xb61290 (__cdecl): the content registry's entry for the resource's package (0: custom content). A resource the registry
// does not know counts as custom when it, a part or an outfit, names its creator (else 1); 0xffff when it is neither.
uint16_t __cdecl ProductOfResource(const cGZPersistResourceKey *key);

// 0x398600 (__cdecl): the package the resource is in added to `packages`, unless it is there already.
void __cdecl AddPackageOf(const cGZPersistResourceKey *key, ContentPackages *packages);

// 0x39c580 (__cdecl): the packages of everything the outfit's parts are made of: the parts, their shapes and nodes, and the
// materials of both. Empty for no outfit.
void __cdecl CollectOutfitPackages(void *outfit, ContentPackages *packages);

// 0x398720 (__cdecl): the package the resource is in added to `packages` when it is custom content (as ProductOfResource
// tells, but outfits are not asked), not `own` and not there already.
void __cdecl AddCustomPackageOf(const cGZPersistResourceKey *key, ContentPackages *packages, const cIGZPersistDBSegment *own);

// 0x38ff60 (__cdecl): AddCustomPackageOf for every overlay of the skin catalogue that belongs to a family the face's material
// names.
void __cdecl AddOverlayPackages(nGZSceneGraph::cIMaterialDefinition *face, ContentPackages *packages,
                                const cIGZPersistDBSegment *own);

// 0x39b480 (__cdecl): CollectOutfitPackages for the custom content only, with the overlays of the faces and without the
// outfit's own package. Empty for no outfit and for one in no package.
void __cdecl CollectCustomOutfitPackages(nTSCASCore::cITSSimOutfitData *outfit, ContentPackages *packages);

// 0xb5e0c0 (__cdecl; the pet bin's 0x603f51 and 0xb5fb70 call it too): the string table that names the breed in a package.
cGZPersistResourceKey __cdecl BreedNamesKey(uint32_t group);

// 0xb5ce90 (__cdecl): the name of the pet's breed; false without an outfit or a name.
bool __cdecl GetBreedName(nTSCASCore::cITSSimOutfitData *outfit, cRZString *name);

// 0x39ac00 (__cdecl): the name of the neighbour's aspiration (left alone when they have none that is known) and what somebody
// of their age, aspiration, score and gender is called. False, without the latter, for an age that has no such names.
bool __cdecl GetAspirationTexts(cITSNeighbor *neighbor, cIGZString *aspiration, cIGZString *moniker);

} // namespace custom_content
