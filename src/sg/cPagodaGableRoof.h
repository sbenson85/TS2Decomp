#pragma once

#include "sg/cGableRoof.h"

namespace nTSSG {

class cPagodaGableRoof : public cGableRoof {
public:
    static constexpr uint32_t kVTable = 0xdc1894;
    __declspec(noinline) cPagodaGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                          const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d4790; 14: 0x3e59f0; 19: 0x3ef2e0; 23: 0x3ec380; 24: 0x3eb0d0. */
    ~cPagodaGableRoof() override;
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) override;
};

} // namespace nTSSG
