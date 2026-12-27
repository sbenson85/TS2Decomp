#pragma once
#include "cas/cTSBodyPartData.h"
#include "gz/cIGZPersistResourceFactory.h"
#include "rz/cRZRefCount.h"

#include <cstdint>
#include <vector>

// nTSCASCore::cTSBodyPartDataFactory (0xc bytes, /O2, RVAs 1.18.0.187): the persist factory of cTSBodyPartData resources.
// cTSCASBodyPartSystem::Init (0xcf3580, ours) builds the only one and registers it with the persist resource manager.
//
// A record is a version number, the part ids, then their points, the sections apart by four-character markers. Version 1
// stores each part's points as they are. Later versions store each distinct point once and the parts as indices into that
// palette, relative to the body the Sim starts from; the body part system turns them back into absolute points:
//   2     a delta per vertex
//   3, 4  a delta and its texture coordinates per vertex, so they fit a changed mesh
//   5     the same, and what the game writes
namespace nTSCASCore {

using PointIndexVector = std::vector<uint16_t>;

// 0xce7e10 (cdecl): the points of `palette` that `indices` name, in that order, in place of what `points` held.
// Throws std::out_of_range for an index past the palette.
void __cdecl ExpandPoints(const PointIndexVector &indices, PartPointVector *points, const PartPointVector &palette);

class cTSBodyPartDataFactory : public cIGZPersistResourceFactory, public cRZUnknown {
public:
    static constexpr uint32_t kVTable = 0xeba300;        // +0
    static constexpr uint32_t kUnknownVTable = 0xeba320; // +4
    static constexpr uint32_t kInterfaceId = 0xa56b8f17; // cIGZPersistResourceFactory

    cTSBodyPartDataFactory() = default;
    ~cTSBodyPartDataFactory() override = default; // +4 slot 3: thunk 0xb87779 to the folded deleting destructor 0x3a2ad0
    cTSBodyPartDataFactory(const cTSBodyPartDataFactory &) = delete;
    cTSBodyPartDataFactory &operator=(const cTSBodyPartDataFactory &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0xb7bd10 (+4 thunk 0xb7bd37)
    uint32_t AddRef() override;                              // slot 1, folded 0x1dab20
    uint32_t Release() override;                             // slot 2, folded 0x1e3970
    // slot 3, folded 0x5522d0: a new resource of the record's type, read from the record.
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                        uint32_t a5) override;
    // slot 4, 0xceaa30: a new, empty cTSBodyPartData as its interface `riid`; false for another type or interface.
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t a4, uint32_t a5) override;
    bool Read(cIGZUnknown *resource, cIGZUnknown *record) override;  // slot 5, 0xcf5f50
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override; // slot 6, 0xcfc460
};
static_assert(sizeof(cTSBodyPartDataFactory) == 0xc, "cTSBodyPartDataFactory size");

} // namespace nTSCASCore
