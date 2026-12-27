// The rooms of a lot and the ways between them (the walk: lane 261221ad; the rest: lane 261221ak).
#include "ts/cEdithObjectRoomConnectivityGraph.h"

#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cTSObject.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"

#include <list>

namespace {

constexpr int32_t kNoRoom = -1;
constexpr int16_t kOutsideRoom = 0;
constexpr int32_t kRoomKind = 2; // the partition manager's kind for rooms proper
constexpr uint32_t kPortalFlagsAttribute = 0x16;
constexpr uint16_t kPortalCheckTreeBits = 0xc; // either bit: the portal decides who may pass
constexpr uint32_t kPortalFunctionIndex = 0xf;
constexpr uint32_t kPortalObjectGroup = 0xf;

// Two slots by what they do here, until the shared interfaces (ifaces/ObjectModule.h, ifaces/cTSObject.h) name them.
class ObjectGroupModule : public padslots::PadAfter<cIGZUnknown, 29> {
public:
    virtual const cEdithObjectModule::ObjectGroup *GetObjectGroup(uint32_t group) = 0; // slot 32 (0x427e50)
};
class RoomPortalObject : public padslots::PadAfter<cIGZUnknown, 229> {
public:
    // Slot 232 (0x5ae520, a multi-tile part's 0x548630): appends the ways between rooms the object makes.
    virtual void AppendRoomPortalLinks(std::vector<TSRoomPortalLink> *outLinks) = 0;
};

} // namespace

cEdithObjectRoomConnectivityGraph::~cEdithObjectRoomConnectivityGraph() = default;

// 0x425340
void cEdithObjectRoomConnectivityGraph::Clear()
{
    mNodes.clear();
    mNodeOfRoom.clear();
}

// 0x424850
void cEdithObjectRoomConnectivityGraph::Rebuild()
{
    Clear();
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    nTSWorld::RoomIdSet rooms;
    AddRooms(partitions, &rooms);
    AddAdjacentRooms(partitions, rooms);
    AddPortals();
}

void cEdithObjectRoomConnectivityGraph::AddRooms(nTSWorld::cIPartitionManager *partitions, nTSWorld::RoomIdSet *rooms)
{
    partitions->GetRooms(kRoomKind, rooms);
    rooms->insert(kOutsideRoom);

    mNodes.resize(rooms->size());
    int32_t index = 0;
    for (const int16_t room : *rooms) {
        mNodes[index].mRoomId = room;
        mNodeOfRoom[room] = index;
        ++index;
    }
}

void cEdithObjectRoomConnectivityGraph::AddAdjacentRooms(nTSWorld::cIPartitionManager *partitions,
                                                         const nTSWorld::RoomIdSet &rooms)
{
    // A neighbour the partitions do not list as a room gets an entry of its own, for node 0; so does a portal's room.
    for (const int16_t room : rooms) {
        if (room == kNoRoom) continue;
        for (const int16_t neighbor : *partitions->AdjacentRooms(room)) {
            if (neighbor == kNoRoom) continue;
            RoomEdge edge{};
            edge.mFromNode = mNodeOfRoom[room];
            edge.mToNode = mNodeOfRoom[neighbor];
            edge.mEntryLevel = 1;
            edge.mExitLevel = 1;
            mNodes[edge.mFromNode].mEdges.push_back(edge);
        }
    }
}

void cEdithObjectRoomConnectivityGraph::AddPortals()
{
    // A copy, which counts its objects: the group may change while the portals look up their rooms.
    const cEdithObjectModule::ObjectGroup portals =
        *As<ObjectGroupModule>(mObjects)->GetObjectGroup(kPortalObjectGroup);
    for (const cRZAutoRefCount<ifaces::cTSObject> &portal : portals) {
        ifaces::cTSObject *const object = portal.Get();
        if (static_cast<int16_t>(object->GetOwnerId()) == kNoRoom || object->HasSlotFlag1A()) continue;

        std::vector<TSRoomPortalLink> links;
        As<RoomPortalObject>(object)->AppendRoomPortalLinks(&links);
        for (const TSRoomPortalLink &link : links) {
            RoomEdge edge{};
            edge.mFromNode = mNodeOfRoom[static_cast<int16_t>(link.mFromRoom)];
            edge.mToNode = mNodeOfRoom[static_cast<int16_t>(link.mToRoom)];
            edge.mPortalObjectId = link.mObjectId;
            edge.mPartObjectId = link.mOwnerObjectId;
            edge.mEntryObjectId = static_cast<int16_t>(link.mFromEntryObjectId);
            edge.mExitObjectId = link.mToEntryObjectId;
            edge.mEntryLevel = link.mFromLevel;
            edge.mExitLevel = link.mToLevel;
            edge.mSlotA = link.mFromSlotIndex;
            edge.mSlotB = link.mToSlotIndex;
            edge.mObjectA = link.mFromEntryObjectId2;
            edge.mObjectB = link.mToEntryObjectId2;
            mNodes[edge.mFromNode].mEdges.push_back(edge);
        }
    }
}

// 0x427970
bool cEdithObjectRoomConnectivityGraph::CollectReachableRooms(ifaces::cITSPerson *person, int32_t startRoom,
                                                              ReachableRoomSet *outRooms)
{
    outRooms->clear();
    if (startRoom == kNoRoom) return false;

    const auto start = mNodeOfRoom.find(static_cast<int16_t>(startRoom));
    if (start == mNodeOfRoom.end()) {
        outRooms->clear();
        return false;
    }

    // ORIGINAL-BUG (0x4279f1): the walk whose stamp wraps to 0 clears the nodes' stamps to that same 0, so it takes the
    // start room for visited and finds no rooms at all.
    const uint32_t walk = StartWalk();
    std::list<int32_t> queue;
    queue.push_back(start->second);
    while (!queue.empty()) {
        RoomNode &node = mNodes[queue.front()];
        queue.pop_front();
        if (node.mVisitedStamp == walk) continue;
        node.mVisitedStamp = walk;
        node.mQueuedStamp = walk;
        outRooms->insert(node.mRoomId);

        for (int32_t i = static_cast<int32_t>(node.mEdges.size()) - 1; i >= 0; --i) {
            const RoomEdge &edge = node.mEdges[i];
            RoomNode &target = mNodes[edge.mToNode];
            if (target.mQueuedStamp == walk || !CanPass(person, edge)) continue;
            queue.push_back(edge.mToNode);
            target.mQueuedStamp = walk;
        }
    }
    return true;
}

uint32_t cEdithObjectRoomConnectivityGraph::StartWalk()
{
    if (++mWalkStamp == 0) {
        for (RoomNode &node : mNodes) {
            node.mVisitedStamp = 0;
            node.mQueuedStamp = 0;
        }
    }
    return mWalkStamp;
}

bool cEdithObjectRoomConnectivityGraph::CanPass(ifaces::cITSPerson *person, const RoomEdge &edge) const
{
    if (edge.mPortalObjectId == 0) return true;

    const cRZAutoRefCount<ifaces::cTSObject> portal(mObjects->FindObject(edge.mPortalObjectId));
    if (!portal) return false;
    if ((portal->GetAttribute(kPortalFlagsAttribute) & kPortalCheckTreeBits) == 0) return true;

    const cRZAutoRefCount<ifaces::cTSObject> entry(mObjects->FindObject(edge.mEntryObjectId));
    if (!entry) return false;

    const uint16_t checkTree = static_cast<uint16_t>(entry->GetFunctionTable()->GetFalseTreeId(kPortalFunctionIndex));
    uint16_t args[] = {
        static_cast<uint16_t>(mNodes[edge.mFromNode].mRoomId),
        static_cast<uint16_t>(mNodes[edge.mToNode].mRoomId),
        edge.mEntryLevel,
        edge.mExitLevel,
        edge.mObjectA,
        edge.mObjectB,
        edge.mSlotA,
        edge.mSlotB,
        1,
    };
    ifaces::cTSObject *const sim = person->GetSimObject();
    const uint16_t entryId = entry->GetObjectId();
    return sim->RunTree(entry->GetTreeOwner(), entryId, checkTree, args, 0, 1, 1) != 0;
}
