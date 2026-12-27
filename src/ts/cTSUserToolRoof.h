#pragma once
// The tool that builds roofs by dragging out their area, takes them down, and gives them another pitch. RVAs are
// 1.18.0.187.
#include "compgeom/CompGeom.h"
#include "gz/cRZAutoRefCount.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolUndoableRoof.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/SnapState.h"
#include "world/WorldStructureQueries.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cVertexLayer.h" // LayerVertex
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace nTSWorld {
class cIWorldRoof;
}

// cTSUserToolRoof (vtable 0xdea8bc, 63 slots; 0xe0 bytes). The tool stands for one roof of the catalogue. A roof is dragged
// out between two corners, with its shape shown over the ground; a dormer is put down with a click, on walls of its own, and
// turned by dragging or with the keys. The shapes shown are in cTSUserToolRoofPreview.size.cpp, the rules for where a roof
// may go and what it costs in cTSUserToolRoofRules.size.cpp.
class cTSUserToolRoof : public cTSUserToolGroundCursor {
public:
    static constexpr uint32_t kClassId = 0x8b79eee4;
    static constexpr uint32_t kVTable = 0xdea8bc;

    using LayerVertex = nTSWorld::LayerVertex;
    using SnapState = ObjectPlacement::SnapState;
    using StraightRoof = cRZAutoRefCount<nTSWorld::cBaseRoofType>;
    using DiagonalRoof = cRZAutoRefCount<nTSWorld::cBaseDiagonalRoof>;

    // The catalogue's id of the roof, which says how it is drawn.
    enum class Kind : int32_t {
        kHalfGable = 0,
        kHalfHipped = 1,
        kTallGable = 2,
        kGable = 3,
        kHipped = 4,
        kMansard = 5,          // a hipped one until it is 7 tiles wide and deep
        kFirstGableDormer = 6, // one to three tiles wide
        kFirstHippedDormer = 9,
        kConical = 0xc,
        kDome = 0xd,
        kOctagonal = 0xe, // these three are alike
        kOctagonal2 = 0xf,
        kOctagonal3 = 0x10,
        kConical2 = 0x11,
        kDiagonalGable = 0x12,
        kDiagonalTallGable = 0x13,
        kDiagonalHipped = 0x14,
        kDiagonalHalfGable = 0x15,
        kDiagonalHalfHipped = 0x16,
        kGreenGreenhouse = 0x17,
        kMetalGreenhouse = 0x18,
        kWhiteGreenhouse = 0x19,
        kHippedPagoda = 0x1a,
        kPagoda = 0x1b,
        kHalfPagoda = 0x1c,
        kDiagonalHippedPagoda = 0x1d,
        kDiagonalPagoda = 0x1e,
        kDiagonalHalfPagoda = 0x1f,
        kOctagonalPagoda = 0x20,
    };
    // tRoofObject::mType: how the lot has it.
    enum class RoofType : int32_t {
        kNone = 0,
        kHalfGable = 1,
        kHalfHipped = 2,
        kTallGable = 3,
        kGable = 4,
        kHipped = 5,
        kMansard = 6,
        kConical = 7,
        kDome = 8,
        kOctagonal = 9,
        kDiagonalGable = 10,
        kDiagonalTallGable = 11,
        kDiagonalHipped = 12,
        kDiagonalHalfGable = 13,
        kDiagonalHalfHipped = 14,
        kGlassGable = 15,
        kHippedPagoda = 16,
        kPagoda = 17,
        kHalfPagoda = 18,
        kDiagonalHippedPagoda = 19,
        kDiagonalPagoda = 20,
        kDiagonalHalfPagoda = 21,
        kOctagonalPagoda = 22,
    };
    enum class Mode : uint32_t {
        kBuild = 0,
        kRemove = 1,
        kSetPitch = 3, // the toolbar's
    };
    // The box between the drag's two corners.
    struct Area {
        float minX, minY, maxX, maxY;

        float Width() const { return maxX - minX; }
        float Depth() const { return maxY - minY; }
        float CentreX() const { return (maxX + minX) * 0.5f; }
        float CentreY() const { return (maxY + minY) * 0.5f; }
        bool IsSquare() const; // and has an extent
    };
    // Walls in a row, along x for direction 6 and along y for direction 0.
    struct WallRun {
        int32_t direction;
        int32_t count;
        LayerVertex start;
    };

    cTSUserToolRoof();                    // 0x6a0e40
    ~cTSUserToolRoof() noexcept override; // 0x6a0f29 (deleting 0x6a0fd6)

    static cIGZUnknown *__cdecl Create(); // 0x6a273b: the COM director's factory: new, uncounted

    // 4 (0x6a27a1): `a1` is a cIGZVariant with the roof's catalogue id.
    bool Init(uint32_t a1) override;
    bool Shutdown() override; // 5: 0x6a86b3
    // 10 (0x6a2ed3): the keys that turn a dormer, and the one that gives up; true for a message it knows.
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override;
    // 11 (0x6a87b4): the low half is one of the toolbar's modes (ToolMode). A dormer has none.
    void UnidentifiedSlot11(uint32_t a1) override;
    uint32_t UnidentifiedSlot15() override;     // 15: 0x6a2770: the class id
    void OnEventDown(const int32_t *pos) override; // 43: 0x6a6fa9
    void OnEventUp(const int32_t *pos) override;   // 44: 0x6a6fcd
    void OnEventMove(const int32_t *pos) override; // 45: 0x6a777a
    void OnDeactivateTool() override;           // 49: 0x6a22cc
    void UnidentifiedSlot50() override;         // 50: 0x6a0ff8: the drag is given up
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: 0x6a7678: the cursor moves, no button down
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x6a73ea: the drag starts
    void UnidentifiedSlot57(void *sub) override;            // 57: 0x6a7a6d: it ends
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x6a751f: it goes on

    // ---- kinds and types ----

    // 0x6a8525 (__thiscall in the original, which does not use its this)
    static bool IsGreenhouse(Kind kind);
    static bool IsDiagonal(Kind kind);
    static Kind DiagonalKindOf(Kind kind); // 0x6a24af (__cdecl)
    // 0x6a8543 (ret 0xc; does not use its this): what a drag between the corners makes; kNone for a dormer.
    static RoofType RoofTypeFor(Kind kind, const LayerVertex &corner0, const LayerVertex &corner1);
    // 0x6a7f6a and 0x6a2303 (ret 0xc; do not use their this): a roof of the type that is not on the lot, for its heights;
    // null for one that is not straight, or not diagonal.
    static StraightRoof MakeStraightRoof(RoofType type, const LayerVertex &corner0, const LayerVertex &corner1);
    static DiagonalRoof MakeDiagonalRoof(RoofType type, const LayerVertex &corner0, const LayerVertex &corner1);

    // ---- building and removing ----

    void BuildRoof(); // 0x6a30cb: the roof dragged out, with the walls that close its open sides
    // 0x6a4349 (ret 0x18): walls under the high end of a straight half roof; nothing for the others.
    void PlaceHighEndWalls(int32_t roofId, const Area &area, int32_t level);
    void LayMansardFloor(); // 0x6a3d6e: a floor on the flat top, in the catalogue's pattern for it
    // 0x6a37ff: the dormer at the corner under the cursor, a level up on walls of its own. False when it may not go there.
    bool PlaceDormer();
    // 0x6a7c88 (ret 8): takes the roof down, and those of its height at the point that continue it. False when none may go.
    bool RemoveRoofAt(int32_t roofId, const fx::Vector3 &point);
    // 0x6a7f5f (ret 0x10): the roof at the mouse position and the point on it; kNoRoof without one.
    int32_t PickRoof(const int32_t *pos, fx::Vector3 *point);

    // ---- the preview ----

    void ClearPreview();  // 0x6a1ac4: the shape is emptied
    void HidePreview();   // 0x6a2776: its node leaves the scene
    void ShowPreview();   // 0x6a867f
    bool BuildPreview();  // 0x6a3f95: the shape and the cost. False without a shape, or when the family cannot pay
    // 0x6a55ab (ret 0x10; it also takes a material, always the roof's own)
    void DrawGable(bool isTall, bool isPagoda);
    void DrawHalfGable(bool isPagoda); // 0x6a5b5a (ret 4)
    void DrawHalfHipped();             // 0x6a5f2d
    void DrawHipped(bool isPagoda);    // 0x6a6553 (ret 4)
    void DrawMansard();                // 0x6a68fb
    void DrawCone();                   // 0x6a44a5
    void DrawDome();                   // 0x6a62e2
    // 0x6a5980 (ret 4 in the original, which does not use its argument)
    void DrawGreenhouse();
    // These draw nothing and answer false for an area they cannot have.
    bool DrawOctagon();                        // 0x6a6c9c
    // 0x6a4732 (ret 8: the original takes whether it is tall and whether it is a pagoda's)
    bool DrawDiagonalGable(RoofType type);
    bool DrawDiagonalHalfGable(RoofType type); // 0x6a4b1b (ret 4: is a pagoda's)
    bool DrawDiagonalHalfHipped();             // 0x6a4e77
    bool DrawDiagonalHipped(RoofType type);    // 0x6a51e1 (ret 4: is a pagoda's)

    // ---- the rules ----

    // 0x6a2a35 (ret 4): the roof may stand on the area; if not, why is shown. The objects under it are only looked at when
    // the drag ends.
    bool CanBuild(bool isDragOver);
    // 0x6a24e2 (__cdecl): a glass roof may not go over any other, nor another over a glass one.
    static bool __cdecl OverlapsGlassRoof(float x0, float x1, float y0, float y1, int32_t level, RoofType type);
    bool HasObjectUnder(SnapState *report); // 0x6a826d (ret 4): too high for the roof
    // 0x6a25c8 (ret 0xc)
    bool IsObjectTooHigh(const nTSWorld::WorldTile &tile, nTSWorld::cBaseRoofType *roof, SnapState *report);
    bool CanPlaceWalls(RoofType type);                         // 0x6a1228 (ret 4): those under its gable ends
    bool CanPlaceStraightWalls(nTSWorld::cBaseRoofType *roof); // 0x6a1668 (ret 4)
    bool CanPlaceDiagonalWalls(nTSWorld::cBaseDiagonalRoof *roof); // 0x6a191e (ret 4)
    // 0x6a137b (ret 0x14): shows the first fault.
    bool CanPlaceRun(nTSWorld::cBaseRoofType *roof, const WallRun &run);
    // 0x6a107c (ret 0x10; does not use its this): the plain walls a dormer stands on. Every fault goes on the report.
    static bool CanPlaceDormerWalls(const WallRun &run, SnapState *report);

    // ---- the cost ----

    int32_t PriceFor(RoofType type); // 0x6a7a95 (ret 4): the roof with its walls and the mansard's floor
    // 0x6a1e03 (ret 0x10): `price` is that of one wall. What a wall that has to go was worth is taken off.
    int32_t PriceOfWalls(nTSWorld::cBaseRoofType *roof, int32_t price, float resaleShare);
    // 0x6a1afc (ret 0x1c: the original takes the run's three parts, and last whether it is a roof's wall, which it always is)
    int32_t PriceOfRun(nTSWorld::cBaseRoofType *roof, const WallRun &run, int32_t price, float resaleShare);

    // Set when a dormer was turned while the button was down: letting it go does not put one down then.
    bool mWasTurned = false;                                    // +0x68
    int32_t mPreviousView = kRoofView;                          // +0x6c: the toolbar's, for when the tool goes
    int32_t mCost = 0;                                          // +0x70: of the roof shown
    nTSWorld::cIWorldRoof *mRoofs = nullptr;                    // +0x74 (not counted)
    LayerVertex mCorner;                                        // +0x78: the grid corner under the cursor
    cRZAutoRefCount<cTSUserToolUndoableRoof> mRoofRecord;       // +0x84
    cRZAutoRefCount<cTSUserToolUndoableWall> mRemovedWalls;     // +0x88
    cRZAutoRefCount<cTSUserToolUndoableWall> mBuiltWalls;       // +0x8c
    Kind mKind = Kind::kHalfGable;                              // +0x90: the tool's
    Kind mDrawnKind = Kind::kHalfGable;                         // +0x94: the drag's
    Kind mNextKind = Kind::kHalfGable;                          // +0x98: the next drag's
    Mode mMode = Mode::kBuild;                                  // +0x9c
    LayerVertex mStart;                                         // +0xa0: the drag's corners
    LayerVertex mEnd;                                           // +0xac: (-1, -1) before it has gone anywhere
    Mode mDragMode = Mode::kBuild;                              // +0xb8: the one it started in
    int32_t mDirection = 2;                                     // +0xbc: the dormer's, in eighths of a turn: 0, 2, 4 or 6
    int32_t mTurnedAt[2] = {0, 0};                              // +0xc0: the mouse where the dormer was turned last
    nTSWorld::WorldName mFloorPattern{nullptr};                 // +0xc8: the mansard's
    float mPitch;                                               // +0xcc: Init sets it
    bool mIsDragging = false;                                   // +0xd0
    cRZAutoRefCount<nGZSceneGraph::cITransformNode> mPreviewRoot;       // +0xd4: at the height of the ground
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mPreviewNode;        // +0xd8: under it
    cRZAutoRefCount<nGZSceneGraph::cIShape> mPreviewShape;              // +0xdc: while a roof is dragged out

private:
    // The open sides of a straight roof over the area, which walls close: its gable ends, and the high end of a half roof.
    static std::vector<WallRun> OpenSides(const nTSWorld::tRoofObject &roof, const Area &area, int32_t level);
    static std::optional<WallRun> HighEnd(const nTSWorld::tRoofObject &roof, const Area &area, int32_t level);

    static constexpr int32_t kRoofView = 3; // the toolbar's view with the roofs on
    static constexpr int32_t kNoRoof = -1;

    // How many vertices a preview has each way: two for each tile, and the last one.
    struct Grid {
        uint32_t xs, ys;

        uint32_t Vertices() const { return xs * ys; }
    };

    bool IsDormer() const;
    float DormerHalfWidth() const; // in tiles
    Area DragArea() const;
    bool HasDragExtent() const; // false when it has not gone anywhere

    // ---- the cursor ----
    void ShowBuildCursor(bool isButtonDown);
    void ShowRemoveCursor(bool isButtonDown);
    void PlaceCursorAt(const LayerVertex &position);
    void PlaceCursorOnRoof(const int32_t *pos); // on the roof there, if any
    fx::Vector3 DormerPosition() const;         // where its effect is: half way along its front
    void TurnDormer(int32_t eighths);

    // ---- the drag's outcome ----
    bool FinishDrag(const int32_t *pos); // false when nothing more is to be done with the event
    void PushChange(); // what is on the records becomes one undoable step, with new records for the next
    static bool HasOwnPitch(int32_t roofId);
    void ShowPoof(const fx::Vector3 &position);
    void Refuse(int32_t fault, const LayerVertex &position, uint32_t flag);
    static void ShowLevel(int32_t level); // the lot has the level and the player sees it

    // ---- the preview ----
    static Grid GridOf(const Area &area);
    static uint32_t SegmentsOf(float radius);
    bool DrawShape(); // of the drag's kind
    // A roof with one normal for each slope; `addVertices` and `addFaces` take the mesh.
    template <class AddVertices, class AddFaces>
    void DrawSlopes(const std::vector<nGZCompGeom::Vec3> &normals, AddVertices addVertices, AddFaces addFaces);
    template <class Build> void DrawRound(Build build); // one that builds its whole mesh itself
    DiagonalRoof MakeDiagonalPreview(RoofType type);
    // `addFaces` takes the mesh and the grid.
    template <class AddFaces>
    void DrawDiagonalSlopes(const nTSWorld::cBaseDiagonalRoof &roof, float pitch,
                            const std::vector<nGZCompGeom::Vec3> &normals, AddFaces addFaces);
};
static_assert(offsetof(cTSUserToolRoof, mPreviousView) == 0x6c, "mPreviousView offset");
static_assert(offsetof(cTSUserToolRoof, mCorner) == 0x78, "mCorner offset");
static_assert(offsetof(cTSUserToolRoof, mRoofRecord) == 0x84, "mRoofRecord offset");
static_assert(offsetof(cTSUserToolRoof, mKind) == 0x90, "mKind offset");
static_assert(offsetof(cTSUserToolRoof, mStart) == 0xa0, "mStart offset");
static_assert(offsetof(cTSUserToolRoof, mDragMode) == 0xb8, "mDragMode offset");
static_assert(offsetof(cTSUserToolRoof, mFloorPattern) == 0xc8, "mFloorPattern offset");
static_assert(offsetof(cTSUserToolRoof, mIsDragging) == 0xd0, "mIsDragging offset");
static_assert(offsetof(cTSUserToolRoof, mPreviewShape) == 0xdc, "mPreviewShape offset");
static_assert(sizeof(cTSUserToolRoof) == 0xe0, "cTSUserToolRoof size");
