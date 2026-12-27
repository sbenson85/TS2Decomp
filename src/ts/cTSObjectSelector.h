#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cITSCatalogResource.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ts/cTSObjectFileRef.h"
#include "ifaces/cITSSlotLoader.h"
#include "ifaces/cITSTreeTable.h"
#include "ifaces/cTSAnimTable.h"

class cITSBehavior;
namespace ifaces {
class cITSPerson;
}

// cTSObjectSelector: one object definition's handle in the object catalogue (class id 0x5b12bf90, interface cITSObjectSelector,
// id 0x5b12bf88): the object's definition resource, its behaviour (the private tree source), function table, tree table and catalogue
// strings, each loaded on first use and held as a counted reference; the slot loaders (resources 0xfba4da52) by slot id; the
// load count that unloads the tree table and catalogue when it reaches zero; and its own persist resource key (type 0x5b12bf90).
// RTTI bases: cITSObjectSelector (+0, vtable 0xdcd1a4, 81 slots; slot 78 the scalar deleting destructor) and
// cIGZPersistResource (+4, 0xdcd2ec, 12 slots). 0xc8 bytes. RVAs 1.18.0.187; lane 261201e.
//
// Shape: a real C++ class. The game creates selectors only through the factory 0x4d9870 (operator new + the constructor
// 0x4d91e0; registered by address in the cTSSimCOMDirector's class list), hooked to Create, so every selector carries our
// vtables; the game's vtables are referenced only by that constructor and the destructor 0x4d9390. Slot 65 is also called
// directly by the build-mode tool code (0x693f09 and five more): its RVA hook is an adapter. Slot 30 is the folded library
// body 0x451050 (`fstream::is_open`'s `+0x64 != 0`), written as HasTreeTable; the other folded bodies are written as this
// class's own methods too and never hooked.

// The selector's interface (the original's name, global as its RTTI). Slot 78 is the class's virtual destructor.
class cITSObjectSelector : public cIGZUnknown {
public:
    virtual void Save() = 0;                                                       // 3
    virtual ifaces::cITSObjectDefinition *GetDefinition() = 0;                     // 4
    virtual void SetDefinition(ifaces::cITSObjectDefinition *definition) = 0;      // 5
    virtual void SetInstanceId(int16_t instance) = 0;                              // 6
    virtual bool GetName(cIGZString *out) = 0;                                     // 7
    virtual const char *GetNameText() = 0;                                         // 8
    virtual void SetNameText(const char *text) = 0;                                // 9
    virtual void SetName(const cIGZString &name) = 0;                              // 10
    virtual bool IsSameGroup(cITSObjectSelector *other) = 0;                       // 11
    virtual void MarkDefinitionChanged() = 0;                                      // 12
    virtual bool HasOpenSegment() = 0;                                             // 13
    virtual int32_t GetDefinitionField99() = 0;                                    // 14
    virtual uint32_t ClassifyObject(ifaces::cITSPerson *person) = 0;               // 15
    virtual void LoadAnimTable(ifaces::cTSAnimTable **out, uint32_t instance) = 0; // 16
    virtual bool GetSlotResource(uint32_t slotId, uint32_t iid, void **out) = 0;   // 17
    virtual cITSBehavior *GetBehavior() = 0;                                       // 18
    virtual void SetBehavior(cITSBehavior *behavior) = 0;                          // 19
    virtual void SetExtra(cIGZUnknown *extra) = 0;                                 // 20
    virtual cIGZUnknown *GetExtra() = 0;                                           // 21
    virtual ifaces::cIEdithObjectFunctionTable *GetFunctionTable() = 0;            // 22
    virtual void SetFunctionTable(ifaces::cIEdithObjectFunctionTable *table) = 0;  // 23
    virtual void GetDisplayName(cIGZString *out) = 0;                              // 24
    virtual void SetDisplayName(const cIGZString &name) = 0;                       // 25
    virtual void FindMaster() = 0;                                                 // 26
    virtual cITSObjectSelector *GetMaster() = 0;                                   // 27
    virtual int32_t GetGUID() = 0;                                                 // 28
    virtual ifaces::cITSTreeTable *GetTreeTable(bool notify) = 0;                  // 29
    virtual bool HasTreeTable() = 0;                                               // 30
    virtual void SetTreeTable(ifaces::cITSTreeTable *table) = 0;                   // 31
    virtual void *FindDefinitionRecord() = 0;                                      // 32
    virtual int32_t GetPlacementKind(uint32_t *out) = 0;                           // 33
    virtual int32_t GetDefinitionFieldCC() = 0;                                    // 34
    virtual uint16_t GetTreeTableId() = 0;                                         // 35
    virtual bool HasTrees() = 0;                                                   // 36
    virtual bool IsMultiTilePart() = 0;                                            // 37
    virtual bool IsPortalType() = 0;                                               // 38
    virtual bool IsClosedPortal() = 0;                                             // 39
    virtual int32_t GetTreeCheckA() = 0;                                           // 40
    virtual void SetTreeCheckA(int32_t value) = 0;                                 // 41
    virtual int32_t GetTreeCheckB() = 0;                                           // 42
    virtual void SetTreeCheckB(int32_t value) = 0;                                 // 43
    virtual bool IsSaveMismatch() = 0;                                             // 44
    virtual uint16_t GetInstanceId() = 0;                                          // 45
    virtual uint32_t GetTypeAttributeCount() = 0;                                  // 46
    virtual uint16_t *GetTypeAttributeValues() = 0;                                // 47
    virtual bool GetCatalogName(cIGZString **out) = 0;                             // 48
    virtual bool CopyCatalogName(cIGZString *out) = 0;                             // 49
    virtual uint32_t GetCatalogValue(uint32_t arg) = 0;                            // 50
    virtual bool CopyCatalogDescription(cIGZString *out) = 0;                      // 51
    virtual bool GetCatalogText(cIGZString **out) = 0;                             // 52
    virtual bool CopyCatalogText(cIGZString *out) = 0;                             // 53
    virtual ifaces::cITSCatalogResource *GetCatalogResource() = 0;                 // 54
    virtual void SetCatalogResource(ifaces::cITSCatalogResource *catalog) = 0;     // 55
    virtual int32_t GetCatalogFlag(uint32_t index) = 0;                            // 56
    virtual uint16_t GetSaveIndex() = 0;                                           // 57
    virtual void SetSaveIndex(uint16_t index) = 0;                                 // 58
    virtual void SetSaveMismatch(bool on) = 0;                                     // 59
    virtual void AddLoadRef() = 0;                                                 // 60
    virtual int32_t ReleaseLoadRef() = 0;                                          // 61
    virtual void SetKeepLoaded(bool keep) = 0;                                     // 62
    virtual bool IsLoaded() = 0;                                                   // 63
    virtual void SetPlacementFlag(uint32_t value) = 0;                             // 64
    virtual bool IsPlacementFlagSet() = 0;                                         // 65
    virtual uint32_t GetGroup() = 0;                                               // 66
    virtual cITSObjectFileRef *GetSourceFileRef() = 0;                     // 67
    virtual void SetSource(const uint32_t *group, cITSObjectFileRef *fileRef) = 0; // 68
    virtual uint32_t GetSecondGroup() = 0;                                         // 69
    virtual cITSObjectFileRef *GetFileRef() = 0;                           // 70
    virtual void SetFileRef(const uint32_t *group, cITSObjectFileRef *fileRef) = 0; // 71
    virtual void SetPortalIndex(uint32_t value) = 0;                               // 72
    virtual uint32_t GetPortalIndex() = 0;                                         // 73
    virtual void Unload() = 0;                                                     // 74
    virtual cIGZPersistResource *GetPersistResource() = 0;                         // 75
    virtual uint32_t GetModelGroup() = 0;                                          // 76
    virtual void SetModelGroup(uint32_t value) = 0;                                // 77
    virtual ~cITSObjectSelector() = default;                                       // 78 (the scalar deleting destructor)
    // UNKNOWN: folded 0x18a7a0 (returns false); vtable slots 79 and 80 of 0xdcd1a4, no known callers.
    virtual bool UnidentifiedSlot79(uint32_t) = 0;                                 // 79 (folded 0x18a7a0: false)
    virtual bool UnidentifiedSlot80(uint32_t) = 0;                                 // 80 (folded 0x18a7a0)
};

class cTSObjectSelector : public cITSObjectSelector, public cIGZPersistResource {
public:
    // The game's vtables (the tests relate ours to them; nothing in src/ installs them).
    static constexpr uint32_t kOriginalVTable = 0xdcd1a4;
    static constexpr uint32_t kOriginalPersistVTable = 0xdcd2ec;
    static constexpr uint32_t kClassId = 0x5b12bf90;              // the persist key's type
    static constexpr uint32_t kInterfaceId = 0x5b12bf88;          // cITSObjectSelector
    static constexpr uint32_t kPersistResourceId = 0x456b8f1d;    // cIGZPersistResource (asked of the definition by Save)
    static constexpr uint32_t kSlotType = 0xfba4da52;             // slot resources: type and class id of the loader
    static constexpr uint32_t kSlotLoaderId = 0xfba4da51;         // cITSSlotLoader
    static constexpr uint32_t kSlotFileFlags = 0x101;
    static constexpr uint32_t kAnimTableType = 0x5b561442;        // cTSAnimTable::kClassId
    static constexpr uint32_t kAnimTableId = 0x3b56143a;          // cTSAnimTable::kIid
    static constexpr uint32_t kFunctionTableType = 0x4f424a66;    // the function table resource type and class id
    static constexpr uint32_t kFunctionTableId = 0xbb6523c7;      // cIEdithObjectFunctionTable
    static constexpr uint32_t kNotFound = static_cast<uint32_t>(-0x62); // GetResourceFromFileRef: no such resource
    static constexpr uint32_t kTreeTableType = 0x54544142;
    static constexpr uint32_t kTreeTableId = 0xbb5a2041;          // cITSTreeTable
    static constexpr uint32_t kTreeTableLoadedMessage = 0xa3;
    static constexpr uint32_t kCatalogClassId = 0xfb7e1e6c;
    static constexpr uint32_t kCatalogId = 0xfb7e1e6b;            // cITSCatalogResource
    static constexpr size_t kSize = 0xc8;

    // The slot loaders by slot id (std::unordered_map, node 0x10 bytes: the loader at node +0xc).
    using SlotLoaderMap = std::unordered_map<int32_t, cRZAutoRefCount<ifaces::cITSSlotLoader>>;

    cTSObjectSelector();           // 0x4d91e0 (the +4 face's base vtable stored first: a dead store)
    ~cTSObjectSelector() noexcept override; // 0x4d9390; slot 78 (0x4d9670) is the compiler's scalar deleting destructor
    cTSObjectSelector(const cTSObjectSelector &) = delete;
    cTSObjectSelector &operator=(const cTSObjectSelector &) = delete;
    static cTSObjectSelector *Create(); // 0x4d9870 (cdecl): new, null on failure

    // cIGZUnknown (both faces; the +4 face's slots 0-2 are the compiler's adjustor thunks, as the original's 0x4da805 / 0x1448e9 /
    // 0x4da82a)
    bool QueryInterface(uint32_t riid, void **out) override; // 0, 0x4da7e0 (ret 8)
    uint32_t AddRef() override;                              // 1, folded 0x145260
    uint32_t Release() override;                             // 2, 0x4da810

    // cITSObjectSelector (+0)
    void Save() override;                                                       // 3, 0x4da840
    ifaces::cITSObjectDefinition *GetDefinition() override;                     // 4, folded 0x230120
    void SetDefinition(ifaces::cITSObjectDefinition *definition) override;      // 5, 0x4da950
    void SetInstanceId(int16_t instance) override;                              // 6, 0x4da940
    bool GetName(cIGZString *out) override;                                     // 7, folded 0x4330c0
    const char *GetNameText() override;                                         // 8, folded 0x4da230
    void SetNameText(const char *text) override;                                // 9, 0x4daa70
    void SetName(const cIGZString &name) override;                              // 10, folded 0x47d430
    bool IsSameGroup(cITSObjectSelector *other) override;                       // 11, 0x4daae0
    void MarkDefinitionChanged() override;                                      // 12, 0x4dab80
    bool HasOpenSegment() override;                                             // 13, 0x4dabc0
    int32_t GetDefinitionField99() override;                                    // 14, 0x4da1f0
    uint32_t ClassifyObject(ifaces::cITSPerson *person) override;               // 15, 0x4d98e0
    void LoadAnimTable(ifaces::cTSAnimTable **out, uint32_t instance) override; // 16, 0x4da770
    bool GetSlotResource(uint32_t slotId, uint32_t iid, void **out) override;   // 17, 0x4da290
    cITSBehavior *GetBehavior() override;                                       // 18, folded 0x148ba0
    void SetBehavior(cITSBehavior *behavior) override;                          // 19, folded 0x4c7e30
    void SetExtra(cIGZUnknown *extra) override;                                 // 20, folded 0x4b8d20
    cIGZUnknown *GetExtra() override;                                           // 21, folded 0x147d00
    ifaces::cIEdithObjectFunctionTable *GetFunctionTable() override;            // 22, 0x4d9f30
    void SetFunctionTable(ifaces::cIEdithObjectFunctionTable *table) override;  // 23, 0x4da980
    void GetDisplayName(cIGZString *out) override;                              // 24, 0x4da210
    void SetDisplayName(const cIGZString &name) override;                       // 25, 0x4daa60
    void FindMaster() override;                                                 // 26, 0x4dab60
    cITSObjectSelector *GetMaster() override;                                   // 27, 0x4da1a0
    int32_t GetGUID() override;                                                 // 28, 0x4da080
    ifaces::cITSTreeTable *GetTreeTable(bool notify) override;                  // 29, 0x4da4d0
    bool HasTreeTable() override;                                               // 30, folded library body 0x451050
    void SetTreeTable(ifaces::cITSTreeTable *table) override;                   // 31, 0x4daab0
    void *FindDefinitionRecord() override;                                      // 32, 0x4da240
    int32_t GetPlacementKind(uint32_t *out) override;                           // 33, 0x4d96a0
    int32_t GetDefinitionFieldCC() override;                                    // 34, 0x4da1c0
    uint16_t GetTreeTableId() override;                                         // 35, 0x4d9ec0
    bool HasTrees() override;                                                   // 36, 0x4da0a0
    bool IsMultiTilePart() override;                                            // 37, 0x4da100
    bool IsPortalType() override;                                               // 38, 0x4da130
    bool IsClosedPortal() override;                                             // 39, 0x4da730
    int32_t GetTreeCheckA() override;                                           // 40, 0x4da0c0
    void SetTreeCheckA(int32_t value) override;                                 // 41, folded 0x4daa20
    int32_t GetTreeCheckB() override;                                           // 42, 0x4da150
    void SetTreeCheckB(int32_t value) override;                                 // 43, folded 0x239850
    bool IsSaveMismatch() override;                                             // 44, 0x4da1e0
    uint16_t GetInstanceId() override;                                          // 45, folded 0x4d9eb0
    uint32_t GetTypeAttributeCount() override;                                  // 46, 0x4d97e0
    uint16_t *GetTypeAttributeValues() override;                                // 47, 0x4da6b0
    bool GetCatalogName(cIGZString **out) override;                             // 48, 0x4d9ac0
    bool CopyCatalogName(cIGZString *out) override;                             // 49, 0x4d9aa0
    uint32_t GetCatalogValue(uint32_t arg) override;                            // 50, 0x4d9e90
    bool CopyCatalogDescription(cIGZString *out) override;                      // 51, 0x4d9e70
    bool GetCatalogText(cIGZString **out) override;                             // 52, 0x4d9a80
    bool CopyCatalogText(cIGZString *out) override;                             // 53, 0x4d9a00
    ifaces::cITSCatalogResource *GetCatalogResource() override;                 // 54, 0x4d9cb0
    void SetCatalogResource(ifaces::cITSCatalogResource *catalog) override;     // 55, folded 0x4da8c0
    int32_t GetCatalogFlag(uint32_t index) override;                            // 56, 0x4d9ae0
    uint16_t GetSaveIndex() override;                                           // 57, 0x4da280
    void SetSaveIndex(uint16_t index) override;                                 // 58, 0x4daaa0
    void SetSaveMismatch(bool on) override;                                     // 59, 0x4daa30
    void AddLoadRef() override;                                                 // 60, 0x4da700
    int32_t ReleaseLoadRef() override;                                          // 61, 0x4d9830
    void SetKeepLoaded(bool keep) override;                                     // 62, 0x4da9b0
    bool IsLoaded() override;                                                   // 63, 0x4da710
    void SetPlacementFlag(uint32_t value) override;                             // 64, folded 0x230ed0
    bool IsPlacementFlagSet() override;                                         // 65, 0x4d9860 (hooked: direct callers)
    uint32_t GetGroup() override; // 66, folded 0x24bda0; also the +4 face's slot 6 (folded 0x22fa70): the same key word
    cITSObjectFileRef *GetSourceFileRef() override;                     // 67, folded 0x145770
    void SetSource(const uint32_t *group, cITSObjectFileRef *fileRef) override;  // 68, 0x4da9e0
    uint32_t GetSecondGroup() override;                                         // 69, folded 0x24b400
    cITSObjectFileRef *GetFileRef() override;                           // 70, folded 0x149cf0
    void SetFileRef(const uint32_t *group, cITSObjectFileRef *fileRef) override; // 71, 0x4da900
    void SetPortalIndex(uint32_t value) override;                               // 72, folded 0x20daf0
    uint32_t GetPortalIndex() override;                                         // 73, folded 0x149d00
    void Unload() override;                                                     // 74, 0x4dab10
    cIGZPersistResource *GetPersistResource() override;                         // 75, folded 0x1c04e0
    uint32_t GetModelGroup() override;                                          // 76, folded 0x155e40
    void SetModelGroup(uint32_t value) override;                                // 77, folded 0x470710
    bool UnidentifiedSlot79(uint32_t) override;                                 // 79, folded 0x18a7a0
    bool UnidentifiedSlot80(uint32_t) override;                                 // 80, folded 0x18a7a0

    // cIGZPersistResource (+4; these run with this = the face; all folded game functions). GetGroup is above.
    cGZPersistResourceKey GetKey() override;                // 3, folded 0x49e6c0
    bool SetKey(const cGZPersistResourceKey &key) override; // 4, folded 0x4a0da0
    uint32_t GetType() override;                            // 5, folded 0x231570
    uint32_t GetInstance() override;                        // 7, folded 0x24bda0
    bool SetType(uint32_t type) override;                   // 8, folded 0x4a0e20
    bool SetGroup(uint32_t group) override;                 // 9, folded 0x479ca0
    bool SetInstance(uint32_t instance) override;           // 10, folded 0x4799c0
    uint32_t GetRefCount() override;                        // 11, folded 0x147a30

    // +0x00 / +0x04: the two vtable pointers
    uint32_t mRefCount;                                            // +0x08
    cRZAutoRefCount<cITSObjectFileRef> mSourceFileRef;     // +0x0c the definition's file (slot resources, catalogue)
    cRZAutoRefCount<cITSObjectFileRef> mFileRef;           // +0x10
    uint32_t mPortalIndex;                                         // +0x14 (-1 after construction; cTSObjectFolder mPortals index)
    cRZAutoRefCount<cITSBehavior> mBehavior;                       // +0x18 the private tree source's behaviour
    cRZAutoRefCount<cIGZUnknown> mExtra;                           // +0x1c (type not established)
    cRZString mName;                                          // +0x20
    cRZString mDisplayName;                                   // +0x40 (empty: the source file's display name instead)
    cRZAutoRefCount<ifaces::cITSObjectDefinition> mDefinition;     // +0x60
    cRZAutoRefCount<ifaces::cITSTreeTable> mTreeTable;             // +0x64
    cITSObjectSelector *mMaster;                                   // +0x68 (not counted)
    cRZAutoRefCount<ifaces::cIEdithObjectFunctionTable> mFunctionTable; // +0x6c
    int32_t mLoadCount;                                            // +0x70
    bool mKeepLoaded;                                              // +0x74
    uint16_t mSaveIndex;                                           // +0x76
    int32_t mTreeCheckA;                                           // +0x78 (-1: not computed)
    int32_t mTreeCheckB;                                           // +0x7c (-1)
    cRZAutoRefCount<ifaces::cITSCatalogResource> mCatalog;         // +0x80
    uint32_t mFlags;                                               // +0x84 bit 1: save mismatch
    uint32_t mPlacementFlag;                                       // +0x88
    cGZPersistResourceKey mKey;                                    // +0x8c own key: type kClassId, instance -1
    uint32_t mSecondGroup;                                         // +0x9c the group tried second for the tree table
    // UNKNOWN: initialized to 0 in cTSObjectSelector::cTSObjectSelector (0x4d91e0); no slot in cTSObjectSelector reads or writes it.
    uint32_t mUnidentifiedA0;                                      // +0xa0
    uint32_t mModelGroup;                                          // +0xa4 (model resource group, cRugGeometryNode / cTSObjectFolder)
    SlotLoaderMap mSlotLoaders;                                    // +0xa8
};
static_assert(sizeof(cTSObjectSelector) == cTSObjectSelector::kSize, "cTSObjectSelector layout");
static_assert(offsetof(cTSObjectSelector, mRefCount) == 0x08);
static_assert(offsetof(cTSObjectSelector, mSourceFileRef) == 0x0c);
static_assert(offsetof(cTSObjectSelector, mFileRef) == 0x10);
static_assert(offsetof(cTSObjectSelector, mPortalIndex) == 0x14);
static_assert(offsetof(cTSObjectSelector, mBehavior) == 0x18);
static_assert(offsetof(cTSObjectSelector, mExtra) == 0x1c);
static_assert(offsetof(cTSObjectSelector, mName) == 0x20);
static_assert(offsetof(cTSObjectSelector, mDisplayName) == 0x40);
static_assert(offsetof(cTSObjectSelector, mDefinition) == 0x60);
static_assert(offsetof(cTSObjectSelector, mTreeTable) == 0x64);
static_assert(offsetof(cTSObjectSelector, mMaster) == 0x68);
static_assert(offsetof(cTSObjectSelector, mFunctionTable) == 0x6c);
static_assert(offsetof(cTSObjectSelector, mLoadCount) == 0x70);
static_assert(offsetof(cTSObjectSelector, mKeepLoaded) == 0x74);
static_assert(offsetof(cTSObjectSelector, mSaveIndex) == 0x76);
static_assert(offsetof(cTSObjectSelector, mTreeCheckA) == 0x78);
static_assert(offsetof(cTSObjectSelector, mTreeCheckB) == 0x7c);
static_assert(offsetof(cTSObjectSelector, mCatalog) == 0x80);
static_assert(offsetof(cTSObjectSelector, mFlags) == 0x84);
static_assert(offsetof(cTSObjectSelector, mPlacementFlag) == 0x88);
static_assert(offsetof(cTSObjectSelector, mKey) == 0x8c);
static_assert(offsetof(cTSObjectSelector, mSecondGroup) == 0x9c);
static_assert(offsetof(cTSObjectSelector, mModelGroup) == 0xa4);
static_assert(offsetof(cTSObjectSelector, mSlotLoaders) == 0xa8);
static_assert(sizeof(cTSObjectSelector::SlotLoaderMap) == 0x20);

// Where the persist face sits (RTTI; base offsets are not constant expressions: the tests check it).
namespace objectselector {
constexpr uint32_t kPersistFace = 0x4;
} // namespace objectselector

// The RVA hook's entry point for slot 65 (called directly by the build-mode tools). Original calling convention, our function
// called without virtual dispatch, body inlined.
struct cTSObjectSelectorAdapters {
    using Self = cTSObjectSelector;
    static bool __fastcall IsPlacementFlagSet(Self *self, void *);
};
