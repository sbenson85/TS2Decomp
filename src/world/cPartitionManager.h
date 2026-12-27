#pragma once
// nTSWorld::cPartitionManager (lane 261207j, campaign world-lot WL-2b): the lot's walls, fences, fence posts and rooms.
// Framework class 0x6ca2a642, interface id 0x6ca2a64e; 0x90 bytes. The world database makes it (cWorldDB::Init through
// the framework, class factory 0x815910 registered by cDllCOMDirector's constructor) and hands it out as its slot 39.
// RVAs 1.18.0.187.
//
// It keeps twelve wall graphs (cWallGraph), each the walls of one role, and three room managers (cRoomManager) for the
// three room kinds. A wall is added by segment with a catalog id; AddToPartitions (0x814f00) files it into every graph
// its catalog entry asks for (the named walls graph, the room-dividing graphs, the raised and fence graphs, ...). Three
// cWallLayer maps keep the ids and pattern names of the walls by the graph's section id, two cStringMaps the pattern
// names in use (walls, fences), a cFencePostLayer the posts. Every change posts a message while the world DB does.
//
// Faces: +0 cIPartitionManager (vtable 0xe04ee8, 88 slots), +4 cRZUnknown (0xe0504c; the reference count at +8).
// Graph roles (GraphForKind maps a caller's kind to these):
//    0 walls of catalog graph role 1              6 room walls of kind 2 (room manager 2)
//    1 graph role 4                                7 every named wall (not ids 300 / 0x12d): the main graph
//    2 graph role 2                                8 kind 3, not raised
//    3 unnamed walls of catalog kind 2             9 catalog kind 4 (bare segments)
//    4 room walls of kind 0 (room manager 0)      10 fences (id 0x12d)
//    5 room walls of kind 1 (room manager 1)      11 kind 3, raised
//
// Standalone shape (docs/standalone-shape.md): a real class; the class factory and the constructor are hooked, so every
// manager the game makes is ours.
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "world/cRoomManager.h"
#include "world/cStringMap.h"
#include "world/cVertexLayer.h"
#include "world/cWallGraph.h"
#include "world/cWallLayer.h"
#include "world/cWorldDB.h"
#include "world/WorldIterators.h"

#include <cstddef>
#include <cstdint>
#include <map>

namespace nTSWorld {

// A region of the lot (slot 39): a rectangle and its height. The third word is stored but never read.
struct PartitionRegion {
    float minX, minY;
    float unused;
    float maxX, maxY;
    float height;
};
static_assert(sizeof(PartitionRegion) == 0x18, "PartitionRegion");

class cIPartitionManager : public cIWorldObject {
public:
    static constexpr uint32_t kIid = 0x6ca2a64e;

    virtual void SetBounds(int32_t minX, int32_t minY, int32_t maxX, int32_t maxY) = 0;  // 5
    virtual void SetLevels(int32_t minLevel, int32_t maxLevel) = 0;                      // 6
    virtual bool Write(void *fileRef) = 0;                                               // 7
    virtual bool Read(void *fileRef) = 0;                                                // 8
    virtual bool Restart() = 0;                                                          // 9
    virtual bool Reset() = 0;                                                            // 10
    virtual void ShiftLevels(int32_t delta, bool top) = 0;                               // 11
    virtual void SetLevelCount(int32_t levels) = 0;                                      // 12
    virtual void Rebuild() = 0;                                                          // 13
    virtual bool AddWall(uint32_t id, const WorldName *nameA, const WorldName *nameB, const WallSegment *segment) = 0; // 14
    virtual bool RemoveWall(const WallSegment *segment) = 0;                             // 15
    virtual bool AddUnnamedWall(uint32_t id, const WallSegment *segment) = 0;            // 16
    virtual bool RemoveUnnamedWall(const WallSegment *segment) = 0;                      // 17
    virtual bool AddBareSegment(uint32_t id, const WallSegment *segment) = 0;            // 18
    virtual bool RemoveBareSegment(const WallSegment *segment) = 0;                      // 19
    virtual bool AddFence(uint32_t id, const WorldName *nameA, const WorldName *nameB, const WallSegment *segment) = 0; // 20
    virtual bool RemoveFence(const WallSegment *segment) = 0;                            // 21
    virtual uint32_t FenceCount() = 0;                                                   // 22
    virtual WallSegment GetFence(uint32_t index) = 0;                                    // 23
    virtual uint32_t FenceEdgeCount(const LayerVertex *vertex) = 0;                      // 24
    virtual bool HasFenceVertex(const LayerVertex *vertex) = 0;                          // 25
    virtual bool FenceInCell(const worlditer::TileCoord *cell) = 0;                      // 26
    virtual bool FenceOnCellEdge(const worlditer::TileCoordBit *edge) = 0;               // 27
    virtual bool HasFenceSegment(const WallSegment *segment) = 0;                        // 28
    virtual WallSegment FenceSegment(const WallSegment *segment) = 0;                    // 29
    virtual bool IsSolid(const WallSegment *segment) = 0;                                // 30
    virtual bool SetPost(const LayerVertex *vertex, uint32_t value) = 0;                 // 31
    virtual bool RemovePostAs(const LayerVertex *vertex, uint32_t id) = 0;               // 32
    virtual bool RemovePost(const LayerVertex *vertex) = 0;                              // 33
    virtual void UpdatePost(const LayerVertex *vertex) = 0;                              // 34
    virtual bool PlacePost(const LayerVertex *vertex, uint32_t value) = 0;               // 35
    virtual bool SetWallPattern(const WorldName *name, const WallSegment *segment) = 0;      // 36
    virtual bool SetFencePattern(const WorldName *name, const WallSegment *segment) = 0;     // 37
    virtual void BroadcastRoomChanges() = 0;                                             // 38
    virtual void SetRegion(uint32_t key, const PartitionRegion *region, bool enabled) = 0; // 39
    virtual cIWallGraph *GraphForKind(int32_t kind) = 0;                                 // 40
    virtual bool WallHasRecord(const WallSegment *segment) = 0;                          // 41
    virtual bool HasWallVertex(const LayerVertex *vertex) = 0;                           // 42
    virtual bool WallOnCellEdge(const worlditer::TileCoordBit *edge) = 0;                // 43
    virtual bool HasWallSegment(const WallSegment *segment) = 0;                         // 44
    virtual bool HasBareSegment(const WallSegment *segment) = 0;                         // 45
    virtual WallSegment BareSegment(const WallSegment *segment) = 0;                     // 46
    virtual bool WallOnDiagonal(const worlditer::TileCoord *cell) = 0;                   // 47
    virtual bool FenceOnDiagonal(const worlditer::TileCoord *cell) = 0;                  // 48
    virtual WallSegment WallSegmentOf(const WallSegment *segment) = 0;                   // 49
    virtual uint32_t GetWallId(const WallSegment *segment) = 0;                          // 50
    // 51, 52: a class returned by value from a member, so MSVC passes a hidden out pointer first and returns it
    // (`ret 8`, as the original).
    virtual WorldName GetWallRecord(const WallSegment *segment) = 0;                   // 51
    virtual WorldName GetFenceRecord(const WallSegment *segment) = 0;                  // 52
    virtual void WallPatternNames(PatternNameSet *out) = 0;                              // 53
    virtual bool UsesWallPattern(const WorldName *name) = 0;                                 // 54
    virtual uint32_t SegmentCount() = 0;                                                 // 55
    virtual WallSegment GetSegment(uint32_t index) = 0;                                  // 56
    virtual uint32_t WallEdgeCount(const LayerVertex *vertex) = 0;                       // 57
    virtual WallSegment WallEdgeAt(const LayerVertex *vertex, uint32_t index) = 0;       // 58
    virtual bool HasPost(const LayerVertex *vertex) = 0;                                 // 59
    virtual uint32_t PostCount() = 0;                                                    // 60
    virtual bool PrunePosts(LayerVertexList *out) = 0;                                   // 61
    virtual uint32_t WallsAtVertex(const LayerVertex *vertex, uint32_t *distinctProducts) = 0; // 62
    virtual uint32_t BestPostFor(const LayerVertex *vertex) = 0;                         // 63
    virtual bool IsStraightPost(const LayerVertex *vertex) = 0;                          // 64
    virtual uint32_t GetPostId(const LayerVertex *vertex) = 0;                           // 65
    virtual uint32_t UnnamedWallCount() = 0;                                             // 66
    virtual WallSegment GetUnnamedWall(uint32_t index) = 0;                              // 67
    virtual uint32_t UnnamedEdgeCount(const LayerVertex *vertex) = 0;                    // 68
    virtual bool HasUnnamedVertex(const LayerVertex *vertex) = 0;                        // 69
    virtual bool UnnamedInCell(const worlditer::TileCoord *cell) = 0;                    // 70
    virtual bool UnnamedOnCellEdge(const worlditer::TileCoordBit *edge) = 0;             // 71
    virtual bool HasUnnamedSegment(const WallSegment *segment) = 0;                      // 72
    virtual WallSegment UnnamedSegment(const WallSegment *segment) = 0;                  // 73
    virtual uint32_t UnnamedWallId(const WallSegment *segment) = 0;                      // 74
    virtual uint32_t Kind2IdAt(const LayerVertex *vertex) = 0;                           // 75
    virtual void GetTiles(int16_t room, QuadrantList *out, int32_t kind) = 0;            // 76
    virtual TileQuadrant FirstTile(int16_t room, int32_t kind) = 0;                      // 77
    virtual TileQuadrant RandomTile(int16_t room, int32_t kind) = 0;                     // 78
    virtual int16_t GetRoomAtTile(const TileQuadrant *tile, int32_t kind, bool exact) = 0;  // 79
    virtual int16_t GetRoomAtPosition(const float *position, int32_t kind, bool exact) = 0; // 80
    virtual void GetRooms(int32_t kind, RoomIdSet *out) = 0;                             // 81
    virtual void GetRoomsOnLevel(int32_t level, int32_t kind, RoomIdSet *out) = 0;       // 82
    virtual bool RegionCorners(uint32_t key, const float *offset, float *out) = 0;       // 83
    virtual float RegionHeight(uint32_t key) = 0;                                        // 84
    virtual const RoomIdSet *AdjacentRooms(int16_t room) = 0;                            // 85
    virtual void RepostWalls(int32_t kind) = 0;                                          // 86
    virtual void RemoveRaisedWalls() = 0;                                                // 87
};

class cPartitionManager : public cIPartitionManager, public cRZUnknown {
public:
    static constexpr uint32_t kClassId = 0x6ca2a642;
    static constexpr uint32_t kSize = 0x90;
    static constexpr int kGraphCount = 12;
    static constexpr int kRoomKinds = 3;

    cPartitionManager();           // 0x813be0
    ~cPartitionManager() noexcept override; // 0x813e40 (deleting 0x814230, reached through the +4 thunk 0x8141dc)
    cPartitionManager(const cPartitionManager &) = delete;
    cPartitionManager &operator=(const cPartitionManager &) = delete;

    static cPartitionManager *__cdecl Create(); // 0x815910: the framework's factory
    static uint32_t __cdecl ClassId();          // 0x815970

    // Lookups shared by the slots (__cdecl in the original, one int argument).
    static int32_t __stdcall RoomKindIndex(int32_t kind);    // 0x818680: 0-2 as is, else -1
    static uint32_t __stdcall RoomResourceType(int32_t kind); // 0x8186b0: the room manager's record instance
    static uint32_t __stdcall GraphResourceType(int32_t index); // 0x819fd0: the wall graph's record instance

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x816c40; +4 thunk 0x816c75
    uint32_t AddRef() override;                              // folded 0x1dab20
    uint32_t Release() override;                             // folded 0x1e3970

    // cIWorldObject
    bool Init() override;     // 0x815ae0 (slot 3)
    bool Shutdown() override; // 0x819030 (slot 4)

    // cIPartitionManager
    void SetBounds(int32_t minX, int32_t minY, int32_t maxX, int32_t maxY) override; // 0x818900 (slot 5)
    void SetLevels(int32_t minLevel, int32_t maxLevel) override;                     // 0x8188e0 (slot 6)
    bool Write(void *fileRef) override;                                              // 0x8186f0 (slot 7)
    bool Read(void *fileRef) override;                                               // 0x816230 (slot 8)
    bool Restart() override;                                                         // 0x8198b0 (slot 9)
    bool Reset() override;                                                           // 0x815d90 (slot 10)
    void ShiftLevels(int32_t delta, bool top) override; // 0x8145e0 (slot 11) eax-ignored: eax holds `this` (the flag store)
    void SetLevelCount(int32_t levels) override;                                     // 0x814650 (slot 12)
    void Rebuild() override;                                                         // 0x817410 (slot 13)
    bool AddWall(uint32_t id, const WorldName *nameA, const WorldName *nameB, const WallSegment *segment) override; // 0x814be0 (slot 14)
    bool RemoveWall(const WallSegment *segment) override;                            // 0x818120 (slot 15)
    bool AddUnnamedWall(uint32_t id, const WallSegment *segment) override;           // 0x8142a0 (slot 16)
    bool RemoveUnnamedWall(const WallSegment *segment) override;                     // 0x817490 (slot 17)
    bool AddBareSegment(uint32_t id, const WallSegment *segment) override;           // 0x8144f0 (slot 18)
    bool RemoveBareSegment(const WallSegment *segment) override;                     // 0x817c70 (slot 19)
    bool AddFence(uint32_t id, const WorldName *nameA, const WorldName *nameB, const WallSegment *segment) override; // 0x8148b0 (slot 20)
    bool RemoveFence(const WallSegment *segment) override;                           // 0x817e60 (slot 21)
    uint32_t FenceCount() override;                                                  // 0x8169d0 (slot 22)
    WallSegment GetFence(uint32_t index) override;                                   // 0x819470 (slot 23)
    uint32_t FenceEdgeCount(const LayerVertex *vertex) override;                     // 0x8169e0 (slot 24)
    bool HasFenceVertex(const LayerVertex *vertex) override;                         // 0x819110 (slot 25)
    bool FenceInCell(const worlditer::TileCoord *cell) override;                     // 0x819310 (slot 26)
    bool FenceOnCellEdge(const worlditer::TileCoordBit *edge) override;              // 0x819130 (slot 27)
    bool HasFenceSegment(const WallSegment *segment) override;                       // 0x8193d0 (slot 28)
    WallSegment FenceSegment(const WallSegment *segment) override;                   // 0x819720 (slot 29)
    bool IsSolid(const WallSegment *segment) override;                               // 0x816a70 (slot 30)
    bool SetPost(const LayerVertex *vertex, uint32_t value) override;                // 0x814680 (slot 31)
    bool RemovePostAs(const LayerVertex *vertex, uint32_t id) override;              // 0x817cd0 (slot 32)
    bool RemovePost(const LayerVertex *vertex) override;                             // 0x8160a0 (slot 33)
    void UpdatePost(const LayerVertex *vertex) override;                             // 0x819a90 (slot 34)
    bool PlacePost(const LayerVertex *vertex, uint32_t value) override;              // 0x814260 (slot 35)
    bool SetWallPattern(const WorldName *name, const WallSegment *segment) override;     // 0x818d20 (slot 36)
    bool SetFencePattern(const WorldName *name, const WallSegment *segment) override;    // 0x818a10 (slot 37)
    void BroadcastRoomChanges() override;                                            // 0x8158e0 (slot 38)
    void SetRegion(uint32_t key, const PartitionRegion *region, bool enabled) override; // 0x818920 (slot 39)
    cIWallGraph *GraphForKind(int32_t kind) override;                                // 0x81a6b0 (slot 40)
    bool WallHasRecord(const WallSegment *segment) override;                         // 0x81a100 (slot 41)
    bool HasWallVertex(const LayerVertex *vertex) override;                          // 0x819d90 (slot 42)
    bool WallOnCellEdge(const worlditer::TileCoordBit *edge) override;               // 0x819f90 (slot 43)
    bool HasWallSegment(const WallSegment *segment) override;                        // 0x819fb0 (slot 44)
    bool HasBareSegment(const WallSegment *segment) override;                        // 0x815f60 (slot 45)
    WallSegment BareSegment(const WallSegment *segment) override;                    // 0x815f80 (slot 46)
    bool WallOnDiagonal(const worlditer::TileCoord *cell) override;                  // 0x81a080 (slot 47)
    bool FenceOnDiagonal(const worlditer::TileCoord *cell) override;                 // 0x8193f0 (slot 48)
    WallSegment WallSegmentOf(const WallSegment *segment) override;                  // 0x81a5d0 (slot 49)
    uint32_t GetWallId(const WallSegment *segment) override;                         // 0x81a670 (slot 50)
    WorldName GetWallRecord(const WallSegment *segment) override;                  // 0x81a2a0 (slot 51)
    WorldName GetFenceRecord(const WallSegment *segment) override;                 // 0x819520 (slot 52)
    void WallPatternNames(PatternNameSet *out) override;                             // 0x81a4a0 (slot 53)
    bool UsesWallPattern(const WorldName *name) override;                                // 0x815ff0 (slot 54)
    uint32_t SegmentCount() override;                                                // 0x816a10 (slot 55)
    WallSegment GetSegment(uint32_t index) override;                                 // 0x81a130 (slot 56)
    uint32_t WallEdgeCount(const LayerVertex *vertex) override;                      // 0x816a40 (slot 57)
    WallSegment WallEdgeAt(const LayerVertex *vertex, uint32_t index) override;      // 0x81a1d0 (slot 58)
    bool HasPost(const LayerVertex *vertex) override;                                // 0x816ac0 (slot 59)
    uint32_t PostCount() override;                                                   // 0x8169c0 (slot 60)
    bool PrunePosts(LayerVertexList *out) override;                                  // 0x815990 (slot 61)
    uint32_t WallsAtVertex(const LayerVertex *vertex, uint32_t *distinctProducts) override; // 0x816700 (slot 62)
    uint32_t BestPostFor(const LayerVertex *vertex) override;                        // 0x819790 (slot 63)
    bool IsStraightPost(const LayerVertex *vertex) override;                         // 0x8150c0 (slot 64)
    uint32_t GetPostId(const LayerVertex *vertex) override;                          // 0x816bf0 (slot 65)
    uint32_t UnnamedWallCount() override;                                            // 0x8166c0 (slot 66)
    WallSegment GetUnnamedWall(uint32_t index) override;                             // 0x815700 (slot 67)
    uint32_t UnnamedEdgeCount(const LayerVertex *vertex) override;                   // 0x8166d0 (slot 68)
    bool HasUnnamedVertex(const LayerVertex *vertex) override;                       // 0x815350 (slot 69)
    bool UnnamedInCell(const worlditer::TileCoord *cell) override;                   // 0x815620 (slot 70)
    bool UnnamedOnCellEdge(const worlditer::TileCoordBit *edge) override;            // 0x815440 (slot 71)
    bool HasUnnamedSegment(const WallSegment *segment) override;                     // 0x8156e0 (slot 72)
    WallSegment UnnamedSegment(const WallSegment *segment) override;                 // 0x8157c0 (slot 73)
    uint32_t UnnamedWallId(const WallSegment *segment) override;                     // 0x815830 (slot 74)
    uint32_t Kind2IdAt(const LayerVertex *vertex) override;                          // 0x815370 (slot 75)
    void GetTiles(int16_t room, QuadrantList *out, int32_t kind) override;           // 0x8158b0 (slot 76)
    TileQuadrant FirstTile(int16_t room, int32_t kind) override;                     // 0x815860 (slot 77)
    TileQuadrant RandomTile(int16_t room, int32_t kind) override;                    // 0x816d40 (slot 78)
    int16_t GetRoomAtTile(const TileQuadrant *tile, int32_t kind, bool exact) override;  // 0x818610 (slot 79)
    int16_t GetRoomAtPosition(const float *position, int32_t kind, bool exact) override; // 0x818640 (slot 80)
    void GetRooms(int32_t kind, RoomIdSet *out) override;                            // 0x815f10 (slot 81)
    void GetRoomsOnLevel(int32_t level, int32_t kind, RoomIdSet *out) override;      // 0x815f30 (slot 82)
    bool RegionCorners(uint32_t key, const float *offset, float *out) override;      // 0x816ad0 (slot 83)
    float RegionHeight(uint32_t key) override;                                       // 0x816b90 (slot 84)
    const RoomIdSet *AdjacentRooms(int16_t room) override;                           // 0x816650 (slot 85)
    void RepostWalls(int32_t kind) override;                                         // 0x817080 (slot 86)
    void RemoveRaisedWalls() override;                                               // 0x817790 (slot 87)

    // Helpers (__thiscall in the original).
    bool AddNamedWall(uint32_t id, const WorldName *nameA, const WorldName *nameB, const WallSegment *segment); // 0x814d60
    void AddToPartitions(const WallSegment *segment, uint32_t id);      // 0x814f00
    cIWallSection *FindNamedWall(const WallSegment *segment);           // 0x815340 (8 bytes: trapped, callers all ours)
    void CreateGraphs();                                                // 0x815e50
    void ReadLegacyGraph(int32_t index, void *fileRef);                 // 0x816460
    uint32_t CountWallsWithId(const LayerVertex *vertex, const uint32_t *id); // 0x8168e0
    void RemoveFromPartitions(const WallSegment *segment, uint32_t id); // 0x8183d0
    void RebuildAdjacency();                                            // 0x8198d0
    WorldName FenceName(const uint16_t *record);                      // 0x819700
    WorldName WallName(const uint16_t *record);                       // 0x81a480
    void SwapFencePattern(const WorldName *oldName, const WorldName *newName);  // 0x819cc0
    void SwapWallPattern(const WorldName *oldName, const WorldName *newName);   // 0x819cf0
    cIWallSection *WallSectionOnCellEdge(const worlditer::TileCoordBit *edge); // 0x819db0

    struct Region {
        PartitionRegion rect;
        bool enabled;
    };
    using RegionMap = std::map<uint32_t, Region>;
    using AdjacencyMap = std::map<int16_t, RoomIdSet>;

    // (cRZUnknown's reference count at +0x08)
    bool mInitialised = false;                              // +0x0c (Init sets it, Shutdown clears it)
    bool mReady = false;                                    // +0x0d (cleared while Reset / Read run)
    int32_t mMinX = 0, mMinY = 0, mMinLevel = 0;            // +0x10
    int32_t mMaxX = -1, mMaxY = -1, mMaxLevel = 0;          // +0x1c
    RegionMap mRegions;                                     // +0x28 slot 39's regions
    cRZAutoRefCount<cIRoomManager> mRooms[kRoomKinds];      // +0x30
    cRZAutoRefCount<cIWallGraph> mGraphs[kGraphCount];      // +0x3c
    AdjacencyMap mAdjacency;                                // +0x6c rooms next to each room (room kind 2)
    bool mAdjacencyDirty = true;                            // +0x74
    cRZAutoRefCount<cWallLayer> mWallIds;                   // +0x78 graph 7's sections: id, pattern names
    cRZAutoRefCount<cStringMap> mWallPatterns;              // +0x7c
    cRZAutoRefCount<cFencePostLayer> mPosts;                // +0x80
    cRZAutoRefCount<cWallLayer> mUnnamedIds;                // +0x84 graph 3's sections: id
    cRZAutoRefCount<cWallLayer> mFenceIds;                  // +0x88 graph 10's sections: id, pattern names
    cRZAutoRefCount<cStringMap> mFencePatterns;             // +0x8c
};

// Hook adapters for the bodies the game calls with its own conventions.
struct cPartitionManagerAdapters {
    static cPartitionManager *__fastcall Construct(void *memory, void *);
    // `self` is the manager (its cIPartitionManager base, at +0); each calls our member without virtual dispatch.
    static bool __fastcall QueryInterface(cPartitionManager *self, void *, uint32_t riid, void **out);
    static void __fastcall SetBounds(cPartitionManager *self, void *, int32_t minX, int32_t minY, int32_t maxX,
                                     int32_t maxY);
    static void __fastcall SetLevels(cPartitionManager *self, void *, int32_t minLevel, int32_t maxLevel);
};

} // namespace nTSWorld
