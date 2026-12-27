#pragma once
// nTSWorld::cBaseDiagonalRoof (vtable 0xe03cfc, 23 slots, slots 6 and 13 purecall; 0xd8 bytes; lane 261116h, row LT3h of
// docs/subsystems/scenegraph.md): the base of the roofs laid at 45 degrees (gable, half gable, hipped, half hipped).
// A cBaseRoofType whose footprint is a diamond: four corners, three quads around them and the vertex counts along the
// two diagonal axes; heights are sampled on a quarter-cell grid along those axes (axis0 (0.5, 0.5), axis1 (-0.5, 0.5),
// from corner 1).
//
// Constructors (src/world/cDiagonalRoofTypes.cpp): 0x7f45c0 (the base diagonal's) and 0x7f78d0 (its init: the corners
// ordered, the axis flags, then slot 22 on the two corners); each type's own (0x7f47b0...). The scene-graph diagonal
// roofs embed these types at +0x14 and overwrite their vtables with their own. Every diagonal type's destructor ends
// in cBaseRoofType's 0x7f58f0.
#include <cstdint>

#include "world/cBaseRoofType.h"

namespace nTSWorld {

// 0x7fe630 (__stdcall): (x, y) inside the quad (four corners, (x, y) pairs, counter-clockwise). The quad is split along
// its 0-2 diagonal; the side of that diagonal picks the triangle, whose two outer edges must both have the point on
// their inner side (a side exactly 0 counts as inside, a NaN side as inside for the edges and as the 0-3 half).
bool __stdcall RoofPointInQuad(float x, float y, const float *quad);

// 0x7df5a0 (__cdecl): corners a and b (x, y) written out in order, a first when b lies past it along the axis they are
// further apart on (|dy| > |dx|: y, else x; a NaN difference or position picks b first). The first x is written from
// the value read on entry, the other three re-read as they are written (they may alias the outputs).
void __cdecl OrderRoofCorners(const float *a, const float *b, float *x0, float *y0, float *x1, float *y1);

// 0x7ffcd0 (__cdecl): the hip edges at vertex (i, j) of an xs by ys grid (unsigned). With middle the smaller of the two
// halves: both at or below it, 0xa on the i == j diagonal; i at or below, j above, 6 on i == ys - j - 1; i above, j at
// or below, 9 on j == xs - i - 1; both above, 5 on ys - j == xs - i; else 0.
uint8_t __cdecl RoofHipEdges(uint32_t i, uint32_t j, uint32_t xs, uint32_t ys);
// 0x7ffc60 (__cdecl): the half hip's edges: the shorter axis doubled less one (the hip mirrored), the vertex shifted
// by half of it along that axis when its rises byte (the low byte of risesX / risesY) is 0, then RoofHipEdges.
uint8_t __cdecl RoofHalfHipEdges(uint32_t i, uint32_t j, uint32_t xs, uint32_t ys, uint32_t risesX, uint32_t risesY);

class cBaseDiagonalRoof : public cBaseRoofType {
public:
    static constexpr uint32_t kVTable = 0xe03cfc;
    static constexpr uint32_t kRoofVTable = 0xe03d5c; // the roof object's at +8

    // 0x7f45c0 (ret 0x10): cBaseRoofType's constructor with eaves, eaves 0.5, Init, then the heights sized to the vertex
    // counts (new ones 0).
    cBaseDiagonalRoof(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type);
    ~cBaseDiagonalRoof() override; // slot 3 is 0x7f5b30
    // 0x7f78d0: the corners ordered (OrderRoofCorners), +0x2e / +0x2f whether corner 1 lies at or past corner 0 along the
    // two diagonal axes, then slot 22 on the ordered corners, each with its stored corner's level (which slot 22 does
    // not read).
    void Init();
    // The tail of the curved types' constructors: the eaves from the settings diagonalPagodaEaveX / Y (1.5 without
    // them), Init again (now through the type's own slot 22) and the heights resized.
    void ReadPagodaEaves();

    // The roof object's counts, from the cell counts (4 * cells + 1).
    int32_t XVertexCount() const override; // 0x7fe8a0
    int32_t YVertexCount() const override; // 0x7fe8b0

    void ResizeHeights() override;                                     // slot 7, 0x7fc6d0: only the elevation
    float InterpolatedHeight(float x, float y, float margin) override; // slot 9, 0x7fb6d0
    float CellHeight(float x, float y, float margin) override;         // slot 10, 0x7f7cb0
    bool ContainsVertex(float x, float y) override;                    // slot 15, 0x7fc9b0: inside the roof quad
    bool NearCorners(float x, float y) override;                       // slot 16, 0x7fcb30: inside the outer quad
    bool IsOverEaves(float x, float y) override;                       // slot 17, 0x7fcbf0: in the roof quad, not inner
    bool OverlapsRect(float minX, float maxX, float minY, float maxY) override; // slot 18: false
    float VertexHeight(uint32_t i, uint32_t j) override;               // slot 20, 0x7f7a90
    virtual void RemoveEaves();                                        // slot 21, 0x7fde30
    // Slot 22, 0x7f6f00: the diamond from two opposite corners (their levels are passed and not read).
    virtual void SetCorners(const tRoofCorner &a, const tRoofCorner &b);

    // 0x7f7fd0: (x, y) from corner 1 along the two diagonal axes (each a dot product with a half-length axis).
    // Every direct caller (0x7fb6d0, 0x7fcd10, 0x7fce10, 0x7fd240, 0x7fd350, 0x7fd4b0) overwrites eax before reading it.
    void ToDiagonal(float x, float y, float *u, float *v); // eax-ignored: no caller reads it

    // Bodies several diagonal types share, none hooked. The edges along the ridge (0xc or 3) when the vertex nearest
    // (shared_vf_7fd240) or under (shared_vf_7fd4b0) the point is above 0 and close to the ridge (slot 14); and the
    // ridge's height from the vertex count across it (shared_vf_7f8030).
    uint8_t NearestVertexRidgeEdges(float x, float y);
    uint8_t FlooredVertexRidgeEdges(float x, float y);
    float GableRidgeHeight();

    // +0x00-0x4f cBaseRoofType
    float mCorner[4][2];  // +0x50: the diamond's corners (eaves included once slot 22 has run)
    float mInnerQuad[8];  // +0x70: the corners before the eaves, each pushed out 0.01
    float mRoofQuad[8];   // +0x90: the corners, each pushed out 0.01
    float mOuterQuad[8];  // +0xb0: the roof quad grown by the eaves again
    int32_t mCountU;      // +0xd0: cells along axis0
    int32_t mCountV;      // +0xd4: along axis1
};
static_assert(sizeof(cBaseDiagonalRoof) == 0xd8);
static_assert(offsetof(cBaseDiagonalRoof, mCorner) == 0x50 && offsetof(cBaseDiagonalRoof, mInnerQuad) == 0x70 &&
              offsetof(cBaseDiagonalRoof, mCountU) == 0xd0);

// The diagonal gable (vtable 0xe03e30): gable heights along the diagonal axes; type 0x14 (the pagoda) the curved ones.
// Each type's constructor runs the base diagonal's, sets +0x2d (the gable, half gable and hipped: cells along axis0 at
// least those along axis1; the half hipped and tall gable: fewer), then (the curved ones, when built as their pagoda
// type) ReadPagodaEaves.
class cDiagonalGableRoofType : public cBaseDiagonalRoof {
public:
    static constexpr uint32_t kVTable = 0xe03e30;
    static constexpr uint32_t kRoofVTable = 0xe03e90;

    cDiagonalGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type); // 0x7f47b0
    ~cDiagonalGableRoofType() override;            // 0x7f5970; slot 3 is 0x7f5ba0
    void BuildHeights() override;                  // slot 6, 0x7f5db0
    uint8_t RidgeEdges(float x, float y) override; // slot 13, shared_vf_7fd240
    float RidgeHeight() override;                  // slot 14, shared_vf_7f8030
};

class cDiagonalHalfGableRoofType : public cBaseDiagonalRoof {
public:
    static constexpr uint32_t kVTable = 0xe04034;
    static constexpr uint32_t kRoofVTable = 0xe04094;

    cDiagonalHalfGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type); // 0x7f4950
    ~cDiagonalHalfGableRoofType() override; // 0x7f5990; slot 3 is 0x7f5bd0
    // Slot 6, 0x7f5e00: the half gable heights (0x7fea40, raised) or, type 0x15, the half pagoda's (0x7ff150), with
    // +0x2e / +0x2f as the rises.
    void BuildHeights() override;
    // Slot 13, 0x7fd350: the vertex under (x, y) floored; when its height (slot 20) is above 0 and close to the ridge
    // (slot 14), 3 if the x count is below the y count, else 0xc; otherwise 0.
    uint8_t RidgeEdges(float x, float y) override;
    // Slot 14, 0x7f80e0: (the smaller vertex count less 1) * pitch * sqrt(2) / 2, raised.
    float RidgeHeight() override;
    // Slot 21, 0x7fe130: the base's RemoveEaves, except that the half pagoda (type 0x15) takes the eaves off its corners
    // by flag25 and the rises bytes (+0x2e / +0x2f), and the counts' and outer quad's operand orders.
    void RemoveEaves() override;
    // Slot 22, 0x7f7300: the base's SetCorners, the half pagoda's eaves placed as RemoveEaves takes them.
    void SetCorners(const tRoofCorner &a, const tRoofCorner &b) override;
};

class cDiagonalHalfHippedRoofType : public cBaseDiagonalRoof {
public:
    static constexpr uint32_t kVTable = 0xe04104;
    static constexpr uint32_t kRoofVTable = 0xe04164;

    cDiagonalHalfHippedRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1); // 0x7f4af0, type 0xe
    ~cDiagonalHalfHippedRoofType() override; // 0x7f59b0; slot 3 is 0x7f5c00
    // Slot 6, 0x7f5e70: a hip on the grid doubled along its shorter axis (+0x2d: x), then the half the rises byte
    // (+0x2e / +0x2f, 0: the far half) picks copied into the heights.
    void BuildHeights() override;
    // Slot 12, 0x7fcd10: the vertex under (x, y) floored, RoofHalfHipEdges on the cell counts' vertex counts.
    uint8_t HipEdges(float x, float y) override;
    uint8_t RidgeEdges(float x, float y) override; // slot 13, shared_vf_7fd4b0
    // Slot 14, 0x7f81c0: the larger half vertex count, capped at the smaller count less 1, * pitch * sqrt(2), raised.
    float RidgeHeight() override;
};

class cDiagonalHippedRoofType : public cBaseDiagonalRoof {
public:
    static constexpr uint32_t kVTable = 0xe03f00;
    static constexpr uint32_t kRoofVTable = 0xe03f60;

    cDiagonalHippedRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type); // 0x7f4b40
    ~cDiagonalHippedRoofType() override; // 0x7f59d0; slot 3 is 0x7f5c30
    // Slot 6, 0x7f6090: the hip heights, or (type 0x13) the hipped pagoda's, eaves from +0x2c, raised.
    void BuildHeights() override;
    // Slot 12, 0x7fce10: the vertex under (x, y) floored, RoofHipEdges on the roof object's vertex counts.
    uint8_t HipEdges(float x, float y) override;
    uint8_t RidgeEdges(float x, float y) override; // slot 13, shared_vf_7fd240
    float RidgeHeight() override;                  // slot 14, shared_vf_7f8030
};

// 0x7f65b0 (__cdecl, lane 261116m): the hip on an xs by ys grid: vertex (i, j) of the lower-left quarter (both halves
// inclusive) gets min(i, j), mirrored into the other three quarters; heights must hold xs * ys floats.
void __cdecl BuildHipHeights(uint32_t xs, uint32_t ys, std::vector<float> *heights);
// 0x7f6790 (__cdecl, lane 261116m): the hipped pagoda: the pagoda curve (settings pagodaSlopeControlX / Y, and
// pagodaEaveX for the lift) sampled per ring, with eaves (low byte of `eaves`) a short eave curve blended into the
// corner rings, then every height lifted (`raised`'s low byte picks the lift).
void __cdecl BuildHippedPagodaHeights(uint32_t xs, uint32_t ys, std::vector<float> *heights, uint32_t eaves,
                                      uint32_t raised);

class cDiagonalTallGableRoofType : public cBaseDiagonalRoof {
public:
    static constexpr uint32_t kVTable = 0xe041d4;
    static constexpr uint32_t kRoofVTable = 0xe04234;

    cDiagonalTallGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1); // 0x7f4ce0, type 0xb
    ~cDiagonalTallGableRoofType() override; // 0x7f59f0; slot 3 is 0x7f5c60
    void BuildHeights() override;                  // slot 6, shared_vf_7f60e0
    uint8_t RidgeEdges(float x, float y) override; // slot 13, shared_vf_7fd4b0
    float RidgeHeight() override;                  // slot 14, shared_vf_7f8030
};

} // namespace nTSWorld

namespace nTSSG {

// The scene-graph diagonal roofs' height lookup (shared_vf_3ec410, a slot of their vtables only): the world roof type
// they hold inline at +0x14, asked for its interpolated height with no margin.
float DiagonalRoofHeightAt(nTSWorld::cBaseDiagonalRoof &type, float x, float y);

} // namespace nTSSG
