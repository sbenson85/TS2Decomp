#pragma once
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZSerializable.h"
#include "ts/cTSFamilyDataImportExportContext.h" // cITSDataImportExportContext, ServiceWordVector
#include "ts/cTSNeighborGeneticDataTable.h" // NeighborDataRef: a counted object reference (slot 1 AddRef, slot 2 Release)

#include <cstddef>
#include <cstdint>
#include <list>
#include <set>
#include <unordered_map>
#include <vector>

// cTSNeighborDataImportExportContext: the context that carries neighbour data through an import or export (RTTI bases
// cITSNeighborDataImportExportContext, cITSDataImportExportContext, cIGZPersistResource at +0 and cIGZSerializable at +4;
// count at +8). 0xa8 bytes; 0x46fb80 allocates and builds one (the cTSSimCOMDirector constructor calls it), 0x46f950 is the
// deleting destructor (slot 37). Vtables 0xdc98b0 (+0, 38 slots) and 0xdc994c (+4, 6 slots).
//
// Standalone shape (docs/standalone-shape.md): a real C++ class deriving from its RTTI interfaces in order, like its
// sibling cTSFamilyDataImportExportContext. The compiler emits both vtables and the adjustor thunks for the +4 face.
//
// It holds two sets of neighbour ids (+0x30 "resolved", +0x38 "pending": a slot moves an id from the second to the first),
// three tables from an id to another id (+0x40, +0x60, +0x80), a vector of ids (+0xc, in the allocator service's memory), a
// 16-byte resource key (+0x18), a list of counted objects (+0x28) and one counted object (+0xa0) the slots 12 and 13
// forward to, plus the context group (+0xa4, -1 initially). The names of the sets and the tables are guesses from how the
// slots use them.

using NeighborIdSet = std::set<int32_t>;
static_assert(sizeof(NeighborIdSet) == 8);
using NeighborIdMap = FamilyIdMap; // unordered_map<uint32_t, uint32_t>
using NeighborContextList = FamilyContextList;

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

// cITSNeighborDataImportExportContext (interface id 0x0db5c0c2). Real abstract interface for the standalone shape; the
// neighbourhood context carries the same face at +0x10.
class cITSNeighborDataImportExportContext : public cITSDataImportExportContext {
public:
    static constexpr uint32_t kIid = 0xdb5c0c2;

    virtual void AddListedId(uint32_t id) = 0;                          // slot 22
    virtual void CopyListedIds(ServiceWordVector *out) = 0;             // slot 23
    virtual void AddResolved(int32_t id) = 0;                           // slot 24
    virtual void AddPending(int32_t id) = 0;                            // slot 25
    virtual void RemoveId(int32_t id) = 0;                              // slot 26
    virtual bool IsResolved(int32_t id) = 0;                            // slot 27
    virtual bool IsKnown(int32_t id) = 0;                               // slot 28
    virtual void CopyResolved(ServiceWordVector *out) = 0;              // slot 29
    virtual void CopyAll(ServiceWordVector *out) = 0;                   // slot 30
    virtual bool SetMapA(int32_t id, uint32_t value) = 0;               // slot 31
    virtual bool GetMapA(uint32_t key, uint32_t *value) = 0;            // slot 32
    virtual uint32_t GetMapC(uint32_t key) = 0;                         // slot 33
    virtual bool AddMapC(int32_t id, uint32_t value) = 0;               // slot 34
    virtual bool SetMapBForValue(uint32_t a, uint32_t b) = 0;           // slot 35
    virtual bool GetMapB(uint32_t key, uint32_t *value) = 0;            // slot 36
};

class cTSNeighborDataImportExportContext : public cITSNeighborDataImportExportContext, public cIGZSerializable {
public:
    static constexpr uint32_t kOriginalVTable = 0xdc98b0;
    static constexpr uint32_t kOriginalSerialVTable = 0xdc994c;
    static constexpr uint32_t kClassId = 0x2db5c0f4;
    static constexpr uint32_t kSize = 0xa8;
    static constexpr uint32_t kNoValue = 0xffffffff;
    static constexpr uint32_t kPersistResourceId = 0x456b8f1d;
    static constexpr uint32_t kSerializableId = 0xe4fda3d4;
    static constexpr uint32_t kBaseContextId = 0x6db5bf2e;

    cTSNeighborDataImportExportContext() = default;
    virtual ~cTSNeighborDataImportExportContext() = default; // slot 37 (0x46f950)
    cTSNeighborDataImportExportContext(const cTSNeighborDataImportExportContext &) = delete;
    cTSNeighborDataImportExportContext &operator=(const cTSNeighborDataImportExportContext &) = delete;

    // 0x46fb80: allocates and builds an empty context (null when the allocation fails).
    static cTSNeighborDataImportExportContext *__cdecl Create();

    // cIGZUnknown
    // 0x470150 (slot 0, ret 8): ids 1, 0x456b8f1d, 0xdb5c0c2, 0x6db5bf2e answer the +0 face, 0xe4fda3d4 the serialize face;
    // both counted.
    bool QueryInterface(uint32_t id, void **out) override;
    uint32_t AddRef() override;  // slot 1 (0x145260)
    // 0x470500 (slot 2): counts down; at the last reference deletes the context and answers 0.
    uint32_t Release() override;

    // cIGZPersistResource (slots 3..11: the key at +0x18 and the count)
    cGZPersistResourceKey GetKey() override;
    bool SetKey(const cGZPersistResourceKey &key) override;
    uint32_t GetType() override;
    uint32_t GetGroup() override;
    uint32_t GetInstance() override;
    bool SetType(uint32_t type) override;
    bool SetGroup(uint32_t group) override;
    bool SetInstance(uint32_t instance) override;
    uint32_t GetRefCount() override;

    // cITSDataImportExportContext
    // 0x46fd40 (slot 12, ret 8): the held object's QueryInterface with the same arguments; false when none.
    bool QueryHeld(uint32_t id, void **out) override;
    // 0x4706d0 (slot 13, ret 4): holds the object (counted), releasing the old one.
    void SetHeld(void *object) override;
    uint32_t GetContextGroup() override;                    // slot 14 (0x155e40)
    void SetContextGroup(uint32_t group) override;          // slot 15 (0x470710)
    // 0x46fa40 (slot 16, ret 4): appends the object (counted) to the list.
    void AddObject(void *object) override;
    // 0x470610 (slot 17, ret 4): removes (and releases) the first list entry that is the object.
    void RemoveObject(void *object) override;
    // 0x46fb50 (slot 18): empties the list, releasing the objects in order.
    void ClearObjects() override;
    // 0x46fd00 (slot 19, ret 4): appends every list object (uncounted) to the vector.
    void CopyObjects(ServicePointerVector *out) override;
    // 0x46fcf0 (slot 20): the class id.
    uint32_t GetClassId() override;
    cIGZPersistResource *AsPersistResource() override; // slot 21 (0x1413e0)

    // cITSNeighborDataImportExportContext
    // 0x46fb00 (slot 22, ret 4): appends the id to the vector unless it is there.
    void AddListedId(uint32_t id) override;
    // 0x46fd60 (slot 23, ret 4): assigns the vector to the caller's.
    void CopyListedIds(ServiceWordVector *out) override;
    // 0x470030 (slot 24, ret 4): adds the id to the resolved set and takes it out of the pending one.
    void AddResolved(int32_t id) override;
    // 0x46ffe0 (slot 25, ret 4): adds the id to the pending set unless it is resolved.
    void AddPending(int32_t id) override;
    // 0x4706a0 (slot 26, ret 4): takes the id out of both sets.
    void RemoveId(int32_t id) override;
    // 0x470110 (slot 27, ret 4): whether the id is resolved.
    bool IsResolved(int32_t id) override;
    // 0x470090 (slot 28, ret 4): whether the id is pending or resolved.
    bool IsKnown(int32_t id) override;
    // 0x46fde0 (slot 29, ret 4): appends the resolved ids to the vector.
    void CopyResolved(ServiceWordVector *out) override;
    // 0x46fd80 (slot 30, ret 4): the same through slot 29, then the pending ids.
    void CopyAll(ServiceWordVector *out) override;
    // 0x470580 (slot 31, ret 8): for a known id (resolved, else pending) sets its entry in the +0x40 table; false for others.
    bool SetMapA(int32_t id, uint32_t value) override;
    // 0x46ff50 (slot 32, ret 8): the +0x40 table's value for the key into `*value`; false when absent.
    bool GetMapA(uint32_t key, uint32_t *value) override;
    // 0x46fe30 (slot 33, ret 4): the +0x80 table's value for the key; -1 when absent.
    uint32_t GetMapC(uint32_t key) override;
    // 0x470720 (slot 34, ret 8): for a known id that the +0x80 table lacks, adds its entry; false otherwise.
    bool AddMapC(int32_t id, uint32_t value) override;
    // 0x470530 (slot 35, ret 8): when some entry of the +0x80 table has the value `a`, sets the +0x60 table's entry for `a` to
    // `b`; false when none has.
    bool SetMapBForValue(uint32_t a, uint32_t b) override;
    // 0x46fec0 (slot 36, ret 8): the +0x60 table's value for the key into `*value`; false when absent.
    bool GetMapB(uint32_t key, uint32_t *value) override;

    // cIGZSerializable (+4)
    // 0x470820 (slot 3, ret 4): version 2, the resolved ids, the pending ids, then the tables +0x80, +0x40, +0x60 as
    // (count, then key and value of each). True when the stream is not in error.
    bool Write(ifaces::cIGZOStream *stream) override;
    // 0x4701c0 (slot 4, ret 4): clears the sets and tables and reads what Write wrote (the +0x40 and +0x60 tables from
    // version 2 on; nothing at all for version 0).
    bool Read(ifaces::cIGZIStream *stream) override;
    uint32_t GetGZCLSID() override; // slot 5 (0x46fd70)

    // +0x00: vtable for cITSNeighborDataImportExportContext
    // +0x04: vtable for cIGZSerializable
    uint32_t mRefCount = 0;                      // +0x08
    ServiceWordVector mListedIds;                // +0x0c
    cGZPersistResourceKey mKey{};                // +0x18 resource key
    NeighborContextList mObjects;                // +0x28 counted objects
    NeighborIdSet mResolved;                     // +0x30
    NeighborIdSet mPending;                      // +0x38
    NeighborIdMap mMapA;                         // +0x40
    NeighborIdMap mMapB;                         // +0x60
    NeighborIdMap mMapC;                         // +0x80
    NeighborDataRef mHeld;                       // +0xa0 counted
    uint32_t mContextGroup = kNoValue;           // +0xa4
};
static_assert(sizeof(cTSNeighborDataImportExportContext) == 0xa8);
static_assert(offsetof(cTSNeighborDataImportExportContext, mRefCount) == 0x8);
static_assert(offsetof(cTSNeighborDataImportExportContext, mListedIds) == 0xc);
static_assert(offsetof(cTSNeighborDataImportExportContext, mKey) == 0x18);
static_assert(offsetof(cTSNeighborDataImportExportContext, mObjects) == 0x28);
static_assert(offsetof(cTSNeighborDataImportExportContext, mResolved) == 0x30);
static_assert(offsetof(cTSNeighborDataImportExportContext, mPending) == 0x38);
static_assert(offsetof(cTSNeighborDataImportExportContext, mMapA) == 0x40);
static_assert(offsetof(cTSNeighborDataImportExportContext, mMapB) == 0x60);
static_assert(offsetof(cTSNeighborDataImportExportContext, mMapC) == 0x80);
static_assert(offsetof(cTSNeighborDataImportExportContext, mHeld) == 0xa0);
static_assert(offsetof(cTSNeighborDataImportExportContext, mContextGroup) == 0xa4);

// Non-virtual __fastcall adapter for the remaining RVA hook (src/hook/tables/cTSNeighborDataImportExportContext.cpp).
// All other virtual slots are vtable-only and trapped ("in_effect": "callers").
struct cTSNeighborDataImportExportContextAdapters {
    using Self = cTSNeighborDataImportExportContext;
    static uint32_t __fastcall GetClassId(Self *self, void *);
};
