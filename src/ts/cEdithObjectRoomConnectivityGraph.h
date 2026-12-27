#pragma once
#include "rz/cRZRefCount.h"
#include "ts/cTSPerson.h"
#include "world/cRoomManager.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace ifaces {
class ObjectModule;
class cITSPerson;
} // namespace ifaces
namespace nTSWorld {
class cIPartitionManager;
} // namespace nTSWorld

// The rooms of a lot and the ways between them (the object module's, cEdithObjectModule +0x1b30): one node per room,
// with an edge for every adjacent room and for every portal (door, stairs) that leads out of it. RVAs are 1.18.0.187.
class cIEdithObjectRoomConnectivityGraph {
public:
    static constexpr uint32_t kOriginalVTable = 0xdc40a4;

    // Slot 0 (ret 0xc, callers read al): the rooms `person` can get to from `startRoom` replace what `outRooms` holds.
    // False, with no rooms, when the graph does not know the room.
    virtual bool CollectReachableRooms(ifaces::cITSPerson *person, int32_t startRoom, ReachableRoomSet *outRooms) = 0;
};

// The graph itself (game vtable 0xdc40ac, 3 slots; the counted face's 0xdc40bc at +4, 6 slots). The game builds it in one
// place, inside the module's constructor (0x421822), so its own constructor has no RVA.
class cEdithObjectRoomConnectivityGraph : public cIEdithObjectRoomConnectivityGraph, public cRZUnknown {
public:
    static constexpr uint32_t kOriginalVTable = 0xdc40ac;
    static constexpr uint32_t kOriginalCountedVTable = 0xdc40bc;

    // One way from a room to another. An edge without a portal joins two rooms that are simply next to each other.
    struct RoomEdge {
        int32_t mFromNode;       // +0x00
        int32_t mToNode;         // +0x04
        int32_t mPortalObjectId; // +0x08: 0 for none
        uint16_t mPartObjectId;  // +0x0c: the part of the portal that named the edge
        int16_t mEntryObjectId;  // +0x0e: the portal part whose check tree is asked
        uint16_t mExitObjectId;  // +0x10
        uint16_t mEntryLevel;    // +0x12: from 1
        uint16_t mExitLevel;     // +0x14
        uint16_t mSlotA;         // +0x16
        uint16_t mSlotB;         // +0x18
        uint16_t mObjectA;       // +0x1a
        uint16_t mObjectB;       // +0x1c
    };

    struct RoomNode {
        std::vector<RoomEdge> mEdges; // +0x00
        int16_t mRoomId;              // +0x0c
        uint32_t mVisitedStamp;       // +0x10: the walk that has been here
        uint32_t mQueuedStamp;        // +0x14: the walk that has this room in its queue, or had
    };

    explicit cEdithObjectRoomConnectivityGraph(ifaces::ObjectModule *objects) : mObjects(objects) {}
    ~cEdithObjectRoomConnectivityGraph() override; // the counted face's slot 3, 0x422890

    // Slot 0, 0x427970: breadth first, each node's edges from the last to the first.
    bool CollectReachableRooms(ifaces::cITSPerson *person, int32_t startRoom, ReachableRoomSet *outRooms) override;
    // Slot 1, 0x425340: forgets every room and edge.
    virtual void Clear();
    // Slot 2, 0x424850: reads the rooms and which ones touch from the lot's partitions, then the portals from the module.
    virtual void Rebuild();

    std::vector<RoomNode> mNodes;          // +0x0c
    // +0x18: room id to index in mNodes (matches MSVC std::map node layout at 0x41e1f0: key +0x10, value +0x14, isnil +0xd, CRT allocator)
    std::map<int16_t, int32_t> mNodeOfRoom;
    uint32_t mWalkStamp = 0;               // +0x20: the current walk's number
    ifaces::ObjectModule *mObjects;        // +0x24: the module that owns the graph

private:
    // One node per room of the lot, and one for the outside.
    void AddRooms(nTSWorld::cIPartitionManager *partitions, nTSWorld::RoomIdSet *rooms);
    // An edge without a portal from each room to every room it touches.
    void AddAdjacentRooms(nTSWorld::cIPartitionManager *partitions, const nTSWorld::RoomIdSet &rooms);
    // The edges the portals (doors, stairs) make.
    void AddPortals();
    // The stamp of a new walk. When the counter wraps, every node forgets its walks.
    uint32_t StartWalk();
    // Whether `person` can use the edge: the portal exists and, when it has a check tree, the tree says yes.
    bool CanPass(ifaces::cITSPerson *person, const RoomEdge &edge) const;

    friend struct cEdithObjectRoomConnectivityGraphLayout;
};

struct cEdithObjectRoomConnectivityGraphLayout {
    using Graph = cEdithObjectRoomConnectivityGraph;
    static_assert(sizeof(Graph) == 0x28);
    static_assert(offsetof(Graph, mNodes) == 0x0c);
    static_assert(offsetof(Graph, mNodeOfRoom) == 0x18);
    static_assert(offsetof(Graph, mWalkStamp) == 0x20);
    static_assert(offsetof(Graph, mObjects) == 0x24);
    static_assert(sizeof(Graph::RoomNode) == 0x18);
    static_assert(offsetof(Graph::RoomNode, mRoomId) == 0x0c);
    static_assert(sizeof(Graph::RoomEdge) == 0x20);
    static_assert(offsetof(Graph::RoomEdge, mEntryObjectId) == 0x0e);
    static_assert(offsetof(Graph::RoomEdge, mObjectB) == 0x1c);
};
