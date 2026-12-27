// A cTSObject as a routing container: its named entries and the pairs of them (rebuilt when placement changes), whether
// it is a routing container (slot 225) and the rooms its two ends stand in (slot 229). Field map and conventions:
// src/ts/cTSObject.h. Calls on the object itself go through its vtable, as the original's do.
#include "ts/cTSObject.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "simantics/SimGeometry.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"

#include <algorithm>
#include <cstdint>

namespace {

constexpr uint16_t kNoRoom = 0xffff;
constexpr int32_t kRoomKind = 2; // the partition kind both ends' rooms are looked up in

} // namespace

// ---- slot 225 ----

bool cTSObject::IsRoutingContainer()
{
    if (!As<ifaces::cTSObject>(this)->HasCleanupTree() || !mInitialized) return false;
    if (mPlacementUpdated) RebuildNamedLinks();
    return !mNamedPairs.empty();
}

// ---- slot 229 ----

bool cTSObject::RefreshRoutingOwnerPair(uint16_t *first, uint16_t *second)
{
    if (!FindNamedPairRooms(first, second)) return false;
    if (*first == mRoutingOwnerPair[0] && *second == mRoutingOwnerPair[1]) return false;
    mRoutingOwnerPair[0] = *first;
    mRoutingOwnerPair[1] = *second;
    return true;
}

// ---- the named entries and pairs ----

void cTSObject::RebuildNamedLinks()
{
    if (!mPlacementUpdated || !mInitialized) return;
    mNamedEntries.clear();
    mNamedPairs.clear();
    As<ifaces::cTSObject>(this)->CollectNamedLinks(this);
    if (mNamedEntries.size() > 1) ResolveNamedPairs();
    mPlacementUpdated = 0;
}

void cTSObject::ResolveNamedPairs()
{
    // The original asks for the object table here and never uses the result; the call is kept because the slot is
    // the globals' own and a fake or replacement may observe it.
    As<ifaces::cITSGlobals>(mContext.Get())->GetObjectTable();

    // The index of the first entry called `name`, other than `skip`; -1 for none.
    const auto entryNamed = [this](const cRZString &name, int32_t skip) {
        for (size_t i = 0; i < mNamedEntries.size(); ++i) {
            const int32_t index = static_cast<int32_t>(i);
            if (index != skip && mNamedEntries[i].mName.mString == name.mString) return index;
        }
        return -1;
    };
    for (TSObjectNamedPair &pair : mNamedPairs) {
        if (pair.mFirstEntry < 0 && !pair.mFirst.mString.empty()) {
            const int32_t found = entryNamed(pair.mFirst, -1);
            if (found >= 0) pair.mFirstEntry = found;
        }
        if (pair.mSecondEntry < 0 && !pair.mSecond.mString.empty()) {
            const int32_t found = entryNamed(pair.mSecond, pair.mFirstEntry);
            if (found >= 0) pair.mSecondEntry = found;
        }
    }

    const auto unlinked = [](const TSObjectNamedPair &pair) {
        return pair.mFirstEntry < 0 || pair.mSecondEntry < 0 || pair.mFirstEntry == pair.mSecondEntry;
    };
    mNamedPairs.erase(std::remove_if(mNamedPairs.begin(), mNamedPairs.end(), unlinked), mNamedPairs.end());
}

bool cTSObject::FindNamedPairRooms(uint16_t *first, uint16_t *second)
{
    RebuildNamedLinks();
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();

    uint16_t roomA = kNoRoom;
    uint16_t roomB = kNoRoom;
    // Notes the room `entry` stands in. The first room met becomes roomA; each later room is stored in roomB, except
    // that a repeat of roomA does so only while roomB is still unset. Returns true once a room other than roomA is
    // met, which ends the walk.
    const auto meet = [&](const TSObjectNamedEntry &entry) {
        nTSWorld::WorldPoint where = {-1.0f, -1.0f, 0};
        if (!GetNamedEntryWorldPosition(&entry, &where)) return false;
        const uint16_t room =
            static_cast<uint16_t>(partitions->GetRoomAtPosition(&where.x, kRoomKind, true));
        if (room == kNoRoom) return false;
        if (roomA == kNoRoom) {
            roomA = room;
            return false;
        }
        if (roomB != kNoRoom && room == roomA) return false;
        roomB = room;
        return room != roomA;
    };
    for (const TSObjectNamedPair &pair : mNamedPairs) {
        const size_t count = mNamedEntries.size();
        if (pair.mFirstEntry < 0 || static_cast<size_t>(pair.mFirstEntry) >= count) continue;
        if (pair.mSecondEntry < 0 || static_cast<size_t>(pair.mSecondEntry) >= count) continue;
        if (meet(mNamedEntries[pair.mFirstEntry]) || meet(mNamedEntries[pair.mSecondEntry])) {
            *first = roomA;
            *second = roomB;
            return true;
        }
    }
    if (roomA == kNoRoom || roomB == kNoRoom) return false;
    *first = roomA;
    *second = roomB;
    return true;
}

bool cTSObject::GetNamedEntryWorldPosition(const TSObjectNamedEntry *entry, nTSWorld::WorldPoint *out)
{
    auto *const objects = As<ifaces::cITSGlobals>(mContext.Get())->GetObjectTable();
    const cRZAutoRefCount<ifaces::cTSObject> object(As<ifaces::cTSObject>(objects->FindObject(entry->mObjectId)));
    if (!object || !object->IsAvailable()) return false;
    const uint16_t facing = object->GetAttribute(1);
    if (out) {
        float turn[4];
        simgeom::NotchQuaternion(turn, facing);
        float offset[3] = {entry->mOffset[0], entry->mOffset[1], entry->mOffset[2]};
        simgeom::RotateByQuaternion(offset, turn);
        const int32_t level = object->GetCategory();
        float cell[3];
        worldmath::FixedToPosition(cell, static_cast<const int32_t *>(object->GetFixedPosition()), level);
        out->x = cell[0] + offset[0];
        out->y = offset[1] + cell[1];
        out->level = object->GetCategory() - 1;
    }
    return true;
}
