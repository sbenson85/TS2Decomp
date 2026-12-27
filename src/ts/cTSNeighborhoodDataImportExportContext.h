#pragma once
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZSerializable.h"
#include "rz/cRZRefCount.h" // cRZUnknown
#include "ts/cTSFamilyDataImportExportContext.h" // cITSDataImportExportContext, cITSFamilyDataImportExportContext, ServiceWordVector, ServicePointerVector, FamilyContextList
#include "ts/cTSNeighborDataImportExportContext.h" // NeighborIdSet
#include "ts/cTSNeighborGeneticDataTable.h" // NeighborDataRef

#include <cstddef>
#include <cstdint>
#include <unordered_map>

// cTSNeighborhoodDataImportExportContext: the context that carries a whole neighbourhood's data (its neighbourhood ids, its
// families and its neighbours) through an import or export. It is the sum of the family and neighbour contexts: RTTI bases
// cRZUnknown (+0, 6 slots, count at +4), cITSNeighborhoodDataImportExportContext (+8, 32 slots),
// cITSFamilyDataImportExportContext (+0xc, 28 slots), cITSNeighborDataImportExportContext (+0x10, 37 slots) and
// cIGZSerializable (+0x14, 6 slots). 0x110 bytes; 0x473be0 allocates and builds one and answers the +8 face (the
// cTSSimCOMDirector constructor calls it), 0x472040 is the constructor, slot 3 of the +0 vtable (0x4728f0) the deleting
// destructor. Vtables 0xdc9df0 (+0), 0xdc9e0c (+8), 0xdc9e90 (+0xc), 0xdc9f04 (+0x10), 0xdc9f9c (+0x14).
//
// Standalone shape (docs/standalone-shape.md): a real C++ class deriving from its RTTI bases in order. The compiler
// emits all five vtables and the adjustor thunks for the secondary faces.

// The id tables (the shared MSVC 14.40 unordered_map of the sibling contexts).
using NhIdMap = std::unordered_map<uint32_t, uint32_t>;
static_assert(sizeof(NhIdMap) == 0x20);

class cITSFamilyDataImportExportContext;
// cITSNeighborhoodDataImportExportContext (interface id 0x4e9c59c7).
// Methods 22..25 use distinct names from cITSFamilyDataImportExportContext so classes implementing both
// interfaces get separate vtable entries for each face.
class cITSNeighborhoodDataImportExportContext : public cITSDataImportExportContext {
public:
    static constexpr uint32_t kIid = 0x4e9c59c7;

    virtual void AddNeighborhoodId(uint32_t id) = 0;                         // slot 22
    virtual void CopyNeighborhoodIds(ServiceWordVector *out) = 0;            // slot 23
    virtual bool SetMappedNeighborhoodId(uint32_t id, uint32_t mapped) = 0;  // slot 24
    virtual bool GetMappedNeighborhoodId(uint32_t id, uint32_t *mapped) = 0; // slot 25
    virtual void SetPairKey(uint32_t key, uint32_t unused) = 0;              // slot 26
    virtual bool GetPairValue(uint32_t key, uint32_t *value) = 0;            // slot 27
    virtual void AddAux(uint32_t id, uint32_t value) = 0;                    // slot 28
    virtual bool GetAux(uint32_t id, uint32_t *value) = 0;                   // slot 29
    virtual cITSFamilyDataImportExportContext *AsFamilyContext() = 0;        // slot 30
    virtual cITSNeighborDataImportExportContext *AsNeighborContext() = 0;    // slot 31
};

class cTSNeighborhoodDataImportExportContext : public cRZUnknown,
                                               public cITSNeighborhoodDataImportExportContext,
                                               public cITSFamilyDataImportExportContext,
                                               public cITSNeighborDataImportExportContext,
                                               public cIGZSerializable {
public:
    static constexpr uint32_t kOriginalVTable = 0xdc9df0;
    static constexpr uint32_t kOriginalHoodVTable = 0xdc9e0c;
    static constexpr uint32_t kOriginalFamilyVTable = 0xdc9e90;
    static constexpr uint32_t kOriginalNeighborVTable = 0xdc9f04;
    static constexpr uint32_t kOriginalSerialVTable = 0xdc9f9c;
    static constexpr uint32_t kClassId = 0x6e9c59cf;
    static constexpr uint32_t kSize = 0x110;
    static constexpr uint32_t kNoValue = 0xffffffff;
    static constexpr uint32_t kPersistResourceId = 0x456b8f1d;
    static constexpr uint32_t kSerializableId = 0xe4fda3d4;

    cTSNeighborhoodDataImportExportContext();  // 0x472040
    ~cTSNeighborhoodDataImportExportContext() override; // 0x4728f0 (slot 3 of +0)
    cTSNeighborhoodDataImportExportContext(const cTSNeighborhoodDataImportExportContext &) = delete;
    cTSNeighborhoodDataImportExportContext &operator=(const cTSNeighborhoodDataImportExportContext &) = delete;

    // 0x473be0: allocates and builds an empty context; answers its +8 face (null when the allocation fails).
    static cITSNeighborhoodDataImportExportContext *__cdecl Create();

    // cRZUnknown (+0)
    bool QueryInterface(uint32_t id, void **out) override; // slot 0 (0x477240)
    uint32_t AddRef() override;                            // slot 1 (0x146a50)
    uint32_t Release() override;                           // slot 2 (0x1f9aa0)

    // cIGZPersistResource (shared across +8, +0xc, +0x10)
    cGZPersistResourceKey GetKey() override;                        // slot 3 (0x4749f0)
    bool SetKey(const cGZPersistResourceKey &key) override;         // slot 4 (0x479a40)
    uint32_t GetType() override;                                    // slot 5 (0x254690)
    uint32_t GetGroup() override;                                   // slot 6 (0x249080)
    uint32_t GetInstance() override;                                // slot 7 (0x247f60)
    bool SetType(uint32_t type) override;                           // slot 8 (0x479cb0)
    bool SetGroup(uint32_t group) override;                         // slot 9 (0x4799d0)
    bool SetInstance(uint32_t instance) override;                   // slot 10 (0x479a00)
    uint32_t GetRefCount() override;                                // slot 11 (0x475750)

    // cITSDataImportExportContext (shared across +8, +0xc, +0x10)
    bool QueryHeld(uint32_t id, void **out) override;               // slot 12 (0x4741c0)
    void SetHeld(void *object) override;                            // slot 13 (0x479940)
    uint32_t GetContextGroup() override;                            // slot 14 (0x418aa0)
    void SetContextGroup(uint32_t value) override;                  // slot 15 (0x479990)
    void AddObject(void *object) override;                          // slot 16 (0x472d30)
    void RemoveObject(void *object) override;                       // slot 17 (0x4789c0)
    void ClearObjects() override;                                   // slot 18 (0x4737a0)
    void CopyObjects(ServicePointerVector *out) override;           // slot 19 (0x474160)
    uint32_t GetClassId() override;                                 // slot 20 (0x473f20)
    cIGZPersistResource *AsPersistResource() override;              // slot 21 (0x4735b0)

    // cITSNeighborhoodDataImportExportContext (+8)
    void AddNeighborhoodId(uint32_t id) override;                         // slot 22 (0x475ed0)
    void CopyNeighborhoodIds(ServiceWordVector *out) override;            // slot 23 (0x474db0)
    bool SetMappedNeighborhoodId(uint32_t id, uint32_t mapped) override;  // slot 24 (0x478920)
    bool GetMappedNeighborhoodId(uint32_t id, uint32_t *mapped) override; // slot 25 (0x4759c0)
    void SetPairKey(uint32_t key, uint32_t unused) override;              // slot 26 (0x4789b0)
    bool GetPairValue(uint32_t key, uint32_t *value) override;            // slot 27 (0x475a50)
    void AddAux(uint32_t id, uint32_t value) override;                    // slot 28 (0x478720)
    bool GetAux(uint32_t id, uint32_t *value) override;                   // slot 29 (0x475780)
    cITSFamilyDataImportExportContext *AsFamilyContext() override;        // slot 30 (0x1f9910)
    cITSNeighborDataImportExportContext *AsNeighborContext() override;    // slot 31 (0x4735d0)

    // cITSFamilyDataImportExportContext (+0xc)
    void AddFamilyId(uint32_t id) override;                         // slot 22 (0x475e40)
    void CopyFamilyIds(ServiceWordVector *out) override;            // slot 23 (0x474210)
    bool SetMappedFamilyId(uint32_t id, uint32_t mapped) override;  // slot 24 (0x4787b0)
    bool GetMappedFamilyId(uint32_t id, uint32_t *mapped) override; // slot 25 (0x475810)
    void SetDestinationFrom(void *object) override;                 // slot 26 (0x300a0: shared ret 4 stub)
    bool QueryDestination(uint32_t id, void **out) override;        // slot 27 (0x475210: QueryOwner)

    // cITSNeighborDataImportExportContext (+0x10)
    void AddListedId(uint32_t id) override;                         // slot 22 (0x472e00)
    void CopyListedIds(ServiceWordVector *out) override;            // slot 23 (0x47424d)
    void AddResolved(int32_t id) override;                          // slot 24 (0x475fb0)
    void AddPending(int32_t id) override;                           // slot 25 (0x475f60)
    void RemoveId(int32_t id) override;                             // slot 26 (0x478d50)
    bool IsResolved(int32_t id) override;                           // slot 27 (0x4762f0)
    bool IsKnown(int32_t id) override;                              // slot 28 (0x476270)
    void CopyResolved(ServiceWordVector *out) override;             // slot 29 (0x474370)
    void CopyAll(ServiceWordVector *out) override;                  // slot 30 (0x474310)
    bool SetMapA(int32_t id, uint32_t value) override;              // slot 31 (0x478890)
    bool GetMapA(uint32_t key, uint32_t *value) override;           // slot 32 (0x475930)
    uint32_t GetMapC(uint32_t key) override;                        // slot 33 (0x475220)
    bool AddMapC(int32_t id, uint32_t value) override;              // slot 34 (0x479a80)
    bool SetMapBForValue(uint32_t a, uint32_t b) override;          // slot 35 (0x478840)
    bool GetMapB(uint32_t key, uint32_t *value) override;           // slot 36 (0x4758a0)

    // cIGZSerializable (+0x14)
    bool Write(ifaces::cIGZOStream *stream) override;               // slot 3 (0x47b150)
    bool Read(ifaces::cIGZIStream *stream) override;                // slot 4 (0x477980)
    uint32_t GetGZCLSID() override;                                 // slot 5 (0x4742ce)

    // +0x00: cRZUnknown (vtable + mRefCount at +0x04)
    // +0x08: vtable for cITSNeighborhoodDataImportExportContext
    // +0x0c: vtable for cITSFamilyDataImportExportContext
    // +0x10: vtable for cITSNeighborDataImportExportContext
    // +0x14: vtable for cIGZSerializable
    NhIdMap mHoodIds;                    // +0x18 id -> mapped id (-1 = none)
    NhIdMap mAux;                        // +0x38 id -> value
    uint32_t mPairKey = kNoValue;        // +0x58 (-1)
    uint32_t mPairValue = 1;             // +0x5c (1)
    NhIdMap mFamilyIds;                  // +0x60 id -> mapped id (-1 = none)
    NeighborIdSet mResolved;             // +0x80
    NeighborIdSet mPending;              // +0x88
    NhIdMap mMapA;                       // +0x90
    NhIdMap mMapB;                       // +0xb0
    NhIdMap mMapC;                       // +0xd0
    cGZPersistResourceKey mKey{};        // +0xf0
    NeighborContextList mObjects;        // +0x100 counted objects
    void *mHeld = nullptr;               // +0x108 counted
    uint32_t mContextGroup = kNoValue;   // +0x10c -1
};
static_assert(sizeof(cTSNeighborhoodDataImportExportContext) == 0x110);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mRefCount) == 0x4);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mHoodIds) == 0x18);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mAux) == 0x38);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mPairKey) == 0x58);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mPairValue) == 0x5c);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mFamilyIds) == 0x60);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mResolved) == 0x80);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mPending) == 0x88);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mMapA) == 0x90);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mMapB) == 0xb0);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mMapC) == 0xd0);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mKey) == 0xf0);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mObjects) == 0x100);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mHeld) == 0x108);
static_assert(offsetof(cTSNeighborhoodDataImportExportContext, mContextGroup) == 0x10c);

// Non-virtual __fastcall adapters for the remaining RVA hooks (src/hook/tables/cTSNeighborhoodDataImportExportContext.cpp).
// All other virtual slots are vtable-only and trapped ("in_effect": "callers").
struct cTSNeighborhoodDataImportExportContextAdapters {
    using Self = cTSNeighborhoodDataImportExportContext;
    using Hood = cITSNeighborhoodDataImportExportContext;

    static Self *__fastcall Construct(void *memory, void *);
    static uint32_t __fastcall GetClassId(Hood *face, void *);
};
