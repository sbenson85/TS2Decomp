#pragma once
// The scene graph's plain round roofs: the conical, the dome and the octagonal (lane 261212r, row WL-RF2 of
// docs/subsystems/world-lot.md). Their vtables have 24 slots, as the hipped roofs' (src/sg/cHippedRoof.h): no grid, so
// the grid passes are empty and the height is nothing; slot 19 measures the footprint and hands it to the class's own
// mesh writer, a direct call.
#include "sg/RoundRoofMath.h"
#include "sg/SceneRoof.h"
#include "world/cPlainRoofTypes.h"

namespace nTSSG {

template <class Type>
class cRoundRoof : public cSceneRoof<cBaseSGRoof, Type> {
public:
    using cSceneRoof<cBaseSGRoof, Type>::cSceneRoof;
    // Slots 9 and 12 share one empty body (0x16a930), slot 11 another (0x300a0), slot 14 a third (0x377e0).
    void AddGridPositions(nGZSceneGraph::cIIndexedMeshBuilder *, float, float, float) override {}
    void AddGridTexCoords(nGZSceneGraph::cIIndexedMeshBuilder *) override {}
    void AddEdgeFaces(nGZSceneGraph::cIIndexedMeshBuilder *, uint32_t, uint32_t, uint32_t) override {}
    void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *, uint32_t, uint32_t) override {}
    float HeightAt(float, float) override { return 0.0f; }                     // slot 16, 0x3ec370
    const std::vector<float> *GetHeights() override { return nullptr; }       // slot 17, 0x6c6b0
};

class cConicalRoof : public cRoundRoof<nTSWorld::cConicalRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc1250;
    __declspec(noinline) cConicalRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                      const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d42c0; 19: 0x3ee060. */
    ~cConicalRoof() override;
    void Rebuild() override;
    // 0x3d5de0: the cone of base radius r and height rise over centre, count vertices round each ring.
    __declspec(noinline) void BuildMesh(float r, float rise, nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                                        RoundRoofCentre centre, uint32_t count);
};

class cDomeRoof : public cRoundRoof<nTSWorld::cDomeRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc14a8;
    __declspec(noinline) cDomeRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                   const nTSWorld::tRoofCorner &second, uint8_t hasEaves);
    /* Scene slots 3: 0x3d45a0; 19: 0x3eedc0. */
    ~cDomeRoof() override;
    void Rebuild() override;
    // 0x3d6cc0: the half sphere of radius r over centre, count vertices round each ring (the roof itself unread).
    __declspec(noinline) void BuildMesh(float r, nGZSceneGraph::cIIndexedMeshBuilder *mesh, RoundRoofCentre centre,
                                        uint32_t count);
};

class cOctogonalRoof : public cRoundRoof<nTSWorld::cOctogonalRoofType> {
public:
    static constexpr uint32_t kVTable = 0xdc1638;
    // type 9 the octagonal roof, 22 (0x16) the pagoda octagonal roof (its sides curved, its eaves wider).
    __declspec(noinline) cOctogonalRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                        const nTSWorld::tRoofCorner &second, uint8_t hasEaves, int32_t type);
    /* Scene slots 3: 0x3d4750; 19: 0x3ef9c0. */
    ~cOctogonalRoof() override;
    void Rebuild() override;
    // 0x3d7c40: the octagonal pyramid of height rise in the span (less one) over centre.
    __declspec(noinline) void BuildMesh(float rise, float spanLess, nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                                        RoundRoofCentre centre);
};

} // namespace nTSSG
