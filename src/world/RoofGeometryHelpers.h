#pragma once
// The roof tools' own geometry: the meshes a roof is previewed with while the player drags it out, the rules for its size,
// and the roofs the auto roof tool puts over a storey (0x7a2d6a-0x7a9f4b, 0x7e20a0, 0x7ffe30 and 0x800310 of the world
// module; RVAs 1.18.0.187). Free __cdecl functions, and the plan the auto roof tool works on.
//
// A preview is a grid of vertices half a tile apart (AddStraightVertices, AddDiagonalVertices), whose heights come from
// src/world/RoofPreview.h, src/world/cBaseRoofType.h or BuildMansardHeights, and then two triangles for each of its cells
// (AddGableFaces and the rest, on the triangles of src/world/RoofModuleTriangles.h). The round roofs make their own
// vertices. The roofs themselves, once they are up, are the scene graph's (src/sg/cGableRoof.h, src/sg/cRoundRoof.h).
#include <cstdint>
#include <set>
#include <vector>

class cTSUserToolUndoableFloorPattern;
class cTSUserToolUndoableRoof;
class cTSUserToolUndoableWall;

namespace nGZSceneGraph {
class cIIndexedMeshBuilder;
}
namespace nTSWorld {
class cBaseDiagonalRoof;
}

namespace roofgeometry {

using nGZSceneGraph::cIIndexedMeshBuilder;

// ---- the rules for a roof's corners ----

// 0x7a7e09: the box between two corners (x, y) is not too large for a roof.
bool __cdecl IsWithinSizeLimit(const float *corner0, const float *corner1);
// 0x7e20a0: the corners (x0, y0) and (x1, y1) are opposite ones of a diamond that a diagonal roof can stand on: it has an
// extent along both diagonals, and its other two corners are on whole tiles.
bool __cdecl IsDiamond(uint32_t x0, uint32_t x1, uint32_t y0, uint32_t y1);
// 0x7ffe30: the corners (x, y) of the ground the roof covers, in order round it, a straight roof's a little inside. False
// when there is no such roof. See roofplacement::RoofFootprint, which does it for a roof that is not up yet.
bool __cdecl RoofOutline(int32_t roofId, float (*corners)[2]);

// ---- the vertices of a preview ----
// `xs` by `ys` of them, x fastest, at the heights times the pitch (the lot's own when it is 0), from the origin.

// 0x7a2ee1: from the corner on, along x and y.
void __cdecl AddStraightVertices(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t xs, uint32_t ys,
                                 float cornerX, float cornerY, float originX, float originY, float originZ, float pitch);
// 0x7a2d6a: from the roof's corner 1 on, along the diagonals.
void __cdecl AddDiagonalVertices(const nTSWorld::cBaseDiagonalRoof *roof, const std::vector<float> *heights,
                                 cIIndexedMeshBuilder *mesh, uint32_t xs, uint32_t ys, float originX, float originY,
                                 float originZ, float pitch);
// 0x7a54cf: the heights of a mansard: a hip whose slopes stop six steps up, or before its middle if that comes first.
void __cdecl BuildMansardHeights(uint32_t xs, uint32_t ys, std::vector<float> *heights);

// ---- the faces of a preview ----
// Two triangles for each cell of a grid of `columns` by `rows` vertices. A slope has one normal, which the caller has added;
// `firstNormal` is the first slope's, and when it is not 0 the faces are turned the other way (the underside). The
// heights of a pagoda are curved; its tiles are laid as on the plain shape.

// 0x7a5968: the two slopes of a gable.
void __cdecl AddGableFaces(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t columns, uint32_t rows,
                           bool ridgeAlongX, bool spansLargerHalf, uint32_t firstVertex, uint32_t firstNormal,
                           bool isPagoda);
// 0x7a5d29: the one slope of a half gable.
void __cdecl AddHalfGableFaces(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t columns,
                               uint32_t rows, bool ridgeAlongX, uint32_t firstVertex, uint32_t normal,
                               bool isPagoda, bool risesX, bool risesY);
// 0x7a6422: a hipped roof; its slopes are HipSide's.
void __cdecl AddHippedFaces(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t columns, uint32_t rows,
                            uint32_t firstVertex, uint32_t firstNormal, bool isPagoda);
// 0x7a60d7: half of a hipped roof. The fifth argument is not used.
void __cdecl AddHalfHippedFaces(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t columns,
                                uint32_t rows, uint32_t unused, bool risesX, bool risesY, uint32_t firstVertex,
                                uint32_t firstNormal);
// 0x7a6934: a mansard; its slopes are MansardSide's.
void __cdecl AddMansardFaces(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t columns, uint32_t rows,
                             uint32_t firstVertex, uint32_t firstNormal);

// 0x7a8666 and 0x7a869e: which slope a face with the normal is of, by the way it leans. The order is that in which the tool
// adds their normals.
uint32_t __cdecl HipSide(const float *normal);
uint32_t __cdecl MansardSide(const float *normal);
// 0x7a9f4b: 0 or 1, by chance: which of two plain tiles a cell gets, and which way round.
int32_t __cdecl RandomBit();

// ---- the round previews ----
// Vertices and faces together, in rings a fifth of a unit apart, with a "subset%d" group for every fifteen of them.

// 0x7a3e9a: a cone. `slope` is its height over its radius.
void __cdecl BuildCone(float radius, float height, cIIndexedMeshBuilder *mesh, float centreX, float centreY, float centreZ,
                       uint32_t segments, float slope);
// 0x7a445f: a half sphere.
void __cdecl BuildDome(float radius, cIIndexedMeshBuilder *mesh, float centreX, float centreY, float centreZ,
                       uint32_t segments);
// 0x7a4a70: an octagonal pyramid. `width` is that of the square it is cut from.
void __cdecl BuildOctagon(float height, float width, cIIndexedMeshBuilder *mesh, float centreX, float centreY,
                          float centreZ);

// ---- the auto roof tool ----

// What the player picks.
enum AutoRoofKind : int32_t {
    kHippedRoofs = 1,
    kGableRoofs = 2,
    kMixedRoofs = 3, // hipped where it is at least as wide as deep, else a gable
    kCrossGables = 4,
    kRoofDeck = 5, // a floor instead of roofs
};

// Tiles of a storey, from (x0, y0) up to but without (x1, y1).
struct TileRect {
    int32_t x0, y0, x1, y1;
    int32_t lastRow; // the row that last made it longer, while the plan is being cut up

    int32_t Width() const { return x1 - x0; }
    int32_t Depth() const { return y1 - y0; }
    bool IsEmpty() const { return x1 <= x0 || y1 <= y0; }
    float Aspect() const; // 0x7a3e51: the longer side over the shorter one
};
static_assert(sizeof(TileRect) == 0x14, "TileRect layout");

struct TileRectOrder {
    bool operator()(const TileRect &a, const TileRect &b) const; // 0x7a2b61: by the corners
};
using TileRectSet = std::set<TileRect, TileRectOrder>;

// The part of a storey that needs a roof: the tiles with rooms under them and nothing on top. FindRects covers it with
// rectangles, one for each roof, which may overlap: each is as wide as the tiles allow for as many rows as it can be.
class cAutoRoofPlan {
public:
    cAutoRoofPlan(int32_t width, int32_t height); // 0x7a212a
    ~cAutoRoofPlan() = default;                   // 0x7a2b20

    void Mark(int32_t x, int32_t y, int8_t quadrants); // 0x7a8b89: the tile's quadrants need a roof
    void FindRects();                                  // 0x7a58d2
    // 0x7a86e1: leaves out the rectangles longer than `maxAspect` times their width that the others cover, and empty ones.
    void DropLongRects(float maxAspect);
    // 0x7a3dc6: a floor over the tiles instead. The second argument is not used.
    void LayFloors(int32_t level, cTSUserToolUndoableRoof *unused, cTSUserToolUndoableFloorPattern *floors);
    // 0x7a8b39: the type of roof for a rectangle; 0 for a kind that has none.
    static int32_t RoofTypeFor(int32_t kind, const TileRect &rect);

    const TileRectSet &Rects() const { return mFinished; }

    // The steps of FindRects, which goes along the rows and keeps the rectangles that reach the last one open.
    int32_t FirstMarked(int32_t row) const; // 0x7a78d7: its column, -1 for none
    int32_t NextMarked(int32_t row) const;  // 0x7a7abb: the same from the scan's column on
    int32_t EndOfRun(int32_t row) const;    // 0x7a7aea: the first column from there that is not marked
    void AddRun(const TileRect *run);       // 0x7a31c6: a run of tiles of the scan's row
    void CloseRects();                      // 0x7a8599: finishes those that the scan's row did not make longer
    void FinishRects();                     // 0x7a8555: finishes the rest

private:
    int8_t TileAt(int32_t x, int32_t y) const { return mTiles[static_cast<size_t>(mWidth * y + x)]; }

    std::vector<int8_t> mTiles;           // +0x00: the quadrants of each, a bit each
    int32_t mScanColumn = 0;              // +0x0c
    int32_t mScanRow = 0;                 // +0x10
    int32_t mWidth, mHeight;              // +0x14
    int32_t mMinX, mMinY;                 // +0x1c: the box of the marked tiles, the last ones included
    int32_t mMaxX = 0, mMaxY = 0;         // +0x24
    TileRectSet mFinished;                // +0x2c
    TileRectSet mOpen;                    // +0x34
};
static_assert(sizeof(cAutoRoofPlan) == 0x3c, "cAutoRoofPlan layout");

// 0x7a3bfc: marks the room's tiles that have no room, floor or roof on top.
void __cdecl MarkRoom(int16_t room, cAutoRoofPlan *plan);
// 0x7a6c69: puts roofs of the kind on the level, over the rooms of the one below, and walls under their gable ends. The
// fourth argument is not used.
void __cdecl PlaceAutoRoof(int32_t level, int32_t kind, cTSUserToolUndoableRoof *roofs, cTSUserToolUndoableWall *unused,
                           cTSUserToolUndoableWall *builtWalls, cTSUserToolUndoableFloorPattern *floors);
// 0x800310: the floor pattern of a flat roof.
const char *__cdecl RoofDeckPattern();

} // namespace roofgeometry
