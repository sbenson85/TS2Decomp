#pragma once
// nTSCASCore::cTSBinCatalog: Create-a-Sim's catalog of collections ("bins": cTSBinInfo resources, type 0x6c4f359d, iid
// 0x6c4f3599) and of the fragments that put outfits into them (cTSSimFragment, type 0x0c560f39, iid 0x0c560f33). Service
// id 0x0c4f252f, priority 0xffd23940; class id 0x2c4f295b, cITSBinCatalog iid 0x2c4f2954. 0x98 bytes, /O2. Lane JG.
//
// What it holds: the sources the bins live in (+0x28, counted packages), the bins by group then instance (+0x4c), the
// bins in display order (+0x40, sorted by their slot 22, the sort index, when mDirty), the bin types (+0x54, filled by
// the loader), a queue of pending objects (+0x60 / +0x6c, worked off by OnTick), and, when mIndexed (+0x84), an index of
// the fragments by the bin they belong to (+0x7c: bin key -> fragments, kept in fragment order). With sort mode 1 (+0x88)
// the positions of the bins in the display order are kept by key (+0x8c).
//
// Loading is lazy: most slots first call EnsureLoaded (the custom collections folder with the game's bin types, the
// fragments package, then the packages of the content folders). LoadSource files a source's bins under +0x4c.
//
// The code is in cTSBinCatalog.cpp (the slots), cTSBinCatalogLoad.cpp (the sources and what they hold),
// cTSBinCatalogIndex.cpp (the fragment index, the gathers and the searches) and cTSBinCatalogPending.cpp (the outfits
// prepared a step per tick); cTSBinCatalogParts.h has what those share.
//
// Faces (RTTI order): +0 cRZSystemService / cIGZSystemService (vtable 0xe8ae0c, 13 slots), +4 cRZUnknownMT (0xe8ae44, 6),
// +0x1c cITSBinCatalog (0xe8ae60, 47). The original's interface slot bodies take `this` as the +0x1c face; ours are members
// (the compiler adjusts).
//
// Standalone shape (docs/standalone-shape.md): the creator 0xb8b270 (registered by address with the COM director, class
// 0x2c4f295b) is the only caller of the constructor 0xb86c50; the vtables are referenced only by the constructor and the
// destructor 0xb87060. Both hooks on: every catalog carries our vtables.
#include "cas/cTSSkinCatalog.h" // SkinKey / SkinKeyLess (the resource key as the maps order it), SkinRef
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cIGZUnknown.h"
#include "rz/RZSystemServiceBase.h"
#include "ts/cTSCatalog.h"              // GZStringList
#include "ts/cTSCustomContentSupport.h" // ContentServiceStrings
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

class cIGZPersistDBSegment;
class cITSPersistDBSegment;
struct cGZPersistResourceKey;
namespace nGZSceneGraph {
class cIShape;
}

namespace nTSCASCore {

class cISegmentFilter;
class cITSBinFilter;
class cITSBinInfo;
class cITSSimFragment;
class cITSSimFragmentFilter;

using BinKey = SkinKey;
using BinKeyLess = SkinKeyLess;
// A counted object (a source, a bin, a fragment, a bin type): AddRef / Release through slots 1 / 2.
using BinRef = cRZAutoRefCount<cIGZUnknown>;
// The counted vectors of the object (+0x28 sources, +0x54 bin types): std::allocator, destroyed by 0x14c060.
using BinRefVector = std::vector<BinRef>;
// A counted vector from the allocator service: the display order (+0x40), the index's values, and the slots'
// out-parameters (destroyed by 0x22589e / 0x1f1f70; growth 0xb83e70).
using BinList = std::vector<BinRef, GZServiceAllocator<BinRef>>;
// instance -> bin (node 0x18: links, colour / nil bytes, the id at +0x10, the counted object at +0x14; _Erase 0x1fc790);
// also the pending objects by id (+0x6c).
using BinInstanceMap = std::map<uint32_t, BinRef>;
// group -> its bins (node 0x1c: the group at +0x10, the inner map at +0x14; _Erase 0xb84110).
using BinGroupMap = std::map<uint32_t, BinInstanceMap>;
// A pending outfit (+0x60): its id and its state: the step WorkPending is at (low byte), the outfit category it is prepared
// for (the next two bytes) and how often the step was tried (high byte); -1 once done.
struct PendingEntry {
    uint32_t id;
    uint32_t state;
};
static_assert(sizeof(PendingEntry) == 8, "pending entry");
using PendingVector = std::vector<PendingEntry>;
// id -> the shapes of a pending outfit's model that WorkPending goes through, not counted (node 0x20: the id at +0x10, a
// std::allocator vector at +0x14; _Erase 0x483b90).
using PendingShapeMap = std::map<uint32_t, std::vector<nGZSceneGraph::cIShape *>>;
// bin key -> its fragments in fragment order (node 0x2c: the key at +0x10, a BinList at +0x20; _Erase 0x71fd97).
using FragmentIndex = std::map<BinKey, BinList, BinKeyLess>;
// bin key -> its position in the display order (node 0x24: the key at +0x10, the index at +0x20).
using BinPositionMap = std::map<BinKey, int32_t, BinKeyLess>;
static_assert(sizeof(BinGroupMap) == 8 && sizeof(FragmentIndex) == 8 && sizeof(PendingShapeMap) == 8, "MSVC 14.40 map");
static_assert(sizeof(BinList) == 0xc && sizeof(PendingVector) == 0xc, "MSVC 14.40 vector");

// cITSBinCatalog (iid 0x2c4f2954): slots 3-46. "source" is a package (cIGZPersistDBSegment); "bin" a cITSBinInfo
// (cas/cTSBinInfo.h); "fragment" a cITSSimFragment (cas/cTSSimFragment.h), whose product the catalogue files it under as its
// layer; "list" a caller's BinList, null for the display order.
class cITSBinCatalog : public cIGZUnknown {
public:
    virtual uint32_t LoadSources() = 0;                                              // 3 (0xb8d5a0)
    virtual bool AddSource(void *source, bool load) = 0;                             // 4 (0xb88600)
    virtual bool RemoveSource(void *source) = 0;                                     // 5 (0xb903e0)
    virtual bool HasSource(void *source) = 0;                                        // 6 (0xb8c1f0)
    virtual void GetSourceNames(ContentServiceStrings *out) = 0;                     // 7 (0xb8bd00)
    virtual bool AddBin(void *bin, void *source) = 0;                                // 8 (0xb877c0)
    virtual bool SaveBins(uint32_t unused) = 0;                                      // 9 (0xb906c0)
    virtual void ClearAll() = 0;                                                     // 10 (0xb8fdc0)
    virtual bool RemoveBin(void *bin) = 0;                                           // 11 (0xb89630)
    virtual uint32_t BinCount() = 0;                                                 // 12 (0xb8d4e0)
    virtual void GetBinsOfType(BinList *out, uint32_t mask) = 0;                     // 13 (0xb8be30)
    virtual void GetBins(BinList *out, cITSBinFilter *filter) = 0;                   // 14 (0xb8beb0)
    virtual void SortBins() = 0;                                                     // 15 (0xb90940)
    virtual bool MoveBin(void *bin, uint32_t direction) = 0;                         // 16 (0xb8c600)
    virtual uint32_t MoveBinAt(uint32_t index, uint32_t direction, BinList *list) = 0; // 17 (0xb8c240)
    virtual bool RenumberBins(BinList *list) = 0;                                    // 18 (0xb89a50)
    virtual void *FindBinType(uint32_t id) = 0;                                      // 19 (0xb8c050)
    virtual bool AddFragment(void *fragment, void *source, bool allowExisting) = 0;  // 20 (0xb87bd0)
    virtual bool SaveFragment(void *fragment) = 0;                                   // 21 (0xb90cd0)
    virtual bool MoveFragment(BinList *list, void *fragment, int32_t delta) = 0;     // 22 (0xb8c640)
    virtual bool MoveFragmentBy(void *fragment, int32_t delta) = 0;                  // 23 (0xb8c7f0)
    virtual bool MoveFragmentBefore(void *fragment) = 0;                             // 24 (0xb8c960)
    virtual bool MoveFragmentAfter(void *fragment) = 0;                              // 25 (0xb8caa0)
    virtual bool RemoveFragment(void *fragment) = 0;                                 // 26 (0xb89820)
    virtual bool RemoveFragmentFor(const BinKey *outfit, const BinKey *bin) = 0;     // 27 (0xb897e0)
    virtual uint32_t FragmentCount(void *bin) = 0;                                   // 28 (0xb8b540)
    virtual void GetFragments(BinList *out, void *bin, cITSSimFragmentFilter *filter, bool append) = 0; // 29 (0xb8b640)
    virtual void GetAllFragments(BinList *out, cITSBinFilter *binFilter, cITSSimFragmentFilter *filter) = 0; // 30 (0xb8c010)
    virtual void GetFragmentsOfType(BinList *out, int32_t type, cITSSimFragmentFilter *filter) = 0; // 31 (0xb8bfc0)
    virtual void GetBinFragments(void *bin, BinList *out, cITSSimFragmentFilter *filter) = 0; // 32 (0xb8c030)
    virtual bool HasFragmentFor(const BinKey *outfit, const BinKey *bin) = 0;        // 33 (0xb90a50)
    virtual bool BinHasFragment(cITSSimFragmentFilter *filter, void *bin) = 0;       // 34 (0xb90ad0)
    virtual bool AnyBinHasFragment(cITSSimFragmentFilter *filter, uint32_t mask) = 0; // 35 (0xb90a70)
    virtual void SetIndexed(bool indexed) = 0;                                       // 36 (0xb89a20)
    virtual void SetSortMode(uint32_t mode) = 0;                                     // 37 (0xb907b0)
    virtual bool RenumberLayer(uint32_t layer, void *bin) = 0;                       // 38 (0xb8aee0)
    virtual bool RenumberFragments(void *bin) = 0;                                   // 39 (0xb8b0c0)
    virtual int32_t NextFragmentIndex(const BinKey *bin) = 0;                        // 40 (0xb8b8d0)
    virtual void ClearPending() = 0;                                                 // 41 (0xb89350)
    virtual bool TakePending(uint32_t id, void **out, bool wait) = 0;                // 42 (0xb89380)
    virtual bool TakeFinished(uint32_t id, void **out, bool wait) = 0;               // 43 (0xb8bbe0)
    virtual bool IsPendingDone(uint32_t id) = 0;                                     // 44 (0xb8d530)
    virtual void QueuePending(uint32_t id, void *object, uint32_t category) = 0;         // 45 (0xb88860)
    virtual bool RemoveOutfit(const BinKey *key) = 0;                                // 46 (0xb89910)
};

class cTSBinCatalog : public rz::cRZSystemService, public cITSBinCatalog {
public:
    static constexpr uint32_t kVTable = 0xe8ae0c;
    static constexpr uint32_t kVTable4 = 0xe8ae44;
    static constexpr uint32_t kCatalogVTable = 0xe8ae60;
    static constexpr uint32_t kSize = 0x98;
    static constexpr uint32_t kServiceId = 0x0c4f252f;
    static constexpr int32_t kPriority = int32_t(0xffd23940);
    static constexpr uint32_t kIid = 0x2c4f2954; // cITSBinCatalog

    cTSBinCatalog();               // 0xb86c50
    // 0xb87060; deleting 0xb87790 (+4 thunk 0xb87771). noexcept as the base's (mCustomSource's destructor is not).
    ~cTSBinCatalog() noexcept override;
    cTSBinCatalog(const cTSBinCatalog &) = delete;
    cTSBinCatalog &operator=(const cTSBinCatalog &) = delete;

    // 0xb8b270 (__cdecl): the COM director's creator: a new catalog (its +0 face; null when new failed).
    static cTSBinCatalog *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xb8dd00; thunks 0xb8dd31 (+4), 0xb8dd39 (+0x1c)
    uint32_t AddRef() override;                              // folded (the service's)
    uint32_t Release() override;                             // folded (the service's)

    // ---- cIGZSystemService ----
    bool Init() override;                   // 0xb8c090
    bool Shutdown() override;               // folded 0xb82190 (shared with cTSSkinCatalog): ClearAll, then true
    bool OnTick(uint32_t counter) override; // 0xb8d510

    // ---- cITSBinCatalog (+0x1c) ----
    uint32_t LoadSources() override;
    bool AddSource(void *source, bool load) override;
    bool RemoveSource(void *source) override;
    bool HasSource(void *source) override;
    void GetSourceNames(ContentServiceStrings *out) override;
    bool AddBin(void *bin, void *source) override;
    bool SaveBins(uint32_t unused) override;
    void ClearAll() override;
    bool RemoveBin(void *bin) override;
    uint32_t BinCount() override;
    void GetBinsOfType(BinList *out, uint32_t mask) override;
    void GetBins(BinList *out, cITSBinFilter *filter) override;
    void SortBins() override;
    bool MoveBin(void *bin, uint32_t direction) override;
    uint32_t MoveBinAt(uint32_t index, uint32_t direction, BinList *list) override;
    bool RenumberBins(BinList *list) override;
    void *FindBinType(uint32_t id) override;
    bool AddFragment(void *fragment, void *source, bool allowExisting) override;
    bool SaveFragment(void *fragment) override;
    bool MoveFragment(BinList *list, void *fragment, int32_t delta) override;
    bool MoveFragmentBy(void *fragment, int32_t delta) override;
    bool MoveFragmentBefore(void *fragment) override;
    bool MoveFragmentAfter(void *fragment) override;
    bool RemoveFragment(void *fragment) override;
    bool RemoveFragmentFor(const BinKey *outfit, const BinKey *bin) override;
    uint32_t FragmentCount(void *bin) override;
    void GetFragments(BinList *out, void *bin, cITSSimFragmentFilter *filter, bool append) override;
    void GetAllFragments(BinList *out, cITSBinFilter *binFilter, cITSSimFragmentFilter *filter) override;
    void GetFragmentsOfType(BinList *out, int32_t type, cITSSimFragmentFilter *filter) override;
    void GetBinFragments(void *bin, BinList *out, cITSSimFragmentFilter *filter) override;
    bool HasFragmentFor(const BinKey *outfit, const BinKey *bin) override;
    bool BinHasFragment(cITSSimFragmentFilter *filter, void *bin) override;
    bool AnyBinHasFragment(cITSSimFragmentFilter *filter, uint32_t mask) override;
    void SetIndexed(bool indexed) override;
    void SetSortMode(uint32_t mode) override;
    bool RenumberLayer(uint32_t layer, void *bin) override;
    bool RenumberFragments(void *bin) override;
    int32_t NextFragmentIndex(const BinKey *bin) override;
    void ClearPending() override;
    bool TakePending(uint32_t id, void **out, bool wait) override;
    bool TakeFinished(uint32_t id, void **out, bool wait) override;
    bool IsPendingDone(uint32_t id) override;
    void QueuePending(uint32_t id, void *object, uint32_t category) override;
    bool RemoveOutfit(const BinKey *key) override;

    // 0xb8a850: the bin filed under the key's group and instance (null when none).
    void *FindBin(const BinKey *key);
    // 0xb8ad20: the position in the display order where `bin` would go by its sort index (lower bound), -1 at the end.
    int32_t IndexOfBin(void *bin);
    // 0xb89320: the fragment index emptied.
    void ClearIndex();

    // ---- loading (cTSBinCatalogLoad.cpp) ----
    // 0xb88e10: the first call opens the catalog's own packages and adds the content folders' as sources, then loads them.
    __declspec(noinline) void EnsureLoaded();
    // 0xb889f0: the game's eight bin types into mBinTypes; one the persist system doesn't have is made and saved in `segment`.
    __declspec(noinline) void LoadBinTypes(cITSPersistDBSegment *segment);
    // 0xb8fc20: AddSourcesUnder the folders of the application option `option`: its application-wide ones when it has some,
    // then all, each list last folder first.
    __declspec(noinline) void AddOptionSources(uint32_t option, bool withSubfolders, cISegmentFilter *filter);
    // 0xb8f450: every open package in one of the folders that exist (or below it) that `filter` (null: any) takes becomes a
    // source.
    __declspec(noinline) void AddSourcesUnder(const GZStringList &folders, bool withSubfolders, cISegmentFilter *filter);
    // 0xb8d6b0: files the source's bins; with `index` (and an index kept) its fragments are indexed. Whether the source has
    // bins or fragments.
    __declspec(noinline) bool LoadSource(cIGZPersistDBSegment *source, bool index);

    // ---- the fragment index (cTSBinCatalogIndex.cpp); nothing without one unless said otherwise ----
    __declspec(noinline) void RebuildIndex();                              // 0xb8f3d0
    __declspec(noinline) void IndexBinFragments(cITSBinInfo *bin);         // 0xb8f370: whether one is kept is not asked
    __declspec(noinline) void IndexBin(cITSBinInfo *bin);                  // 0xb87a40
    __declspec(noinline) void UnindexBin(cITSBinInfo *bin);                // 0xb90150
    __declspec(noinline) void IndexFragment(cITSSimFragment *fragment);    // 0xb87eb0
    __declspec(noinline) void IndexFragments(BinList *fragments);          // 0xb88380
    __declspec(noinline) void UnindexFragment(cITSSimFragment *fragment);  // 0xb90210
    __declspec(noinline) void UnindexFragments(BinList *fragments);        // 0xb903a0
    // 0xb8f420: the bin's fragments put in order again; whether an index is kept is not asked.
    __declspec(noinline) void SortIndexedBin(const cGZPersistResourceKey &bin);
    // 0xb90b80: mPositions rebuilt from the display order (sort mode 1), or emptied.
    __declspec(noinline) void UpdatePositions();

    // ---- gathering: the fragments of a bin (null: of all) that a filter (null: any) takes, into `out` ----
    // 0xb8ba90: read from the sources: the bin's own when its fragments live with it, else all.
    __declspec(noinline) void GatherFragments(BinList *out, cITSBinInfo *bin, cITSSimFragmentFilter *filter, bool append);
    // 0xb87f70 (__cdecl): those of one source; answers the number of fragments the source has.
    __declspec(noinline) static uint32_t __cdecl GatherFromSource(cIGZPersistDBSegment *source, BinList *out, cITSBinInfo *bin,
                                                                  cITSSimFragmentFilter *filter);
    // 0xb8b4a0: from the index.
    __declspec(noinline) void GetIndexedFragments(BinList *out, cITSBinInfo *bin, cITSSimFragmentFilter *filter, bool append);
    // 0xb8bf50: GetFragments, with what it added in order.
    __declspec(noinline) void GetSortedFragments(BinList *out, cITSBinInfo *bin, cITSSimFragmentFilter *filter, bool append);
    // 0xb8b660: bin after bin in display order (sort mode 0).
    __declspec(noinline) void GetFragmentsByBin(BinList *out, cITSBinFilter *binFilter, cITSSimFragmentFilter *filter);
    // 0xb8b6c0: layer after layer, the bins in display order within each (sort mode 1).
    __declspec(noinline) void GetFragmentsByLayer(BinList *out, cITSBinFilter *binFilter, cITSSimFragmentFilter *filter);
    // 0xb8aba0: every fragment of an object; whether there is one.
    __declspec(noinline) bool GetFragmentsOf(const BinKey &object, BinList *out);

    // ---- finding and ordering ----
    // 0xb8a8d0: the fragment filing `object` in the bin (not counted), null when none.
    __declspec(noinline) cITSSimFragment *FindFragment(const BinKey &object, const BinKey &bin);
    // 0xb8b770 / 0xb8b340: the first / last fragment of the bin of `fragment` in its layer, counted into *out; without one,
    // the first of the layers after / the last of those before. False (null) when there is no such fragment.
    __declspec(noinline) bool GetFirstOfLayer(cITSSimFragment *fragment, void **out);
    __declspec(noinline) bool GetLastOfLayer(cITSSimFragment *fragment, void **out);
    // 0xb8adc0: gives the fragments [first, last) of a sorted list sort indexes that differ, saving each one changed; false
    // (and the range sorted again) once one isn't saved.
    __declspec(noinline) bool RenumberFragmentRange(BinRef *first, BinRef *last);

    // 0xb8cbe0 (cTSBinCatalogPending.cpp): one step of a pending outfit's preparation.
    __declspec(noinline) void WorkPending(PendingEntry *entry);

    // +0x00 .. +0x1b: cRZSystemService; +0x1c: the cITSBinCatalog vtable
    uint32_t mLoaded;              // 0x20 set by EnsureLoaded when it runs; cleared by ClearAll
    uint32_t mBinCount;            // 0x24 LoadSources' answer: bins the loads filed (LoadSource counts them)
    BinRefVector mSources;         // 0x28 the catalog's sources
    BinRef mCustomSource;          // 0x34 the custom collections source (set by EnsureLoaded), counted
    bool mDirty;                   // 0x38 the display order needs sorting (slot 15)
    bool mSourcesLoaded;           // 0x39 every source loaded (LoadSources); cleared by AddSource without a load
    uint32_t mNextInstance;        // 0x3c the last instance AddBin / AddFragment handed out
    BinList mOrder;                // 0x40 the bins in display order
    BinGroupMap mBins;             // 0x4c group -> instance -> bin
    BinRefVector mBinTypes;        // 0x54 the bin types (slot 19 finds one by its slot 12)
    PendingVector mPending;        // 0x60 the pending objects' ids and states, in queue order
    BinInstanceMap mPendingObjects; // 0x6c id -> pending object
    PendingShapeMap mPendingShapes; // 0x74 id -> the shapes of the pending outfit's model
    FragmentIndex mIndex;          // 0x7c bin key -> its fragments (when mIndexed)
    bool mIndexed;                 // 0x84 the fragment index is kept (slot 36)
    uint32_t mSortMode;            // 0x88 1: the positions (+0x8c) are kept (slot 37)
    BinPositionMap mPositions;     // 0x8c bin key -> its index in mOrder
    uint32_t mUnidentified94;      // 0x94 never written
};

static_assert(sizeof(BinPositionMap) == 8 && sizeof(BinRefVector) == 0xc, "MSVC 14.40 containers");
static_assert(alignof(cTSBinCatalog) == 4, "cTSBinCatalog alignment");
static_assert(offsetof(cTSBinCatalog, mUnidentified94) == 0x94, "mUnidentified94");
static_assert(sizeof(cTSBinCatalog) == cTSBinCatalog::kSize, "cTSBinCatalog size");
static_assert(offsetof(cTSBinCatalog, mLoaded) == 0x20, "mLoaded");
static_assert(offsetof(cTSBinCatalog, mSources) == 0x28, "mSources");
static_assert(offsetof(cTSBinCatalog, mCustomSource) == 0x34, "mCustomSource");
static_assert(offsetof(cTSBinCatalog, mDirty) == 0x38, "mDirty");
static_assert(offsetof(cTSBinCatalog, mSourcesLoaded) == 0x39, "mSourcesLoaded");
static_assert(offsetof(cTSBinCatalog, mNextInstance) == 0x3c, "mNextInstance");
static_assert(offsetof(cTSBinCatalog, mOrder) == 0x40, "mOrder");
static_assert(offsetof(cTSBinCatalog, mBins) == 0x4c, "mBins");
static_assert(offsetof(cTSBinCatalog, mBinTypes) == 0x54, "mBinTypes");
static_assert(offsetof(cTSBinCatalog, mPending) == 0x60, "mPending");
static_assert(offsetof(cTSBinCatalog, mPendingObjects) == 0x6c, "mPendingObjects");
static_assert(offsetof(cTSBinCatalog, mPendingShapes) == 0x74, "mPendingShapes");
static_assert(offsetof(cTSBinCatalog, mIndex) == 0x7c, "mIndex");
static_assert(offsetof(cTSBinCatalog, mIndexed) == 0x84, "mIndexed");
static_assert(offsetof(cTSBinCatalog, mSortMode) == 0x88, "mSortMode");
static_assert(offsetof(cTSBinCatalog, mPositions) == 0x8c, "mPositions");

// The hooks' entry points: the constructor (placement new of ours) for the creator's call; the creator itself is hooked
// directly (Create).
struct cTSBinCatalogAdapters {
    static cTSBinCatalog *__fastcall Construct(void *memory, void *edx); // 0xb86c50
};

} // namespace nTSCASCore
