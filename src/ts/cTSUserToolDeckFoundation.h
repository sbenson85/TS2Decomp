#pragma once
// The tool that builds and removes decks, foundations, pools and stages by dragging out their area. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "ts/cITSProductBuildStructures.h" // DeckKind
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolUndoableDeckFoundation.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/DeckFoundationHelpers.h"

#include <cstddef>
#include <cstdint>

namespace nGZSceneGraph {
class cIGeometryNode;
}
namespace nTSSG {
class cIFloor;
}

// cTSUserToolDeckFoundation (vtable 0xde9f30, 63 slots; 0x1fc bytes). The tool stands for one product of the catalogue.
// While the button is down the area from the drag's start to the cursor is checked and shown: its tiles are coloured, and a
// box shows how high the deck will be. The rules are in cTSUserToolDeckFoundationRules.size.cpp; what changes the lot is
// deckfoundation::BuildDeck and RemoveDeck (world/DeckFoundationHelpers.h).
class cTSUserToolDeckFoundation : public cTSUserToolGroundCursor {
public:
    static constexpr uint32_t kClassId = 0xeaccdf17;
    static constexpr uint32_t kVTable = 0xde9f30;

    using LayerVertex = nTSWorld::LayerVertex;
    using SnapState = ObjectPlacement::SnapState;
    using TileCoord = worlditer::TileCoord;
    using TileQuadrant = worldmath::TileQuadrant;
    using WallSegment = worldstructure::WallSegment;

    // A deck goes under the floor pointed at; an upward one goes on it, a level higher.
    enum class Mode : uint32_t { kBuild, kRemove, kBuildUpward, kRemoveUpward };
    enum class Shape : uint32_t { kRectangle, kDiagonal };

    cTSUserToolDeckFoundation();           // 0x693344
    ~cTSUserToolDeckFoundation() noexcept override; // 0x6934a4 (deleting 0x6935b9)

    static cIGZUnknown *__cdecl Create(); // 0x693eb7: the COM director's factory: new, uncounted

    // 4 (0x693f48): `a1` is a cIGZVariant with the product's catalogue id.
    bool Init(uint32_t a1) override;
    bool Shutdown() override; // 5: 0x697d28
    // 11 (0x697dd8): the low half is the mode, counted from 1; another number asks for no change. During a drag it waits.
    void UnidentifiedSlot11(uint32_t a1) override;
    uint32_t UnidentifiedSlot15() override; // 15: 0x693eec: the class id
    void OnActivateTool() override;         // 38: 0x693651
    void OnDeactivateTool() override;       // 49: 0x693da4
    void UnidentifiedSlot50() override;     // 50: 0x6935db: the drag is given up
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: 0x6968e9 (folded): the cursor moves, no button down
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x696698: the drag starts
    void UnidentifiedSlot57(void *sub) override;            // 57: 0x696910: it ends at the position
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x69676c: it goes on

    // ---- the drag ----

    void SetEffectNames();                        // 0x69795b
    void UpdateMode();                            // 0x697e2d: the mode asked for is in effect, with its cursor
    void StartDrag(const GroundCursorPos *start); // 0x697d61 (ret 4)
    void FinishDrag();                            // 0x693e49: what is on the record is kept if it may be placed
    // 0x696e62 (ret 4): the area reaches to the cursor. Checks it and shows it; true when the deck may be placed.
    bool UpdateArea(const LayerVertex *cursor);
    void Build();      // 0x693ce3
    void Remove();     // 0x697409
    void UpdateCost(); // 0x696bb8: shows what the area costs

    // 0x693ef2, 0x693f31, 0x693f26 and 0x4d9860 (folded)
    bool IsBuilding() const { return mMode == Mode::kBuild || mMode == Mode::kBuildUpward; }
    bool IsUpward() const { return mMode == Mode::kBuildUpward || mMode == Mode::kRemoveUpward; }
    bool IsRectangle() const { return mShape == Shape::kRectangle; }
    bool IsDiagonal() const { return mShape == Shape::kDiagonal; }
    bool IsShapeKnown() const { return IsRectangle() || IsDiagonal(); } // 0x693f09

    // ---- the preview ----

    void ClearMarks();         // 0x69747d: the area's floor gets its own look back
    void MarkArea(bool isFine); // 0x697ae2 (ret 4)
    // 0x697a51 (ret 0xc): what will change of the tile's floor is drawn with the material.
    void MarkTile(const TileQuadrant *tile, const char *material, nTSSG::cIFloor *floor);

    // ---- the rules (they answer whether all is well, but for HasAreaFault; the report may be null) ----

    bool CanBuild(SnapState *report);     // 0x694b32 (ret 4)
    bool CanRemove(SnapState *report);    // 0x6943c4 (ret 4)
    bool HasAreaFault(SnapState *report); // 0x6976be (ret 4): the area itself is not one the deck can have
    // 0x696554 (ret 8): one of the walls round it may stand there, or does already.
    bool CanPlaceDeckWall(const WallSegment *wall, SnapState *report);
    bool CanBuildStage(SnapState *report);  // 0x695fb8 (ret 4)
    bool CanRemoveStage(SnapState *report); // 0x694960 (ret 4)
    bool CanRemovePool(SnapState *report);  // 0x694207 (ret 4)
    // 0x696171 (ret 8): nothing on the tile's quarters is in a stage's way.
    bool CanBuildStageOn(const TileQuadrant *tile, SnapState *report);
    // 0x693a5c (ret 8; does not use its this): a pool may be dug there: the ground, the road, objects, a rounded pool corner.
    bool CanDigPool(const nTSWorld::WorldTile *tile, SnapState *report);
    // 0x696ad7 (ret 0xc): the wall is not inside the area. `onEdge` tells which of the two it is and is left alone for one
    // inside; it may only be null when the wall is outside or inside.
    bool IsWallOutsideOrOnEdge(const WallSegment *wall, bool anyLevel, bool *onEdge);
    // 0x69419f and 0x6940f1 (ret 8): on one of the area's four sides, carried on beyond its corners.
    bool IsOnRectangleSide(const LayerVertex *vertex, int32_t side);
    bool IsOnDiamondSide(const LayerVertex *vertex, int32_t side);

    cRZAutoRefCount<cTSUserToolUndoableWall> mWallRecord;           // +0x68: made and dropped, never written to
    cRZAutoRefCount<cTSUserToolUndoableDeckFoundation> mDeckRecord; // +0x6c
    // The product (Init sets them all)
    uint32_t mProduct;                    // +0x70: its catalogue id
    uint32_t mDeckId = 0xffffffff;        // +0x74
    DeckKind mKind;                       // +0x78
    uint32_t mVariant;                    // +0x7c
    uint32_t mWallStyle = 0;              // +0x80
    const char *mFloorPattern = nullptr;  // +0x84
    Shape mShape = Shape::kRectangle;     // +0x88
    Mode mMode = Mode::kBuild;            // +0x8c
    Mode mWantedMode = Mode::kBuild;      // +0x90
    LayerVertex mDragStart;               // +0x94
    bool mIsDragging = false;             // +0xa0
    wallplacement::WallList mOutline;     // +0xa4: the walls round the area
    float mElevation = 0.0f;              // +0xb0: of the deck's top
    uint32_t mSupportGuid = 0;            // +0xb4
    uint32_t mUpperSupportGuid = 0;       // +0xb8
    int32_t mSupportSpacing = 0;          // +0xbc
    bool mIsFloodFilled = false;          // +0xc0: with supports, as SupportLayout has it
    bool mIsEdgeFilled = false;           // +0xc1
    bool mHasCornerSupports = false;      // +0xc2
    bool mMayPlace = false;               // +0xc3
    bool mIsFoundation = true;            // +0xc4
    bool mIsPool = false;                 // +0xc5
    bool mIsStage;                        // +0xc6: Init's too
    bool mUnidentifiedC7 = false;         // +0xc7: UNKNOWN: cleared at 0x6933e5, never read
    bool mIsMarked = false;               // +0xc8: there has been an area to clear
    // The area goes up to, not including, `mTo`. It is on the level the deck is built from.
    TileCoord mFrom{-1, -1, 0};           // +0xcc
    TileCoord mTo{-1, -1, 0};             // +0xd8
    LayerVertex mLastCursor;              // +0xe4
    cRZAutoRefCount<nGZSceneGraph::cIShape> mPreviewShape;       // +0xf0
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mPreviewNode; // +0xf4
    cRZString mCursorEffects[2][4];       // +0xf8: by whether the button is down, then by the mode
    bool mCanAfford = true;               // +0x1f8

private:
    // The area's tiles: whole ones of a rectangle, the quarters of a diagonal one's. `visit` takes a TileQuadrant.
    template <class Visit> void ForEachPart(const TileCoord &from, const TileCoord &to, Visit visit) const;
    // The parts the preview colours; none when their level is not one of the world's.
    template <class Visit> void ForEachMarkedPart(Visit visit) const;
    // The two corners are not a proper area's: a tile wide and deep at least, and no diagonal's ends.
    bool HasNoExtent() const;
    // The area on the level its floor is on: on top of a deck or foundation.
    int32_t LevelsToFloor() const { return mIsPool || mIsStage ? 0 : 1; }

    LayerVertex SnapToGrid(const GroundCursorPos *position) const;
    void SetCursorOf(bool isButtonDown);
    void CommitRecords();
    void HideFeedback();
    void ClearPreviewShape();
    void ShowPreviewShape(const LayerVertex &first, const LayerVertex &second, bool isFine);
};
static_assert(offsetof(cTSUserToolDeckFoundation, mWallRecord) == 0x68, "mWallRecord offset");
static_assert(offsetof(cTSUserToolDeckFoundation, mProduct) == 0x70, "mProduct offset");
static_assert(offsetof(cTSUserToolDeckFoundation, mDragStart) == 0x94, "mDragStart offset");
static_assert(offsetof(cTSUserToolDeckFoundation, mOutline) == 0xa4, "mOutline offset");
static_assert(offsetof(cTSUserToolDeckFoundation, mMayPlace) == 0xc3, "mMayPlace offset");
static_assert(offsetof(cTSUserToolDeckFoundation, mFrom) == 0xcc, "mFrom offset");
static_assert(offsetof(cTSUserToolDeckFoundation, mPreviewShape) == 0xf0, "mPreviewShape offset");
static_assert(offsetof(cTSUserToolDeckFoundation, mCursorEffects) == 0xf8, "mCursorEffects offset");
static_assert(offsetof(cTSUserToolDeckFoundation, mCanAfford) == 0x1f8, "mCanAfford offset");
static_assert(sizeof(cTSUserToolDeckFoundation) == 0x1fc, "cTSUserToolDeckFoundation size");

template <class Visit>
void cTSUserToolDeckFoundation::ForEachPart(const TileCoord &from, const TileCoord &to, Visit visit) const
{
    if (IsRectangle()) {
        deckfoundation::ForEachTile(from, deckfoundation::LastTile(to), [&](const TileCoord &tile) {
            visit(TileQuadrant{tile.x, tile.y, tile.level, 0xf});
        });
    } else {
        deckfoundation::ForEachQuarterInDiamond(from, to, [&](const nTSWorld::WorldTile &quarter) {
            visit(TileQuadrant{quarter.x, quarter.y, quarter.level, static_cast<uint8_t>(quarter.segments)});
        });
    }
}

// 0x697ecc: the level's floor is made anew, with the thickness it has over open air.
void __cdecl RebuildFloor(int32_t level);

// 0x6936d8: as nGZSceneGraph::MakeBoxMesh, but the box stands on the diamond of the two corners. Returns out.
nGZSceneGraph::cIGeometryNode **__cdecl MakeDiamondMesh(nGZSceneGraph::cIGeometryNode **out,
                                                        const nGZCompGeom::Vec3 *low, const nGZCompGeom::Vec3 *high);

// 0x696624: an object that may stay where a foundation is built: one of the definition table's three special kinds, or one
// of kind 5 with a post transform.
bool __cdecl MayStayUnderFoundation(ifaces::cTSObject *occupant);
