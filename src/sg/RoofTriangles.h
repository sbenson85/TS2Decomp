#pragma once
// The roof triangles (scenegraph row LT3i; lanes 261116g, 261117f, 261117j, 261126ad; real classes since lane 261210b):
// the polygons a roof face hands to its mesh builder, one per half of a grid cell. The roofs build one on their own
// stack and call Emit; leaving the scope releases the owner (src/sg/cGableRoof.cpp BuildTriangle and the other roofs'
// slot 14 bodies).
//
// Class tree (vtable, constructor; the game's RTTI names):
//   nTSSG::cBasePolygon 0xdc25c4 (0x4129e0), abstract: slots 1 and 2 are _purecall
//     cBaseEvenTriangleFirst 0xdc25d4 (0x4125a0)
//       cSnowEvenTriangleFirst 0xdc25e4 (0x413260)
//       cEvenTriangleFirstGable 0xdc25f4 (0x412a20)
//         cEvenTriangleFirstHalfGable 0xdc2a14 (0x412ae0)
//         cEvenTriangleFirstHipped 0xdc2774 (0x412b90)
//           cEvenTriangleFirstHalfHipped 0xdc2b34 (0x412b30)
//           cEvenTriangleFirstMansard 0xdc28c4 (0x412be0)
//     and the same for cBaseEvenTriangleSecond 0xdc263c, cBaseOddTriangleFirst 0xdc26a4,
//     cBaseOddTriangleSecond 0xdc270c
//     (the tables are listed with the aliases below).
// "Even" cells split along the rising diagonal, "odd" ones along the falling one; "first" and "second" are the two
// halves. cRoofTriangle is ours: the game has no class between cBasePolygon and the four base triangles, which each
// repeat the cell fields; it holds them once.
//
// The owner's index sinks (sg/cIndexedMeshBuilder.h): a triangle hands its three corners' vertex indices to
// AddPositionIndex (slot 1), one normal index per corner to AddNormalIndex (slot 0: the face id, or the corners for the
// snow triangles' smooth layer) and texture-coordinate indices to AddTexCoordIndex (slot 2). Meanings tentative.
#include "gz/cRZAutoRefCount.h"
#include "sg/RoofFaces.h"
#include "sg/cIndexedMeshBuilder.h"

#include <cstddef>
#include <cstdint>
#include <new>

namespace nTSSG {

using nGZSceneGraph::cIIndexedMeshBuilder;

// The roof's height grid (a vector of floats: begin, end): one height per vertex, xs per row.
struct tRoofHeightGrid {
    const float *mBegin;
    const float *mEnd;
};

// One of a gable triangle's three edge records: the roof's own (sg/RoofFaces.h). In flags, bit 0 marks the edge, bit 1
// a hip edge, bit 2 a covered edge (tentative).
using tTriangleEdge = RoofEdgeRecord;

// A polygon of the scene graph's triangulated surfaces: its id (the roof face's side) and the mesh builder it feeds.
// The constructor (0x4129e0, ret 8) counts the owner through its virtual base; the (inlined, non-virtual) destructor
// releases it: the roofs' slot 14 bodies release +8 through the virtual base after Emit, under their own unwind state
// (e.g. 0x3e2399 .. 0x3e23bd in 0x3e1f50).
class cBasePolygon {
public:
    cBasePolygon(uint32_t id, cIIndexedMeshBuilder *owner);

    // Slot 0 (0x413360): the id as the normal index of each of the three corners (no null check on the owner).
    virtual void AddNormalIndices();
    virtual void AddPositionIndices() = 0; // slot 1
    virtual void AddTexCoordIndices() = 0; // slot 2

    // 0x413510 (ret 0): the owner opens a group, the polygon hands its positions, normals and texture coordinates
    // (slots 1, 0, 2), the owner commits the group.
    void Emit();
    void BeginGroup(); // 0x413e20: the owner's MarkUnknown when there is one
    void EndGroup();   // 0x4145e0: the owner's CommitGroup when there is one

    uint32_t mId;                                 // +4
    cRZAutoRefCount<cIIndexedMeshBuilder> mOwner; // +8

protected:
    // Not virtual: the game never deletes a polygon through this base (every triangle lives on a roof's stack and is
    // destroyed as its own type), so the destructor is kept out of reach from outside the family.
    ~cBasePolygon() = default;
};

// The cell fields every base triangle's constructor stores, and the helpers the derived triangles share.
class cRoofTriangle : public cBasePolygon {
public:
    // The base constructors' nine words (__thiscall, ret 0x24): id, owner, flipped, xs, ys, column, row, first vertex,
    // heights.
#define ROOF_TRIANGLE_CTOR_ARGS                                                                                        \
    uint32_t id, cIIndexedMeshBuilder *owner, int32_t flipped, uint32_t xs, uint32_t ys, int32_t column, int32_t row,  \
        int32_t firstVertex, const tRoofHeightGrid *heights
    cRoofTriangle(ROOF_TRIANGLE_CTOR_ARGS);

    // 0x4147b0 (ret 8): a texture corner, mirrored when the byte is set (0 -> 1, 10 <-> 11, any other -> 0).
    uint32_t MirrorCorner(uint32_t corner, uint8_t mirrored) const;

    int32_t mFlipped;                // +0xc: the cell seen from below (tentative): the corners in the other winding
    uint32_t mColumns;               // +0x10 (xs: vertices per grid row)
    uint32_t mRows;                  // +0x14 (ys)
    int32_t mColumn;                 // +0x18
    int32_t mRow;                    // +0x1c
    int32_t mFirstVertex;            // +0x20
    const tRoofHeightGrid *mHeights; // +0x24
    float mNormal[3];                // +0x28 (z always 1)

protected:
    // Corner (dx, dy) of the cell: (mRow + dy) * xs + mFirstVertex + mColumn + dx.
    uint32_t CornerIndex(int32_t dx, int32_t dy) const;
    // The three corners to the owner's AddPositionIndex, in the other order when flipped (the base triangles' slot 1).
    void AddCornerPositions(const int32_t (&corners)[3][2]);
    // The three corners as texture coordinates, set 0 then set 1; nothing when flipped (the base triangles' slot 2).
    void AddCornerTexCoords(const int32_t (&corners)[3][2]);
    // The three corners as normal indices; nothing when flipped (the snow triangles' slot 0).
    void AddCornerNormals(const int32_t (&corners)[3][2]);

    // The heights of the cell's corners. When the grid holds exactly (xs - 4) * (ys - 4) heights (the roof without
    // its two-vertex margin), the cell moves in by 2 and is clamped into that smaller grid.
    struct Corners {
        const float *data;
        int32_t stride, column, row;
        float At(int32_t dx, int32_t dy) const;
    };
    Corners CellCorners() const;

    // The slot 16 spans (Span below), as floats.
    float GableSpan() const;      // 0x4145f0: the smaller of xs / 2 and ys / 2
    float HalfGableSpan() const;  // 0x414640: the smaller of xs - 1 and ys - 1 (unsigned)
    float HalfHippedSpan() const; // 0x414690: min(max(ys / 2, xs / 2), HalfGableSpan())
    // 0x414720: the smaller of xs / 2 and ys / 2 (unsigned), less one, as a signed integer, as a float capped at 6 (so
    // -1 for a grid under two vertices across).
    float MansardSpan() const;
};
static_assert(offsetof(cRoofTriangle, mId) == 4 && offsetof(cRoofTriangle, mOwner) == 8 &&
                  offsetof(cRoofTriangle, mFlipped) == 0xc && offsetof(cRoofTriangle, mHeights) == 0x24 &&
                  sizeof(cRoofTriangle) == 0x34,
              "layout");

// The four base triangles: each constructor works out the face normal from the heights at the cell's corners; slot 1
// hands the corners as positions, slot 2 as texture coordinates.
class cBaseEvenTriangleFirst : public cRoofTriangle { // corners (0,0) (1,1) (0,1)
public:
    cBaseEvenTriangleFirst(ROOF_TRIANGLE_CTOR_ARGS); // 0x4125a0
    void AddPositionIndices() override;              // 0x413540
    void AddTexCoordIndices() override;              // 0x413800
    static constexpr int32_t kCorners[3][2] = {{0, 0}, {1, 1}, {0, 1}};
};
class cBaseEvenTriangleSecond : public cRoofTriangle { // corners (0,0) (1,0) (1,1)
public:
    cBaseEvenTriangleSecond(ROOF_TRIANGLE_CTOR_ARGS); // 0x4126b0
    void AddPositionIndices() override;               // 0x4135e0
    void AddTexCoordIndices() override;               // 0x4138c0
    static constexpr int32_t kCorners[3][2] = {{0, 0}, {1, 0}, {1, 1}};
};
class cBaseOddTriangleFirst : public cRoofTriangle { // corners (0,0) (1,0) (0,1)
public:
    cBaseOddTriangleFirst(ROOF_TRIANGLE_CTOR_ARGS); // 0x4127c0
    void AddPositionIndices() override;             // 0x4136a0
    void AddTexCoordIndices() override;             // 0x413990
    static constexpr int32_t kCorners[3][2] = {{0, 0}, {1, 0}, {0, 1}};
};
class cBaseOddTriangleSecond : public cRoofTriangle { // corners (1,0) (1,1) (0,1)
public:
    cBaseOddTriangleSecond(ROOF_TRIANGLE_CTOR_ARGS); // 0x4128d0
    void AddPositionIndices() override;              // 0x413740
    void AddTexCoordIndices() override;              // 0x413a50
    static constexpr int32_t kCorners[3][2] = {{1, 0}, {1, 1}, {0, 1}};
};

// The snow triangles (0x413260, 0x4132a0, 0x4132e0, 0x413320; 0x34 bytes): the base triangle with the corners as
// normal indices (slot 0: 0x413390, 0x4133f0, 0x413450, 0x4134b0), a smooth layer. The snow roofs' top faces build
// them (src/sg/DiagonalSnowTopFaces.cpp, src/sg/SquareSnowTopFaces.h).
template <class Base> class tTriangleSnow : public Base {
public:
    tTriangleSnow(ROOF_TRIANGLE_CTOR_ARGS);
    void AddNormalIndices() override;
};
using cSnowEvenTriangleFirst = tTriangleSnow<cBaseEvenTriangleFirst>;   // 0xdc25e4
using cSnowEvenTriangleSecond = tTriangleSnow<cBaseEvenTriangleSecond>; // 0xdc264c
using cSnowOddTriangleFirst = tTriangleSnow<cBaseOddTriangleFirst>;     // 0xdc26b4
using cSnowOddTriangleSecond = tTriangleSnow<cBaseOddTriangleSecond>;   // 0xdc271c
static_assert(sizeof(cSnowEvenTriangleFirst) == 0x34, "layout");

// ---- The gables ----
// A gable picks its texture coordinate (mTexCoord) and mirror flag (mMirrored) from its covered edges and the face
// normal's facing, then hands three texture indices to the owner. Its fields come in two layouts: A
// (cEvenTriangleFirstGable only, 0x68 bytes: the three cleared bytes right after the mirror byte) and B (the other
// three, 0x6c bytes: the cleared bytes after mUnidentified3c).
template <class Base> struct tGableFields { // layout B
    uint32_t mTexCoord;         // +0x34
    uint8_t mMirrored;          // +0x38: the corners are mirrored (MirrorCorner); cleared when an edge is marked
    uint8_t mPadAfterMirror[3]; // +0x39 (not written)
    // +0x3c UNKNOWN: a constructor argument the gable constructors store (0x412a20, 0x412c30, 0x412e40, 0x413050) and
    // none of the family's slots (0x413b20-0x4159b0) reads; the gable roof hands 0.
    uint32_t mUnidentified3c;
    uint8_t mCleared[3];      // +0x40
    uint8_t mPadAfterCleared; // +0x43 (not written)
    tTriangleEdge mEdges[3];  // +0x44
    uint32_t mCount;          // +0x5c: the number of other covered edges
    float mNormalCopy[3];     // +0x60: the normal the texture corners follow (slot 3 sets it)
};
template <> struct tGableFields<cBaseEvenTriangleFirst> { // layout A
    uint32_t mTexCoord;       // +0x34
    uint8_t mMirrored;        // +0x38
    uint8_t mCleared[3];      // +0x39
    uint32_t mUnidentified3c; // +0x3c (as layout B's)
    tTriangleEdge mEdges[3];  // +0x40
    uint32_t mCount;          // +0x58
    float mNormalCopy[3];     // +0x5c
};

// The gable constructors (__thiscall, 13 words, ret 0x34): the base's nine, then a word (mUnidentified3c), the mirror
// byte (zero-extended), the edge records to copy (or null) and their count. mTexCoord starts at 0x3c and the normal is
// copied.
#define ROOF_GABLE_CTOR_ARGS                                                                                           \
    ROOF_TRIANGLE_CTOR_ARGS, uint32_t unidentified3c, uint32_t mirrored, const tTriangleEdge *edges, uint32_t count

// The per-gable tables (src/sg/RoofTriangles.slots.cpp), keyed by the base triangle.
struct tGablePick {
    enum Form : uint8_t {
        // raised 1: one covered edge `edge` (with count 1) -> byte; raised 2: edges `other` and `last` -> byte 0
        kPair,
        kSingle // the pair flag -> byte; else edge `edge` covered: count 2 -> byte 0, else -> byte `other`
    } form;
    uint8_t edge, byte, other, last;
};
struct tGableTraits {
    uint32_t flippedCoords[3]; // slot 2 on a flipped triangle: the three indices
    bool fixedTexCoord;        // slot 2 facing nowhere: 0x3c three times (the even gables) or mTexCoord (the odd ones)
    tGablePick picks[4];       // slots 5-8
    uint8_t corners[4][3];     // slots 9-12: the corners, mirrored, plus mTexCoord
    uint8_t pair[2];           // slot 15: the two edges
};
template <class Base> struct tGableTraitsOf;

template <class Base> class tTriangleGable : public Base, public tGableFields<Base> {
public:
    tTriangleGable(ROOF_GABLE_CTOR_ARGS);

    void AddTexCoordIndices() override;                                // 2
    virtual void SetNormalCopy(float x, float y, float z);             // 3
    virtual void ChooseTexCoord();                                     // 4 (0x413e30, one body for both layouts)
    virtual void PickXPositive(int32_t marked, int32_t raised, uint8_t both); // 5
    virtual void PickXNegative(int32_t marked, int32_t raised, uint8_t both); // 6
    virtual void PickYPositive(int32_t marked, int32_t raised, uint8_t both); // 7
    virtual void PickYNegative(int32_t marked, int32_t raised, uint8_t both); // 8
    virtual void AddCornersXNegative();                                // 9
    virtual void AddCornersXPositive();                                // 10
    virtual void AddCornersYNegative();                                // 11
    virtual void AddCornersYPositive();                                // 12
    virtual int32_t CountMarked();                                     // 13 (calls slot 16 first, its result unused)
    virtual int32_t CountRaised();                                     // 14
    virtual bool PairRaised();                                         // 15
    virtual float Span();                                              // 16 (0x4145f0, GableSpan)

private:
    void Pick(int32_t marked, int32_t raised, uint8_t both, const tGablePick &p);
    void AddCorners(const uint8_t (&corners)[3]);
};
using cEvenTriangleFirstGable = tTriangleGable<cBaseEvenTriangleFirst>;   // 0xdc25f4
using cEvenTriangleSecondGable = tTriangleGable<cBaseEvenTriangleSecond>; // 0xdc265c
using cOddTriangleFirstGable = tTriangleGable<cBaseOddTriangleFirst>;     // 0xdc26c4
using cOddTriangleSecondGable = tTriangleGable<cBaseOddTriangleSecond>;   // 0xdc272c
static_assert(offsetof(cEvenTriangleFirstGable, mTexCoord) == 0x34 &&
                  offsetof(cEvenTriangleFirstGable, mEdges) == 0x40 && sizeof(cEvenTriangleFirstGable) == 0x68,
              "layout A");
static_assert(offsetof(cEvenTriangleSecondGable, mTexCoord) == 0x34 &&
                  offsetof(cEvenTriangleSecondGable, mEdges) == 0x44 && sizeof(cEvenTriangleSecondGable) == 0x6c,
              "layout B");
static_assert(offsetof(cEvenTriangleFirstGable, mMirrored) == offsetof(cEvenTriangleSecondGable, mMirrored),
              "slot 4 is one body for both layouts");

// The half-gable triangles (0x412ae0, 0x412cf0, 0x412f00, 0x413110): the gable but for slot 16 (0x414640).
template <class Base> class tTriangleHalfGable : public tTriangleGable<Base> {
public:
    tTriangleHalfGable(ROOF_GABLE_CTOR_ARGS);
    float Span() override;
};
using cEvenTriangleFirstHalfGable = tTriangleHalfGable<cBaseEvenTriangleFirst>;   // 0xdc2a14
using cEvenTriangleSecondHalfGable = tTriangleHalfGable<cBaseEvenTriangleSecond>; // 0xdc2a5c
using cOddTriangleFirstHalfGable = tTriangleHalfGable<cBaseOddTriangleFirst>;     // 0xdc2aa4
using cOddTriangleSecondHalfGable = tTriangleHalfGable<cBaseOddTriangleSecond>;   // 0xdc2aec

// ---- The hipped triangles (0x412b90, 0x412da0, 0x412fb0, 0x4131c0; lane 261117f) ----
// A hipped triangle's edges carry a second bit, bit 1 (a hip edge, tentative). Slot 4 counts them (slot 17) and picks
// the texture coordinate by that count: none, the gable's slot 4; one, slot 18; two, slot 19. Slots 18 and 19 test the
// copied normal's lean (sg/RoofFaces.h, the NormalLeans tests) and pick from the covered edges as the gables do. The
// diagonal and square hipped and pagoda roofs build them. Meanings tentative.
enum class tLean : uint8_t { kNegX, kNegY, kPosX, kPosY };
struct tHipPick { // slot 18, one per lean in the order -y, -x, +x, +y
    enum Form : uint8_t {
        kPair,     // raised 2: edges `a` and `b` covered -> 0x18; raised 1, count 1, edge `edge` covered -> 0x3e
        kHip,      // hip edge `hip` (kNoHip: none) not a hip -> !byte; the pair flag -> 0x28; raised 1, edge covered:
                   // count 2 -> 0x18, count 1 -> 0x3e
        kHipEither // as kHip, but when `hip` is not a hip and raised 1, count 1 and `edge` or `hip` covered: 0x3e, the
                   // byte left as it was
    } form;
    uint8_t hip, a, b, edge, byte;
    static constexpr uint8_t kNoHip = 0xff;
};
struct tHipTest { // slot 19, two leans tested in order
    tLean lean;
    bool ridge; // facing the ridge: nothing picked -> 0x52, byte 0
    uint8_t edge, a, b;
};
struct tHippedTraits {
    tHipPick one[4];
    tHipTest two[2];
};
template <class Base> struct tHippedTraitsOf;

template <class Base> class tTriangleHipped : public tTriangleGable<Base> {
public:
    tTriangleHipped(ROOF_GABLE_CTOR_ARGS);

    void ChooseTexCoord() override;  // 4 (0x413ef0, one body for the whole family)
    virtual int32_t CountHips();     // 17 (0x414df0 layout A, 0x414e20 layout B)
    virtual void ChooseOneHip();     // 18
    virtual void ChooseTwoHips();    // 19

private:
    void PickOne(int32_t marked, int32_t raised, uint8_t both, const tHipPick &p);
};
using cEvenTriangleFirstHipped = tTriangleHipped<cBaseEvenTriangleFirst>;   // 0xdc2774
using cEvenTriangleSecondHipped = tTriangleHipped<cBaseEvenTriangleSecond>; // 0xdc27c8
using cOddTriangleFirstHipped = tTriangleHipped<cBaseOddTriangleFirst>;     // 0xdc281c
using cOddTriangleSecondHipped = tTriangleHipped<cBaseOddTriangleSecond>;   // 0xdc2870

// The half hipped triangles (0x412b30, 0x412d40, 0x412f50, 0x413160; lane 261117f): the hipped triangle, the roof's
// two rise bytes (the scene roof's own corners: x1 > x0, y1 > y0; handed in as whole words whose upper bytes are
// stale, only the low byte stored; lane 261212p) right after the hipped layout, and their own span (slot 16, 0x414690).
#define ROOF_HALF_HIPPED_CTOR_ARGS                                                                                     \
    ROOF_TRIANGLE_CTOR_ARGS, uint32_t risesX, uint32_t risesY, uint32_t unidentified3c, uint32_t mirrored,             \
        const tTriangleEdge *edges, uint32_t count
template <class Base> class tTriangleHalfHipped : public tTriangleHipped<Base> {
public:
    tTriangleHalfHipped(ROOF_HALF_HIPPED_CTOR_ARGS);
    float Span() override;
    uint8_t mRisesX; // +0x68 (layout A) or +0x6c (layout B)
    uint8_t mRisesY;
};
using cEvenTriangleFirstHalfHipped = tTriangleHalfHipped<cBaseEvenTriangleFirst>;   // 0xdc2b34
using cEvenTriangleSecondHalfHipped = tTriangleHalfHipped<cBaseEvenTriangleSecond>; // 0xdc2b88
using cOddTriangleFirstHalfHipped = tTriangleHalfHipped<cBaseOddTriangleFirst>;     // 0xdc2bdc
using cOddTriangleSecondHalfHipped = tTriangleHalfHipped<cBaseOddTriangleSecond>;   // 0xdc2c30
static_assert(offsetof(cEvenTriangleFirstHalfHipped, mRisesX) == 0x68 &&
                  offsetof(cEvenTriangleSecondHalfHipped, mRisesX) == 0x6c &&
                  offsetof(cOddTriangleSecondHalfHipped, mRisesY) == 0x6d &&
                  sizeof(cOddTriangleFirstHalfHipped) == 0x70,
              "layout");

// The mansard triangles (0x412be0, 0x412df0, 0x413000, 0x413210; lane 261126ad): the hipped triangle but for slot 16
// (0x414720). The mansard roof's slot 14 body (0x3e4b00) builds them.
template <class Base> class tTriangleMansard : public tTriangleHipped<Base> {
public:
    tTriangleMansard(ROOF_GABLE_CTOR_ARGS);
    float Span() override;
};
using cEvenTriangleFirstMansard = tTriangleMansard<cBaseEvenTriangleFirst>;   // 0xdc28c4
using cEvenTriangleSecondMansard = tTriangleMansard<cBaseEvenTriangleSecond>; // 0xdc2918
using cOddTriangleFirstMansard = tTriangleMansard<cBaseOddTriangleFirst>;     // 0xdc296c
using cOddTriangleSecondMansard = tTriangleMansard<cBaseOddTriangleSecond>;   // 0xdc29c0
static_assert(sizeof(cEvenTriangleFirstMansard) == 0x68 && sizeof(cOddTriangleSecondMansard) == 0x6c, "layout");

// The hooks' entry points (src/hook/tables/RoofTriangles.cpp): the constructors, as placement new on the caller's
// block, and the slot bodies the game's own code still reaches, as qualified calls.
template <class T> struct RoofTriangleAdapters {
    static T *__fastcall Construct(void *memory, void *, uint32_t id, cIIndexedMeshBuilder *owner, int32_t flipped,
                                  uint32_t xs, uint32_t ys, int32_t column, int32_t row, int32_t firstVertex,
                                  const tRoofHeightGrid *heights)
    {
        return ::new (memory) T(id, owner, flipped, xs, ys, column, row, firstVertex, heights);
    }
    static T *__fastcall ConstructGable(void *memory, void *, uint32_t id, cIIndexedMeshBuilder *owner, int32_t flipped,
                                       uint32_t xs, uint32_t ys, int32_t column, int32_t row, int32_t firstVertex,
                                       const tRoofHeightGrid *heights, uint32_t unidentified3c, uint32_t mirrored,
                                       const tTriangleEdge *edges, uint32_t count)
    {
        return ::new (memory) T(id, owner, flipped, xs, ys, column, row, firstVertex, heights, unidentified3c,
                                mirrored, edges, count);
    }
    static T *__fastcall ConstructHalfHipped(void *memory, void *, uint32_t id, cIIndexedMeshBuilder *owner,
                                            int32_t flipped, uint32_t xs, uint32_t ys, int32_t column, int32_t row,
                                            int32_t firstVertex, const tRoofHeightGrid *heights, uint32_t risesX,
                                            uint32_t risesY, uint32_t unidentified3c, uint32_t mirrored,
                                            const tTriangleEdge *edges, uint32_t count)
    {
        return ::new (memory) T(id, owner, flipped, xs, ys, column, row, firstVertex, heights, risesX, risesY,
                                unidentified3c, mirrored, edges, count);
    }
    static void __fastcall AddNormalIndices(T *self, void *)
    {
        [[msvc::forceinline_calls]] self->T::AddNormalIndices();
    }
    static void __fastcall AddPositionIndices(T *self, void *)
    {
        [[msvc::forceinline_calls]] self->T::AddPositionIndices();
    }
    static void __fastcall SetNormalCopy(T *self, void *, float x, float y, float z)
    {
        [[msvc::forceinline_calls]] self->T::SetNormalCopy(x, y, z);
    }
};

// Instantiated once, in src/sg/RoofTriangles.slots.cpp.
#define ROOF_TRIANGLE_FAMILY(X)                                                                                        \
    X(cBaseEvenTriangleFirst) X(cBaseEvenTriangleSecond) X(cBaseOddTriangleFirst) X(cBaseOddTriangleSecond)
#define ROOF_TRIANGLE_EXTERN(Base)                                                                                     \
    extern template class tTriangleSnow<Base>;                                                                         \
    extern template class tTriangleGable<Base>;                                                                        \
    extern template class tTriangleHalfGable<Base>;                                                                    \
    extern template class tTriangleHipped<Base>;                                                                       \
    extern template class tTriangleHalfHipped<Base>;                                                                   \
    extern template class tTriangleMansard<Base>;
ROOF_TRIANGLE_FAMILY(ROOF_TRIANGLE_EXTERN)
#undef ROOF_TRIANGLE_EXTERN

} // namespace nTSSG

// Our constructors by C name (the /alternatename lines in src/sg/RoofTriangles.slots.cpp), for the tests' stand-ins.
extern "C" const uint8_t nTSSG_cBaseEvenTriangleFirst_Constructor;
extern "C" const uint8_t nTSSG_cBaseEvenTriangleSecond_Constructor;
extern "C" const uint8_t nTSSG_cBaseOddTriangleFirst_Constructor;
extern "C" const uint8_t nTSSG_cBaseOddTriangleSecond_Constructor;
extern "C" const uint8_t nTSSG_cSnowEvenTriangleFirst_Constructor;
extern "C" const uint8_t nTSSG_cSnowEvenTriangleSecond_Constructor;
extern "C" const uint8_t nTSSG_cSnowOddTriangleFirst_Constructor;
extern "C" const uint8_t nTSSG_cSnowOddTriangleSecond_Constructor;
extern "C" const uint8_t nTSSG_cEvenTriangleFirstGable_Constructor;
extern "C" const uint8_t nTSSG_cEvenTriangleSecondGable_Constructor;
extern "C" const uint8_t nTSSG_cOddTriangleFirstGable_Constructor;
extern "C" const uint8_t nTSSG_cOddTriangleSecondGable_Constructor;
extern "C" const uint8_t nTSSG_cEvenTriangleFirstHalfGable_Constructor;
extern "C" const uint8_t nTSSG_cEvenTriangleSecondHalfGable_Constructor;
extern "C" const uint8_t nTSSG_cOddTriangleFirstHalfGable_Constructor;
extern "C" const uint8_t nTSSG_cOddTriangleSecondHalfGable_Constructor;
extern "C" const uint8_t nTSSG_cEvenTriangleFirstHipped_Constructor;
extern "C" const uint8_t nTSSG_cEvenTriangleSecondHipped_Constructor;
extern "C" const uint8_t nTSSG_cOddTriangleFirstHipped_Constructor;
extern "C" const uint8_t nTSSG_cOddTriangleSecondHipped_Constructor;
extern "C" const uint8_t nTSSG_cEvenTriangleFirstHalfHipped_Constructor;
extern "C" const uint8_t nTSSG_cEvenTriangleSecondHalfHipped_Constructor;
extern "C" const uint8_t nTSSG_cOddTriangleFirstHalfHipped_Constructor;
extern "C" const uint8_t nTSSG_cOddTriangleSecondHalfHipped_Constructor;
extern "C" const uint8_t nTSSG_cEvenTriangleFirstMansard_Constructor;
extern "C" const uint8_t nTSSG_cEvenTriangleSecondMansard_Constructor;
extern "C" const uint8_t nTSSG_cOddTriangleFirstMansard_Constructor;
extern "C" const uint8_t nTSSG_cOddTriangleSecondMansard_Constructor;
