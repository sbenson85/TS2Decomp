// The roof tools' previews and the auto roof tool (src/world/RoofGeometryHelpers.h). Built for size, as the original is.
#include "world/RoofGeometryHelpers.h"

#include "game/owned.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "sg/RoofFaces.h" // NormalLeansNegX and the others
#include "sg/cIndexedMeshBuilder.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "world/FloorLayingRules.h"
#include "world/RoofHelpers.h"
#include "world/RoofMath.h" // UlpsClose
#include "world/RoofModuleTriangles.h"
#include "world/RoofPreview.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"
#include "world/cPartitionManager.h"
#include "world/cWorldRoof.h"

#include <algorithm>
#include <cmath>

TS2_OWNED_STATIC(cRZRandom, 10deeb0);

namespace roofgeometry {

using nTSRoofModule::cBaseEvenTriangleFirst;
using nTSRoofModule::cBaseEvenTriangleSecond;
using nTSRoofModule::cBaseOddTriangleFirst;
using nTSRoofModule::cBaseOddTriangleSecond;
using nTSRoofModule::tRoofCell;
using nTSRoofModule::tTriangleGable;
using nTSRoofModule::tTriangleHalfGable;
using nTSRoofModule::tTriangleHalfHipped;
using nTSRoofModule::tTriangleHipped;
using nTSRoofModule::tTriangleMansard;
using nTSWorld::cIPartitionManager;
using nTSWorld::cIWorldDB;
using nTSWorld::cIWorldRoof;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using worldmath::TileQuadrant;
using worldstructure::WallSegment;

namespace {

constexpr float kSqrt2 = 1.4142135f;
constexpr float kTurn = 6.2831855f;

cIWorldRoof *RoofsOf(cIWorldDB *world) { return static_cast<cIWorldRoof *>(world->GetRoofs()); }

float LotPitch() { return RoofsOf(worldsvc::GetWorldDB())->GetPitch(); }

void AddPosition(cIIndexedMeshBuilder *mesh, float x, float y, float z)
{
    const float position[3] = {x, y, z};
    mesh->AddPosition(position);
}

} // namespace

// ---- the vertices of a preview ----

bool __cdecl IsWithinSizeLimit(const float *corner0, const float *corner1)
{
    constexpr float kLargestArea = 1840.0f;
    return std::fabs(corner0[1] - corner1[1]) * std::fabs(corner0[0] - corner1[0]) < kLargestArea;
}

void __cdecl AddStraightVertices(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t xs, uint32_t ys,
                                 float cornerX, float cornerY, float originX, float originY, float originZ, float pitch)
{
    constexpr float kStep = 0.5f;
    if (pitch == 0.0f) pitch = LotPitch();
    const float *height = heights->data();
    for (uint32_t y = 0; y < ys; ++y) {
        for (uint32_t x = 0; x < xs; ++x) {
            AddPosition(mesh, static_cast<float>(x) * kStep + cornerX - originX,
                        static_cast<float>(y) * kStep + cornerY - originY, pitch * *height++ - originZ);
        }
    }
}

void __cdecl AddDiagonalVertices(const nTSWorld::cBaseDiagonalRoof *roof, const std::vector<float> *heights,
                                 cIIndexedMeshBuilder *mesh, uint32_t xs, uint32_t ys, float originX, float originY,
                                 float originZ, float pitch)
{
    // A step to the right goes a quarter of a tile along x and y; one to the left goes back along x.
    constexpr float kStep = 0.25f;
    if (pitch == 0.0f) pitch = LotPitch() * kSqrt2 * 0.5f;
    const float *const corner = roof->mCorner[1];
    const float *height = heights->data();
    for (uint32_t left = 0; left < ys; ++left) {
        for (uint32_t right = 0; right < xs; ++right) {
            const float alongRight = static_cast<float>(right) * kStep;
            const float alongLeft = static_cast<float>(left) * kStep;
            AddPosition(mesh, alongRight + corner[0] - alongLeft - originX, alongRight + corner[1] + alongLeft - originY,
                        pitch * *height++ - originZ);
        }
    }
}

void __cdecl BuildMansardHeights(uint32_t xs, uint32_t ys, std::vector<float> *heights)
{
    constexpr float kLift = 0.08f; // roofpreview's
    constexpr int32_t kSteps = 6;
    const uint32_t middleX = xs / 2, middleY = ys / 2;
    const int32_t top = std::clamp(static_cast<int32_t>(std::min(middleX, middleY)) - 1, 1, kSteps);
    for (uint32_t y = 0; y < ys; ++y) {
        for (uint32_t x = 0; x < xs; ++x) {
            const uint32_t step = std::min({x, xs - 1 - x, y, ys - 1 - y, static_cast<uint32_t>(top)});
            (*heights)[y * xs + x] = static_cast<float>(step) + kLift;
        }
    }
}

// ---- the faces of a preview ----

uint32_t __cdecl HipSide(const float *normal)
{
    if (nTSSG::NormalLeansPosX(normal)) return 3;
    if (nTSSG::NormalLeansNegX(normal)) return 2;
    return nTSSG::NormalLeansPosY(normal) ? 1 : 0;
}

uint32_t __cdecl MansardSide(const float *normal)
{
    if (nTSSG::NormalLeansNegY(normal)) return 0;
    if (nTSSG::NormalLeansNegX(normal)) return 1;
    if (nTSSG::NormalLeansPosY(normal)) return 2;
    if (nTSSG::NormalLeansPosX(normal)) return 3;
    return 4; // the flat top
}

int32_t __cdecl RandomBit() { return ts2_rva_10deeb0.RandomSint32RangeUniform(0, 1); }

namespace {

// How a cell's two triangles lean: their normals, not normalised.
struct CellNormals {
    float first[3], second[3];
};

// The grid of a preview's vertices, whose cells are split along one diagonal or the other in turn, like the squares of a
// chessboard.
struct Grid {
    uint32_t columns, rows;

    template <class Visit> void ForEachCell(Visit visit) const
    {
        for (uint32_t row = 0; row < rows - 1; ++row) {
            for (uint32_t column = 0; column < columns - 1; ++column) visit(column, row);
        }
    }
    static bool IsEven(uint32_t column, uint32_t row) { return (column + row) % 2 == 0; }

    CellNormals NormalsAt(const std::vector<float> &heights, uint32_t column, uint32_t row) const
    {
        return IsEven(column, row) ? EvenNormalsAt(heights, column, row) : OddNormalsAt(heights, column, row);
    }
    CellNormals EvenNormalsAt(const std::vector<float> &heights, uint32_t column, uint32_t row) const
    {
        const float *const near = &heights[row * columns + column], *const far = near + columns;
        const float right = near[1] - near[0], up = far[0] - near[0], across = far[1] - near[0];
        return {{up - across, -up, 1.0f}, {-right, right - across, 1.0f}};
    }
    CellNormals OddNormalsAt(const std::vector<float> &heights, uint32_t column, uint32_t row) const
    {
        const float *const near = &heights[row * columns + column], *const far = near + columns;
        const float right = near[1] - near[0], up = far[0] - near[0];
        const float farRight = far[1] - far[0], down = near[1] - far[0];
        return {{-right, -up, 1.0f}, {-farRight, down - farRight, 1.0f}};
    }
};

// What the builders below have in common: the cells of the grid, on their way into the mesh.
class FaceWriter {
public:
    FaceWriter(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, const Grid &grid, uint32_t firstVertex,
               uint32_t firstNormal)
        : mCell{0, mesh, firstNormal != 0, grid.columns, grid.rows, 0, 0, firstVertex, heights}
    {
    }

    // Adds the cell's triangles, of the class and with the rest of its constructor's arguments. The tile is turned by the
    // normal the class works out, or by the one in `tileNormals`.
    template <template <class> class Triangle, class... Rest>
    void AddCell(uint32_t column, uint32_t row, uint32_t firstNormal, uint32_t secondNormal, const CellNormals *tileNormals,
                 Rest... rest)
    {
        mCell.column = column;
        mCell.row = row;
        const float *const firstTile = tileNormals ? tileNormals->first : nullptr;
        const float *const secondTile = tileNormals ? tileNormals->second : nullptr;
        if (Grid::IsEven(column, row)) {
            AddTriangle<Triangle<cBaseEvenTriangleFirst>>(firstNormal, firstTile, rest...);
            AddTriangle<Triangle<cBaseEvenTriangleSecond>>(secondNormal, secondTile, rest...);
        } else {
            AddTriangle<Triangle<cBaseOddTriangleFirst>>(firstNormal, firstTile, rest...);
            AddTriangle<Triangle<cBaseOddTriangleSecond>>(secondNormal, secondTile, rest...);
        }
    }

private:
    template <class Triangle, class... Rest> void AddTriangle(uint32_t normal, const float *tileNormal, Rest... rest)
    {
        mCell.id = normal;
        Triangle triangle(mCell, rest...);
        if (tileNormal) triangle.SetTileNormal(tileNormal[0], tileNormal[1], tileNormal[2]);
        triangle.Emit();
    }

    tRoofCell mCell;
};

bool RandomMirror() { return RandomBit() == 0; }

} // namespace

void __cdecl AddGableFaces(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t columns, uint32_t rows,
                           bool ridgeAlongX, bool spansLargerHalf, uint32_t firstVertex, uint32_t firstNormal, bool isPagoda)
{
    const Grid grid{columns, rows};
    std::vector<float> plain;
    if (isPagoda) {
        plain.resize(columns * rows);
        nTSWorld::BuildGableHeights(columns, rows, ridgeAlongX, &plain, true);
    }
    FaceWriter faces(heights, mesh, grid, firstVertex, firstNormal);
    grid.ForEachCell([&](uint32_t column, uint32_t row) {
        const bool isFarSlope = ridgeAlongX ? row >= rows / 2 : column >= columns / 2;
        const uint32_t normal = firstNormal + isFarSlope;
        const uint32_t tileVariant = RandomBit();
        const bool mirrored = RandomMirror();
        CellNormals tileNormals;
        // ORIGINAL-BUG: 0x7a5c03 takes an odd cell's normals as if it were split the way of an even one.
        if (isPagoda) tileNormals = grid.EvenNormalsAt(plain, column, row);
        faces.AddCell<tTriangleGable>(column, row, normal, normal, isPagoda ? &tileNormals : nullptr, tileVariant, mirrored,
                                      spansLargerHalf);
    });
}

void __cdecl AddHalfGableFaces(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t columns,
                               uint32_t rows, bool ridgeAlongX, uint32_t firstVertex, uint32_t normal, bool isPagoda,
                               bool risesX, bool risesY)
{
    const Grid grid{columns, rows};
    std::vector<float> plain;
    if (isPagoda) {
        plain.resize(columns * rows);
        nTSWorld::BuildHalfGableHeights(columns, rows, ridgeAlongX, &plain, risesX, risesY, false);
    }
    FaceWriter faces(heights, mesh, grid, firstVertex, normal);
    grid.ForEachCell([&](uint32_t column, uint32_t row) {
        const uint32_t tileVariant = RandomBit();
        const bool mirrored = RandomMirror();
        CellNormals tileNormals;
        if (isPagoda) tileNormals = grid.NormalsAt(plain, column, row);
        faces.AddCell<tTriangleHalfGable>(column, row, normal, normal, isPagoda ? &tileNormals : nullptr, tileVariant,
                                          mirrored);
    });
}

void __cdecl AddHippedFaces(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t columns, uint32_t rows,
                            uint32_t firstVertex, uint32_t firstNormal, bool isPagoda)
{
    const Grid grid{columns, rows};
    std::vector<float> plain;
    if (isPagoda) {
        plain.resize(columns * rows);
        roofpreview::BuildHipHeights(columns, rows, columns >= rows, &plain);
    }
    FaceWriter faces(heights, mesh, grid, firstVertex, firstNormal);
    grid.ForEachCell([&](uint32_t column, uint32_t row) {
        const uint32_t tileVariant = Grid::IsEven(column, row) ? RandomBit() : 1;
        const bool mirrored = RandomMirror();
        const CellNormals normals = grid.NormalsAt(*heights, column, row);
        CellNormals tileNormals;
        if (isPagoda) tileNormals = grid.NormalsAt(plain, column, row);
        faces.AddCell<tTriangleHipped>(column, row, firstNormal + HipSide(normals.first),
                                       firstNormal + HipSide(normals.second), isPagoda ? &tileNormals : nullptr,
                                       tileVariant, mirrored);
    });
}

void __cdecl AddHalfHippedFaces(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t columns,
                                uint32_t rows, uint32_t, bool risesX, bool risesY, uint32_t firstVertex,
                                uint32_t firstNormal)
{
    const Grid grid{columns, rows};
    FaceWriter faces(heights, mesh, grid, firstVertex, firstNormal);
    grid.ForEachCell([&](uint32_t column, uint32_t row) {
        const uint32_t tileVariant = Grid::IsEven(column, row) ? RandomBit() : 1;
        const bool mirrored = RandomMirror();
        const CellNormals normals = grid.NormalsAt(*heights, column, row);
        faces.AddCell<tTriangleHalfHipped>(column, row, firstNormal + HipSide(normals.first),
                                           firstNormal + HipSide(normals.second), nullptr, risesX, risesY, tileVariant,
                                           mirrored);
    });
}

void __cdecl AddMansardFaces(const std::vector<float> *heights, cIIndexedMeshBuilder *mesh, uint32_t columns, uint32_t rows,
                             uint32_t firstVertex, uint32_t firstNormal)
{
    const Grid grid{columns, rows};
    FaceWriter faces(heights, mesh, grid, firstVertex, firstNormal);
    grid.ForEachCell([&](uint32_t column, uint32_t row) {
        const uint32_t tileVariant = RandomBit();
        const bool mirrored = RandomMirror();
        const CellNormals normals = grid.NormalsAt(*heights, column, row);
        faces.AddCell<tTriangleMansard>(column, row, firstNormal + MansardSide(normals.first),
                                        firstNormal + MansardSide(normals.second), nullptr, tileVariant, mirrored);
    });
}

// ---- the round previews ----

namespace {

constexpr float kRingStep = 0.2f;

uint32_t RingsFor(float height) { return static_cast<uint32_t>(std::ceil(height / kRingStep)); }

// The height of the ring after the one at `rise`.
float NextRise(float rise, float height) { return std::min(height, std::max(0.0f, rise + kRingStep)); }

float Length(float x, float y) { return static_cast<float>(std::sqrt(static_cast<double>(x * x + y * y))); }

void AddNormal(cIIndexedMeshBuilder *mesh, float x, float y, float z)
{
    const float scale = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(y * y + x * x + z * z)));
    const float normal[3] = {scale * x, scale * y, scale * z};
    mesh->AddNormal(normal);
}

// The plain tile's picture in the roof texture (roofpreview::AddTextureCorners), the first of the fifth row. A ring is a
// third of it high, and three rings make up one tile.
constexpr float kTile = 102.0f * 0.0019569471f;

struct TileStrip {
    float bottom, top;

    explicit TileStrip(uint32_t ring)
    {
        const float edges[4] = {kTile, (kTile + kTile) / 3.0f, kTile / 3.0f, 0.0f};
        bottom = kTile * 4.0f + edges[ring % 3];
        top = kTile * 4.0f + edges[ring % 3 + 1];
    }

    // A vertex's four texture coordinates: the corners of the piece of the strip that begins with it, for the face to
    // its right. `left` and `right` are fractions of the tile.
    void AddCorners(cIIndexedMeshBuilder *mesh, float left, float right) const
    {
        const float u0 = left * kTile, u1 = right * kTile;
        const float corners[4][2] = {{u0, bottom}, {u1, bottom}, {u1, top}, {u0, top}};
        for (const auto &corner : corners) mesh->AddTexCoord(corner, 0);
    }
};

// The pieces of the tile along a ring, each `width` of it, the first tile's start again after a whole one.
class TilePieces {
public:
    explicit TilePieces(float width) : mWidth(width), mLast(1.0f - width) {}

    float Left() const { return mLeft; }
    float Right() const { return mLeft + mWidth; }
    void Advance()
    {
        mLeft = nTSWorld::roof::UlpsClose(mLeft, mLast) ? 0.0f : mLeft + mWidth;
        if (Right() > 1.0f) mLeft = mLast;
    }

private:
    float mWidth;
    float mLast;
    float mLeft = 0.0f;
};

// Every fifteen bands of faces are a group.
void NameGroupOf(uint32_t band, cIIndexedMeshBuilder *mesh)
{
    constexpr uint32_t kBandsPerGroup = 15;
    if (band % kBandsPerGroup != 0) return;
    cRZString name;
    name.Sprintf("subset%d", band / kBandsPerGroup);
    mesh->SetGroupName(name.ToChar());
}

// A face between two rings: its vertices, from the lower left one on round it, and their normals.
void AddQuad(cIIndexedMeshBuilder *mesh, const uint32_t (&vertices)[4], const uint32_t (&normals)[4])
{
    mesh->MarkUnknown();
    for (const uint32_t vertex : vertices) mesh->AddPositionIndex(vertex);
    for (const uint32_t normal : normals) mesh->AddNormalIndex(normal);
    for (uint32_t corner = 0; corner < 4; ++corner) mesh->AddTexCoordIndex(vertices[0] * 4 + corner, 0);
    mesh->CommitGroup();
}

// The faces of a cone or a dome, a normal for each vertex.
void AddBands(cIIndexedMeshBuilder *mesh, uint32_t bands, uint32_t segments)
{
    for (uint32_t band = 0; band < bands; ++band) {
        NameGroupOf(band, mesh);
        const uint32_t ring = band * segments;
        for (uint32_t segment = 0; segment < segments; ++segment) {
            const uint32_t left = ring + segment, right = ring + (segment + 1) % segments;
            const uint32_t corners[4] = {left, right, right + segments, left + segments};
            AddQuad(mesh, corners, corners);
        }
    }
}

} // namespace

void __cdecl BuildCone(float radius, float height, cIIndexedMeshBuilder *mesh, float centreX, float centreY, float centreZ,
                       uint32_t segments, float slope)
{
    mesh->Reset(false);
    const uint32_t rings = RingsFor(height);
    const float segmentCount = static_cast<float>(segments);
    const float normalZ = radius / height;
    float rise = 0.0f;
    for (uint32_t ring = 0; ring < rings; ++ring) {
        const float ringRadius = (height - rise) / slope;
        const TileStrip strip(ring);
        TilePieces pieces(ringRadius * kTurn / segmentCount);
        float angle = 0.0f;
        for (uint32_t segment = 0; segment < segments; ++segment) {
            const float x = std::cos(static_cast<double>(angle)), y = std::sin(static_cast<double>(angle));
            AddPosition(mesh, x * ringRadius + centreX, y * ringRadius + centreY, centreZ + rise);
            AddNormal(mesh, x, y, normalZ);
            strip.AddCorners(mesh, pieces.Left(), pieces.Right());
            pieces.Advance();
            angle += kTurn / segmentCount;
        }
        rise = NextRise(rise, height);
    }
    AddBands(mesh, rings - 1, segments);
    mesh->Finish();
}

void __cdecl BuildDome(float radius, cIIndexedMeshBuilder *mesh, float centreX, float centreY, float centreZ,
                       uint32_t segments)
{
    mesh->Reset(false);
    const uint32_t bands = RingsFor(radius);
    const float segmentCount = static_cast<float>(segments);
    float polar = 0.25f * kTurn; // from straight up; the first ring is on the ground
    const float polarStep = polar / static_cast<float>(bands);
    for (uint32_t ring = 0; ring <= bands; ++ring) {
        const float up = std::cos(static_cast<double>(polar)), out = std::sin(static_cast<double>(polar));
        const TileStrip strip(ring);
        TilePieces pieces(radius * kTurn * out / segmentCount);
        float angle = 0.0f;
        for (uint32_t segment = 0; segment < segments; ++segment) {
            const float x = std::cos(static_cast<double>(angle)), y = std::sin(static_cast<double>(angle));
            AddPosition(mesh, x * radius * out + centreX, y * radius * out + centreY, up * radius + centreZ);
            AddNormal(mesh, x * out, y * out, up);
            strip.AddCorners(mesh, pieces.Left(), pieces.Right());
            pieces.Advance();
            angle += kTurn / segmentCount;
        }
        polar -= polarStep;
    }
    AddBands(mesh, bands, segments);
    mesh->Finish();
}

void __cdecl BuildOctagon(float height, float width, cIIndexedMeshBuilder *mesh, float centreX, float centreY,
                          float centreZ)
{
    constexpr uint32_t kSides = 8;
    struct Point {
        float x, y;
    };
    const uint32_t rings = RingsFor(height);
    // The square's corners are cut off a third of the way along, on whole tiles.
    const float cut = std::floor(width / 3.0f);
    const float straight = width - (cut + cut);
    const float half = width * 0.5f, halfStraight = straight * 0.5f;
    const Point corners[kSides] = {{halfStraight, -half}, {half, -halfStraight}, {half, halfStraight}, {halfStraight, half},
                                   {-halfStraight, half}, {-half, halfStraight}, {-half, -halfStraight}, {-halfStraight, -half}};
    // The vertices along a side, by turns one across a corner of the square and one along its side.
    const uint32_t perSide[2] = {static_cast<uint32_t>(std::ceil(cut * kSqrt2)) + 1,
                                 static_cast<uint32_t>(std::ceil(straight)) + 1};
    const uint32_t perRing = 4 * (perSide[0] + perSide[1]);

    mesh->Reset(false);
    for (uint32_t side = 0; side < kSides; ++side) {
        const Point &a = corners[side], &b = corners[(side + 1) % kSides];
        AddNormal(mesh, height * b.y - height * a.y, height * a.x - height * b.x, b.y * a.x - b.x * a.y);
    }

    float rise = 0.0f;
    for (uint32_t ring = 0; ring < rings; ++ring) {
        const float scale = 1.0f - static_cast<float>(ring) / static_cast<float>(rings - 1);
        const TileStrip strip(ring);
        for (uint32_t side = 0; side < kSides; ++side) {
            const Point &a = corners[side], &b = corners[(side + 1) % kSides];
            const Point from{scale * a.x, scale * a.y}, to{scale * b.x, scale * b.y};
            const float length = Length(to.x - from.x, to.y - from.y);
            float left = length;
            for (uint32_t i = 0; i < perSide[side % 2]; ++i) {
                // ORIGINAL-BUG: 0x7a4f2f: the last ring is the tip, with sides of no length, so this is 0 / 0 and its
                // vertices are nowhere: the topmost band is not drawn.
                const float toShare = 1.0f - left / length, fromShare = 1.0f - toShare;
                AddPosition(mesh, centreX + (to.x * toShare + from.x * fromShare),
                            centreY + (to.y * toShare + from.y * fromShare), centreZ + rise);
                strip.AddCorners(mesh, 0.0f, std::min(length, 1.0f));
                left = std::max(0.0f, left - 1.0f);
            }
        }
        rise = NextRise(rise, height);
    }

    for (uint32_t band = 0; band < rings - 1; ++band) {
        NameGroupOf(band, mesh);
        uint32_t left = band * perRing;
        for (uint32_t side = 0; side < kSides; ++side) {
            for (uint32_t i = 0; i < perSide[side % 2] - 1; ++i, ++left)
                AddQuad(mesh, {left, left + 1, left + 1 + perRing, left + perRing}, {side, side, side, side});
            ++left; // the side's last vertex, where the next side has one of its own
        }
    }
    mesh->Finish();
}

// ---- the auto roof tool's plan ----

namespace {

// tRoofObject::mType, as far as this tool uses them.
enum RoofType : int32_t {
    kNoRoofType = 0,
    kTallGable = 3,
    kGable = 4,
    kHipped = 5,
};

constexpr uint32_t kFlatRoofCatalogId = 5;

} // namespace

float TileRect::Aspect() const
{
    const float width = std::max(1.0f, static_cast<float>(Width())), depth = std::max(1.0f, static_cast<float>(Depth()));
    return std::max(width / depth, depth / width);
}

// 0x7a2b61
bool TileRectOrder::operator()(const TileRect &a, const TileRect &b) const
{
    if (a.x0 != b.x0) return a.x0 < b.x0;
    if (a.y0 != b.y0) return a.y0 < b.y0;
    if (a.x1 != b.x1) return a.x1 < b.x1;
    return a.y1 < b.y1;
}

// The destructor (0x7a2b20) is the compiler's: it drops the rectangles and the tiles.
cAutoRoofPlan::cAutoRoofPlan(int32_t width, int32_t height)
    : mTiles(static_cast<size_t>(width * height)), mWidth(width), mHeight(height), mMinX(width - 1), mMinY(height - 1)
{
}

void cAutoRoofPlan::Mark(int32_t x, int32_t y, int8_t quadrants)
{
    mTiles[static_cast<size_t>(mWidth * y + x)] |= quadrants;
    mMinX = std::min(mMinX, x);
    mMinY = std::min(mMinY, y);
    mMaxX = std::max(mMaxX, x);
    mMaxY = std::max(mMaxY, y);
}

int32_t cAutoRoofPlan::FirstMarked(int32_t row) const
{
    for (int32_t x = mMinX; x <= mMaxX; ++x) {
        if (TileAt(x, row) > 0) return x;
    }
    return -1;
}

int32_t cAutoRoofPlan::NextMarked(int32_t row) const
{
    for (int32_t x = mScanColumn; x <= mMaxX; ++x) {
        if (TileAt(x, row) > 0) return x;
    }
    return -1;
}

int32_t cAutoRoofPlan::EndOfRun(int32_t row) const
{
    int32_t x = mScanColumn;
    while (x <= mMaxX && TileAt(x, row) > 0) ++x;
    return x;
}

void cAutoRoofPlan::FindRects()
{
    for (int32_t row = mMinY; row <= mMaxY; ++row) {
        mScanRow = row;
        mScanColumn = FirstMarked(row);
        while (mScanColumn != -1) {
            const int32_t end = EndOfRun(row);
            const TileRect run{mScanColumn, row, end, row + 1, row};
            AddRun(&run);
            mScanColumn = end;
            mScanColumn = NextMarked(row);
        }
        CloseRects();
    }
    FinishRects();
}

void cAutoRoofPlan::AddRun(const TileRect *run)
{
    std::vector<bool> isUncovered(static_cast<size_t>(run->Width()), true);
    const auto cover = [&](const TileRect &rect) {
        std::fill_n(isUncovered.begin() + (rect.x0 - run->x0), rect.Width(), false);
    };

    // A rectangle that the run goes on with below its whole width gets longer. One that sticks out goes on for the part they
    // share, as a new rectangle, and ends here itself. One that only touches the run gives an empty part, left out later.
    TileRectSet longer, parts;
    for (TileRect rect : mOpen) {
        if (rect.x0 >= run->x0 && rect.x1 <= run->x1) {
            ++rect.y1;
            rect.lastRow = run->lastRow;
            cover(rect);
            longer.insert(rect);
        } else if (rect.x1 >= run->x0 && rect.x0 <= run->x1) {
            const TileRect part{std::max(rect.x0, run->x0), rect.y0, std::min(rect.x1, run->x1), rect.y1 + 1, run->lastRow};
            cover(part);
            parts.insert(part);
        }
    }

    for (const TileRect &rect : longer) {
        TileRect before = rect;
        --before.y1;
        mOpen.erase(before);
        mOpen.insert(rect);
    }
    for (const TileRect &part : parts) {
        const bool isAnothers = std::any_of(longer.begin(), longer.end(), [&](const TileRect &rect) {
            return rect.x0 == part.x0 && rect.x1 == part.x1;
        });
        if (!isAnothers) mOpen.insert(part);
    }
    if (std::find(isUncovered.begin(), isUncovered.end(), true) != isUncovered.end()) mOpen.insert(*run);
}

void cAutoRoofPlan::CloseRects()
{
    for (auto rect = mOpen.begin(); rect != mOpen.end();) {
        if (rect->lastRow == mScanRow) {
            ++rect;
        } else {
            mFinished.insert(*rect);
            rect = mOpen.erase(rect);
        }
    }
}

void cAutoRoofPlan::FinishRects()
{
    mFinished.insert(mOpen.begin(), mOpen.end());
    mOpen.clear();
}

void cAutoRoofPlan::DropLongRects(float maxAspect)
{
    std::vector<TileRect> rects(mFinished.begin(), mFinished.end());
    std::sort(rects.begin(), rects.end(), [](const TileRect &a, const TileRect &b) { return a.Aspect() > b.Aspect(); });
    rects.erase(std::remove_if(rects.begin(), rects.end(), [](const TileRect &rect) { return rect.IsEmpty(); }),
                rects.end());
    mFinished.clear();

    std::vector<int32_t> covers(static_cast<size_t>(mWidth * mHeight)); // how many rectangles each tile is in
    const auto forEachCover = [&](const TileRect &rect, auto visit) {
        for (int32_t y = rect.y0; y < rect.y1; ++y) {
            for (int32_t x = rect.x0; x < rect.x1; ++x) visit(covers[static_cast<size_t>(mWidth * y + x)]);
        }
    };
    for (const TileRect &rect : rects) forEachCover(rect, [](int32_t &count) { ++count; });

    // The longest first.
    for (const TileRect &rect : rects) {
        bool isNeeded = true;
        if (rect.Aspect() > maxAspect) {
            isNeeded = false;
            // ORIGINAL-BUG: 0x7a88dc takes a long rectangle off the counts even if it stays, so that one after it may be
            // kept for tiles which this one covers.
            forEachCover(rect, [&](int32_t &count) {
                if (--count <= 0) isNeeded = true;
            });
        }
        if (isNeeded) mFinished.insert(rect);
    }
}

void cAutoRoofPlan::LayFloors(int32_t level, cTSUserToolUndoableRoof *, cTSUserToolUndoableFloorPattern *floors)
{
    const nTSWorld::WorldName pattern{RoofDeckPattern()};
    for (int32_t y = mMinY; y <= mMaxY; ++y) {
        for (int32_t x = mMinX; x <= mMaxX; ++x) {
            const WorldTile tile{x, y, level, TileAt(x, y)};
            if (tile.segments > 0 && floorrules::CanLayFloor(&tile, nullptr, nullptr, true))
                floors->LayFloor(&tile, &pattern);
        }
    }
}

int32_t cAutoRoofPlan::RoofTypeFor(int32_t kind, const TileRect &rect)
{
    switch (kind) {
    case kHippedRoofs: return kHipped;
    case kGableRoofs: return kGable;
    case kMixedRoofs: return rect.Width() >= rect.Depth() ? kHipped : kGable;
    case kCrossGables: return rect.Width() > rect.Depth() ? kTallGable : kGable;
    default: return kNoRoofType;
    }
}

const char *__cdecl RoofDeckPattern()
{
    auto *const flatRoof = static_cast<cITSProductRoof *>(TSGlobals()->GetCatalog()->FindRoof(kFlatRoofCatalogId));
    const char *const pattern = flatRoof ? flatRoof->GetRoofFloorPatternName() : nullptr;
    return pattern ? pattern : "floor_loftcoralsandstone";
}

// ---- the auto roof tool ----

void __cdecl MarkRoom(int16_t room, cAutoRoofPlan *plan)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    cIWorldRoof *const roofs = RoofsOf(world);
    cIPartitionManager *const partitions = world->GetPartitions();

    // Whether the quadrant is in a room, and nothing is built on it.
    const auto needsRoof = [&](const TileQuadrant &quadrant) {
        const WorldTile above{quadrant.x, quadrant.y, quadrant.level + 1, static_cast<int8_t>(quadrant.quadrant)};
        const TileQuadrant quadrantAbove{above.x, above.y, above.level, quadrant.quadrant};
        float centre[3], centreAbove[3];
        worldmath::QuadrantCentre(centre, &quadrant);
        worldmath::QuadrantCentre(centreAbove, &quadrantAbove);
        if (partitions->GetRoomAtPosition(centreAbove, 1, true) != 0) return false;
        if (partitions->GetRoomAtPosition(centre, 0, true) == 0) return false;
        if (world->HasAnyFloor(&above, above.segments, true)) return false;
        return !roofs->HasRoofAt(reinterpret_cast<const WorldPoint *>(centreAbove), true);
    };

    nTSWorld::QuadrantList tiles;
    partitions->GetTiles(room, &tiles, 1);
    for (const TileQuadrant &tile : tiles) {
        for (uint8_t bit = 1; bit <= 8; bit <<= 1) {
            if ((tile.quadrant & bit) && needsRoof({tile.x, tile.y, tile.level, bit}))
                plan->Mark(tile.x, tile.y, static_cast<int8_t>(bit));
        }
    }
}

void __cdecl PlaceAutoRoof(int32_t level, int32_t kind, cTSUserToolUndoableRoof *roofs, cTSUserToolUndoableWall *,
                           cTSUserToolUndoableWall *builtWalls, cTSUserToolUndoableFloorPattern *floors)
{
    constexpr float kMaxAspect = 2.0f;
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const float pitch = RoofsOf(world)->GetPitch();

    nTSWorld::RoomIdSet rooms;
    world->GetPartitions()->GetRoomsOnLevel(level - 1, 1, &rooms);
    cAutoRoofPlan plan(static_cast<int32_t>(world->GetWidthF()), static_cast<int32_t>(world->GetHeightF()));
    for (const int16_t room : rooms) MarkRoom(room, &plan);
    if (kind == kRoofDeck) {
        plan.LayFloors(level, roofs, floors);
        return;
    }
    plan.FindRects();
    plan.DropLongRects(kMaxAspect);

    // The walls go up once all of the roofs are there: a roof wall is left out where another roof is higher.
    struct GableRoof {
        int32_t id;
        WallSegment diagonal; // of its box
    };
    std::vector<GableRoof> gables;
    for (const TileRect &rect : plan.Rects()) {
        const auto x0 = static_cast<float>(rect.x0), y0 = static_cast<float>(rect.y0);
        const auto x1 = static_cast<float>(rect.x1), y1 = static_cast<float>(rect.y1);
        const nTSWorld::tRoofCorner corner0{x0, y0, static_cast<uint32_t>(level)};
        const nTSWorld::tRoofCorner corner1{x1, y1, static_cast<uint32_t>(level)};
        const int32_t type = cAutoRoofPlan::RoofTypeFor(kind, rect);
        int32_t id;
        roofplacement::AddRoof(&corner0, &corner1, type, &id, roofs, false, pitch, static_cast<uint32_t>(kind));
        if (type == kGable || type == kTallGable) gables.push_back({id, {{x0, y0, level}, {x1, y1, level}}});
    }
    for (const auto &[id, box] : gables) {
        roofplacement::PlaceGableWalls(id, box.from.x, box.to.x, box.from.y, box.to.y, box.from.level, nullptr, builtWalls);
    }
}

} // namespace roofgeometry
