#pragma once
// nTSRoofModule: the roof geometry module's triangles (lane 261215h, campaign world-lot). RVAs 1.18.0.187.
//
// The roof builders (0x7a5968, 0x7a5d29, 0x7a6422) cover each cell of a roof's height grid with two triangles. A
// triangle is built on the builder's stack, works out its face normal from the grid's heights, and Emit hands its three
// corners to the mesh builder: a position index and a texture index each, and one normal index for the whole face. The
// texture index names a corner of a tile in the roof texture's atlas; the gable, hipped and mansard classes differ only
// in how they recognise ridge and hip cells, which have tiles of their own.
//
// These are the module's own classes, simpler than the scene graph's nTSSG::cRoofTriangle family
// (src/sg/RoofTriangles.h), which shares their names and two of their bodies. In the original they are at global scope;
// the namespace keeps the two families apart.
//
//   cBasePolygon > cRoofTriangle (ours) > cBase{Even,Odd}Triangle{First,Second}
//     > ...Gable > ...HalfGable
//                > ...Hipped > ...HalfHipped
//                            > ...Mansard
//
// "Even" and "odd" are the parity of row + column, which decides the diagonal a cell is split along: from (0,0) to
// (1,1) on an even cell, from (1,0) to (0,1) on an odd one.
#include "gz/cRZAutoRefCount.h"
#include "sg/cIndexedMeshBuilder.h"

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <new>
#include <vector>

namespace nTSRoofModule {

using nGZSceneGraph::cIIndexedMeshBuilder;

// Where a triangle lies: what every constructor takes first (nine words on the stack, in this order).
struct tRoofCell {
    uint32_t id;                       // the face's normal index
    cIIndexedMeshBuilder *owner;       // the mesh being built (counted while the triangle lives)
    int32_t flipped;                   // the corners in the other winding
    uint32_t columns, rows;            // the height grid's size, in vertices
    uint32_t column, row;              // the cell
    uint32_t firstVertex;              // the mesh's index of the grid's first vertex
    const std::vector<float> *heights; // the grid, row by row
};
static_assert(sizeof(tRoofCell) == 0x24, "passed by value, as nine words");

// A corner of a cell.
struct tCorner {
    uint32_t dx, dy;
};

class cBasePolygon { // 0xdfe830 (both slots pure)
public:
    cBasePolygon(uint32_t id, cIIndexedMeshBuilder *owner) : mId(id), mOwner(owner) {} // 0x7a2490

    virtual void AddPositionIndices() = 0; // 0
    virtual void AddTexCoordIndices() = 0; // 1

    void Emit();             // 0x7a2bd5: the triangle as a group of the owner's
    void AddNormalIndices(); // 0x413360 (folded with nTSSG::cBasePolygon's): the id for each of the three corners

protected:
    // Not virtual: every triangle lives on a roof builder's stack and is destroyed as its own type.
    ~cBasePolygon() = default;

    uint32_t mId;                                 // +4
    cRZAutoRefCount<cIIndexedMeshBuilder> mOwner; // +8
};

// What the four base triangles have in common.
class cRoofTriangle : public cBasePolygon {
protected:
    explicit cRoofTriangle(const tRoofCell &cell);
    ~cRoofTriangle() = default;

    // The owner's index of a corner.
    uint32_t VertexIndex(tCorner corner) const;
    float HeightAt(tCorner corner) const;
    // The corners to the owner as positions, in the other order when flipped.
    void AddCornerPositions(const tCorner (&corners)[3]);
    // The face normal (not normalised, z always 1): the cross product of the two edges leaving corners[origin].
    void SetFaceNormal(const tCorner (&corners)[3], int origin);

    int32_t mFlipped;                   // +0xc
    uint32_t mColumns;                  // +0x10
    uint32_t mRows;                     // +0x14
    uint32_t mColumn;                   // +0x18
    uint32_t mRow;                      // +0x1c
    uint32_t mFirstVertex;              // +0x20
    const std::vector<float> *mHeights; // +0x24
    float mNormal[3];                   // +0x28
};
static_assert(sizeof(cRoofTriangle) == 0x34, "layout");

class cBaseEvenTriangleFirst : public cRoofTriangle { // 0xdfe83c
public:
    static constexpr tCorner kCorners[3] = {{0, 0}, {1, 1}, {0, 1}};
    static constexpr uint32_t kFirstTile = 0x3c; // a triangle's tile until ChooseTile
    explicit cBaseEvenTriangleFirst(const tRoofCell &cell); // 0x7a21d0
    void AddPositionIndices() override;                     // 0x413540 (folded with nTSSG's)
protected:
    ~cBaseEvenTriangleFirst() = default;
};
class cBaseEvenTriangleSecond : public cRoofTriangle { // 0xdfe874
public:
    static constexpr tCorner kCorners[3] = {{0, 0}, {1, 0}, {1, 1}};
    static constexpr uint32_t kFirstTile = 0x3c; // a triangle's tile until ChooseTile
    explicit cBaseEvenTriangleSecond(const tRoofCell &cell); // 0x7a2273
    void AddPositionIndices() override;                      // 0x7a2c06
protected:
    ~cBaseEvenTriangleSecond() = default;
};
class cBaseOddTriangleFirst : public cRoofTriangle { // 0xdfe8ac
public:
    static constexpr tCorner kCorners[3] = {{0, 0}, {1, 0}, {0, 1}};
    static constexpr uint32_t kFirstTile = 0x50; // a triangle's tile until ChooseTile
    explicit cBaseOddTriangleFirst(const tRoofCell &cell); // 0x7a2329
    void AddPositionIndices() override;                    // 0x4136a0 (folded with nTSSG's)
protected:
    ~cBaseOddTriangleFirst() = default;
};
class cBaseOddTriangleSecond : public cRoofTriangle { // 0xdfe8e4
public:
    static constexpr tCorner kCorners[3] = {{1, 0}, {1, 1}, {0, 1}};
    static constexpr uint32_t kFirstTile = 0x50; // a triangle's tile until ChooseTile
    explicit cBaseOddTriangleSecond(const tRoofCell &cell); // 0x7a23e1
    void AddPositionIndices() override;                     // 0x7a2cb8
protected:
    ~cBaseOddTriangleSecond() = default;
};

// What CountRidgeCorners and CountHipCorners found at a corner.
enum tCornerFlag { kOnRidge = 0, kOnHip = 1 };
using tCornerFlags = std::bitset<5>;

// A gable triangle's own fields. The even first triangle has its two unused bytes before the tile variant, the other
// three have them after it.
template <class Base> struct tGableFields {
    uint32_t mTexCoord = Base::kFirstTile; // +0x34: the atlas index of the tile's first corner
    bool mMirrored;                        // +0x38: the tile's left and right swapped
    uint32_t mTileVariant;                 // +0x3c: which plain tile (the builders draw 0 or 1, 0x7a9f4b)
    // Unused: the gable constructors clear these two bytes (0x7a2641) and nothing reads them.
    bool mUnused40 = false;
    bool mUnused41 = false;
    bool mSpansLargerHalf;        // +0x42
    tCornerFlags mCornerFlags[3]; // +0x44: in the order of kCorners
    float mTileNormal[3];         // +0x50: the normal the tile is turned by (the face's own until SetTileNormal)
};
template <> struct tGableFields<cBaseEvenTriangleFirst> {
    uint32_t mTexCoord = cBaseEvenTriangleFirst::kFirstTile; // +0x34
    bool mMirrored;                                          // +0x38
    // Unused, as the other layout's (0x7a24c5).
    bool mUnused39 = false;
    bool mUnused3a = false;
    uint32_t mTileVariant;        // +0x3c
    bool mSpansLargerHalf;        // +0x40
    tCornerFlags mCornerFlags[3]; // +0x44
    float mTileNormal[3];         // +0x50
};

template <class Base> class tTriangleGable : public Base, public tGableFields<Base> {
public:
    tTriangleGable(const tRoofCell &cell, uint32_t tileVariant, bool mirrored, bool spansLargerHalf);

    void AddTexCoordIndices() override;                    // 1
    virtual void SetTileNormal(float x, float y, float z); // 2
    virtual void ChooseTile();                             // 3: sets mTexCoord and mMirrored
    // The tile's corners to the owner, turned to suit the way the face leans.
    virtual void AddTileFacingXNegative(); // 4
    virtual void AddTileFacingXPositive(); // 5
    virtual void AddTileFacingYNegative(); // 6
    virtual void AddTileFacingYPositive(); // 7
    virtual int32_t CountRidgeCorners();   // 8: flags and counts the corners as high as the roof gets
    virtual float Span();                  // 9: the roof's height at its ridge, in grid steps

private:
    void AddTileCorners(const uint32_t (&corners)[3]);
};

// The half gable: one slope only, over the roof's whole depth.
template <class Base> class tTriangleHalfGable : public tTriangleGable<Base> {
public:
    tTriangleHalfGable(const tRoofCell &cell, uint32_t tileVariant, bool mirrored)
        : tTriangleGable<Base>(cell, tileVariant, mirrored, false)
    {
    }
    float Span() override;
};

template <class Base> class tTriangleHipped : public tTriangleGable<Base> {
public:
    tTriangleHipped(const tRoofCell &cell, uint32_t tileVariant, bool mirrored)
        : tTriangleGable<Base>(cell, tileVariant, mirrored, false)
    {
    }
    void ChooseTile() override;
    virtual int32_t CountHipCorners(); // 10: flags and counts the corners on a line where two slopes meet
    virtual void ChooseOneHipTile();   // 11: one corner on a hip
    virtual void ChooseTwoHipsTile();  // 12: an edge along a hip

protected:
    template <class OnLine> int32_t FlagHipCorners(OnLine onLine);
};

// The half hipped: a hipped roof cut in two along its ridge.
template <class Base> class tTriangleHalfHipped : public tTriangleHipped<Base> {
public:
    tTriangleHalfHipped(const tRoofCell &cell, bool risesX, bool risesY, uint32_t tileVariant, bool mirrored)
        : tTriangleHipped<Base>(cell, tileVariant, mirrored), mRisesX(risesX), mRisesY(risesY)
    {
    }
    float Span() override;
    int32_t CountHipCorners() override;

private:
    bool mRisesX; // +0x5c: which half of the hipped roof this is, along each axis
    bool mRisesY; // +0x5d
};

// The mansard: a hipped roof whose slopes stop after six steps.
template <class Base> class tTriangleMansard : public tTriangleHipped<Base> {
public:
    tTriangleMansard(const tRoofCell &cell, uint32_t tileVariant, bool mirrored)
        : tTriangleHipped<Base>(cell, tileVariant, mirrored)
    {
    }
    float Span() override;
    int32_t CountHipCorners() override;
};

using cEvenTriangleFirstGable = tTriangleGable<cBaseEvenTriangleFirst>;             // 0xdfe848 (constructor 0x7a24c5)
using cEvenTriangleSecondGable = tTriangleGable<cBaseEvenTriangleSecond>;           // 0xdfe880 (0x7a2641)
using cOddTriangleFirstGable = tTriangleGable<cBaseOddTriangleFirst>;               // 0xdfe8b8 (0x7a27bd)
using cOddTriangleSecondGable = tTriangleGable<cBaseOddTriangleSecond>;             // 0xdfe8f0 (0x7a2939)
using cEvenTriangleFirstHipped = tTriangleHipped<cBaseEvenTriangleFirst>;           // 0xdfe91c (0x7a25c5)
using cEvenTriangleSecondHipped = tTriangleHipped<cBaseEvenTriangleSecond>;         // 0xdfe954 (0x7a2741)
using cOddTriangleFirstHipped = tTriangleHipped<cBaseOddTriangleFirst>;             // 0xdfe98c (0x7a28bd)
using cOddTriangleSecondHipped = tTriangleHipped<cBaseOddTriangleSecond>;           // 0xdfe9c4 (0x7a2a39)
using cEvenTriangleFirstMansard = tTriangleMansard<cBaseEvenTriangleFirst>;         // 0xdfe9fc (0x7a2604)
using cEvenTriangleSecondMansard = tTriangleMansard<cBaseEvenTriangleSecond>;       // 0xdfea34 (0x7a2780)
using cOddTriangleFirstMansard = tTriangleMansard<cBaseOddTriangleFirst>;           // 0xdfea6c (0x7a28fc)
using cOddTriangleSecondMansard = tTriangleMansard<cBaseOddTriangleSecond>;         // 0xdfeaa4 (0x7a2a78)
using cEvenTriangleFirstHalfGable = tTriangleHalfGable<cBaseEvenTriangleFirst>;     // 0xdfeadc (0x7a253d)
using cEvenTriangleSecondHalfGable = tTriangleHalfGable<cBaseEvenTriangleSecond>;   // 0xdfeb08 (0x7a26b9)
using cOddTriangleFirstHalfGable = tTriangleHalfGable<cBaseOddTriangleFirst>;       // 0xdfeb34 (0x7a2835)
using cOddTriangleSecondHalfGable = tTriangleHalfGable<cBaseOddTriangleSecond>;     // 0xdfeb60 (0x7a29b1)
using cEvenTriangleFirstHalfHipped = tTriangleHalfHipped<cBaseEvenTriangleFirst>;   // 0xdfeb8c (0x7a257c)
using cEvenTriangleSecondHalfHipped = tTriangleHalfHipped<cBaseEvenTriangleSecond>; // 0xdfebc4 (0x7a26f8)
using cOddTriangleFirstHalfHipped = tTriangleHalfHipped<cBaseOddTriangleFirst>;     // 0xdfebfc (0x7a2874)
using cOddTriangleSecondHalfHipped = tTriangleHalfHipped<cBaseOddTriangleSecond>;   // 0xdfec34 (0x7a29f0)
static_assert(sizeof(cEvenTriangleFirstGable) == 0x5c && sizeof(cOddTriangleSecondGable) == 0x5c, "layout");
static_assert(sizeof(cEvenTriangleFirstMansard) == 0x5c && sizeof(cOddTriangleSecondHalfHipped) == 0x60, "layout");

// Whether the grid vertex (x, y) is on a hip line: the lines that leave the roof's four corners at 45 degrees and meet
// its ridge. The grid is columns * rows vertices.
bool __cdecl OnHipLine(uint32_t x, uint32_t y, uint32_t columns, uint32_t rows); // 0x7a7ca1
// The same on half a hipped roof: the test is made on the whole roof the half was cut from.
bool __cdecl OnHalfHipLine(uint32_t x, uint32_t y, uint32_t columns, uint32_t rows, bool risesX,
                           bool risesY); // 0x7a7c44
// The same on a mansard, whose hips end with its slopes.
bool __cdecl OnMansardHipLine(uint32_t x, uint32_t y, uint32_t columns, uint32_t rows); // 0x7a7cf5

// 0x7a7b92: a tile corner (0 and 1 along one edge of the tile, 10 and 11 along the opposite one) with left and right
// swapped when mirrored.
uint32_t MirrorCorner(uint32_t corner, bool mirrored);

// The hooks' entry points (src/hook/tables/RoofModuleTriangles.cpp).
template <class T> struct RoofModuleGableAdapters {
    static T *__fastcall Construct(void *memory, void *, tRoofCell cell, uint32_t tileVariant, bool mirrored,
                                   bool spansLargerHalf)
    {
        return ::new (memory) T(cell, tileVariant, mirrored, spansLargerHalf);
    }
    static void __fastcall AddTexCoordIndices(T *self, void *)
    {
        [[msvc::forceinline_calls]] self->T::AddTexCoordIndices();
    }
    static void __fastcall SetTileNormal(T *self, void *, float x, float y, float z)
    {
        [[msvc::forceinline_calls]] self->T::SetTileNormal(x, y, z);
    }
    static void __fastcall ChooseTile(T *self, void *) { [[msvc::forceinline_calls]] self->T::ChooseTile(); }
    static void __fastcall AddTileFacingXNegative(T *self, void *)
    {
        [[msvc::forceinline_calls]] self->T::AddTileFacingXNegative();
    }
    static void __fastcall AddTileFacingXPositive(T *self, void *)
    {
        [[msvc::forceinline_calls]] self->T::AddTileFacingXPositive();
    }
    static void __fastcall AddTileFacingYNegative(T *self, void *)
    {
        [[msvc::forceinline_calls]] self->T::AddTileFacingYNegative();
    }
    static void __fastcall AddTileFacingYPositive(T *self, void *)
    {
        [[msvc::forceinline_calls]] self->T::AddTileFacingYPositive();
    }
    static int32_t __fastcall CountRidgeCorners(T *self, void *)
    {
        [[msvc::forceinline_calls]] return self->T::CountRidgeCorners();
    }
    static float __fastcall Span(T *self, void *) { [[msvc::forceinline_calls]] return self->T::Span(); }
};
template <class T> struct RoofModuleHippedAdapters {
    static T *__fastcall Construct(void *memory, void *, tRoofCell cell, uint32_t tileVariant, bool mirrored)
    {
        return ::new (memory) T(cell, tileVariant, mirrored);
    }
    static void __fastcall ChooseTile(T *self, void *) { [[msvc::forceinline_calls]] self->T::ChooseTile(); }
    static int32_t __fastcall CountHipCorners(T *self, void *)
    {
        [[msvc::forceinline_calls]] return self->T::CountHipCorners();
    }
    static void __fastcall ChooseOneHipTile(T *self, void *)
    {
        [[msvc::forceinline_calls]] self->T::ChooseOneHipTile();
    }
    static void __fastcall ChooseTwoHipsTile(T *self, void *)
    {
        [[msvc::forceinline_calls]] self->T::ChooseTwoHipsTile();
    }
    static float __fastcall Span(T *self, void *) { [[msvc::forceinline_calls]] return self->T::Span(); }
};
template <class T> struct RoofModuleHalfHippedAdapters : RoofModuleHippedAdapters<T> {
    static T *__fastcall Construct(void *memory, void *, tRoofCell cell, bool risesX, bool risesY, uint32_t tileVariant,
                                   bool mirrored)
    {
        return ::new (memory) T(cell, risesX, risesY, tileVariant, mirrored);
    }
};
struct RoofModuleTriangleAdapters {
    static void __fastcall EvenSecondAddPositionIndices(cBaseEvenTriangleSecond *self, void *);
    static void __fastcall OddSecondAddPositionIndices(cBaseOddTriangleSecond *self, void *);
    // A member of the triangles in the original, its receiver unused.
    static uint32_t __fastcall MirrorCorner(const cRoofTriangle *, void *, uint32_t corner, bool mirrored);
};

// Instantiated once, in src/world/RoofModuleTriangles.size.cpp.
#define ROOF_MODULE_FAMILY(Instantiation, Base)                                                                        \
    Instantiation class tTriangleGable<Base>;                                                                          \
    Instantiation class tTriangleHalfGable<Base>;                                                                      \
    Instantiation class tTriangleHipped<Base>;                                                                         \
    Instantiation class tTriangleHalfHipped<Base>;                                                                     \
    Instantiation class tTriangleMansard<Base>;
ROOF_MODULE_FAMILY(extern template, cBaseEvenTriangleFirst)
ROOF_MODULE_FAMILY(extern template, cBaseEvenTriangleSecond)
ROOF_MODULE_FAMILY(extern template, cBaseOddTriangleFirst)
ROOF_MODULE_FAMILY(extern template, cBaseOddTriangleSecond)

} // namespace nTSRoofModule
