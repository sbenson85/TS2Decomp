#pragma once
#include "gz/cIGZPersistResourceFactory.h"
#include "rz/cRZRefCount.h"

#include <cstdint>

// cTSModelMaterialEntryFactory (/O2, RVAs 1.18.0.187): the persist factory of the material catalogue's entries
// (cTSModelMaterialEntry, resource type 0x4c697e5a), each stored as a string property set. cTSMaterialCatalog::Init makes
// the only one (its constructor is inlined there) and registers it with the persist resource manager. Game vtables
// 0xebabf4 (+0, cIGZPersistResourceFactory) and 0xebac14 (+4, cRZUnknown).
class cTSModelMaterialEntryFactory : public cIGZPersistResourceFactory, public cRZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0xa56b8f17; // cIGZPersistResourceFactory

    cTSModelMaterialEntryFactory() = default;
    ~cTSModelMaterialEntryFactory() override = default; // +4 slot 3, folded thunk 0xb87779
    cTSModelMaterialEntryFactory(const cTSModelMaterialEntryFactory &) = delete;
    cTSModelMaterialEntryFactory &operator=(const cTSModelMaterialEntryFactory &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0xb7bd10 (+4 thunk 0xb7bd37)
    uint32_t AddRef() override;                              // slot 1, folded 0x1dab20
    uint32_t Release() override;                             // slot 2, folded 0x1e3970
    // slot 3, folded 0x5522d0: a new entry of the record's type, read from the record.
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                        uint32_t a5) override;
    // slot 4, 0xd05df0: a new entry as its interface `riid`; false for another type or an unknown interface.
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t a4, uint32_t a5) override;
    // slot 5, 0xd07560: fills the entry `resource` from the record's property set.
    bool Read(cIGZUnknown *resource, cIGZUnknown *record) override;
    // slot 6, 0xd07f00: saves the entry `resource` in the record as a property set, in XML.
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override;
};
static_assert(sizeof(cTSModelMaterialEntryFactory) == 0xc, "cTSModelMaterialEntryFactory layout");

// The hook's entry point for CreateInstanceByType (0xd05df0).
struct cTSModelMaterialEntryFactoryAdapters {
    static bool __fastcall CreateInstanceByType(cTSModelMaterialEntryFactory *self, void *, uint32_t type, uint32_t riid,
                                                void **out, uint32_t a4, uint32_t a5);
};
