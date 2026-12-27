#pragma once
#include "gz/cIGZPersistResourceFactory.h"
#include "rz/cRZRefCount.h"

#include <cstdint>

// cTSProductPatternFactory (/O1, RVAs 1.18.0.187): the persist factory of the pattern catalogue's entries (wall and floor
// coverings, roofs, fences, neighborhood objects and terrain paints), each stored as a string property set.
// cTSPatternCatalog::Init and cTSCatalog::Init each register one with the persist resource manager under the five types.
class cTSProductPatternFactory : public cIGZPersistResourceFactory, public cRZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0xa56b8f17; // cIGZPersistResourceFactory

    // The resource types of the entries.
    static constexpr uint32_t kCoveringType = 0xcca8e925;           // cTSProductPatternEntry
    static constexpr uint32_t kRoofType = 0xaca8ea06;               // cTSRoofPatternEntry
    static constexpr uint32_t kFenceType = 0x2cb230b8;              // cTSFenceEntry
    static constexpr uint32_t kNeighborhoodObjectType = 0x6d619378; // cTSCANHEntry
    static constexpr uint32_t kTerrainPaintType = 0x4dcadb7e;       // cTSTerrainPaintEntry

    cTSProductPatternFactory(); // 0xc0e8c8
    // +4 slot 3: 0xc0ed0e, to the deleting destructor 0xc0edaa (one body with cGZPropertySetFactory's)
    ~cTSProductPatternFactory() override = default;
    cTSProductPatternFactory(const cTSProductPatternFactory &) = delete;
    cTSProductPatternFactory &operator=(const cTSProductPatternFactory &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xc14428 (+4 thunk 0xc1444a)
    uint32_t AddRef() override;                              // slot 1, folded 0x1dab20
    uint32_t Release() override;                             // slot 2, folded 0x1e3970
    // slot 3, 0xc0fd52: a new entry of the record's type, read from the record.
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                        uint32_t a5) override;
    // slot 4, 0xc0fdd2: a new entry of `type` as its interface `riid`; false for an unknown type or interface.
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t a4, uint32_t a5) override;
    // slot 5, 0xc14452: fills the entry `resource` from the record's property set.
    bool Read(cIGZUnknown *resource, cIGZUnknown *record) override;
    // slot 6, 0xc1497a: saves the entry `resource` in the record as a property set, in XML.
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override;
};
static_assert(sizeof(cTSProductPatternFactory) == 0xc, "cTSProductPatternFactory layout");

// The compiler's own symbol of the constructor, for its hook (src/hook/tables/cTSProductPatternEntries.cpp).
extern "C" const uint8_t AN_cTSProductPatternFactory_Constructor;
