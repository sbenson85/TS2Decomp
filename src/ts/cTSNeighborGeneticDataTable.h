#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZPropertySetString.h" // the data objects
#include "ts/cITSDataContainer.h"
#include "ts/NeighborDataRef.h" // not used here: the neighbourhood classes include it through this header

#include <cstddef>
#include <cstdint>
#include <map>

// cTSNeighborGeneticDataTable: the genetic data of every neighbour (sim) of a neighbourhood: neighbour id -> a counted
// property set, each saved as its own resource of type 0xebfee33f in the group of the table's key; the table's record
// (class id 0x2c310f46) holds the ids. 0x2c bytes. RTTI bases: cITSNeighborGeneticDataTable (+0, itself a
// cIGZSerializable; vtable 0xdcdf6c), cITSDataContainer (+4, 0xdcdfc8), cIGZPersistResource (+8, 0xdcdfe4).
// RVAs 1.18.0.187; all /O2.
//
// Standalone shape (docs/standalone-shape.md): the compiler emits the three vtables and the adjustor thunks. The game
// creates tables through Create (0x4f0f30) and the persist resource factory (0x4f0c50), both through the constructor
// 0x4f0ac0, so every table carries our vtables. There is no virtual destructor: Release destroys the object itself.

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
class cITSDataImportExportContext;
} // namespace ifaces

// The table's own interface (RTTI: derived from cIGZSerializable, slots 0-5; 22 slots). The slot names are ours.
class cITSNeighborGeneticDataTable : public cIGZSerializable {
public:
    virtual bool Clear() = 0;                                                     // slot 6
    virtual bool Save() = 0;                                                      // slot 7
    virtual bool Set(uint32_t id, ifaces::cIGZPropertySetString *data) = 0;       // slot 8
    virtual bool Remove(uint32_t id) = 0;                                         // slot 9
    virtual bool IsModified() = 0;                                                // slot 10
    virtual void SetModified() = 0;                                               // slot 11
    virtual ifaces::cIGZPropertySetString *Get(uint32_t id) = 0;                  // slot 12
    virtual uint32_t Count() = 0;                                                 // slot 13
    virtual uint32_t FirstId() = 0;                                               // slot 14
    virtual uint32_t NextId(uint32_t id) = 0;                                     // slot 15
    virtual ifaces::cIGZPropertySetString *CreateData() = 0;                      // slot 16
    virtual ifaces::cIGZPropertySetString *LoadOrCreate(uint32_t id) = 0;         // slot 17
    virtual uint32_t GetRefCount() = 0;                                           // slot 18
    virtual bool ReadFromHolder(cIGZUnknown *holder) = 0;                         // slot 19
    virtual bool WriteToHolder(cIGZUnknown *holder) = 0;                          // slot 20
    virtual cIGZPersistResource *GetPersistResource() = 0;                        // slot 21
};

using NeighborGeneticDataRef = cRZAutoRefCount<ifaces::cIGZPropertySetString>;

// neighbour id -> data object: MSVC 14.40's std::map, as in the game (node 0x18 bytes; erasing one releases its object).
using NeighborGeneticDataMap = std::map<uint32_t, NeighborGeneticDataRef>;
static_assert(sizeof(NeighborGeneticDataMap) == 8);

class cTSNeighborGeneticDataTable : public cITSNeighborGeneticDataTable, public cITSDataContainer, public cIGZPersistResource {
public:
    static constexpr uint32_t kVTable = 0xdcdf6c; // the game's
    static constexpr uint32_t kContainerVTable = 0xdcdfc8;
    static constexpr uint32_t kPersistVTable = 0xdcdfe4;
    static constexpr uint32_t kClassId = 0x2c310f46;          // GetGZCLSID, the resource key's type
    static constexpr uint32_t kIid = 0xec2391bf;              // cITSNeighborGeneticDataTable
    static constexpr uint32_t kDataResourceType = 0xebfee33f; // the type word of the data objects' resource keys
    static constexpr uint32_t kNoId = 0xffffffff;             // FirstId / NextId: no (more) entry
    static const void *OwnVTable();                           // ours: the words our constructor stores
    static const void *OwnContainerVTable();
    static const void *OwnPersistVTable();

    static cTSNeighborGeneticDataTable *__cdecl Create(); // 0x4f0f30: the COM factory, a new one, not counted

    cTSNeighborGeneticDataTable();  // 0x4f0ac0; hook entry: cTSNeighborGeneticDataTableAdapters::Construct
    ~cTSNeighborGeneticDataTable(); // no game function: Release (0x4f1660) inlines it
    cTSNeighborGeneticDataTable(const cTSNeighborGeneticDataTable &) = delete;
    cTSNeighborGeneticDataTable &operator=(const cTSNeighborGeneticDataTable &) = delete;

    // cIGZUnknown (the faces' slots 0-2 are the compiler's adjustor thunks, as in the original)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x4f10c0
    uint32_t AddRef() override;                              // slot 1, folded 0x15e520
    uint32_t Release() override;                             // slot 2, 0x4f1660

    // cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override; // slot 3, 0x4f1950: the ids, and each data object as its own resource
    bool Read(ifaces::cIGZIStream *stream) override;  // slot 4, 0x4f1130: the ids; their data objects from the persist system
    uint32_t GetGZCLSID() override;                   // slot 5, 0x4f0fc0

    // cITSNeighborGeneticDataTable
    bool Clear() override; // slot 6, 0x4f1920: releases every data object; not modified any more; true
    bool Save() override;  // slot 7, 0x4f1860: into the database segment that holds the table's key
    bool Set(uint32_t id, ifaces::cIGZPropertySetString *data) override; // slot 8, 0x4f0b80: true if replaced, false if added
    bool Remove(uint32_t id) override;                                   // slot 9, 0x4f16c0: true if there was one
    bool IsModified() override;                                          // slot 10, folded 0x46a260
    void SetModified() override;                                         // slot 11, 0x4f10b0
    ifaces::cIGZPropertySetString *Get(uint32_t id) override;            // slot 12, 0x4f1000: not counted, or null
    uint32_t Count() override;                                           // slot 13, folded 0x15f390
    uint32_t FirstId() override;                                         // slot 14, 0x4f0fe0: the smallest id, or kNoId
    uint32_t NextId(uint32_t id) override;                               // slot 15, 0x4f1050: the one after `id`, or kNoId
    ifaces::cIGZPropertySetString *CreateData() override;                // slot 16, 0x4f0ea0: a new empty one, owned by its cache
    ifaces::cIGZPropertySetString *LoadOrCreate(uint32_t id) override;   // slot 17, 0x4f0d00: the saved one or a new one, stored
    uint32_t GetRefCount() override;                                     // slot 18, folded 0x145770 (+8 slot 11: thunk 0x4f1099)
    bool ReadFromHolder(cIGZUnknown *holder) override;                   // slot 19, 0x4f1760: Read from its stream reader
    bool WriteToHolder(cIGZUnknown *holder) override;                    // slot 20, 0x4f17e0: Write to its stream writer
    cIGZPersistResource *GetPersistResource() override;                  // slot 21, folded 0x3a4f40

    // cITSDataContainer (+4)
    bool CollectReferenced(ifaces::cITSDataImportExportContext *context) override; // slot 3, folded 0x18a7a0: false
    bool Export(ifaces::cITSDataImportExportContext *context) override;            // slot 4, 0x4f1b60
    bool Import(ifaces::cITSDataImportExportContext *context) override;            // slot 5, 0x4f13b0

    // cIGZPersistResource (+8; all folded with the other persist resources)
    cGZPersistResourceKey GetKey() override;                // slot 3, folded 0x1ebbd0
    bool SetKey(const cGZPersistResourceKey &key) override; // slot 4, folded 0x1eec50
    uint32_t GetType() override;                            // slot 5, folded 0x46390
    uint32_t GetGroup() override;                           // slot 6, folded 0x145770
    uint32_t GetInstance() override;                        // slot 7, folded 0x149cf0
    bool SetType(uint32_t type) override;                   // slot 8, folded 0x1eefc0
    bool SetGroup(uint32_t group) override;                 // slot 9, folded 0x1eeb70
    bool SetInstance(uint32_t instance) override;           // slot 10, folded 0x1eec40

    uint32_t mRefCount;          // +0x0c
    cGZPersistResourceKey mKey;  // +0x10 {kClassId, group, instance, 0}; zero after construction
    bool mModified;              // +0x20 set by Set, Remove and SetModified; cleared by Save and Clear
    NeighborGeneticDataMap mData; // +0x24

private:
    cGZPersistResourceKey DataKey(uint32_t id) const { return {kDataResourceType, mKey.group, id, 0}; }
};
static_assert(sizeof(cTSNeighborGeneticDataTable) == 0x2c);
static_assert(offsetof(cTSNeighborGeneticDataTable, mRefCount) == 0x0c);
static_assert(offsetof(cTSNeighborGeneticDataTable, mKey) == 0x10);
static_assert(offsetof(cTSNeighborGeneticDataTable, mModified) == 0x20);
static_assert(offsetof(cTSNeighborGeneticDataTable, mData) == 0x24);

// The RVA hooks' entry points where the game calls an old function directly (src/hook/tables/cTSNeighborGeneticDataTable.cpp).
struct cTSNeighborGeneticDataTableAdapters {
    using Self = cTSNeighborGeneticDataTable;
    static Self *__fastcall Construct(void *memory, void *);
    static uint32_t __fastcall GetGZCLSID(cIGZSerializable *face, void *);
};

// The compiler's vtables of the class, as plain symbols.
extern "C" const uint8_t ts2_cTSNeighborGeneticDataTable_vftable;
extern "C" const uint8_t ts2_cTSNeighborGeneticDataTable_container_vftable;
extern "C" const uint8_t ts2_cTSNeighborGeneticDataTable_persist_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSNeighborGeneticDataTable_vftable=??_7cTSNeighborGeneticDataTable@@6BcITSNeighborGeneticDataTable@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSNeighborGeneticDataTable_container_vftable=??_7cTSNeighborGeneticDataTable@@6BcITSDataContainer@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSNeighborGeneticDataTable_persist_vftable=??_7cTSNeighborGeneticDataTable@@6BcIGZPersistResource@@@")
inline const void *cTSNeighborGeneticDataTable::OwnVTable() { return &ts2_cTSNeighborGeneticDataTable_vftable; }
inline const void *cTSNeighborGeneticDataTable::OwnContainerVTable() { return &ts2_cTSNeighborGeneticDataTable_container_vftable; }
inline const void *cTSNeighborGeneticDataTable::OwnPersistVTable() { return &ts2_cTSNeighborGeneticDataTable_persist_vftable; }
