#pragma once
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSerializable.h"
#include "ts/cTSNeighborGeneticDataTable.h" // NeighborDataRef: a counted object reference (slot 1 AddRef, slot 2 Release)

#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>
#include <vector>

// cTSFamilyDataImportExportContext: the context that carries family data through an import or export (RTTI bases
// cITSFamilyDataImportExportContext, cITSDataImportExportContext, cIGZPersistResource at +0 and cIGZSerializable at +4;
// count at +8). 0x50 bytes; 0x470bf0 allocates and builds one (the cTSSimCOMDirector constructor calls it), 0x470a60 is the
// deleting destructor (slot 28). Vtables 0xdc99e0 (+0, 29 slots) and 0xdc9a58 (+4, 6 slots).
//
// Standalone shape (docs/standalone-shape.md): a real C++ class deriving from its RTTI interfaces in order. The compiler
// emits both vtables and the adjustor thunks for the +4 face.
//
// It holds a table from a family id to the id it maps to (+0xc, -1 while nothing is mapped), a 16-byte resource key
// (+0x2c), a list of counted objects (+0x3c) and two counted objects (+0x44 and +0x48) that slots 12, 13, 26 and 27
// forward to, plus the destination context group (+0x4c, -1 initially).

using FamilyIdMap = std::unordered_map<uint32_t, uint32_t>;
static_assert(sizeof(FamilyIdMap) == 0x20);
using FamilyContextList = std::list<NeighborDataRef>;
static_assert(sizeof(FamilyContextList) == 8);
// A vector in the allocator service's memory (the callers' out-vectors).
using ServiceWordVector = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;
static_assert(sizeof(ServiceWordVector) == 12);
using ServicePointerVector = std::vector<void *, GZServiceAllocator<void *>>;
static_assert(sizeof(ServicePointerVector) == 12);

// cITSDataImportExportContext (interface id 0x6db5bf2e): shared base of the family, neighbor, and neighborhood contexts.
// Real abstract interface per docs/standalone-shape.md (cannot inherit from ifaces:: caller views: those omit
// cIGZPersistResource, slots 3..11/17..21/26..27 and destructors, and place AddId at slot 22).
// Slots 14-15 use GetContextGroup/SetContextGroup to avoid colliding with cIGZPersistResource::GetGroup/SetGroup (slots 6, 9).
class cITSDataImportExportContext : public cIGZPersistResource {
public:
    static constexpr uint32_t kIid = 0x6db5bf2e;

    virtual bool QueryHeld(uint32_t iid, void **out) = 0;     // slot 12
    virtual void SetHeld(void *object) = 0;                   // slot 13
    virtual uint32_t GetContextGroup() = 0;                   // slot 14
    virtual void SetContextGroup(uint32_t group) = 0;         // slot 15
    virtual void AddObject(void *object) = 0;                 // slot 16
    virtual void RemoveObject(void *object) = 0;              // slot 17
    virtual void ClearObjects() = 0;                          // slot 18
    virtual void CopyObjects(ServicePointerVector *out) = 0;  // slot 19
    virtual uint32_t GetClassId() = 0;                        // slot 20
    virtual cIGZPersistResource *AsPersistResource() = 0;     // slot 21
};

// cITSFamilyDataImportExportContext (interface id 0x6db6f3ff).
// Methods 22..25 use distinct names from cITSNeighborhoodDataImportExportContext so classes implementing both
// interfaces get separate vtable entries for each face.
class cITSFamilyDataImportExportContext : public cITSDataImportExportContext {
public:
    static constexpr uint32_t kIid = 0x6db6f3ff;

    virtual void AddFamilyId(uint32_t id) = 0;                         // slot 22
    virtual void CopyFamilyIds(ServiceWordVector *out) = 0;            // slot 23
    virtual bool SetMappedFamilyId(uint32_t id, uint32_t mapped) = 0;  // slot 24
    virtual bool GetMappedFamilyId(uint32_t id, uint32_t *mapped) = 0; // slot 25
    virtual void SetDestinationFrom(void *object) = 0;                 // slot 26
    virtual bool QueryDestination(uint32_t iid, void **out) = 0;       // slot 27
};

class cTSFamilyDataImportExportContext : public cITSFamilyDataImportExportContext,
                                         public cIGZSerializable {
public:
    static constexpr uint32_t kOriginalVTable = 0xdc99e0;
    static constexpr uint32_t kOriginalSerialVTable = 0xdc9a58;
    static constexpr uint32_t kClassId = 0x6db6f410;
    static constexpr uint32_t kSize = 0x50;
    static constexpr uint32_t kNoMapping = 0xffffffff;
    static constexpr uint32_t kPersistResourceId = 0x456b8f1d;
    static constexpr uint32_t kSerializableId = 0xe4fda3d4;
    static constexpr uint32_t kDestinationInterface = 0xdb5c0c2;

    cTSFamilyDataImportExportContext();
    virtual ~cTSFamilyDataImportExportContext(); // slot 28 (0x470a60)
    cTSFamilyDataImportExportContext(const cTSFamilyDataImportExportContext &) = delete;
    cTSFamilyDataImportExportContext &operator=(const cTSFamilyDataImportExportContext &) = delete;

    // 0x470bf0: allocates and builds an empty context (null when the allocation fails).
    static cTSFamilyDataImportExportContext *__cdecl Create();

    // cIGZUnknown
    bool QueryInterface(uint32_t id, void **out) override; // slot 0 (0x470f40)
    uint32_t AddRef() override;                            // slot 1 (0x145260)
    uint32_t Release() override;                           // slot 2 (0x471080)

    // cIGZPersistResource
    cGZPersistResourceKey GetKey() override;                        // slot 3 (0x470df0)
    bool SetKey(const cGZPersistResourceKey &key) override;         // slot 4 (0x471210)
    uint32_t GetType() override;                                    // slot 5 (0x147770)
    uint32_t GetGroup() override;                                   // slot 6 (0x1457d0)
    uint32_t GetInstance() override;                                // slot 7 (0x147800)
    bool SetType(uint32_t type) override;                           // slot 8 (0x471250)
    bool SetGroup(uint32_t group) override;                         // slot 9 (0x4711f0)
    bool SetInstance(uint32_t instance) override;                   // slot 10 (0x471200)
    uint32_t GetRefCount() override;                                // slot 11 (0x46390)

    // cITSDataImportExportContext
    bool QueryHeld(uint32_t id, void **out) override;               // slot 12 (0x470d80)
    void SetHeld(void *object) override;                            // slot 13 (0x4711c0)
    uint32_t GetContextGroup() override;                            // slot 14 (0x169f60)
    void SetContextGroup(uint32_t group) override;                  // slot 15 (0x3a6450)
    void AddObject(void *object) override;                          // slot 16 (0x470b00)
    void RemoveObject(void *object) override;                       // slot 17 (0x471130)
    void ClearObjects() override;                                   // slot 18 (0x470bc0)
    void CopyObjects(ServicePointerVector *out) override;           // slot 19 (0x470d40)
    uint32_t GetClassId() override;                                 // slot 20 (0x470d30)
    cIGZPersistResource *AsPersistResource() override;              // slot 21 (0x1413e0)

    // cITSFamilyDataImportExportContext
    void AddFamilyId(uint32_t id) override;                         // slot 22 (0x470eb0)
    void CopyFamilyIds(ServiceWordVector *out) override;            // slot 23 (0x470da0)
    bool SetMappedFamilyId(uint32_t id, uint32_t mapped) override;  // slot 24 (0x4710a0)
    bool GetMappedFamilyId(uint32_t id, uint32_t *mapped) override; // slot 25 (0x470e20)
    void SetDestinationFrom(void *object) override;                 // slot 26 (0x471220)
    bool QueryDestination(uint32_t id, void **out) override;        // slot 27 (0x470e00)

    // cIGZSerializable (+4)
    bool Write(ifaces::cIGZOStream *stream) override;               // slot 3 (0x471260)
    bool Read(ifaces::cIGZIStream *stream) override;                // slot 4 (0x470fb0)
    uint32_t GetGZCLSID() override;                                 // slot 5 (0x470ddd)

    // +0x00: vtable for cITSFamilyDataImportExportContext
    // +0x04: vtable for cIGZSerializable
    uint32_t mRefCount = 0;                // +0x08
    FamilyIdMap mIdMap;                    // +0x0c id -> mapped id
    cGZPersistResourceKey mKey{};          // +0x2c resource key
    FamilyContextList mObjects;            // +0x3c counted objects
    NeighborDataRef mSource;               // +0x44 counted
    cIGZUnknown *mDestination = nullptr;   // +0x48 counted
    uint32_t mContextGroup = kNoMapping;   // +0x4c -1
};
static_assert(sizeof(cTSFamilyDataImportExportContext) == 0x50);
static_assert(offsetof(cTSFamilyDataImportExportContext, mRefCount) == 0x8);
static_assert(offsetof(cTSFamilyDataImportExportContext, mIdMap) == 0xc);
static_assert(offsetof(cTSFamilyDataImportExportContext, mKey) == 0x2c);
static_assert(offsetof(cTSFamilyDataImportExportContext, mObjects) == 0x3c);
static_assert(offsetof(cTSFamilyDataImportExportContext, mSource) == 0x44);
static_assert(offsetof(cTSFamilyDataImportExportContext, mDestination) == 0x48);
static_assert(offsetof(cTSFamilyDataImportExportContext, mContextGroup) == 0x4c);

// Non-virtual __fastcall adapters for the remaining RVA hooks (src/hook/tables/cTSFamilyDataImportExportContext.cpp).
// All other virtual slots are vtable-only and trapped ("in_effect": "callers").
struct cTSFamilyDataImportExportContextAdapters {
    using Self = cTSFamilyDataImportExportContext;
    static uint32_t __fastcall GetClassId(Self *self, void *);
};
