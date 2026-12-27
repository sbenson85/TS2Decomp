#pragma once
// nTSWorld::cBaseRoofType (vtable 0xe03c98, 21 slots, 0x50 bytes; lane 261116a, row LT3c of
// docs/subsystems/scenegraph.md): the base of the world's roof types (gable, half gable, tall gable, hipped,
// diagonal, octagonal...). A cRZUnknown with the roof's extent (tRoofObject, its own 2-slot vtable 0xe03cf0, at +8),
// a height per roof vertex (half-tile grid, x fastest) and the floor elevation under the first corner.
//
// Constructor 0x7f46a0 (Construct; lane 261116j): (roof id, stored at +0xc, corner 0, corner 1, type, has eaves); the
// pitch at +0x30 and both eaves at +0x38 / +0x3c start at 0.5, +0x2e / +0x2f say whether corner 1 lies at or past
// corner 0 along x / y.
//
// The game also builds these objects (and the scene-graph roofs embed them under their own vtables): our members run
// on them in place, and virtual calls go through the object's own tables.
#include <cstddef>
#include <cstdint>
#include <vector>

#include "misc/ClassesRound3.h"
#include "rz/cRZRefCount.h"

struct ScopedRef; // rz/Singleton_20ddfb.h

namespace nTSWorld {

// A triangle of half a roof cell, in cell units (the cell is 0.5 by 0.5), built on the stack by the height
// interpolation (cBaseRoofType slot 9, the diagonal and octagonal roofs' slot 9, the hipped roofs' slot 11). 0x54 bytes.
struct tRoofTriangle {
    float mPoint[3][2];  // +0x00
    float mEdge[3][2];   // +0x18: point i+1 minus point i (the third closes back to point 0)
    float mNormal[3][2]; // +0x30: each edge turned a quarter (y, -x)
    float mWeight[3];    // +0x48: the barycentric weights Test writes (point 0, 1, 2), unset before

    // The four triangles of a cell, split along one diagonal or the other (each fills the record and returns it).
    tRoofTriangle *BuildDiagonalUpperLeft();  // 0x7f4d70: (0,0) (.5,.5) (0,.5)
    tRoofTriangle *BuildDiagonalLowerRight(); // 0x7f4e20: (0,0) (.5,0) (.5,.5)
    tRoofTriangle *BuildAntiLowerLeft();      // 0x7f5660: (0,0) (.5,0) (0,.5)
    tRoofTriangle *BuildAntiUpperRight();     // 0x7f5710: (.5,0) (.5,.5) (0,.5)

    // 0x7fdd10: true when the point is inside (each edge's side at most a few floats above zero); with weights,
    // writes the point's barycentric weights first.
    bool Test(const float *point, bool weights);
};
static_assert(sizeof(tRoofTriangle) == 0x54);

// The eaves' drop below a roof of this pitch (0x800440, __cdecl, the x87 result in st(0)): 0.5 - pitch for pitches
// under 0.499, else 0. Shared by every roof type and the scene-graph roofs.
double __cdecl RoofEavesDrop(float pitch);

// 0x7f7a40 (__cdecl): v's fraction in a half cell (v - floor(v), less 0.5 when that is 0.5 or more).
float __cdecl RoofHalfCellFraction(float v);

class cBaseRoofType : public cRZUnknown, public tRoofObject {
public:
    static constexpr uint32_t kVTable = 0xe03c98;
    static constexpr uint32_t kRoofVTable = 0xe03cf0; // the roof object's at +8

    // 0x7f46a0 (ret 0x14; src/world/cDiagonalRoofTypes.cpp): the roof object's id, corners (three words each), type and
    // eaves flag, the 0.5 defaults and an empty heights vector.
    cBaseRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type, uint8_t hasEaves);
    ~cBaseRoofType() override; // 0x7f58f0 (every roof type's destructor ends here); slot 3 is 0x7f5b60

    // Slots 6 and 13 are _purecall in the game's table: every real type overrides them. Ours have empty bodies so that
    // the class is concrete: its constructor and destructor are hooked on their own, and their tests construct it.
    // Slot 6: fills mHeights from the vertex counts.
    virtual void BuildHeights();
    virtual void ResizeHeights();                                      // slot 7, 0x7fc760
    virtual void SetPitch(float pitch);                                // slot 8, 0x7fe610
    virtual float InterpolatedHeight(float x, float y, float margin);  // slot 9, 0x7fbb90
    virtual float CellHeight(float x, float y, float margin);          // slot 10, 0x7f7e70
    virtual bool SurfaceNormal(float x, float y, float *normal, float margin); // slot 11: false
    virtual uint8_t HipEdges(float x, float y);                        // slot 12: none
    virtual uint8_t RidgeEdges(float x, float y);                      // slot 13 (see slot 6)
    virtual float RidgeHeight();                                       // slot 14: 0
    virtual bool ContainsVertex(float x, float y);                     // slot 15, 0x7fc9e0
    virtual bool NearCorners(float x, float y);                        // slot 16, 0x7fcb60
    virtual bool IsOverEaves(float x, float y);                        // slot 17, 0x7fcc60
    virtual bool OverlapsRect(float minX, float maxX, float minY, float maxY); // slot 18, 0x7f79c0
    virtual float BaseElevation();                                     // slot 19: mBaseElevation
    virtual float VertexHeight(uint32_t i, uint32_t j);                // slot 20, 0x7f7b60

    // +0 vtable, +4 reference count (cRZUnknown); +8 tRoofObject: corners at +0x10 (x, y, level) and +0x1c, type +0x28,
    // has eaves +0x2c, the pitch +0x30, eaves +0x38 / +0x3c
    std::vector<float> mHeights;  // +0x40: a height per vertex, x fastest (std::allocator: the process heap)
    float mBaseElevation;         // +0x4c: the floor elevation at the first corner's tile (slot 7)

protected:
    // The curved (pagoda) types' eaves: two float settings (class 0x0ac1887e) read into mEavesX / mEavesY, each 1.5
    // when the settings service or the setting is missing. The service is acquired into `settings`, which the caller
    // releases when its own work is done (the diagonal pagodas hold it while they lay out their grid).
    void ReadEaveSettings(ScopedRef &settings, const char *xName, const char *yName);
    // The same, the service released on return (the plain pagodas, whose constructors end with the read).
    void ReadEaveSettings(const char *xName, const char *yName);
};
static_assert(sizeof(cBaseRoofType) == 0x50);
static_assert(offsetof(cBaseRoofType, mHeights) == 0x40 && offsetof(cBaseRoofType, mBaseElevation) == 0x4c);

// The gable heights (0x7fe920, __cdecl): xs * ys vertices, x fastest; along y (the flag byte) rows from both ends
// rising by one per row to the middle, else columns; each plus 0.08 when `raised` (its low byte) is set.
void __cdecl BuildGableHeights(uint32_t xs, uint32_t ys, uint32_t alongY, std::vector<float> *heights, uint32_t raised);

// The half gable heights (0x7fea40, __cdecl): one slope along y (the flag byte) or x, rising towards the far side when
// that axis's rises byte is set, else towards the near side; each plus 0.08 when `raised` is set.
void __cdecl BuildHalfGableHeights(uint32_t xs, uint32_t ys, uint32_t alongY, std::vector<float> *heights, uint32_t risesX,
                                   uint32_t risesY, uint32_t raised);

// The pagoda heights (0x7feb60, __cdecl; src/world/RoofHeightBuilders.cpp): a curved gable. Along y (the flag byte)
// rows from both ends to the middle, else columns, each the height of a quadratic Bezier curve (0x800280) whose control
// point the settings pagodaSlopeControlX / Y place, sampled at the row's distance from its end over half the count;
// all lifted by 0.08 when `raised` is set, else so that the curve at 2 * pagodaEaveY rows is at 1 (at pagodaEaveY rows
// at 1.4 when `eaves` is set).
void __cdecl BuildPagodaHeights(uint32_t xs, uint32_t ys, uint32_t alongY, std::vector<float> *heights, uint32_t raised,
                                uint32_t eaves);

// The pagoda curve (0x7ff860, __cdecl; the pagoda octagonal scene roof's heights): count samples (new[], the caller's
// to free) of the curve from (0, 0) to (run, rise) whose control point the settings pagodaSlopeControlX / Y place, at
// k / count of its parameter; each lifted by 0.08 when `raised` (its low byte) is set, else by 1 less the curve at
// 2 * pagodaEaveY / count.
float *__cdecl PagodaCurve(uint32_t count, float run, float rise, uint32_t raised);

// The half pagoda heights (0x7ff150, __cdecl): one curved slope along y (the flag byte) or x over the whole count,
// rising towards the far side when that axis's rises byte is set, else towards the near side; lifted by 0.08 when
// `raised` is set, else by 1 less the curve at 2 * pagodaEaveY (1.5 when `eaves` is set).
void __cdecl BuildHalfPagodaHeights(uint32_t xs, uint32_t ys, uint32_t alongY, std::vector<float> *heights,
                                    uint32_t risesX, uint32_t risesY, uint32_t raised, uint32_t eaves);

// The point at t on the quadratic Bezier curve from (c[0], c[1]) through the control point (c[2], c[3]) to (c[4],
// c[5]) (0x800280, __cdecl): written to out, which is returned.
float *__cdecl RoofBezierPoint(float *out, const float *curve, float t);

// The gable roof (vtable 0xe03d68): types 4 and 0x11 (the pagoda, curved heights and its eaves from the settings
// pagodaEaveX / Y). The gable, half gable and hipped constructors run the base's with eaves, then set +0x2d when the
// roof is at least as long along x as along y. Slots 11, 13 and 14 are bodies the image shares with the scene-graph
// roofs (shared_vf_7f86d0, 7fd600, 7f8300): ours here, tested, not hooked.
class cGableRoofType : public cBaseRoofType {
public:
    static constexpr uint32_t kVTable = 0xe03d68;
    static constexpr uint32_t kRoofVTable = 0xe03dc0;

    cGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type); // 0x7f4ed0
    ~cGableRoofType() override;                                                 // 0x7f5a30; slot 3 is 0x7f5cb0

    void BuildHeights() override;                                               // slot 6, 0x7f6200
    bool SurfaceNormal(float x, float y, float *normal, float margin) override; // slot 11, shared_vf_7f86d0
    uint8_t RidgeEdges(float x, float y) override;                              // slot 13, shared_vf_7fd600
    float RidgeHeight() override;                                               // slot 14, shared_vf_7f8300
};

// The tall gable (vtable 0xe04170, type 3): heights rising to the middle as the gable's, the ridge from the counts;
// +0x2d set when the roof is longer along y than along x. Its slots 11 and 13 are the gable's bodies.
class cTallGableRoofType : public cBaseRoofType {
public:
    static constexpr uint32_t kVTable = 0xe04170;
    static constexpr uint32_t kRoofVTable = 0xe041c8;

    cTallGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1); // 0x7f57c0
    ~cTallGableRoofType() override;                                             // 0x7f5b10; slot 3 is 0x7f5d90

    void BuildHeights() override;                                               // slot 6, shared_vf_7f60e0 (not hooked)
    bool SurfaceNormal(float x, float y, float *normal, float margin) override; // slot 11, shared_vf_7f86d0
    uint8_t RidgeEdges(float x, float y) override;                              // slot 13, shared_vf_7fd600
    float RidgeHeight() override;                                               // slot 14, 0x7f8630
};

// The tall gables' heights (shared_vf_7f60e0, the plain and diagonal tall gables' slot 6): the plain gable's.
void BuildTallGableHeights(cBaseRoofType &type);

// The half gable (vtable 0xe03fd0, types 1 and 0x12, the half pagoda): one slope; mNoEavesX / mNoEavesY say which way
// it rises.
class cHalfGableRoofType : public cBaseRoofType {
public:
    static constexpr uint32_t kVTable = 0xe03fd0;
    static constexpr uint32_t kRoofVTable = 0xe04028;

    cHalfGableRoofType(uint32_t roofId, const tRoofCorner &corner0, const tRoofCorner &corner1, int32_t type); // 0x7f50c0
    ~cHalfGableRoofType() override;                                             // 0x7f5a70; slot 3 is 0x7f5cf0

    void BuildHeights() override;                                               // slot 6, 0x7f6250
    bool SurfaceNormal(float x, float y, float *normal, float margin) override; // slot 11, 0x7f8950
    uint8_t RidgeEdges(float x, float y) override;                              // slot 13, 0x7fd740
    float RidgeHeight() override;                                               // slot 14, 0x7f8400
};

} // namespace nTSWorld
