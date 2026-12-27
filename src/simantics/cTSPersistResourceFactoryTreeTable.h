#pragma once
#include "game/owned.h"
#include "gz/cIGZPersistResourceFactory.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZPersistDBRecord;
} // namespace ifaces

// Our vtable's address as a link-time constant (cTSPersistResourceFactoryTreeTable.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cTSPersistResourceFactoryTreeTable_vftable;

// cTSPersistResourceFactoryTreeTable: the persist resource factory of the interaction tables (record type 'TTAB'): creates
// cTSTreeTable objects (src/simantics/cTSTreeTable.h) and reads / writes them through the table's ReadFrom / WriteTo. RTTI:
// cIGZPersistResourceFactory (+0, vtable 0xdc4674, 8 slots). 8 bytes: vtable, reference count. RVAs 1.18.0.187.
//
// Standalone shape (docs/standalone-shape.md): a real C++ class; the compiler emits its vtable (slot 7 the scalar deleting
// destructor). The game creates the factory only through 0x4327f0 (the constructor inline; registered by address in the
// simulation's COM directory, src/rz/COMDirectorData.cpp), which is hooked to Create, so every factory carries our vtable.
// Slots 0-3 are folded bodies shared with other factories (0x1ee250, 0x148fb0, 0x1ee310, 0x431e60): implemented here, never
// hooked. The others (0x431f10, 0x433a90, 0x435650, 0x4311f0) are reached only through the game's vtable: trapped.
class cTSPersistResourceFactoryTreeTable : public cIGZPersistResourceFactory {
public:
    static constexpr uint32_t kOriginalVTable = 0xdc4674;
    static const void *OwnVTable() { return &ts2_cTSPersistResourceFactoryTreeTable_vftable; }
    static constexpr uint32_t kFactoryId = 0xa56b8f17;  // cIGZPersistResourceFactory (QueryInterface answers it and 1)
    static constexpr uint32_t kResourceId = 0x456b8f1d; // cIGZPersistResource: what slot 3 asks the new table for first

    cTSPersistResourceFactoryTreeTable() : mRefCount(0) {}
    virtual ~cTSPersistResourceFactoryTreeTable(); // slot 7: scalar deleting destructor 0x4311f0 (ret 4)
    cTSPersistResourceFactoryTreeTable(const cTSPersistResourceFactoryTreeTable &) = delete;
    cTSPersistResourceFactoryTreeTable &operator=(const cTSPersistResourceFactoryTreeTable &) = delete;
    static cTSPersistResourceFactoryTreeTable *Create(); // 0x4327f0 (cdecl)

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0x1ee250
    uint32_t AddRef() override;                              // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x1ee310
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                        uint32_t a5) override;               // slot 3, folded 0x431e60
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t a4,
                              uint32_t a5) override;         // slot 4, 0x431f10
    bool Read(cIGZUnknown *resource, cIGZUnknown *record) override;  // slot 5, 0x433a90
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override; // slot 6, 0x435650

    // +0x00 the vtable pointer
    uint32_t mRefCount; // +0x04
};
static_assert(sizeof(cTSPersistResourceFactoryTreeTable) == 8, "new 8 in 0x4327f0");
static_assert(offsetof(cTSPersistResourceFactoryTreeTable, mRefCount) == 4, "reference count");
