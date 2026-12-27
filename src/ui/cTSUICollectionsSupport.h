#pragma once
// cTSUICollectionsSupport (0x30 bytes, vtables 0xdf3324 and 0xdf3344): the TS UI service that bridges the UI's
// collections browser and nTSCASCore::cTSBinCatalog. It keeps the user collections directory segment, an icon cache
// keyed by resource key, the cached collection-item lists per collection key, and the list of collection package keys.
// RVAs are 1.18.0.187.
//
// Faces (RTTI order):
//   +0   cTSUIService (vtable 0xdf3324, 7 slots; mRefCount at +4)
//   +8   cITSUICollectionsSupport (vtable 0xdf3344, iid 0xacad101f, 24 slots)
//
// Standalone shape: the factory 0x721128 (`new 0x30`, ctor 0x720660, returning the +8 face) is hooked, so every
// instance carries our compiler-emitted vtables. The ctor, dtor 0x72070b, deleting dtor 0x7207f9, and every slot are
// trapped under that hook.
//
// Allocator families (verified against 0x720660 / 0x72070b / 0x5dcf4d / 0x5f1fde / 0x5f204d / 0x1a94c2 / 0x5f3d31 /
// 0x71fd77 / 0x71fdc8 / 0x22589e / 0x22ea36 / 0x1d1370):
//   +0x0c mIconCache:             std::map (CRT std::allocator, node 0x24)
//   +0x14 mFragmentsByCollection: std::map (CRT std::allocator, node 0x2c) -> BinList (GZServiceAllocator)
//   +0x1c mCollectionKeys:        std::vector (GZServiceAllocator, 16-byte elements)
#include "cas/cTSBinCatalog.h"          // BinKey, BinKeyLess, BinList, BinRef, FragmentIndex
#include "gz/PadSlots.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"
#include "misc/ClassesRound4.h"           // cTSUIService
#include "rz/GameAllocator.h"             // GZServiceAllocator

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

class cIGZBuffer;
class cIGZPersistDBSegment;
class cIGZString;
class cITSProductBase;

// Identifies a catalogued item inside a collection: product interface id, sub-type (0 for objects, 1 or 2 for
// patterns), and object GUID or lowercased pattern-name CRC32.
struct CollectionItemId {
    uint32_t mProductType = 0; // 0x69da3f9f (object) or 0xe9da450e (pattern)
    uint32_t mSubType = 0;     // 0 for objects; 1 or 2 for patterns
    uint32_t mId = 0;          // object GUID or Crc32(lowercased pattern name)
    uint32_t mReserved = 0;    // always 0; 0x7210b4 compares all 16 bytes via cGZRect::operator==
};
static_assert(sizeof(CollectionItemId) == 0x10, "CollectionItemId layout");

// cITSUICollectionsSupport (iid 0xacad101f, 24 slots; game vtable 0xdf3344 at +8).
class cITSUICollectionsSupport : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xacad101f;

    // slot 3, 0x721abe: ensure the user collections segment is registered and reload mCollectionKeys.
    virtual bool InitCollections() = 0;
    // slot 4, 0x7213c3: number of keys in mCollectionKeys.
    virtual uint32_t GetCollectionKeyCount() = 0;
    // slot 5, 0x7212aa (ret 4): cached icon buffer for collection at `index` (uncounted), or null.
    virtual cIGZBuffer *GetCollectionIcon(uint32_t index) = 0;
    // slot 6, 0x7213cd (ret 8): copy mCollectionKeys[index] into `out`; false if out of range.
    virtual bool GetCollectionKeyAt(uint32_t index, cGZPersistResourceKey *out) = 0;
    // slot 7, 0x7211a8 (ret 0xc): fill `out` with collections matching `filter`; renumber if requested.
    virtual bool GetCollectionsOfType(nTSCASCore::BinList *out, nTSCASCore::cITSBinFilter *filter, bool renumber) = 0;
    // slot 8, 0x72116b (ret 8): fill `out` with collections matching `typeMask` without renumbering.
    virtual bool GetCollectionsOfTypeRaw(nTSCASCore::BinList *out, uint32_t typeMask) = 0;
    // slot 9, 0x7211f8 (ret 4): cached item list for `collection`, or null.
    virtual nTSCASCore::BinList *GetCollectionItemsPtr(cIGZUnknown *collection) = 0;
    // slot 10, 0x72123f (ret 8): copy cached items of `collection` into `out`; false if empty/missing.
    virtual bool GetCollectionItems(cIGZUnknown *collection, nTSCASCore::BinList *out) = 0;
    // slot 11, 0x7218c0 (ret 0xc): move item at `index` within `collectionKey`'s cached list.
    virtual uint32_t MoveCollectionItem(uint32_t index, uint32_t direction,
                                        const nTSCASCore::BinKey *collectionKey) = 0;
    // slot 12, 0x721806 (ret 0xc): move item at `index` within `list` and re-sort its collection cache.
    virtual uint32_t MoveCollectionItemInList(uint32_t index, uint32_t direction, nTSCASCore::BinList *list) = 0;
    // slot 13, 0x720818 (ret 0x10): create a new collection package, bin info, icon, and string set.
    virtual bool CreateCollection(const cIGZString *name, const cGZPersistResourceKey *iconKey, uint32_t typeMask,
                                  cIGZUnknown **outCollection) = 0;
    // slot 14, 0x721e69 (-> 0xb613e0, ret 8): rename a collection's string set entry.
    virtual bool SetCollectionName(cIGZUnknown *collection, const cIGZString *newName) = 0;
    // slot 15, 0x721e57 (-> 0xb609d0, ret 8): replace a collection's icon resource.
    virtual bool SetCollectionIconKey(cIGZUnknown *collection, const cGZPersistResourceKey *newIconKey) = 0;
    // slot 16, 0x721e7b (-> 0xb60b40, ret 8): update a collection's flags and save it.
    virtual bool SetCollectionFlags(cIGZUnknown *collection, uint32_t newFlags) = 0;
    // slot 17, 0x720ee9 (ret 4): remove and delete a collection and its package file.
    virtual bool DeleteCollection(cIGZUnknown *collection) = 0;
    // slot 18, 0x720cce (ret 8): create and append a fragment for `itemId` in `collection`.
    virtual bool AddItemToCollection(cIGZUnknown *collection, const CollectionItemId *itemId) = 0;
    // slot 19, 0x72199b (ret 8): remove `itemId`'s fragment from `collection`.
    virtual bool RemoveItemFromCollection(cIGZUnknown *collection, const CollectionItemId *itemId) = 0;
    // slot 20, 0x7217d6 (ret 8): whether `collection` contains `itemId`.
    virtual bool CollectionHasItem(cIGZUnknown *collection, const CollectionItemId *itemId) = 0;
    // slot 21, 0x7217ef (ret 0xc): forward to cTSBinCatalog::MoveBinAt.
    virtual uint32_t MoveCollectionAt(uint32_t index, uint32_t direction, nTSCASCore::BinList *list) = 0;
    // slot 22, 0x7213f9 (ret 8): extract CollectionItemId from a cITSProductObject or cITSProductPattern.
    virtual bool GetItemIdForProduct(cIGZUnknown *product, CollectionItemId *out) = 0;
    // slot 23, 0x721558 (ret 4): locate the cITSProduct matching `itemId` in TSGlobals' catalog.
    virtual cITSProductBase *FindProductForItemId(const CollectionItemId *itemId) = 0;
};

namespace ui_collections_detail {
struct NoSlots {};
} // namespace ui_collections_detail

// Minimal interface views for cTSBinInfo, cTSSimFragment, and the virtual-base product objects queried by slots 22/23.
class cITSCollectionBinInfoKeyBase : public cIGZUnknown {
public:
    virtual nTSCASCore::BinKey *GetKey(nTSCASCore::BinKey *out) = 0; // slot 3 (+0x0c)
    virtual void SetKey(const nTSCASCore::BinKey *key) = 0;          // slot 4 (+0x10)
};

class cITSCollectionBinInfoMetaBase : public padslots::PadAfter<cITSCollectionBinInfoKeyBase, 7> {
public:
    virtual uint32_t GetTypeMask() = 0;                                 // slot 12 (+0x30)
    virtual void SetTypeMask(uint32_t mask) = 0;                        // slot 13 (+0x34)
    virtual const cGZPersistResourceKey *GetIconKey() = 0;              // slot 14 (+0x38)
    virtual void SetIconKey(const cGZPersistResourceKey *key) = 0;      // slot 15 (+0x3c)
    virtual const cGZPersistResourceKey *GetStringSetKey() = 0;         // slot 16 (+0x40)
    virtual void SetStringSetKey(const cGZPersistResourceKey *key) = 0; // slot 17 (+0x44)
};

class cITSCollectionBinInfoSortBase : public padslots::PadAfter<cITSCollectionBinInfoMetaBase, 4> {
public:
    virtual int32_t GetSortIndex() = 0;       // slot 22 (+0x58)
    virtual void SetSortIndex(int32_t index) = 0; // slot 23 (+0x5c)
};

class cITSCollectionBinInfoFlagsBase : public padslots::PadAfter<cITSCollectionBinInfoSortBase, 2> {
public:
    virtual void SetFlags(uint32_t flags) = 0; // slot 26 (+0x68)
};

class cITSCollectionBinInfo : public padslots::PadAfter<cITSCollectionBinInfoFlagsBase, 2> {
public:
    virtual uint16_t GetNameIndex() = 0; // slot 29 (+0x74)
};

// Minimal view of the handle returned by cITSPersistSystem::OpenSegmentFromValues (class 0x3b2271bb).
class cITSCollectionPackage : public cIGZUnknown {
public:
    virtual cIGZPersistDBSegment *GetSegment() = 0; // slot 3 (+0x0c)
    virtual uint32_t GetGroupId() = 0;              // slot 4 (+0x10)
};

class cITSCollectionFragmentKeyBase : public cIGZUnknown {
public:
    virtual nTSCASCore::BinKey *GetKey(nTSCASCore::BinKey *out) = 0; // slot 3 (+0x0c)
    virtual void SetKey(const nTSCASCore::BinKey *key) = 0;          // slot 4 (+0x10)
};

class cITSCollectionFragmentItemBase : public padslots::PadAfter<cITSCollectionFragmentKeyBase, 13> {
public:
    virtual void SetCollectionKey(const nTSCASCore::BinKey *key) = 0; // slot 18 (+0x48)
    virtual const nTSCASCore::BinKey *GetCollectionKey() = 0;         // slot 19 (+0x4c)
    virtual void SetItemId(const CollectionItemId *id) = 0;           // slot 20 (+0x50)
    virtual const CollectionItemId *GetItemId() = 0;                  // slot 21 (+0x54)
};

class cITSCollectionFragmentSortBase : public padslots::PadAfter<cITSCollectionFragmentItemBase, 2> {
public:
    virtual void SetSortIndex(int32_t index) = 0; // slot 24 (+0x60)
    virtual int32_t GetSortIndex() = 0;           // slot 25 (+0x64)
};

class cITSCollectionFragment : public padslots::PadAfter<cITSCollectionFragmentSortBase, 1> {
public:
    virtual uint16_t GetLayer() = 0; // slot 27 (+0x6c)
};

// Virtual-base layout matching the game's cITSProduct family (vbtable offsets: [1]=cIGZUnknown, [2]=cITSProduct,
// [3]=cITSProductNameProvider).
class cITSProductNameProvider : public padslots::PadAfter<ui_collections_detail::NoSlots, 2> {
public:
    virtual const char *GetName() = 0; // slot 2 (+0x08)
};

class cITSProductBase : public padslots::PadAfter<ui_collections_detail::NoSlots, 1> {};

class cITSProductObjectDef : public padslots::PadAfter<ui_collections_detail::NoSlots, 28> {
public:
    virtual uint32_t GetGUID() = 0; // slot 28 (+0x70)
};

class cITSProductObjectView : public padslots::PadAfter<ui_collections_detail::NoSlots, 1>,
                              public virtual cIGZUnknown,
                              public virtual cITSProductBase,
                              public virtual cITSProductNameProvider {
public:
    virtual void *GetObjectDef() = 0; // slot 1 (+0x04)
};

class cITSProductPatternView : public padslots::PadAfter<ui_collections_detail::NoSlots, 6>,
                               public virtual cIGZUnknown,
                               public virtual cITSProductBase,
                               public virtual cITSProductNameProvider {
public:
    virtual uint32_t GetPatternType() = 0; // slot 6 (+0x18)
};

class cTSUICollectionsSupport : public cTSUIService, public cITSUICollectionsSupport {
public:
    static constexpr uint32_t kPrimaryVTable = 0xdf3324;
    static constexpr uint32_t kInterfaceVTable = 0xdf3344;
    static constexpr uint32_t kObjectSize = 0x30;

    static constexpr uint32_t kUserCollectionsOptionId = 0x0cad1a88;
    static constexpr uint32_t kCollectionsDirOptionId = 0x8d470e6b;
    static constexpr uint32_t kCollectionPackageType = 0x3b2271bb;
    static constexpr uint32_t kCollectionTypeKey = 0x0dbe5391;
    static constexpr uint32_t kImageBufferResourceType = 0x856ddbac;
    static constexpr uint32_t kDirSegmentClassId = 0xa079ce1b;
    static constexpr uint32_t kBufferResourceIid = 0x06f1568e;
    static constexpr uint32_t kProductObjectIid = 0x69da3f9f;
    static constexpr uint32_t kProductPatternIid = 0xe9da450e;
    static constexpr uint32_t kCollectionTypeMask = 0x500;
    static constexpr uint32_t kMsgCollectionCreated = 0xed474b84;
    static constexpr uint32_t kMsgCollectionDeleted = 0xed474b89;

    using IconCache = std::map<nTSCASCore::BinKey, nTSCASCore::BinRef, nTSCASCore::BinKeyLess>;
    using KeyVector = std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>>;

    cTSUICollectionsSupport() = default;           // 0x720660
    ~cTSUICollectionsSupport() noexcept override;  // 0x72070b; deleting dtor slot 6, 0x7207f9

    // slot 0 of both faces (0x721956, +8 thunk 0x721993)
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return cTSUIService::AddRef(); }
    uint32_t Release() override { return cTSUIService::Release(); }

    // cITSUIService
    bool Shutdown() override; // slot 4, 0x721dde

    // cITSUICollectionsSupport (+8)
    bool InitCollections() override;
    uint32_t GetCollectionKeyCount() override;
    cIGZBuffer *GetCollectionIcon(uint32_t index) override;
    bool GetCollectionKeyAt(uint32_t index, cGZPersistResourceKey *out) override;
    bool GetCollectionsOfType(nTSCASCore::BinList *out, nTSCASCore::cITSBinFilter *filter, bool renumber) override;
    bool GetCollectionsOfTypeRaw(nTSCASCore::BinList *out, uint32_t typeMask) override;
    nTSCASCore::BinList *GetCollectionItemsPtr(cIGZUnknown *collection) override;
    bool GetCollectionItems(cIGZUnknown *collection, nTSCASCore::BinList *out) override;
    uint32_t MoveCollectionItem(uint32_t index, uint32_t direction,
                                const nTSCASCore::BinKey *collectionKey) override;
    uint32_t MoveCollectionItemInList(uint32_t index, uint32_t direction, nTSCASCore::BinList *list) override;
    bool CreateCollection(const cIGZString *name, const cGZPersistResourceKey *iconKey, uint32_t typeMask,
                          cIGZUnknown **outCollection) override;
    bool SetCollectionName(cIGZUnknown *collection, const cIGZString *newName) override;
    bool SetCollectionIconKey(cIGZUnknown *collection, const cGZPersistResourceKey *newIconKey) override;
    bool SetCollectionFlags(cIGZUnknown *collection, uint32_t newFlags) override;
    bool DeleteCollection(cIGZUnknown *collection) override;
    bool AddItemToCollection(cIGZUnknown *collection, const CollectionItemId *itemId) override;
    bool RemoveItemFromCollection(cIGZUnknown *collection, const CollectionItemId *itemId) override;
    bool CollectionHasItem(cIGZUnknown *collection, const CollectionItemId *itemId) override;
    uint32_t MoveCollectionAt(uint32_t index, uint32_t direction, nTSCASCore::BinList *list) override;
    bool GetItemIdForProduct(cIGZUnknown *product, CollectionItemId *out) override;
    cITSProductBase *FindProductForItemId(const CollectionItemId *itemId) override;

    // Internal helpers (0x721679, 0x721725, 0x7210b4, 0x721dc2, 0x720eac, 0x72079e)
    void EnsureCollectionsIndexed();
    bool EnsureCollectionItemsLoaded(cIGZUnknown *collection, bool loadIfEmpty);
    int32_t FindItemIndex(cIGZUnknown *collection, const CollectionItemId *itemId);
    bool IsIndexedCollection(cIGZUnknown *collection);
    static int32_t CompareLayerTypes(uint16_t a, uint16_t b);
    static bool CompareFragments(const nTSCASCore::BinRef &a, const nTSCASCore::BinRef &b);

    IconCache mIconCache;                                    // +0x0c (CRT std::allocator, node 0x24)
    nTSCASCore::FragmentIndex mFragmentsByCollection;        // +0x14 (CRT map, GZServiceAllocator inner vector)
    KeyVector mCollectionKeys;                               // +0x1c (GZServiceAllocator, 16 B elements)
    // +0x28 is never set: Shutdown (0x721dde) would remove it as a segment and the dtor (0x72070b) releases it, and
    // nothing else of the class touches it.
    cRZAutoRefCount<cIGZPersistDBSegment> mUnidentified28;   // +0x28
    cRZAutoRefCount<cIGZPersistDBSegment> mUserSegment;      // +0x2c
};
static_assert(sizeof(cTSUIService) == 8, "cTSUIService size (+8 face offset)");
static_assert(sizeof(cTSUICollectionsSupport::IconCache) == 8, "map layout");
static_assert(sizeof(nTSCASCore::FragmentIndex) == 8, "fragment map layout");
static_assert(sizeof(cTSUICollectionsSupport::KeyVector) == 12, "vector layout");
static_assert(sizeof(cTSUICollectionsSupport) == cTSUICollectionsSupport::kObjectSize, "cTSUICollectionsSupport size");
static_assert(offsetof(cTSUICollectionsSupport, mRefCount) == 4, "mRefCount offset");
static_assert(offsetof(cTSUICollectionsSupport, mIconCache) == 0x0c, "mIconCache offset");
static_assert(offsetof(cTSUICollectionsSupport, mFragmentsByCollection) == 0x14, "mFragmentsByCollection offset");
static_assert(offsetof(cTSUICollectionsSupport, mCollectionKeys) == 0x1c, "mCollectionKeys offset");
static_assert(offsetof(cTSUICollectionsSupport, mUnidentified28) == 0x28, "mUnidentified28 offset");
static_assert(offsetof(cTSUICollectionsSupport, mUserSegment) == 0x2c, "mUserSegment offset");

struct cTSUICollectionsSupportAdapters {
    static cITSUICollectionsSupport *__cdecl Create();                 // 0x721128
    // 0x72079e (__stdcall, ret 8): takes raw cIGZUnknown* so the hook avoids BinRef AddRef/Release.
    static bool __stdcall CompareFragmentPtrs(cIGZUnknown *a, cIGZUnknown *b);
};
