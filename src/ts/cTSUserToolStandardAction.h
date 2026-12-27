#pragma once
// The tool the player lives with: sims and objects are clicked, sims are sent about, other lots are visited. RVAs are
// 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "ts/UserTools.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
class cITSLotInfo;
class cRZString;
namespace ifaces {
class cITSPerson;
class cTSObject;
} // namespace ifaces
namespace nGZSceneGraph {
class cIShape;
class cIShapeRefNode;
} // namespace nGZSceneGraph
namespace nTSWorld {
struct WorldPoint;
} // namespace nTSWorld

// cTSUserToolStandardAction (vtable 0xde9374, 38 slots, 0x54 bytes). Outside build and buy mode it is the tool in use. The
// cursor tells what a click would do, the object under it is lit up and named; a click offers its interactions, sends the
// selected sim to the ground clicked (a marker object there holds the interactions), or asks whether to visit the lot.
class cTSUserToolStandardAction : public cTSUserToolBase {
public:
    static constexpr uint32_t kClassId = 0xc6c4c442;
    static constexpr uint32_t kVTable = 0xde9374;

    using Object = ifaces::cTSObject;
    using Person = ifaces::cITSPerson;

    cTSUserToolStandardAction();           // 0x68b641
    ~cTSUserToolStandardAction() noexcept override; // 0x68b6ca (deleting 0x68b734)

    static cIGZUnknown *__cdecl Create(); // 0x68be6a: the COM director's factory: new, uncounted

    // ---- cITSUserTool ----
    bool UnidentifiedSlot3(uint32_t message) override; // 3: 0x68bdb7: a message (cIGZMessage2 *)
    bool Init(uint32_t argument) override;             // 4: 0x68c50a
    bool Shutdown() override;                          // 5: 0x68e207
    bool SetActive(uint32_t active) override;          // 7: 0x68b753
    uint32_t OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos,
                          uint32_t modifiers) override; // 8: 0x68c624
    uint32_t UnidentifiedSlot15() override;             // 15: 0x68be9c: the class id

    cRZAutoRefCount<Object> mMarker;                       // +0x1c: made with the tool, deleted with it; not used between
    MessageIdSet mMessageIds;                              // +0x20
    int32_t mMousePos[2];                                  // +0x28: in the window
    Object *mHoveredObject;                                // +0x30: what mHasInteractions is about (uncounted)
    Person *mSelectedPerson;                               // +0x34: the last one asked for (uncounted)
    bool mHasInteractions;                                 // +0x38: HasInteractions' last answer
    bool mShiftHeld;                                       // +0x39: and the shift key it was given under
    bool mDeepSnow;                                        // +0x3a: lies on the lot
    cRZAutoRefCount<nGZSceneGraph::cIShape> mXRayShape;    // +0x3c: the box that shows the ground under the snow
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mXRayNode; // +0x40: its node, while the tool is active
    nTSSG::cIObject *mNamedObject;                         // +0x44: the one the tooltip names (uncounted)
    int32_t mNormalDrawMode;                               // +0x48: what the lit object had
    int32_t mLitObjectId;                                  // +0x4c: or -1
    bool mTooltipShown;                                    // +0x50

private:
    // A tool starts with the slots of a message target.
    cIGZMessageTarget2 *MessageTarget()
    {
        return reinterpret_cast<cIGZMessageTarget2 *>(static_cast<cITSUserTool *>(this));
    }

    // ---- the cursor ----
    void CreateXRayCursor();                               // 0x68bc73
    void RemoveXRayCursor();                               // 0x68dbc5
    void UpdateCursor(const int32_t *pos, bool shiftHeld); // 0x68b782 (ret 8)
    void PointAtObject(nTSSG::cIObject *picked, const float *point, bool shiftHeld, uint32_t *cursor);
    void PointAtGroundOrLot(const int32_t *pos, bool shiftHeld, float *point, uint32_t *cursor, cRZString *lotName);
    void ShowName(const cIGZString &text, const float *point, uint32_t icon);
    // 0x68e260 (ret 8): the object lit before gets its draw mode back, and `picked` (null: none) is lit when `lit`.
    void LightObject(nTSSG::cIObject *picked, bool lit);
    // 0x68dce7 (ret 8): the tooltip names the object `picked` is a part of, when it is one the player is told about.
    void UpdateObjectTooltip(nTSSG::cIObject *picked, const float *point);

    // ---- where the mouse is; `x` and `y` in the window ----
    bool PickLotSurface(int32_t x, int32_t y, nTSWorld::WorldPoint *point); // 0x68c4c1 (ret 0xc): inside the lot
    bool PickLotGround(int32_t x, int32_t y, nTSWorld::WorldPoint *point);  // 0x68c487 (ret 0xc): and on the ground

    // ---- the sims ----
    // 0x68d9e1 (ret 8): whether the selected sim could do something with the object. The answer is kept while the object
    // and the shift key stay the same.
    bool HasInteractions(Object *object, bool shiftHeld);
    // 0x68db5b (ret 8): whether the person (null: the selected one) can go where there is no floor, as a game tree says.
    bool CanUseOpenAir(Person *person, bool shiftHeld);
    // 0x68c265 (ret 8): a marker is put at the point, as near as the walls and objects let a sim stand. It is handed over in
    // `marker`, or without one, clicked for the selected sim at once. False when there is no such sim or no place.
    bool GoHere(const nTSWorld::WorldPoint *point, Object **marker);

    // ---- the parts of a click ----
    void ClickObject(nTSSG::cIObject *picked, const int32_t *pos, const float *point, bool shiftHeld);
    void ClickWithMarker(Object *object, Object *marker);
    void ClickGround(nTSWorld::WorldPoint point);
    void VisitLotAt(const int32_t *pos);
    void VisitLot(cITSLotInfo *lot);
};
static_assert(offsetof(cTSUserToolStandardAction, mMarker) == 0x1c, "mMarker offset");
static_assert(offsetof(cTSUserToolStandardAction, mMessageIds) == 0x20, "mMessageIds offset");
static_assert(offsetof(cTSUserToolStandardAction, mMousePos) == 0x28, "mMousePos offset");
static_assert(offsetof(cTSUserToolStandardAction, mHasInteractions) == 0x38, "mHasInteractions offset");
static_assert(offsetof(cTSUserToolStandardAction, mDeepSnow) == 0x3a, "mDeepSnow offset");
static_assert(offsetof(cTSUserToolStandardAction, mXRayNode) == 0x40, "mXRayNode offset");
static_assert(offsetof(cTSUserToolStandardAction, mLitObjectId) == 0x4c, "mLitObjectId offset");
static_assert(offsetof(cTSUserToolStandardAction, mTooltipShown) == 0x50, "mTooltipShown offset");
static_assert(sizeof(cTSUserToolStandardAction) == 0x54, "cTSUserToolStandardAction size");
