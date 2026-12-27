#pragma once
#include "gz/cIGZPersistResourceFactory.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZPersistDBRecord;
} // namespace ifaces

// cTSPersistResourceFactoryNeighborGeneticDataTable: the persist resource factory of the neighbours' genetic data tables
// (record type 0x2c310f46): creates cTSNeighborGeneticDataTable objects and reads / writes them through the table's
// ReadFromHolder / WriteToHolder slots. RTTI: cIGZPersistResourceFactory (+0, vtable 0xdce018, 9 slots). 8 bytes: vtable,
// reference count. A twin of cTSPersistResourceFactoryFamilyRelationshipArray, but Read first gives the resource the record's
// key. RVAs 1.18.0.187; all /O2.
//
// Standalone shape (docs/standalone-shape.md). The game creates the factory only through 0x4f0f90 (registered by address in
// the cTSSimCOMDirector constructor 0x415ae0), which is hooked to Create, so every factory carries our vtable. Slots 0-3 and
// 8 are folded bodies shared with other factories (0x1ee250, 0x148fb0, 0x1ee310, 0x431e60, 0x147a30): implemented here,
// never hooked.
class cTSPersistResourceFactoryNeighborGeneticDataTable : public cIGZPersistResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xdce018;    // the game's
    static const void *OwnVTable();                     // ours: the word the constructor stores
    static constexpr uint32_t kFactoryId = 0xa56b8f17;  // cIGZPersistResourceFactory (QueryInterface answers it and 1)
    static constexpr uint32_t kResourceId = 0x456b8f1d; // cIGZPersistResource: what slot 3 asks the new resource for first

    cTSPersistResourceFactoryNeighborGeneticDataTable() : mRefCount(0) {} // inline in Create (0x4f0f90)
    virtual ~cTSPersistResourceFactoryNeighborGeneticDataTable();          // slot 7: scalar deleting destructor 0x4f0b50 (ret 4)
    cTSPersistResourceFactoryNeighborGeneticDataTable(const cTSPersistResourceFactoryNeighborGeneticDataTable &) = delete;
    cTSPersistResourceFactoryNeighborGeneticDataTable &operator=(const cTSPersistResourceFactoryNeighborGeneticDataTable &) = delete;
    static cTSPersistResourceFactoryNeighborGeneticDataTable *Create(); // 0x4f0f90 (cdecl): new 8 (the original's null test is moot: new throws)

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0x1ee250 (ret 8): 1 and kFactoryId give this
    uint32_t AddRef() override;                              // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x1ee310: at 1 or below, delete this (slot 7)
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                        uint32_t a5) override;               // slot 3, folded 0x431e60 (ret 0x14, EH frame)
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t a4,
                              uint32_t a5) override;         // slot 4, 0x4f0c50 (ret 0x14, EH frame)
    bool Read(cIGZUnknown *resource, cIGZUnknown *record) override;  // slot 5, 0x4f1320 (ret 8, EH frame)
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override; // slot 6, 0x4f1ae0 (ret 8, EH frame)
    virtual uint32_t GetRefCount();                                  // slot 8, folded 0x147a30

    // +0x00 the vtable pointer
    uint32_t mRefCount; // +0x04
};
static_assert(sizeof(cTSPersistResourceFactoryNeighborGeneticDataTable) == 8, "new 8 in 0x4f0f90");
static_assert(offsetof(cTSPersistResourceFactoryNeighborGeneticDataTable, mRefCount) == 4, "reference count");

// The compiler's vtable of the class, as a plain symbol.
extern "C" const uint8_t ts2_cTSPersistResourceFactoryNeighborGeneticDataTable_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSPersistResourceFactoryNeighborGeneticDataTable_vftable=??_7cTSPersistResourceFactoryNeighborGeneticDataTable@@6B@")
inline const void *cTSPersistResourceFactoryNeighborGeneticDataTable::OwnVTable()
{
    return &ts2_cTSPersistResourceFactoryNeighborGeneticDataTable_vftable;
}
