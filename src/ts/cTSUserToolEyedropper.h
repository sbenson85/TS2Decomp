#pragma once
// The tool that picks what is under the mouse and hands over to the tool that builds the same. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "sg/cShape.h" // ShapeMaterialHandle
#include "ts/UserTools.h"
#include "world/WorldStructureQueries.h" // WallSegment
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

class cIGZMessage2Standard;
class cRZString;
namespace ifaces {
class cTSObject;
}
namespace nTSSG {
class cIObject;
}

// .data: the style of the tooltip that names the target.
TS2_OWNED_STATIC(int32_t, 10dd284);

// cTSUserToolEyedropper (vtable 0xdeb2a4, 61 slots; 0xa8 bytes). What the mouse is over is its target: highlighted, and
// named by a tooltip. A click tells the game which tool makes the target, and with what. The sledgehammer
// (cTSUserToolSledgeHammer) and the roof angle tool (cTSUserToolRoofAngle) derive from it: they change slots 55 to 60.
class cTSUserToolEyedropper : public cTSUserToolBuyBuild {
public:
    static constexpr uint32_t kClassId = 0x4c4dc78f;
    static constexpr uint32_t kSledgehammerClassId = 0x7117f903;
    static constexpr uint32_t kVTable = 0xdeb2a4;

    // What cTSUserToolBase::PickElement answers.
    enum TargetKind : uint32_t {
        kNothing = 0,
        kFloor = 1,
        kCeiling = 2,
        kWallPattern = 3,
        kObject = 4,
        kWallPart = 5, // a fence, or a wall by its kind
        kAwning = 6,
        kRoof = 7, // the eyedropper keeps it as a target but does nothing with it (0x6aeefb); other tools do
    };

    cTSUserToolEyedropper();                    // 0x6ae04a
    ~cTSUserToolEyedropper() noexcept override; // 0x6ae0eb (deleting 0x6ae112)

    static cIGZUnknown *__cdecl Create(); // 0x6aebe4: the COM director's factory: new, uncounted

    // ---- cITSUserTool ----
    void UnidentifiedSlot11(uint32_t command) override; // 11: 0x6af303
    uint32_t UnidentifiedSlot15() override;             // 15: 0x6aec19: the class id

    // ---- cTSUserToolOneButton, cTSUserToolBuyBuild ----
    void OnActivateTool() override;                 // 38: 0x6ae1d4
    void OnEventDown(const int32_t *pos) override;  // 43: 0x6aeec3
    void OnEventUp(const int32_t *pos) override;    // 44: 0x6aeefb: hands over to the target's tool
    void OnEventMove(const int32_t *pos) override;  // 45: 0x6af103
    void OnDeactivateTool() override;               // 49: 0x6ae3ed
    void UnidentifiedSlot50() override;             // 50: 0x6ae134: cancelled: the tool that places objects takes over

    // ---- its own ----
    virtual void UpdateTarget(int32_t x, int32_t y); // 55: 0x6af32c
    virtual void ShowTargetName();                   // 56: 0x6ae421
    virtual bool TakesUnlistedPatterns() { return false; } // 57: folded 0x147480: also those the catalogue does not show
    // 58 (folded 0x1474a0): another kind of target than what was picked at the point, `distance` away.
    virtual bool PickOther(const int32_t *point, float distance, uint32_t *kind)
    {
        (void)point;
        (void)distance;
        (void)kind;
        return false;
    }
    virtual uint32_t ToolCursor() { return kEyedropperCursor; } // 59: 0x6aec1f (4 bytes)
    virtual bool TakesUnsoldObjects() { return false; }         // 60: folded 0x147480: also those that cannot be bought

    // ---- not virtual ----
    void Unhighlight();                   // 0x6ae1f9
    void Highlight();                     // 0x6af13e
    void FindTarget(int32_t x, int32_t y); // 0x6ae55e

    // 0x6aec23: a tool of the class `toolClassId` always takes the object: the sledgehammer, objects of placement type 0xa7.
    static bool __cdecl IsAlwaysTakenBy(ifaces::cTSObject *object, uint32_t toolClassId);
    // 0x6aec47: the catalogue sells it, on its own or as part of another object.
    static bool __cdecl IsSold(ifaces::cTSObject *object);
    // 0x6aed28: the name of the floor pattern's material, or of a highlighted copy of it, which `copy` then keeps. False,
    // and nothing done, for a pattern without one.
    static bool __cdecl FloorMaterial(const char *pattern, bool highlighted, cRZString *name,
                                      nGZSceneGraph::ShapeMaterialHandle *copy);

private:
    static constexpr uint32_t kEyedropperCursor = 0x38;

    // The scene's object under the mouse, counted. (A cIObject counts through its aggregate, a virtual base.)
    class ObjectNodeHold {
    public:
        ObjectNodeHold() = default;
        ObjectNodeHold(const ObjectNodeHold &) = delete;
        ObjectNodeHold &operator=(const ObjectNodeHold &) = delete;
        ~ObjectNodeHold() { Assign(nullptr); }
        void Assign(nTSSG::cIObject *node); // the new one is counted before the old one is let go
        nTSSG::cIObject *Get() const { return mNode; }
        nTSSG::cIObject *operator->() const { return mNode; }

    private:
        nTSSG::cIObject *mNode = nullptr;
    };

    void ShowHighlight(bool on);
    void ShowFloorHighlight(bool on);
    void ShowObjectHighlight(bool on);
    void DescribeTarget(cIGZMessage2Standard *message);
    // Each: whether the kind of thing picked may be taken. They keep what names it.
    bool TakeWallPattern(const worldstructure::WallSegment &segment, uint32_t wallId);
    bool TakeWallPart(const worldstructure::WallSegment &segment);
    bool TakeFloorPattern(const GroundCursorPos &position);
    bool TakeAwning(const nTSWorld::WorldCell &tile);
    bool MayTakeObject(ifaces::cTSObject *object);
    const char *FloorPatternAt(const nTSWorld::WorldTile &tile);

public:
    int32_t mUnidentified50;                    // +0x50 UNKNOWN: 1, or 0 after the commands 3 and 4 (0x6af303)
    bool mHasTarget;                            // +0x54
    bool mNamesTarget;                          // +0x55
    uint32_t mKind;                             // +0x58: a TargetKind
    const char *mPattern;                       // +0x5c: of the floor or the ceiling
    const char *mWallPattern;                   // +0x60
    nTSWorld::WorldTile mTile;                  // +0x64: of the floor or ceiling, with the quarters that look the same
    worldstructure::WallSegment mSegment;       // +0x74
    nTSWorld::WorldCell mAwningTile;            // +0x8c
    uint32_t mWallId;                           // +0x98
    uint32_t mAwningId;                         // +0x9c
    ObjectNodeHold mObject;                     // +0xa0
    nGZSceneGraph::ShapeMaterialHandle mHighlightMaterial; // +0xa4: the highlighted floor's
};
static_assert(offsetof(cTSUserToolEyedropper, mUnidentified50) == 0x50, "mUnidentified50 offset");
static_assert(offsetof(cTSUserToolEyedropper, mHasTarget) == 0x54, "mHasTarget offset");
static_assert(offsetof(cTSUserToolEyedropper, mNamesTarget) == 0x55, "mNamesTarget offset");
static_assert(offsetof(cTSUserToolEyedropper, mKind) == 0x58, "mKind offset");
static_assert(offsetof(cTSUserToolEyedropper, mPattern) == 0x5c, "mPattern offset");
static_assert(offsetof(cTSUserToolEyedropper, mWallPattern) == 0x60, "mWallPattern offset");
static_assert(offsetof(cTSUserToolEyedropper, mTile) == 0x64, "mTile offset");
static_assert(offsetof(cTSUserToolEyedropper, mSegment) == 0x74, "mSegment offset");
static_assert(offsetof(cTSUserToolEyedropper, mAwningTile) == 0x8c, "mAwningTile offset");
static_assert(offsetof(cTSUserToolEyedropper, mWallId) == 0x98, "mWallId offset");
static_assert(offsetof(cTSUserToolEyedropper, mAwningId) == 0x9c, "mAwningId offset");
static_assert(offsetof(cTSUserToolEyedropper, mObject) == 0xa0, "mObject offset");
static_assert(offsetof(cTSUserToolEyedropper, mHighlightMaterial) == 0xa4, "mHighlightMaterial offset");
static_assert(sizeof(cTSUserToolEyedropper) == 0xa8, "cTSUserToolEyedropper size");

// Hook entry points: the sledgehammer and the roof angle tool, still the original's, reach these.
struct cTSUserToolEyedropperAdapters {
    using Self = cTSUserToolEyedropper;
    static Self *__fastcall Construct(Self *self, void *);
    static void __fastcall Destruct(Self *self, void *);
    static void __fastcall UnidentifiedSlot11(Self *self, void *, uint32_t command);
    static void __fastcall OnActivateTool(Self *self, void *);
    static void __fastcall OnEventDown(Self *self, void *, const int32_t *pos);
    static void __fastcall OnEventMove(Self *self, void *, const int32_t *pos);
    static void __fastcall OnDeactivateTool(Self *self, void *);
    static void __fastcall UpdateTarget(Self *self, void *, int32_t x, int32_t y);
};
