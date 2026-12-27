// cTSPerson, slice 11a (lane 261221t): primary slot 367 CollectReachableRooms (0x517030), cITSPerson slot 78
// GetInteractionFactor (0x517b90), and cITSPerson slot 144 IsPrimaryOwnerOf (0x51c530).
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h.
#include "ts/cTSPerson.h"

#include "game/owned.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSRelationshipTable.h"
#include "ifaces/cTSObject.h"
#include "rz/GameAllocator.h"
#include "rz/ServiceGetters.h"
#include "simantics/cTSInteraction.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <cmath>
#include <cstdint>
#include <list>
#include <map>
#include <unordered_map>
#include <unordered_set>

TS2_OWNED_STATIC(uint32_t, 1014408); // feature bits; bit 2 gates both linked Sim row (cTSPersonSlice5.cpp) and autonomy bias (0x517b90)

namespace {

constexpr uint32_t kPortalObjectGroup = 0xfu;
constexpr int32_t kPortalKind = 0xc;
constexpr uint32_t kMultiTileTrackerIid = 0x5a6216f6u;
constexpr uint32_t kPortalFlagsAttribute = 0x16u;
constexpr uint32_t kPortalHasCheckTreeBit = 4u;
constexpr uint32_t kPortalFunctionIndex = 0xfu;

constexpr uint32_t kAutonomyBiasFeatureBit = 4u;
constexpr uint32_t kFuriousExcludeFlag = 1u;
constexpr float kMinInteractionFactor = 0.0001f;

constexpr uint32_t kOwnershipFlagIndex = 0x19u;
constexpr uint32_t kNoMoreRows = 0xffffffffu;

// Identity pointer hash matching the game's cEdithObjectModule group set (0x50e500 / 0x42dc40).
struct PortalPtrHash {
    size_t operator()(const cRZAutoRefCount<ifaces::cTSObject> &entry) const noexcept
    {
        return reinterpret_cast<uintptr_t>(entry.Get());
    }
};

struct PortalPtrEqual {
    bool operator()(const cRZAutoRefCount<ifaces::cTSObject> &a,
                    const cRZAutoRefCount<ifaces::cTSObject> &b) const noexcept
    {
        return a.Get() == b.Get();
    }
};

using PortalObjectSet =
    std::unordered_set<cRZAutoRefCount<ifaces::cTSObject>, PortalPtrHash, PortalPtrEqual,
                       GZServiceAllocator<cRZAutoRefCount<ifaces::cTSObject>>>;
static_assert(sizeof(PortalObjectSet) == 0x20, "PortalObjectSet layout");

// Minimal typed view of cEdithObjectModule slot 32 (0x427e50): avoids renaming vf32_ObjectModule in generated
// ifaces/ObjectModule.h while standalone/lot_route_plan.h overrides vf32_ObjectModule by name.
class ObjectModuleGroupView : public padslots::PadAfter<cIGZUnknown, 29> {
public:
    virtual const PortalObjectSet *GetObjectGroupSet(uint32_t groupIndex) = 0; // slot 32 (+0x80, 0x427e50)
};

inline int32_t DeactivateAutonomyBias() { return ts2_rva_10dac4c; }
inline bool AutonomyBiasFeatureEnabled() { return (ts2_rva_1014408 & kAutonomyBiasFeatureBit) != 0; }
inline float BiasPositiveExponent() { return ts2_rva_1014534; }
inline float BiasNegativeExponent() { return ts2_rva_1014538; }
inline float FuriousPreferredTuning() { return ts2_rva_1014554; }
inline float GroupLeaderJoinableTuning() { return ts2_rva_1014558; }
inline float GroupMemberJoinableTuning() { return ts2_rva_101455c; }
inline float GroupJoinMemberTuning() { return ts2_rva_1014560; }
inline float GroupJoinLeaderTuning() { return ts2_rva_1014564; }

} // namespace

// ---- primary (+0) slot 367 ----

bool cTSPerson::CollectReachableRooms(ReachableRoomSet *outRooms, int32_t startRoom)
{
    std::unordered_set<int32_t> visitedPortalIds;
    std::list<int32_t> roomQueue;
    std::unordered_set<int32_t> queuedRooms;
    std::map<uint32_t, std::list<ifaces::cTSObject *>> portalsByRoom;

    auto *const self = As<ifaces::cTSObject>(this);
    const PortalObjectSet *const sourcePortals =
        As<ObjectModuleGroupView>(self->GetObjectModule())->GetObjectGroupSet(kPortalObjectGroup);
    // Copy the portal set under counted references so check-tree calls during BFS cannot invalidate iteration.
    PortalObjectSet portalObjects(*sourcePortals);

    for (const auto &entry : portalObjects) {
        ifaces::cTSObject *const obj = entry.Get();
        const int32_t kind = obj->ObjectKind();
        if (static_cast<int16_t>(obj->GetOwnerId()) == -1) continue;

        const bool isWallDoor = obj->IsKind8WithPlacementFlags50();
        if (kind == kPortalKind || obj->ForwardsPrimitives() == 0 || isWallDoor) {
            uint16_t roomA = 0xffffu;
            uint16_t roomB = 0xffffu;
            obj->RefreshRoutingOwnerPair(&roomA, &roomB);
            if (static_cast<int16_t>(roomA) == -1 || static_cast<int16_t>(roomB) == -1) continue;
            portalsByRoom[static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(roomA)))].push_back(obj);
            portalsByRoom[static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(roomB)))].push_back(obj);
        } else {
            const int32_t room = static_cast<int16_t>(obj->GetOwnerId());
            portalsByRoom[static_cast<uint32_t>(room)].push_back(obj);
        }
    }

    auto *const worldDb = As<nTSWorld::cIWorldDB>(
        CachedServiceGetter<ts2_rva_10cc45c, nTSWorld::cWorldDB::kServiceId, nTSWorld::cWorldDB::kIid>());
    nTSWorld::cIPartitionManager *const partitions = worldDb ? worldDb->GetPartitions() : nullptr;

    roomQueue.push_back(startRoom);
    while (!roomQueue.empty()) {
        const int32_t currentRoom = roomQueue.front();
        roomQueue.pop_front();
        if (outRooms->find(currentRoom) != outRooms->end()) continue;

        outRooms->insert(currentRoom);

        if (partitions != nullptr && currentRoom != -1) {
            const nTSWorld::RoomIdSet *const adjacent = partitions->AdjacentRooms(static_cast<int16_t>(currentRoom));
            for (const int16_t adjRoom : *adjacent) {
                if (adjRoom == -1) continue;
                const int32_t nextRoom = static_cast<int32_t>(adjRoom);
                if (outRooms->find(nextRoom) == outRooms->end() && queuedRooms.find(nextRoom) == queuedRooms.end()) {
                    roomQueue.push_back(nextRoom);
                    queuedRooms.insert(nextRoom);
                }
            }
        }

        const auto roomIt = portalsByRoom.find(static_cast<uint32_t>(currentRoom));
        if (roomIt == portalsByRoom.end()) continue;

        for (ifaces::cTSObject *const portalObj : roomIt->second) {
            const int32_t portalId = static_cast<int16_t>(portalObj->GetObjectId());
            if (visitedPortalIds.find(portalId) != visitedPortalIds.end()) continue;

            uint16_t pairA = 0xffffu;
            uint16_t pairB = 0xffffu;
            portalObj->RefreshRoutingOwnerPair(&pairA, &pairB);
            if (static_cast<int16_t>(pairA) == -1 || static_cast<int16_t>(pairB) == -1) continue;

            const uint16_t otherRoomWord = (pairA == static_cast<uint16_t>(currentRoom)) ? pairB : pairA;
            const int32_t otherRoom = static_cast<int16_t>(otherRoomWord);
            if (outRooms->find(otherRoom) != outRooms->end() || queuedRooms.find(otherRoom) != queuedRooms.end()) {
                continue;
            }

            ifaces::cTSObject *const entryPart = portalObj;
            ifaces::cTSObject *const exitPart = portalObj;
            ifaces::cTSObject *leadObj = portalObj;

            cRZAutoRefCount<ifaces::ObjectTracker> tracker;
            if (portalObj->QueryInterface(kMultiTileTrackerIid, tracker.AsPPVoid()) != 0) {
                leadObj = tracker->GetHost()->GetMainObject();
                // ORIGINAL-BUG (0x5177fd..0x517853): entryPart and exitPart are initialised to portalObj (non-null)
                // before scanning the multi-tile host chain, so the loop terminates on the first host. Preserve the
                // second GetHost() call and keep entryPart == exitPart == portalObj.
                (void)tracker->GetHost();
            }

            visitedPortalIds.insert(static_cast<int16_t>(entryPart->GetObjectId()));
            visitedPortalIds.insert(static_cast<int16_t>(exitPart->GetObjectId()));
            visitedPortalIds.insert(static_cast<int16_t>(portalObj->GetObjectId()));

            if ((leadObj->GetAttribute(kPortalFlagsAttribute) & kPortalHasCheckTreeBit) != 0) {
                uint16_t objA = 0;
                uint16_t slotA = 0;
                uint16_t objB = 0;
                uint16_t slotB = 0;
                leadObj->FindNamedPairForRooms(static_cast<uint16_t>(currentRoom), otherRoomWord, &objA, &slotA, &objB,
                                               &slotB);
                const uint16_t treeId =
                    static_cast<uint16_t>(entryPart->GetFunctionTable()->GetFalseTreeId(kPortalFunctionIndex));
                uint16_t args[9] = {};
                args[0] = static_cast<uint16_t>(currentRoom);
                args[1] = otherRoomWord;
                args[2] = static_cast<uint16_t>(entryPart->GetCategory());
                args[3] = static_cast<uint16_t>(exitPart->GetCategory());
                args[4] = objA;
                args[5] = objB;
                args[6] = slotA;
                args[7] = slotB;
                args[8] = 1;
                const uint32_t subjectId = entryPart->GetObjectId();
                ifaces::TreeOwner *const treeOwner = entryPart->GetTreeOwner();
                if (self->RunTree(treeOwner, subjectId, treeId, args, 0, 1, 1) == 0) {
                    continue;
                }
            }

            roomQueue.push_back(otherRoom);
            queuedRooms.insert(otherRoom);
        }
    }

    return true;
}

// ---- cITSPerson (+0x2f0) slot 78 ----

float cTSPersonITS::GetInteractionFactor(ifaces::cTSObject *stackObject, cITSInteraction *interaction)
{
    if (!stackObject || stackObject->IsAvailable() == 0 || DeactivateAutonomyBias() != 0 ||
        !AutonomyBiasFeatureEnabled()) {
        return 1.0f;
    }

    float multiplier = 1.0f;
    uint32_t excludeMask = 0;

    if (interaction != nullptr && interaction->GetTableEntry() != nullptr) {
        if (As<cITSTreeTableEntry>(interaction->GetTableEntry())->GetPreferredByFurious()) {
            cRZAutoRefCount<ifaces::cITSPerson> targetPerson;
            if (stackObject->QueryInterface(cTSPerson::kIidITSPerson, targetPerson.AsPPVoid()) != 0) {
                const int16_t targetRow = static_cast<int16_t>(targetPerson->GetSimRow());
                if (mFuriousSimRows.find(targetRow) != mFuriousSimRows.end()) {
                    excludeMask = kFuriousExcludeFlag;
                    multiplier = FuriousPreferredTuning();
                }
            }
        }

        if (mGroupLeaderSimRow != 0) {
            if (As<cITSTreeTableEntry>(interaction->GetTableEntry())->GetCanJoin()) {
                if (!mGroupJoinMembers.empty()) {
                    const int16_t entryIndex =
                        static_cast<int16_t>(As<cITSTreeTableEntry>(interaction->GetTableEntry())->GetIndex());
                    const int16_t objId = static_cast<int16_t>(stackObject->GetObjectId());
                    std::set<int16_t> &participants = mGroupJoinMembers[{objId, entryIndex}];
                    if (!participants.empty()) {
                        if (participants.find(mGroupLeaderSimRow) != participants.end()) {
                            multiplier *= GroupJoinLeaderTuning();
                        } else {
                            multiplier *= GroupJoinMemberTuning();
                        }
                    }
                }
                const int16_t myRow = static_cast<int16_t>(As<ifaces::cITSPerson>(this)->GetSimRow());
                multiplier *= (mGroupLeaderSimRow == myRow) ? GroupLeaderJoinableTuning() : GroupMemberJoinableTuning();
            }
        }
    }

    nTSWorld::WorldPoint position{};
    stackObject->GetDefinitionKey(&position);
    const uint16_t ownerRoom = stackObject->GetOwnerId();

    float totalBias = 0.0f;
    for (const AutonomyBiasRegion &region : mAutonomyBiasRegions) {
        if (region.mLevel != position.level) continue;
        if (static_cast<uint16_t>(region.mRoomId) != ownerRoom) continue;
        if ((region.mFlags & excludeMask) != 0) continue;

        const float dx = position.x - region.mX;
        const float dy = position.y - region.mY;
        const float dist = static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx)));

        float falloff = 1.0f;
        if (region.mInnerRadius < dist) {
            if (dist < region.mOuterRadius) {
                falloff = (region.mOuterRadius - dist) / (region.mOuterRadius - region.mInnerRadius);
            } else {
                falloff = 0.0f;
            }
        }
        totalBias += falloff * region.mWeight;
    }

    if (totalBias >= 0.0f) {
        const float scale = static_cast<float>(
            std::pow(static_cast<double>(totalBias + 1.0f), static_cast<double>(BiasPositiveExponent())));
        return scale * multiplier;
    }

    const float inv = 1.0f / (1.0f - totalBias);
    const float scale = static_cast<float>(std::pow(static_cast<double>(inv), static_cast<double>(BiasNegativeExponent())));
    const float result = scale * multiplier;
    return result < kMinInteractionFactor ? kMinInteractionFactor : result;
}

// ---- cITSPerson (+0x2f0) slot 144 ----

bool cTSPersonITS::IsPrimaryOwnerOf(ifaces::cTSObject *object)
{
    if (!object) return false;

    const uint32_t simRow =
        static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(As<ifaces::cITSPerson>(this)->GetSimRow())));

    if (object->ForwardsPrimitives() == 0) {
        if ((object->GetAttributeTable()->GetFlags(kOwnershipFlagIndex) & 1u) == 0) return false;
        auto *const useCounters = As<ifaces::cITSRelationshipTable>(object->GetUseCounters());
        if (!useCounters || useCounters->GetValueCount(simRow) <= 1u) return false;

        const uint32_t myUses = useCounters->GetValue(simRow, 1);
        uint32_t maxOtherUses = 0;
        for (uint32_t row = useCounters->GetFirstPerson(); row != kNoMoreRows; row = useCounters->GetNextPerson(row)) {
            if (row != simRow) {
                const uint32_t other = useCounters->GetValue(row, 1);
                if (other >= maxOtherUses) maxOtherUses = other;
            }
        }
        return myUses > maxOtherUses;
    }

    bool result = false;
    cRZAutoRefCount<ifaces::ObjectTracker> tracker;
    if (object->QueryInterface(kMultiTileTrackerIid, tracker.AsPPVoid()) != 0) {
        std::unordered_map<uint32_t, uint32_t> otherUses;
        uint32_t myTotalUses = 0;

        ifaces::ObjectTrackerHost *host = tracker->GetHost();
        ifaces::TokenObjectInfo *const linkedInfo = object->GetObjectInfo()->GetLinkedInfo();
        while (host != nullptr) {
            if ((linkedInfo->GetDefinition()->GetField(kOwnershipFlagIndex) & 1) != 0) {
                ifaces::cTSObject *const part = host->GetMainObject();
                auto *const useCounters = As<ifaces::cITSRelationshipTable>(part->GetUseCounters());
                if (useCounters != nullptr && useCounters->GetValueCount(simRow) > 1u) {
                    myTotalUses += useCounters->GetValue(simRow, 1);
                    for (uint32_t row = useCounters->GetFirstPerson(); row != kNoMoreRows;
                         row = useCounters->GetNextPerson(row)) {
                        if (row != simRow) {
                            uint32_t &accum = otherUses[row];
                            accum += useCounters->GetValue(row, 1);
                        }
                    }
                }
            }
            host = host->GetNextHost();
        }

        uint32_t maxOtherUses = 0;
        for (const auto &entry : otherUses) {
            if (entry.second > maxOtherUses) maxOtherUses = entry.second;
        }
        result = myTotalUses > maxOtherUses;
    }
    return result;
}
