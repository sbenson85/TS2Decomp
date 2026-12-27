#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZFrameWorkHooks.h"
#include "gz/cGZPersistResourceKeyFilter.h"
#include "rz/CountedRefVector.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "rz/nGZLog.h"
#include "ts/ChangeRecordSet.h"
#include "ts/cITSPersistResourceFactory.h"
#include "ts/cTSPersistKeyFilters.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

class cIGZString;
class cIGZVariant;

// Owned mutable globals (standalone/owned_statics.cpp):
//   0x10f5194: cached framework service pointer
// (0x10cc13c / 0x10cc140, the object-file references' directory cache and string pool: ts/cTSDirectoryCache.h)
TS2_OWNED_STATIC(void *, 10f5194);
inline void *&CachedFrameworkService() { return ts2_rva_10f5194; }

// cTSPersistSystem, the persistence system service (derives from cGZPersistResourceManager). RVAs are
// 1.18.0.187. Destructor: 0x1d9cb0 (rewrites the vtables below; 0x1da310 is the deleting destructor, operator delete of 0x268 bytes).
//
// Subobjects of the primary object (offsets from the primary object, which is at +0):
//   +0x000  primary vtable 0xda5d74 (58 slots, cGZPersistResourceManager's layout)
//   +0x004  cRZSystemService / cIGZSystemService, vtable 0xda5e60 (13 slots).
//   +0x008  cRZUnknownMT, vtable 0xda5e98 (6 slots)
//   +0x0a8  cITSPersistSystem, vtable 0xda5eb4 (75 slots). The original's code for these slots takes `this` as this
//           subobject and reaches the fields at negative offsets (sub + N = primary + 0xa8 + N); ours are members of
//           the class, which the compiler builds the same way.
//   +0x0ac  cIGZFrameWorkHooks, vtable 0xda5fe4
//   +0x0b0  cGroupNameTranslationProvider, vtable 0xda6014
//
// The field layout is the class cTSPersistSystem at the end of this file (lane CN, from the constructor
// 0x1d8b90, Init 0x1e0d60 and the slots). Lane GD moved every slot body into the class (stage B of the standalone shape);
// each function's notes are next to its body in cTSPersistSystem.cpp.

// 0x1e5260 (__cdecl; lane EW): when `segment` answers the packed-file query (0x286d4a6a), that face's slot 26 gets
// group | 0x10000; true when it answered. A null segment gives false.
uint8_t __cdecl PersistSetPackedFileGroup(void *segment, uint16_t group);


// 0x1dacb0 (403 B, __cdecl; lane FK): the debug compare of primary slot 39. Both records' sizes (slot 10); different: 0.
// Else a zeroed buffer of twice the size, a's raw read (slot 8) into the first half and b's into the second; 1 when both
// reads succeed and the halves are equal.
uint8_t __cdecl CompareRecordContents(void *a, void *b);

// 0x1d0cc0 (70 B, __cdecl; lane 261213n): queries the cached cITSAppCommon (ts2_rva_10cc040, fetched via
// framework->Application()->QueryInterface(0xebabd35c) and immediately released) for HasOption(optionId).
bool __cdecl PersistHasAppOption(uint32_t optionId);

class cIGZUnknown; // the hand-written global base interface (src/gz/cIGZUnknown.h), not an ifaces:: one

namespace ifaces {
class cIGZPersistDBSegment;
class cIGZPersistCacheStrategy;
class cITSPersistSpeculativeLoader;
class cIGZThread;
class PersistSystemListener;
} // namespace ifaces

// cITSPersistSystem (75 slots, game vtable 0xda5eb4 at +0xa8; only cTSPersistSystem implements it). Slot order = declaration
// order; the signatures are the hook-shaped bodies' (lane FX; each is described at its body in cTSPersistSystem.cpp).
class cITSPersistSystem : public cIGZUnknown {
public:
    virtual void *GetResourceManager() = 0;                                                              // 3
    virtual uint32_t GetResourceFromFileRef(uint32_t type, void *fileRef, uint32_t instance, uint32_t iid, void **out) = 0; // 4
    virtual uint32_t GetResource(const uint32_t *key, uint32_t iid, void **out, uint32_t a4, uint32_t a5) = 0; // 5
    virtual uint8_t QueueResourceLoad(const cGZPersistResourceKey *key, uint32_t priority, uint32_t lifetimeMs, uint32_t poolOnly,
                                      uint32_t followReferences) = 0;   // 6
    virtual uint8_t GetResourceSpeculative(uint32_t a1, uint32_t a2, uint32_t a3, void *a4) = 0;            // 7
    virtual uint8_t IsResourceAvailable(uint32_t key) = 0;                                               // 8
    virtual uint8_t IsResourcePending(uint32_t key) = 0;                                                 // 9
    virtual uint32_t GetGroupIdForPathChars(const char *path) = 0;                                       // 10
    virtual uint32_t GetGroupIdForPath(void *path) = 0;                                                  // 11
    virtual uint32_t GetGroupIdForNameChars(const char *name) = 0;                                       // 12
    virtual uint32_t GetGroupIdForFileName(void *segment) = 0;                                           // 13
    virtual uint32_t GetPackedFileGroup(uint32_t group) = 0;                                             // 14
    virtual void Ignore15(uint32_t a1, uint32_t a2) = 0;                                                 // 15 (folded `ret 8`)
    virtual uint8_t SaveResource(void *resource, void *segment) = 0;                                     // 16
    virtual uint8_t DeleteResource(const cGZPersistResourceKey *key) = 0;                               // 17
    virtual uint8_t HasSegmentForFile(void *name, void *path, uint32_t mode) = 0;                        // 18
    virtual void SetDefaultSegmentType(uint32_t value) = 0;                                              // 19 (folded setter)
    virtual uint8_t OpenSegmentByInfo(uint32_t iid, void **out, void *info) = 0;                         // 20
    virtual uint8_t OpenSegmentFromValues(uint32_t iid, void **out, uint32_t mode, const char *folder, const char *fileName,
                                          uint32_t a6, uint32_t a7) = 0; // 21
    virtual uint8_t OpenSegment(uint32_t iid, void **out, uint32_t mode, void *folder, void *fileName, uint32_t a6, uint32_t a7) = 0; // 22
    virtual uint8_t FlushSegmentByInfo(uint32_t info) = 0;                                               // 23
    virtual uint8_t DeleteGroupFiles(uint32_t group, uint32_t onlyUnused) = 0;                           // 24
    virtual uint8_t ReleaseSegmentsForFile(void *path, uint32_t flag) = 0;                               // 25
    virtual void ReopenSegment(void *segment) = 0;                                                       // 26
    virtual void ReopenSegmentsForPath(void *path) = 0;                                                  // 27
    virtual uint8_t IsSegmentWritable(void *segment) = 0;                                                // 28
    virtual void GetWritableSegments(void *out) = 0;                                                     // 29
    virtual uint8_t SegmentHasGroup(void *segment, uint32_t group) = 0;                                  // 30
    virtual uint8_t GetSegmentPath(void *segment, uint32_t path) = 0;                                    // 31
    virtual uint32_t ScoreSegment(void *segment, const uint32_t *info) = 0;                              // 32
    virtual uint8_t FindBestSegment(const uint32_t *key, uint32_t iid, void **out) = 0;                  // 33
    virtual uint8_t FindSegment(const uint32_t *key, uint32_t iid, void **out) = 0;                      // 34
    virtual uint32_t ListKeysOfType(void *out, uint32_t type) = 0;                                       // 35
    virtual uint32_t ListKeys(void *out, uint32_t type, uint32_t value) = 0;                             // 36
    virtual uint8_t CopyResource(const void *key, void *source, const void *newKey, void *target) = 0;   // 37
    virtual uint8_t CopySegmentResources(void *target, void *source, void *mapper, void *filter) = 0;    // 38
    virtual void AgeCaches() = 0;                                                                        // 39
    virtual void PurgeCaches() = 0;                                                                      // 40
    virtual void ClearDeferWrites() = 0;                                                                 // 41
    virtual void CloseAllSegments() = 0;                                                                 // 42
    virtual uint8_t OpenContentPaths(uint32_t categoryMask) = 0;                                         // 43
    virtual void AddCategoryPath(int32_t categoryMask, const char *name) = 0;                            // 44
    virtual uint8_t RegisterSegment(void *segment) = 0;                                                  // 45
    virtual uint8_t AddPackageFile(cIGZString *path) = 0;                                                // 46
    virtual uint8_t CollectPathGroups(cIGZString *path, void *groups) = 0;                               // 47
    virtual void GetSegmentsForGroup(uint32_t group, void *out) = 0;                                     // 48
    virtual uint8_t FlushRollbackSegments(void *const *segments) = 0;                                    // 49
    virtual uint8_t CommitSegmentsWithBackup(void *const *segments, uint32_t guardLowDiskSpace) = 0;     // 50
    virtual uint8_t CommitSegments(void *const *segments) = 0;                                           // 51
    virtual bool LockSystem() = 0;                                                                       // 52
    virtual bool UnlockSystem() = 0;                                                                     // 53
    virtual uint8_t SetResourceName(void *segment, const uint32_t *key, cIGZString *name) = 0;           // 54
    virtual uint8_t GetResourceName(void *segment, const uint32_t *key, cIGZString **out) = 0;           // 55
    virtual uint8_t SaveSegmentResourceNames(void *record) = 0;                                          // 56
    virtual uint8_t RegisterSegmentForKey(uint32_t segment, void *key, uint32_t expected) = 0;          // 57
    virtual uint8_t GetCachedResource(uint32_t group, const uint32_t *key, void **out) = 0;              // 58
    virtual void NoteResourceChange(uint32_t group, const cGZPersistResourceKey *key, const cIGZVariant *record) = 0; // 59
    virtual uint8_t IsVersionSigFound() = 0;                                                             // 60 (folded getter)
    virtual void AddListener(void *listener) = 0;                                                        // 61
    virtual void RemoveListener(void *listener) = 0;                                                     // 62
    virtual void SetKeyedObject(uint32_t key, void *object) = 0;                                         // 63
    virtual uint32_t GetKeyedObject(uint32_t key) = 0;                                                   // 64
    virtual void SetFlushInterval(uint32_t ms) = 0;                                                      // 65 (folded setter)
    virtual uint32_t GetFlushInterval() = 0;                                                             // 66 (folded getter)
    virtual void StartBackgroundOpen() = 0;                                                              // 67
    virtual void StopBackgroundOpen() = 0;                                                               // 68
    virtual uint8_t OpenRecordFromFileRef(void *fileRef, uint32_t type, uint32_t instance, uint32_t iid, uint32_t out, uint32_t *status) = 0; // 69
    virtual uint8_t CreateRecord(uint32_t iid, void **out) = 0;                                          // 70
    virtual uint8_t CommitRecordToFileRef(void *fileRef, uint32_t record, uint32_t type, uint32_t instance, void *name) = 0; // 71
    virtual uint32_t WriteResourceToFileRef(void *resource, void *fileRef, uint32_t instance) = 0;       // 72
    virtual uint32_t ReadResourceFromSegment(void *resource, void *fileRef, uint32_t instance, uint32_t metadata) = 0; // 73
    virtual uint8_t GetAnimTable(const uint32_t *key, uint32_t iid, void *out) = 0;                      // 74
};

namespace nRZSceneGraph {
// The scene graph's group-name translation (game vtable 0xda6014 at +0xb0, 2 slots; not a cIGZUnknown). cTSPersistSystem
// answers slot 0 with cITSPersistSystem slot 10 (the original's thunk 0x1e012a: sub ecx, 8) and slot 1 with its Release
// (thunk 0x1e39ab), so both are declared with those slots' names and signatures and one override covers each pair.
class cGroupNameTranslationProvider {
public:
    virtual uint32_t GetGroupIdForPathChars(const char *path) = 0; // 0
    virtual uint32_t Release() = 0;                                // 1
};
} // namespace nRZSceneGraph

namespace ts {

// 4-byte RAII counted pointer (matches cRZAutoRefCount<T> layout and destruction order in cTSPersistSystem).
template <typename T> class PersistAutoRef {
public:
    PersistAutoRef() = default;
    ~PersistAutoRef()
    {
        if (mPtr) reinterpret_cast<::cIGZUnknown *>(mPtr)->Release();
    }
    PersistAutoRef(const PersistAutoRef &) = delete;
    PersistAutoRef &operator=(const PersistAutoRef &) = delete;

    T *operator=(T *p) noexcept
    {
        mPtr = p;
        return mPtr;
    }
    operator T *() const noexcept { return mPtr; }
    T *operator->() const noexcept { return mPtr; }
    T *Get() const noexcept { return mPtr; }
    T *&Ref() noexcept { return mPtr; }

private:
    T *mPtr = nullptr;
};
static_assert(sizeof(PersistAutoRef<void>) == 4, "PersistAutoRef layout");

// A cRZString held by value (0x20 bytes) as a hash-map key.
struct PersistPathKey {
    cRZString text;
    PersistPathKey() = default;
    explicit PersistPathKey(const char *s) { text.mString.assign(s); }
    explicit PersistPathKey(const cRZString &s) { text.mString.assign(s.mString.data(), s.mString.size()); }
    PersistPathKey(const PersistPathKey &other) { text.mString.assign(other.text.mString.data(), other.text.mString.size()); }
    PersistPathKey &operator=(const PersistPathKey &) = delete;
    ~PersistPathKey() = default;
};
static_assert(sizeof(PersistPathKey) == 0x20, "path key");

struct PersistPathKeyHash {
    size_t operator()(const PersistPathKey &key) const { return nGZLog::HashChars(key.text.ToChar()); }
};
struct PersistPathKeyEqual {
    bool operator()(const PersistPathKey &left, const PersistPathKey &right) const { return left.text.mString == right.text.mString; }
};

// mPathGroups (node 0x2c): case-insensitive prefix up to '.' (0x1d4a70 hash, 0x1d5b50 compare).
struct PersistPathGroupHash {
    static uint32_t __stdcall Hash(const cRZString *key) noexcept
    {
        const char *s = key->mString.c_str();
        uint32_t hash = 0;
        // ORIGINAL-BUG (0x1d4a70): never advances the string pointer, hashing the first character 7 times.
        for (uint32_t count = 0; count < 7; ++count) {
            const unsigned char ch = static_cast<unsigned char>(*s);
            if (ch == 0 || ch == '.') break;
            hash = (hash << 4) | static_cast<uint32_t>(std::tolower(ch));
        }
        return hash;
    }
    size_t operator()(const PersistPathKey &key) const noexcept { return Hash(&key.text); }
};
struct PersistPathGroupEqual {
    bool operator()(const PersistPathKey &left, const PersistPathKey &right) const noexcept
    {
        const unsigned char *a = reinterpret_cast<const unsigned char *>(left.text.mString.c_str());
        const unsigned char *b = reinterpret_cast<const unsigned char *>(right.text.mString.c_str());
        for (;; ++a, ++b) {
            const bool endA = (*a == 0 || *a == '.');
            const bool endB = (*b == 0 || *b == '.');
            if (endA && endB) return true;
            if (*a != *b && std::tolower(*a) != std::tolower(*b)) return false;
        }
    }
};

struct PersistIdentityHash {
    size_t operator()(uint32_t key) const noexcept { return key; }
};

// A counted pointer held as a map value: released (slot 2) if set.
struct PersistCountedRef {
    void *mObject = nullptr;
    PersistCountedRef() = default;
    PersistCountedRef(const PersistCountedRef &) = delete;
    PersistCountedRef &operator=(const PersistCountedRef &) = delete;
    ~PersistCountedRef()
    {
        if (mObject) static_cast<::cIGZUnknown *>(mObject)->Release();
    }
};
static_assert(sizeof(PersistCountedRef) == 4, "counted ref");

// mMap154 value: two words and a vector of group ids (at pair+0x28).
struct PersistPathEntry {
    uint32_t mWords[2] = {0, 0};
    std::vector<uint32_t> mValues;
};
static_assert(offsetof(PersistPathEntry, mValues) == 8, "vector at pair+0x28");

// Resource names tree leaf: counted cRZString* (released on destruction).
struct PersistCountedName {
    cRZString *text = nullptr;
    PersistCountedName() = default;
    PersistCountedName(const PersistCountedName &) = delete;
    PersistCountedName &operator=(const PersistCountedName &) = delete;
    ~PersistCountedName()
    {
        if (text) text->Release();
    }
};
static_assert(sizeof(PersistCountedName) == sizeof(cRZString *), "counted name");

using NamedSegmentMap = std::unordered_multimap<PersistPathKey, ifaces::cIGZPersistDBSegment *, PersistPathKeyHash, PersistPathKeyEqual>;
using GroupSegmentMap = std::unordered_map<uint32_t, CountedServiceVector, PersistIdentityHash>;
using SegmentGroupsById = std::unordered_map<uint32_t, std::vector<uint32_t> *>;
using PathEntryMap = std::unordered_map<PersistPathKey, PersistPathEntry, PersistPathKeyHash, PersistPathKeyEqual>;
using KeptSegmentMap = std::unordered_map<PersistPathKey, PersistCountedRef, PersistPathKeyHash, PersistPathKeyEqual>;
using OwnedNamesByKey = std::map<std::pair<uint32_t, uint32_t>, PersistCountedName>;
using OwnedNamesByType = std::map<uint32_t, OwnedNamesByKey>;
using OwnedResourceNames = std::map<uint32_t, OwnedNamesByType>;
using PathGroupMap = std::unordered_map<PersistPathKey, uint32_t, PersistPathGroupHash, PersistPathGroupEqual>;
using ChangeRecordMap = std::unordered_map<uint32_t, ::ChangeRecordSet>;
using CategoryMap = std::map<int32_t, std::list<cRZString>>;
using KeyedObjectMap = std::unordered_map<uint32_t, PersistCountedRef>;

static_assert(sizeof(NamedSegmentMap) == 0x20 && sizeof(std::pair<const PersistPathKey, ifaces::cIGZPersistDBSegment *>) + 8 == 0x2c, "mNamedMap layout");
static_assert(sizeof(GroupSegmentMap) == 0x20 && sizeof(std::pair<const uint32_t, CountedServiceVector>) + 8 == 0x18, "mSegmentsByGroup layout");
static_assert(sizeof(SegmentGroupsById) == 0x20 && sizeof(std::pair<const uint32_t, std::vector<uint32_t> *>) + 8 == 0x10, "mSegmentIdRanges layout");
static_assert(sizeof(PathEntryMap) == 0x20 && sizeof(std::pair<const PersistPathKey, PersistPathEntry>) + 8 == 0x3c, "mMap154 layout");
static_assert(sizeof(KeptSegmentMap) == 0x20 && sizeof(std::pair<const PersistPathKey, PersistCountedRef>) + 8 == 0x2c, "kept-segment layout");
static_assert(sizeof(OwnedResourceNames) == 8, "mResourceNames layout");
static_assert(sizeof(PathGroupMap) == 0x20 && sizeof(std::pair<const PersistPathKey, uint32_t>) + 8 == 0x2c, "mPathGroups layout");
static_assert(sizeof(ChangeRecordMap) == 0x20 && sizeof(std::pair<const uint32_t, ::ChangeRecordSet>) + 8 == 0x30, "mChangeRecords layout");
static_assert(sizeof(CategoryMap) == 8, "mCategories layout");
static_assert(sizeof(KeyedObjectMap) == 0x20 && sizeof(std::pair<const uint32_t, PersistCountedRef>) + 8 == 0x10, "mKeyedObjects layout");

} // namespace ts

// The whole object in the standalone shape (lane FX, stage A). Bases in RTTI order: the resource manager (its
// cIGZPersistResourceManager face at +0, the system service at +4, cRZUnknownMT at +8), cITSPersistSystem at +0xa8,
// cIGZFrameWorkHooks at +0xac, the translation provider at +0xb0. The compiler builds the vtables (58 / 13 / 6 / 75 / 11 / 2
// slots) and the adjustor thunks. Constructor 0x1d8b90 (the only creation site is cTSPersistCOMDirector::OnStart 0x1d3e20,
// ours, which calls it: its hook is the switch), destructor 0x1d9cb0, deleting destructor 0x1da310 (+8 thunk 0x1da053).
//
// Stage B (lane GD): every slot body is a member of this class (the base's slots are cGZPersistResourceManager's); calls the original makes through a face's vtable are virtual calls on the face, and the
// RVA hooks are one-statement adapters (cTSPersistSystemAdapters). Values in brackets are what the constructor or Init
// (0x1e0d60) stores.
class cTSPersistSystem : public cGZPersistResourceManager,
                         public cITSPersistSystem,
                         public cIGZFrameWorkHooks,
                         public nRZSceneGraph::cGroupNameTranslationProvider {
public:
    static constexpr uint32_t kSize = 0x268;
    // The game's vtables (the tests' original side).
    static constexpr uint32_t kPrimaryVTable = 0xda5d74;      // 58 slots: 0..53 cIGZPersistResourceManager, 54..57 cTS
    static constexpr uint32_t kServiceVTable = 0xda5e60;      // +0x04 cRZSystemService
    static constexpr uint32_t kUnknownVTable = 0xda5e98;      // +0x08 cRZUnknownMT
    static constexpr uint32_t kITSVTable = 0xda5eb4;          // +0xa8 cITSPersistSystem (75 slots)
    static constexpr uint32_t kHooksVTable = 0xda5fe4;        // +0xac cIGZFrameWorkHooks
    static constexpr uint32_t kTranslationVTable = 0xda6014;  // +0xb0 cGroupNameTranslationProvider

    cTSPersistSystem();            // 0x1d8b90
    ~cTSPersistSystem() override;  // 0x1d9cb0 (out of line: the vtable stores, FI's rule)

    // The face addresses without a null test, for the raw slot calls (VirtualCall) and the ifaces:: views of a face.
    void *ServiceFace() { return static_cast<cIGZSystemService *>(this); }
    void *ITSFace() { return static_cast<cITSPersistSystem *>(this); }
    void *HooksFace() { return static_cast<cIGZFrameWorkHooks *>(this); }

    // cIGZUnknown, every face: QueryInterface 0x1e2e50; AddRef 0x1dab30 / Release 0x1e3980 (jumps to the service's).
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZPersistResourceManager slots this class overrides.
    // 3, 0x1e0890
    cGZRawBool GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4, uint32_t a5) override;
    // 4, 0x1e08e0
    cGZRawBool GetResourceFromSegment(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4, uint32_t a5,
                                      cIGZPersistDBSegment *segment) override;
    // 5, 0x1e04a0
    uint8_t GetPrivateResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4, uint32_t a5) override;
    uint8_t TestForKey(const cGZPersistResourceKey &key) override;                                              // 15, 0x1e5670
    uint32_t GetResourceKeyListOfType(cIGZPersistResourceKeyList *list, uint32_t type) override;                // 19, 0x1df9b0
    cGZRawBool AddSegmentToFront(cIGZPersistDBSegment *segment) override;                                       // 28, 0x1e36f0
    uint8_t AddSegmentToBack(cIGZPersistDBSegment *segment) override;                                           // 29, 0x1e36e0 (-> 28)
    uint8_t RemoveSegment(cIGZPersistDBSegment *segment) override;                                              // 30, 0x1e57a0
    uint8_t FindSegmentWithKey(const cGZPersistResourceKey &key, cIGZPersistDBSegment **out) override;          // 34, 0x1dea30
    // 39, 0x1e2850
    uint8_t OpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **record, uint32_t mode) override;
    uint8_t FindCachedResource(const cGZPersistResourceKey &key, uint32_t riid, void **out) override;           // 49, 0x1dfd00
    // 52, 0x1dd9d0
    uint8_t LoadResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4, uint32_t a5,
                         cIGZPersistDBSegment *segment) override;
    // 53, 0x1e2f00
    uint8_t LoadResourceFromSegment(const cGZPersistResourceKey &key, cIGZPersistResourceFactory *factory,
                                    cIGZPersistDBSegment *segment, uint32_t riid, void **out, uint32_t a6,
                                    uint32_t a7) override;
    // Slots 54..57, new in this class (appended to the primary vtable in this order).
    virtual void ClearSpeculativeLoader();                                    // 54, 0x1defd0
    virtual uint8_t GetRecordChangeID(uint32_t key, uint32_t changeId);       // 55, 0x1e0780
    virtual uint8_t CheckCommandLine();                                       // 56, 0x1e2d50
    virtual void RemoveSegmentsWithPrefix(void *prefix);                      // 57, 0x1dcd80

    // cIGZSystemService (+4).
    int32_t GetServicePriority() override;          // 5, 0x1e0930
    bool Init() override;                           // 8, 0x1e0d60
    bool Shutdown() override;                       // 9, 0x1e53c0
    bool OnTick(uint32_t counter) override;         // 10, 0x1e27c0
    bool OnIdle(uint32_t counter) override;         // 11, 0x1e2740

    // cITSPersistSystem (+0xa8).
    void *GetResourceManager() override;
    uint32_t GetResourceFromFileRef(uint32_t type, void *fileRef, uint32_t instance, uint32_t iid, void **out) override;
    uint32_t GetResource(const uint32_t *key, uint32_t iid, void **out, uint32_t a4, uint32_t a5) override;
    uint8_t QueueResourceLoad(const cGZPersistResourceKey *key, uint32_t priority, uint32_t lifetimeMs, uint32_t poolOnly,
                              uint32_t followReferences) override;
    uint8_t GetResourceSpeculative(uint32_t a1, uint32_t a2, uint32_t a3, void *a4) override;
    uint8_t IsResourceAvailable(uint32_t key) override;
    uint8_t IsResourcePending(uint32_t key) override;
    uint32_t GetGroupIdForPathChars(const char *path) override; // also the translation provider's slot 0
    uint32_t GetGroupIdForPath(void *path) override;
    uint32_t GetGroupIdForNameChars(const char *name) override;
    uint32_t GetGroupIdForFileName(void *segment) override;
    uint32_t GetPackedFileGroup(uint32_t group) override;
    void Ignore15(uint32_t, uint32_t) override {}                         // 0x1b9a50 `ret 8`
    uint8_t SaveResource(void *resource, void *segment) override;
    uint8_t DeleteResource(const cGZPersistResourceKey *key) override;
    uint8_t HasSegmentForFile(void *name, void *path, uint32_t mode) override;
    void SetDefaultSegmentType(uint32_t value) override { mDefaultSegmentType = value; } // 0x1e4d40 (ITS +0x48)
    uint8_t OpenSegmentByInfo(uint32_t iid, void **out, void *info) override;
    uint8_t OpenSegmentFromValues(uint32_t iid, void **out, uint32_t mode, const char *folder, const char *fileName,
                                  uint32_t a6, uint32_t a7) override;
    uint8_t OpenSegment(uint32_t iid, void **out, uint32_t mode, void *folder, void *fileName, uint32_t a6, uint32_t a7) override;
    uint8_t FlushSegmentByInfo(uint32_t info) override;
    uint8_t DeleteGroupFiles(uint32_t group, uint32_t onlyUnused) override;
    uint8_t ReleaseSegmentsForFile(void *path, uint32_t flag) override;
    void ReopenSegment(void *segment) override;
    void ReopenSegmentsForPath(void *path) override;
    uint8_t IsSegmentWritable(void *segment) override;
    void GetWritableSegments(void *out) override;
    uint8_t SegmentHasGroup(void *segment, uint32_t group) override;
    uint8_t GetSegmentPath(void *segment, uint32_t path) override;
    uint32_t ScoreSegment(void *segment, const uint32_t *info) override;
    uint8_t FindBestSegment(const uint32_t *key, uint32_t iid, void **out) override;
    uint8_t FindSegment(const uint32_t *key, uint32_t iid, void **out) override;
    uint32_t ListKeysOfType(void *out, uint32_t type) override;
    uint32_t ListKeys(void *out, uint32_t type, uint32_t value) override;
    uint8_t CopyResource(const void *key, void *source, const void *newKey, void *target) override;
    uint8_t CopySegmentResources(void *target, void *source, void *mapper, void *filter) override;
    void AgeCaches() override;
    void PurgeCaches() override;
    void ClearDeferWrites() override;
    void CloseAllSegments() override;
    uint8_t OpenContentPaths(uint32_t categoryMask) override;
    void AddCategoryPath(int32_t categoryMask, const char *name) override;
    uint8_t RegisterSegment(void *segment) override;
    uint8_t AddPackageFile(cIGZString *path) override;
    uint8_t CollectPathGroups(cIGZString *path, void *groups) override;
    void GetSegmentsForGroup(uint32_t group, void *out) override;
    uint8_t FlushRollbackSegments(void *const *segments) override;
    uint8_t CommitSegmentsWithBackup(void *const *segments, uint32_t guardLowDiskSpace) override;
    uint8_t CommitSegments(void *const *segments) override;
    bool LockSystem() override;
    bool UnlockSystem() override;
    uint8_t SetResourceName(void *segment, const uint32_t *key, cIGZString *name) override;
    uint8_t GetResourceName(void *segment, const uint32_t *key, cIGZString **out) override;
    uint8_t SaveSegmentResourceNames(void *record) override;
    uint8_t RegisterSegmentForKey(uint32_t segment, void *key, uint32_t expected) override;
    uint8_t GetCachedResource(uint32_t group, const uint32_t *key, void **out) override;
    void NoteResourceChange(uint32_t group, const cGZPersistResourceKey *key, const cIGZVariant *record) override;
    uint8_t IsVersionSigFound() override { return mVersionSigFound; }    // 0x1b7090 (ITS +0xc)
    void AddListener(void *listener) override;
    void RemoveListener(void *listener) override;
    void SetKeyedObject(uint32_t key, void *object) override;
    uint32_t GetKeyedObject(uint32_t key) override;
    void SetFlushInterval(uint32_t ms) override { mFlushIntervalMs = ms; } // 0x1e4da0 (ITS +0x138)
    uint32_t GetFlushInterval() override { return mFlushIntervalMs; }    // 0x1dff80 (ITS +0x138)
    void StartBackgroundOpen() override;
    void StopBackgroundOpen() override;
    uint8_t OpenRecordFromFileRef(void *fileRef, uint32_t type, uint32_t instance, uint32_t iid, uint32_t out, uint32_t *status) override;
    uint8_t CreateRecord(uint32_t iid, void **out) override;
    uint8_t CommitRecordToFileRef(void *fileRef, uint32_t record, uint32_t type, uint32_t instance, void *name) override;
    uint32_t WriteResourceToFileRef(void *resource, void *fileRef, uint32_t instance) override;
    uint32_t ReadResourceFromSegment(void *resource, void *fileRef, uint32_t instance, uint32_t metadata) override;
    uint8_t GetAnimTable(const uint32_t *key, uint32_t iid, void *out) override;

    // cIGZFrameWorkHooks (+0xac): PreAppShutdown 0x1e2ce0; the rest the shared `mov al, 1; ret` 0x144910.
    bool PreFrameWorkInit() override { return true; }
    bool PreAppInit() override { return true; }
    bool PostAppInit() override { return true; }
    bool PreAppShutdown() override;
    bool PostAppShutdown() override { return true; }
    bool PostSystemServiceShutdown() override { return true; }
    bool AbortiveQuit() override { return true; }
    bool OnInstall() override { return true; }

    // Non-virtual members (hooked at the member: MemberAddress<&cTSPersistSystem::X>(); notes at the bodies).
    void NotifyListeners(uint32_t event, uint32_t arg); // 0x1de870
    void ReleaseSegments();                             // 0x1e5580
    void SetUpSegment(cRZString *path, cRZString *name, uint32_t info, uint32_t type, void *segment); // 0x1e7230
    uint8_t OpenContentFolder(uint32_t mode, cRZString *path, uint32_t recursive, void *category, void *out, void *onlyFiles); // 0x1e3c70
    // Members tests stand in for through their code (shape::MemberCode): never inlined into their callers here.
    __declspec(noinline) void MakePathKey(const cRZString *path, cRZString *key); // 0x1e6e80
    __declspec(noinline) void NormalisePath(cRZString *path);                     // 0x1e8b80
    __declspec(noinline) void *FillInSegments(uint32_t group); // 0x1e95c0: the group's segment vector (first, last, end)
    __declspec(noinline) void SaveChangeRecords();             // 0x1dedf0
    __declspec(noinline) uint32_t PathStamp(const cRZString *path);                   // 0x1e8ef0
    __declspec(noinline) void *ResetPathEntry(const cRZString *path, uint32_t value); // 0x1e94e0: the entry's vector
    __declspec(noinline) void IndexSegmentGroups(void *segment);                      // 0x1e9b50
    __declspec(noinline) void *SegmentGroups(void *segment); // 0x1e97b0: the segment's group list (std::vector<uint32_t>*) or 0
    __declspec(noinline) void ParkOpenSegments();            // 0x1ea760
    __declspec(noinline) void RelistParkedSegments();        // 0x1e9eb0
    __declspec(noinline) uint8_t LoadResourceNames(void *segment); // 0x1e8fd0
    __declspec(noinline) uint8_t SaveResourceNames(void *segment); // 0x1ea4f0
    __declspec(noinline) void SaveGroupMap();                      // 0x1ea190
    static uint32_t __stdcall BackgroundOpenThread(void *argument); // 0x1defe0: the background thread's procedure

    // Fields. The base's are used under these names: mLockB (+0x68) is the segment lock (cIGZCriticalSection: 1 Lock,
    // 2 Unlock; ITS sub-0x40), mLockD (+0x98) the listener lock, mSegments (+0x70) the base segment list.
    uint8_t mVersionSigFound;            // +0xb4 [0; Init: 1 when Version.sig exists]; ITS slot 60 reads it
    uint8_t mAssignGroupToNewFiles;      // +0xb5 [1] (the constructor stores the word 0x100 at +0xb4)
    uint32_t mContentFolderCounts[4];    // +0xb8..+0xc4: not written by the constructor; OpenContentFolder counts in [1..3]
    uint32_t mNextSegmentId;             // +0xc8 [5000]
    ts::PersistAutoRef<cITSPersistResourceFactory> mTypeHandler2026960b; // +0xcc: Init creates class 0xdb5cb1ab (iid 0xa56b8e23); primary vf3/4/5
                                         //        send keys of type 0x2026960b to its GetResource / GetPrivateResource.
    ts::PersistAutoRef<cITSPersistResourceFactory> mTypeHandler4d45f8e6; // +0xd0: class 0xed45f777, keys of type 0x4d45f8e6, same slots.
    CountedServiceVector mSegments;      // +0xd4: std::vector<cIGZPersistDBSegment*> (counted, allocator service) (ITS +0x2c)
    ts::PersistAutoRef<::cIGZPersistCacheStrategy> mSmallObjectCache; // +0xe0: generational (0x78 B), SmallObjectKeyFilter
    ts::PersistAutoRef<::cIGZPersistCacheStrategy> mLongTermCache;    // +0xe4: generational, LongTermObjectKeyFilter
    ts::PersistAutoRef<::cIGZPersistCacheStrategy> mGeneralCache;     // +0xe8: generational
    ts::PersistAutoRef<::cIGZPersistCacheStrategy> mSimCache;         // +0xec: basic (0x34 B, ctor 0x9b35f0), SimKeyFilter
    uint32_t mDefaultSegmentType;        // +0xf0 [1]; ITS slot 19 sets it
    ts::NamedSegmentMap mNamedMap;       // +0xf4: cRZString-keyed (node 0x2c); vf168_42 empties it
    ts::GroupSegmentMap mSegmentsByGroup; // +0x114: group -> std::vector<cIGZPersistDBSegment*> (node 0x18, vector at +0xc)
    ts::SegmentGroupsById mSegmentIdRanges; // +0x134: segment id -> std::vector<uint32_t>* (node 0x10)
    ts::PathEntryMap mMap154;            // +0x154: node 0x3c (path key -> two dwords and a vector)
    uint8_t mOpeningContent;             // +0x174 [0]: ITS 43 OpenContentPaths sets it while it runs, clears it at the end
    uint8_t mContentOpened;              // +0x175 [0]: set by the end of ITS 43 (it stores the word 0x100 at +0x174)
    ts::KeptSegmentMap mMap178;          // +0x178: cRZString -> counted segment (node 0x2c), kept from an earlier open
    ts::KeptSegmentMap mMap198;          // +0x198: cRZString -> counted segment (node 0x2c), made by OpenContentFolder
    ts::OwnedResourceNames mResourceNames; // +0x1b8: the resource names (lane FD): std::map<segment id, std::map<type,
                                         //         std::map<std::pair<group, instance>, counted cRZString*>>> (nodes 0x1c)
    ts::PersistAutoRef<ifaces::cITSPersistSpeculativeLoader> mSpeculativeLoader; // +0x1c0 (Init: class 0x8ccf489d, iid 0x6ccf488d)
    uint32_t mUnidentified1C4;           // +0x1c4: UNKNOWN: not written by constructor 0x1d8b90 and no known reader in cTSPersistSystem
    cRZStopwatch mFlushTimer;            // +0x1c8 [mode 4] (OnTick: auto flush)
    uint32_t mFlushIntervalMs;           // +0x1e0 [0] (ITS slots 65 set, 66 get; 0 = no auto flush)
    ifaces::cIGZThread *mBackgroundThread; // +0x1e4 [0]: cRZThread (8 B) made by ITS 67, joined by 68 (not released)
    ts::PathGroupMap mPathGroups;        // +0x1e8: path cRZString -> group id (node 0x2c, value at node+0x28); ITS 10
    uint32_t mNextPathGroup;             // +0x208 [1]: ITS 10 hands out mNextPathGroup++ | 0x6f000000
    ts::ChangeRecordMap mChangeRecords;  // +0x20c: group -> change records (node 0x30; 0x1d7970 / 0x1f6de0)
    uint8_t mHasChangeRecords;           // +0x22c: set by ITS 59 (not written by the constructor)
    uint8_t mDeferWrites;                // +0x22d [0]: OnTick and primary vf53 test it; ITS 41 clears it
    // +0x22e [0]: a debug check: a record opened from a copy is compared with the segments' own.
    // UNKNOWN: what sets it; the only known writer, 0x1d8b90, clears it.
    uint8_t mChecksCopiedRecords;
    CountedHeapVector mListeners;        // +0x230: std::vector, counted (ITS 61 add / 62 remove)
    ts::CategoryMap mCategories;         // +0x23c: std::map<int category mask, std::list<cRZString>> (node 0x1c)
    uint32_t mOwnerThreadId;             // +0x244 (StoreCurrentThreadId)
    ts::KeyedObjectMap mKeyedObjects;    // +0x248: key -> counted object (node 0x10); ITS 63 set / 64 get
};

// The hook entries' entry points (docs/standalone-shape.md, step 6).
struct cTSPersistSystemAdapters {
    static cTSPersistSystem *__fastcall Construct(void *memory, void *edx);                                     // 0x1d8b90
    static void __fastcall Destruct(cTSPersistSystem *self, void *edx);                                         // 0x1d9cb0
    // The slots and non-virtual members (`face` is the face of the slot; one statement each, in cTSPersistSystem.cpp).
    static int32_t __fastcall GetServicePriority(cIGZSystemService *face, void *);
    static void * __fastcall GetResourceManager(cITSPersistSystem *face, void *);
    static void __fastcall ClearDeferWrites(cITSPersistSystem *face, void *);
    static bool __fastcall LockSystem(cITSPersistSystem *face, void *);
    static bool __fastcall UnlockSystem(cITSPersistSystem *face, void *);
    static void __fastcall StopBackgroundOpen(cITSPersistSystem *face, void *);
    static uint8_t __fastcall CheckCommandLine(cTSPersistSystem *face, void *);
    static cGZRawBool __fastcall PrimaryGetResource(cIGZPersistResourceManager *face, void *, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4, uint32_t a5);
    static uint8_t __fastcall FindCachedResource(cIGZPersistResourceManager *face, void *, const cGZPersistResourceKey &key, uint32_t riid, void **out);
    static uint8_t __fastcall LoadResource(cIGZPersistResourceManager *face, void *, const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4, uint32_t a5, cIGZPersistDBSegment *segment);
    static void __fastcall ClearSpeculativeLoader(cTSPersistSystem *face, void *);
    static void __fastcall SetKeyedObject(cITSPersistSystem *face, void *, uint32_t key, void *object);
    static uint8_t __fastcall SaveSegmentResourceNames(cITSPersistSystem *face, void *, void *record);
};

static_assert(sizeof(cTSPersistSystem) == cTSPersistSystem::kSize, "cTSPersistSystem size");
static_assert(offsetof(cTSPersistSystem, mVersionSigFound) == 0xb4, "cTSPersistSystem +0xb4: the bases end at +0xb4");
static_assert(offsetof(cTSPersistSystem, mNextSegmentId) == 0xc8, "cTSPersistSystem +0xc8");
static_assert(offsetof(cTSPersistSystem, mTypeHandler2026960b) == 0xcc, "cTSPersistSystem +0xcc");
static_assert(offsetof(cTSPersistSystem, mSegments) == 0xd4, "cTSPersistSystem segment vector");
static_assert(offsetof(cTSPersistSystem, mSmallObjectCache) == 0xe0, "cTSPersistSystem caches");
static_assert(offsetof(cTSPersistSystem, mSimCache) == 0xec, "cTSPersistSystem sim cache");
static_assert(offsetof(cTSPersistSystem, mNamedMap) == 0xf4, "cTSPersistSystem +0xf4");
static_assert(offsetof(cTSPersistSystem, mSegmentsByGroup) == 0x114, "cTSPersistSystem +0x114");
static_assert(offsetof(cTSPersistSystem, mSegmentIdRanges) == 0x134, "cTSPersistSystem +0x134");
static_assert(offsetof(cTSPersistSystem, mMap154) == 0x154, "cTSPersistSystem +0x154");
static_assert(offsetof(cTSPersistSystem, mOpeningContent) == 0x174, "cTSPersistSystem +0x174");
static_assert(offsetof(cTSPersistSystem, mMap178) == 0x178, "cTSPersistSystem +0x178");
static_assert(offsetof(cTSPersistSystem, mMap198) == 0x198, "cTSPersistSystem +0x198");
static_assert(offsetof(cTSPersistSystem, mResourceNames) == 0x1b8, "cTSPersistSystem +0x1b8");
static_assert(offsetof(cTSPersistSystem, mSpeculativeLoader) == 0x1c0, "cTSPersistSystem +0x1c0");
static_assert(offsetof(cTSPersistSystem, mFlushTimer) == 0x1c8, "cTSPersistSystem +0x1c8");
static_assert(offsetof(cTSPersistSystem, mPathGroups) == 0x1e8, "cTSPersistSystem +0x1e8");
static_assert(offsetof(cTSPersistSystem, mChangeRecords) == 0x20c, "cTSPersistSystem +0x20c");
static_assert(offsetof(cTSPersistSystem, mDeferWrites) == 0x22d, "cTSPersistSystem +0x22d");
static_assert(offsetof(cTSPersistSystem, mListeners) == 0x230, "cTSPersistSystem +0x230");
static_assert(offsetof(cTSPersistSystem, mCategories) == 0x23c, "cTSPersistSystem +0x23c");
static_assert(offsetof(cTSPersistSystem, mOwnerThreadId) == 0x244, "cTSPersistSystem +0x244");
static_assert(offsetof(cTSPersistSystem, mKeyedObjects) == 0x248, "cTSPersistSystem +0x248");

namespace ts {

// cGZPersistResourceKeyFilterByTypeAndGroup (16 bytes, game vtable 0xda5d08): accepts the keys of one type and group.
class TypeGroupKeyFilter : public cGZPersistResourceKeyFilter {
public:
    TypeGroupKeyFilter(uint32_t type, uint32_t group) noexcept : mType(type), mGroup(group) {}
    bool IsKeyIncluded(const uint32_t *key) override { return key[0] == mType && key[1] == mGroup; }

    uint32_t mType;
    uint32_t mGroup;
};
static_assert(sizeof(TypeGroupKeyFilter) == 0x10, "type-and-group key filter layout");

} // namespace ts
