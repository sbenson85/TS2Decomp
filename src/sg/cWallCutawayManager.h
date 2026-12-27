#pragma once
// nTSSG::cWallCutawayManager (lane 261212h, world-lot WL-W2a): decides which walls of the viewed level are cut away in
// the walls-cutaway view. The wall manager creates one (cWallManager slot 3, 0x300eb0), hands it its own pointer, and
// calls Update every frame with the view's camera. The manager tracks what would change the cut (the selected Sim
// moving, the camera moving, requested points, wall edits, the room list being reset), and when any of them changed it
// collects the level's walls, cuts around the Sim (or the requested points), and pushes the changed cut vertices to the
// wall manager. Three settings come from the property manager: "cutawayOutside", "cutawayMemorySize" and
// "cutawayForSelectedSim".
//
//   +0x00 vtable (0xdbfbc4, 15 slots)  +0x04 mRefCount  +0x08 mMessageIds  +0x10 mWallManager
//   +0x14 mCutVertices   +0x1c mLevelWalls  +0x24 mCutWalls  +0x2c mOccludingWalls  +0x34 mCandidateWalls
//   +0x3c mRecentRooms   +0x50 mMemorySize  +0x54 mCutawayOutside
//   +0x58 mSimPosition / +0x64 mSimPositionValid   +0x68 mSecondPosition / +0x74 mSecondPositionValid
//   +0x78 mRequestedPoints   +0x84 mCameraFrame / +0xb8 mCameraFrameValid
//   +0xb9..+0xbf the change flags, the requested-points switch and "cutawayForSelectedSim"
//
// How a cut is made: every wall of the level starts as a candidate. Around the selected Sim (CutAroundPosition) the
// candidates whose room side faces the eye are cut, and the walls standing between the Sim and the eye are kept as
// occluding walls. Around requested points (CutAroundPoints) the rooms the points stand in are remembered (the last
// "cutawayMemorySize" of them) and each one is cut (CutRoom): its walls facing the eye, and every level wall the eye
// sees past them (CutVisibleWalls); outdoor points cut the walls seen past the open ground around them
// (CutAroundOutdoorPoint). ApplyCuts turns the cut walls into cut vertices (keeping a vertex up when one of its walls
// leads to an uncut vertex), adds the occluding walls' vertices, and lowers or raises what changed in the wall manager.
//
// Standalone shape: the constructor (0x3cc460, called only by cWallManager slot 3) is hooked, so every manager carries
// our vtable; the slots, destructors and every helper are in effect through callers (lanes 261212h, 261212m).
#include "compgeom/CompGeom.h" // Vec3
#include "gz/cIGZMessageTarget2.h"
#include "misc/UtilitiesC.h" // AffineTransform3
#include "rz/MessageIdSet.h"
#include "world/cVertexLayer.h" // LayerVertex, LayerVertexLess
#include "world/cWallGraph.h"   // WallSegmentSet
#include "world/cWorldDB.h"     // nTSWorld::WorldPoint

#include <cstddef>
#include <cstdint>
#include <deque>
#include <set>
#include <vector>

namespace nTSSG {
class cIWallManager;
}
namespace nGZSceneGraph {
class cIViewerRefNode;
}

namespace nTSSG {

class cWallCutawayManager : public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0xc0;

    // Messages the manager listens for (the first three through mMessageIds, the rest as property notifications).
    static constexpr uint32_t kRoomsResetMessage = 0x2b4d18fb;
    static constexpr uint32_t kWallsChangedMessageA = 0x0b4cf313;
    static constexpr uint32_t kWallsChangedMessageB = 0x2b4cf319;
    static constexpr uint32_t kCutawayOutsideMessage = 0x0bf487b2;
    static constexpr uint32_t kCutawayMemorySizeMessage = 0xcbf487c6;
    static constexpr uint32_t kCutawayForSelectedSimMessage = 0x8d9b7ce1;

    static constexpr uint32_t kDefaultMemorySize = 3;

    using WallSegmentSet = nTSWorld::WallSegmentSet;
    using WorldPoint = nTSWorld::WorldPoint;
    using CutVertexSet = std::set<nTSWorld::LayerVertex, nTSWorld::LayerVertexLess>;
    using PointList = std::vector<nTSWorld::WorldPoint>;

    cWallCutawayManager();                    // 0x3cc460
    virtual ~cWallCutawayManager() noexcept; // 0x3cc6b0 (deleting 0x3cc930, slot 4)
    cWallCutawayManager(const cWallCutawayManager &) = delete;
    cWallCutawayManager &operator=(const cWallCutawayManager &) = delete;

    // cIGZUnknown: slots 0-2 (QueryInterface 0x178b20, AddRef 0x148fb0 and Release 0x2c1150 are folded bodies; ours
    // only in our vtable).
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;

    // cIGZMessageTarget2 slot 3 (0x3ccea0).
    bool DoMessage(void *message) override;

    // Slot 4 is the deleting destructor. Slots 5-14:
    virtual bool Init();                                         // 5 (0x3cd2f0)
    virtual bool Shutdown();                                     // 6 (0x3cee20)
    virtual void SetWallManager(nTSSG::cIWallManager *manager); // 7 (0x1eeb80 folded; ours only in our vtable)
    virtual void AddRequestedPoint(const nTSWorld::WorldPoint *point);     // 8 (0x3cc960)
    virtual void ClearRequestedPoints();                         // 9 (0x3cdc70)
    virtual void SetUseRequestedPoints(bool use);                // 10 (0x3cec60)
    virtual void Reset(int32_t level);                           // 11 (0x3cdcf0)
    // 12 (0x3cdaa0): the per-frame update. `camera` is the view's camera (null: TrackCamera asks the scene for it).
    virtual void Update(nGZSceneGraph::cIViewerRefNode *camera);
    virtual bool UsesRequestedPoints();                          // 13 (0x3cd460)
    virtual void Clear();                                        // 14 (0x3cdc90)

    // ---- helpers (no slots) ----
    // 0x3cca00: clears the change flags (+0xb9..+0xbc and +0xbe; not the requested-points switch).
    void ResetChangeFlags();
    // 0x3cce60: true when anything that moves the cut changed since the last ResetChangeFlags.
    bool AnyChange() const;
    // 0x3ccb90: mLevelWalls = every bare wall segment on `level` that is not in the graph of kind 9 and that the
    // catalog query 0x7ef940 accepts by wall id; then mCandidateWalls = mLevelWalls.
    void CollectLevelWalls(int32_t level);
    // 0x3cca20: every level raised again, the objects on each cut wall (both directions) told, the cut forgotten, and
    // the level's walls collected afresh.
    void RestoreCutWalls(int32_t level);
    // 0x3cec70: the selected Sim's tile position, when the Sim stands on the toolbar's level; mSimMoved when it entered
    // another room (or outdoors another tile quadrant).
    void TrackSelectedSim();
    // 0x3cea50: the camera's frame (the scene's viewer when `camera` is null); mCameraMoved when it changed.
    void TrackCamera(nGZSceneGraph::cIViewerRefNode *camera);
    // 0x3cd470: the candidate walls facing the eye cut; with a position (a world point with its height), the level walls
    // between it and the eye kept in mOccludingWalls. The candidates are used up.
    void CutAroundPosition(bool hasPosition, nGZCompGeom::Vec3 position, nGZSceneGraph::cIViewerRefNode *camera);
    // 0x3ccfe0: the rooms of the points remembered (outdoor points cut around when "cutawayOutside" is on), then every
    // remembered room cut.
    void CutAroundPoints(const PointList *points);
    // 0x3cef50: the cut pushed to the wall manager (see the top of the file).
    void ApplyCuts();
    // 0x3ccd70: whether `to` is in another room than `from` (outdoors: another tile quadrant). Both are tile positions.
    static bool __stdcall PlaceChanged(const nTSWorld::WorldPoint *from, const nTSWorld::WorldPoint *to);
    // 0x3ce1c0: the candidate walls of `room` cut (all of a wall with the room on both sides, else those whose room side
    // faces the eye), then the level walls seen past the facing ones.
    void CutRoom(const float *eye, const uint16_t &room); // room: an entry of mRecentRooms
    // 0x3cdd20: the level walls seen past the open ground within `radius` of an outdoor point.
    void CutAroundOutdoorPoint(const float *eye, const nTSWorld::WorldPoint *point, float radius);
    // 0x3ce690: the level walls the eye sees through towards the lights (graph of kind 3) cut and no longer candidates.
    void CutVisibleWalls(const nTSWorld::LightSet *lights, const float *eye, int32_t level);
    // The walls of `walls` that are level walls too (the match loop CutAroundPosition and CutVisibleWalls each inline).
    WallSegmentSet LevelWallsAmong(const WallSegmentSet &walls) const;

    uint32_t mRefCount = 0;                        // +0x04
    MessageIdSet mMessageIds;                      // +0x08
    nTSSG::cIWallManager *mWallManager;           // +0x10 (the constructor leaves it unset; SetWallManager fills it)
    CutVertexSet mCutVertices;                     // +0x14 the wall vertices last pushed to the wall manager as cut
    WallSegmentSet mLevelWalls;                    // +0x1c the viewed level's walls (CollectLevelWalls)
    WallSegmentSet mCutWalls;                      // +0x24 the walls cut this update (RestoreCutWalls puts them back up)
    WallSegmentSet mOccludingWalls;                // +0x2c level walls between the Sim and the eye (forced into the cut)
    WallSegmentSet mCandidateWalls;                // +0x34 the walls still to cut this update (copy of mLevelWalls)
    std::deque<uint16_t> mRecentRooms;             // +0x3c room ids cut around lately (at most mMemorySize)
    uint32_t mMemorySize = kDefaultMemorySize;     // +0x50 "cutawayMemorySize"
    bool mCutawayOutside = true;                   // +0x54 "cutawayOutside"
    nTSWorld::WorldPoint mSimPosition{-1.0f, -1.0f, 0};      // +0x58 the selected Sim's position (TrackSelectedSim)
    bool mSimPositionValid = false;                // +0x64
    nTSWorld::WorldPoint mSecondPosition{-1.0f, -1.0f, 0};   // +0x68 UNKNOWN: never written (Reset and Clear drop it)
    bool mSecondPositionValid = false;             // +0x74
    PointList mRequestedPoints;                    // +0x78 points cut around when mUseRequestedPoints is set
    AffineTransform3 mCameraFrame;                 // +0x84 the camera frame TrackCamera last saw
    bool mCameraFrameValid = false;                // +0xb8
    bool mSimMoved = false;                        // +0xb9
    bool mRequestsChanged = false;                 // +0xba
    bool mCameraMoved = false;                     // +0xbb
    bool mRoomsReset = false;                      // +0xbc
    bool mUseRequestedPoints = false;              // +0xbd
    bool mWallsChanged = false;                    // +0xbe
    bool mCutawayForSelectedSim = true;            // +0xbf "cutawayForSelectedSim"
};

// The hook entry point for the constructor.
struct cWallCutawayManagerAdapters {
    static cWallCutawayManager *__fastcall Construct(void *memory, void *); // 0x3cc460
};

} // namespace nTSSG
