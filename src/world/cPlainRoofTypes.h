#pragma once
// The plain (square) roof types other than the gables (lane 261211g; src/world/cPlainRoofTypes.cpp): the hipped and
// half hipped roofs, the mansard, the round ones (conical, dome, octagonal) and the glass gable. MakeRoof (a file-local
// helper in src/world/cWorldRoof.cpp, called by its StoreRoof at 0x80d6e0) builds them by type; the scene-graph snow roofs (src/sg/SquareSnowRoofTypes.cpp) build them in place.
// Each constructor runs the base's with eaves (cBaseRoofType, 0x7f46a0).
#include <cstdint>
#include <vector>

#include "world/cBaseRoofType.h"

namespace nTSWorld {

// The hipped roof (vtable 0xe03e9c, types 5 and 0x10, the hipped pagoda): sloping on all four sides to a ridge along
// the longer axis (+0x2d set when the roof is at least as long along x as along y). Slots 13 and 14 are the gable's
// bodies (shared_vf_7fd600, 7f8300).
class cHippedRoofType : public cBaseRoofType {
public:
    static constexpr uint32_t kVTable = 0xe03e9c;
    static constexpr uint32_t kRoofVTable = 0xe03ef4;

    cHippedRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type); // 0x7f52a0
    ~cHippedRoofType() override; // 0x7f5ab0; slot 3 is 0x7f5d30

    // Slot 6, 0x7f6530: the hip heights (0x7f65b0) or, type 0x10, the hipped pagoda's (0x7f6790, with eaves).
    void BuildHeights() override;
    // Slot 11, 0x7fa3c0: up on the ridge, else the face (two end triangles, two side quads) holding the point.
    bool SurfaceNormal(float x, float y, float *normal, float margin) override;
    uint8_t HipEdges(float x, float y) override;   // slot 12, 0x7fd080: RoofHipEdges on the vertex under the point
    uint8_t RidgeEdges(float x, float y) override; // slot 13, shared_vf_7fd600
    float RidgeHeight() override;                  // slot 14, shared_vf_7f8300
};

// The half hipped roof (vtable 0xe040a0, type 2): a hip at one end of a gable. +0x2d set when the roof is longer along
// y than along x; mNoEavesX / mNoEavesY pick the end without the hip.
class cHalfHippedRoofType : public cBaseRoofType {
public:
    static constexpr uint32_t kVTable = 0xe040a0;
    static constexpr uint32_t kRoofVTable = 0xe040f8;

    cHalfHippedRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1); // 0x7f5240
    ~cHalfHippedRoofType() override; // 0x7f5a90; slot 3 is 0x7f5d10

    // Slot 6, 0x7f62c0: one half of a hip twice as long (0x7f65b0, on a scratch grid), copied from the end the flags
    // pick.
    void BuildHeights() override;
    // Slot 11, 0x7f8ad0: up on the ridge, else the face holding the point (hip faces as deep as the ridge height,
    // capped at the middle).
    bool SurfaceNormal(float x, float y, float *normal, float margin) override;
    // Slot 12, 0x7fcf00: RoofHalfHipEdges (0x7ffc60) on the vertex under the point, the grid from the corners.
    uint8_t HipEdges(float x, float y) override;
    uint8_t RidgeEdges(float x, float y) override; // slot 13, shared_vf_7fd600
    // Slot 14, 0x7f8490: the larger half count, capped at the smaller count less 1, raised.
    float RidgeHeight() override;
};

// The mansard (vtable 0xe03f6c, type 6): a hip cut flat at up to 7 storeys.
class cMansardRoofType : public cBaseRoofType {
public:
    static constexpr uint32_t kVTable = 0xe03f6c;
    static constexpr uint32_t kRoofVTable = 0xe03fc4;

    cMansardRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1); // 0x7f5420
    ~cMansardRoofType() override; // 0x7f5ad0; slot 3 is 0x7f5d50

    void BuildHeights() override; // slot 6, 0x7f6580: BuildMansardHeights
    // Slot 11, 0x7fb090: up on the flat top, else the side quad holding the point.
    bool SurfaceNormal(float x, float y, float *normal, float margin) override;
    uint8_t HipEdges(float x, float y) override;   // slot 12, 0x7fd160: MansardHipEdges on the vertex under the point
    // Slot 13, 0x7fd890: on the top, its edges where the vertex lies on the top's border (bit 0x10 always).
    uint8_t RidgeEdges(float x, float y) override;
    float RidgeHeight() override; // slot 14, 0x7f85c0: the top's height
};

// The round roofs share a table shape: the floor elevation at a corner tile (slot 7, no heights), a height from the
// shape (slot 9), and no cells (slot 10 is 0); their slots 6, 11 to 14 are the image's folded empty bodies (the base's).

// The cone (vtable 0xe04240, type 7).
class cConicalRoofType : public cBaseRoofType {
public:
    static constexpr uint32_t kVTable = 0xe04240;
    static constexpr uint32_t kRoofVTable = 0xe04298;

    cConicalRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1); // 0x7f4770
    ~cConicalRoofType() override; // 0x7f5950; slot 3 is 0x7f5b80

    void ResizeHeights() override; // slot 7, shared_vf_7fc860 (with the dome)
    // Slot 9, 0x7fbf50: the pitch times the point's distance in from the circle round the corners, plus the floor.
    float InterpolatedHeight(float x, float y, float margin) override;
    float CellHeight(float x, float y, float margin) override; // slot 10: 0
};

// The dome (vtable 0xe042a4, type 8).
class cDomeRoofType : public cBaseRoofType {
public:
    static constexpr uint32_t kVTable = 0xe042a4;
    static constexpr uint32_t kRoofVTable = 0xe042fc;

    cDomeRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1); // 0x7f4d30
    ~cDomeRoofType() override; // 0x7f5a10; slot 3 is 0x7f5c90

    void ResizeHeights() override; // slot 7, shared_vf_7fc860 (with the cone)
    // Slot 9, 0x7fc130: the sphere through the circle round the corners, plus the floor.
    float InterpolatedHeight(float x, float y, float margin) override;
    float CellHeight(float x, float y, float margin) override; // slot 10: 0
};

// The octagonal roof (vtable 0xe04308, types 9 and 0x16): an eight-sided cone.
class cOctogonalRoofType : public cBaseRoofType {
public:
    static constexpr uint32_t kVTable = 0xe04308;
    static constexpr uint32_t kRoofVTable = 0xe04360;

    // 0x7f5460: with clampToWorld, the corners widened by a tile each way within the world's extent; else (a real id)
    // the corners copied from the world's roof of that id, when there is one.
    cOctogonalRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, uint8_t clampToWorld,
                       int32_t type);
    ~cOctogonalRoofType() override; // 0x7f5af0; slot 3 is 0x7f5d70

    void ResizeHeights() override; // slot 7, 0x7fc8e0: the floor elevation at the middle tile
    // Slot 9, 0x7fc330: the cone over the octagon's eight triangles round the middle; the floor outside them.
    float InterpolatedHeight(float x, float y, float margin) override;
    float CellHeight(float x, float y, float margin) override; // slot 10: 0
};

// The glass gable (vtable 0xe03dcc, type 0xf): a gable at pitch 0.5 without eaves, its heights lifted by 0.1.
class cGlassGableRoofType : public cGableRoofType {
public:
    static constexpr uint32_t kVTable = 0xe03dcc;
    static constexpr uint32_t kRoofVTable = 0xe03e24;

    cGlassGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1); // 0x7f5050
    ~cGlassGableRoofType() override; // 0x7f5a50; slot 3 is 0x7f5cd0

    void SetPitch(float pitch) override;              // slot 8, 0x7fe620: always 0.5
    float RidgeHeight() override;                     // slot 14, 0x7f8380
    float VertexHeight(uint32_t i, uint32_t j) override; // slot 20, 0x7f7c20
};

// 0x7f6660 (__cdecl): the mansard on an xs by ys grid: the hip's min(i, j), capped at the smaller half count less 1
// (1 to 7), mirrored into the four quarters.
void __cdecl BuildMansardHeights(uint32_t xs, uint32_t ys, std::vector<float> *heights);

// 0x7ffd50 (__cdecl): the mansard's hip edges at vertex (i, j) of an xs by ys grid: the diagonal through the corner
// quarter the vertex lies in, up to the flat top's cap (5, 6, 9 or 10; 0 off it).
uint8_t __cdecl MansardHipEdges(uint32_t i, uint32_t j, uint32_t xs, uint32_t ys);

// A point and four corners (x, y each) as the mansard's and hips' normals test them.
struct tRoofPoint {
    float x;
    float y;
};

// 0x7fda60 (__cdecl): the point inside the quad (corners in order; the vector holds four), split along its 0-2
// diagonal into two triangles, edges included.
bool __cdecl RoofQuadHolds(const float *point, const std::vector<tRoofPoint> *quad);

} // namespace nTSWorld
