// A cTSObject's routing / entry-point and named-link cluster (Slice 12, lane 261220u):
//   slot 228 GetPortalIndex (0x5ae8d0)
//   slot 230 FindNamedPairForRooms (0x5adfd0)
//   slot 231 FindRoutingSlotIndex (0x5adca0)
//   slot 347 CollectNamedLinks (0x5ac9f0)
//   slot 348 CollectRoutingSlotLinks (0x5acfb0)
//   slot 349 AppendRoomPortalLinks (0x5ae550)
// and their private helpers:
//   OppositeDirectionName (0x5aed30)
//   CollectLinkedObjectPortal (0x5acab0)
//   FindContainmentSlotIndexByName (0x5adda0)
//   FindNamedEntryIndex (0x5aeb50)
//   TSObjectNamedEntry::TSObjectNamedEntry (0x5aaae0)
//
// Field map and conventions: src/ts/cTSObject.h. Calls on objects go through typed interfaces, matching the original's
// virtual dispatch order and short-circuit behavior.
#include "ts/cTSObject.h"

#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "rz/StringKeyParser.h"
#include "ts/cITSSlot.h"
#include "ts/cTSObjectSelector.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"

#include <cstdint>
#include <cstring>

namespace {

constexpr uint16_t kNoRoom = 0xffff;
constexpr int32_t kRoomKind = 2; // partition kind for room lookups

// ObjectKind values that produce directional/portal routing-slot entries.
constexpr int32_t kKindDoor = 8;
constexpr int32_t kKindArchOrPortalA = 10;
constexpr int32_t kKindStairsOrPortalB = 11;
constexpr int32_t kKindStairsOrPortalC = 12;

// TSObjectNamedEntry::mFlags bits.
constexpr uint16_t kEntryFlagBit0 = 0x0001; // set when !TestsFlagBit22() (or for non-seat entries)
constexpr uint16_t kEntryFlagBit1 = 0x0002; // set when !TestsFlagBit23() (or for non-seat entries)
constexpr uint16_t kEntryFlagNegatesRadius = 0x0100;
constexpr uint16_t kEntryFlagIgnoresRadius = 0x0200;

// Inter-Object Portal Link (#IOPL1 / #IOPL2) attribute indices.
constexpr uint32_t kAttrIopl1SourceSlot = 0x58;
constexpr uint32_t kAttrIopl1TargetSlot = 0x59;
constexpr uint32_t kAttrIopl1TargetId = 0x5a;
constexpr uint32_t kAttrIopl1GuidLow = 0x5b;
constexpr uint32_t kAttrIopl1GuidHigh = 0x5c;

constexpr uint32_t kAttrIopl2SourceSlot = 0x5d;
constexpr uint32_t kAttrIopl2TargetSlot = 0x5e;
constexpr uint32_t kAttrIopl2TargetId = 0x5f;
constexpr uint32_t kAttrIopl2GuidLow = 0x60;
constexpr uint32_t kAttrIopl2GuidHigh = 0x61;

struct OppositeSuffix {
    const char *suffix;
    uint32_t suffixLen;
    const char *opposite;
};

constexpr OppositeSuffix kOppositeSuffixes[] = {
    {"_n", 2, "_s"},
    {"_s", 2, "_n"},
    {"_e", 2, "_w"},
    {"_w", 2, "_e"},
    {"_nw", 3, "_se"},
    {"_ne", 3, "_sw"},
    {"_sw", 3, "_ne"},
    {"_se", 3, "_nw"},
    {"_top", 4, "_bottom"},
    {"_bottom", 7, "_top"},
};

} // namespace

// ---- 0x5aaae0: TSObjectNamedEntry default constructor ----

TSObjectNamedEntry::TSObjectNamedEntry() : mObjectId(0), mFlags(0), mSlotIndex(0), mContainmentSlot(0) {}

// ---- slot 228 (0x5ae8d0) ----

int32_t cTSObject::GetPortalIndex(uint32_t objectId, uint32_t portal)
{
    RebuildNamedLinks();
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();

    const int16_t targetObjId = static_cast<int16_t>(objectId);
    const int32_t targetSlot = static_cast<int32_t>(static_cast<int16_t>(portal));
    for (const TSObjectNamedEntry &entry : mNamedEntries) {
        if (entry.mObjectId == targetObjId && entry.mSlotIndex == targetSlot) {
            nTSWorld::WorldPoint where = {-1.0f, -1.0f, 0};
            if (GetNamedEntryWorldPosition(&entry, &where)) {
                return partitions->GetRoomAtPosition(&where.x, kRoomKind, true);
            }
        }
    }
    return -1;
}

// ---- slot 230 (0x5adfd0) ----

bool cTSObject::FindNamedPairForRooms(uint16_t roomA, uint16_t roomB, uint16_t *outObjA, uint16_t *outSlotA,
                                      uint16_t *outObjB, uint16_t *outSlotB)
{
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();

    for (const TSObjectNamedPair &pair : mNamedPairs) {
        const int32_t firstIdx = pair.mFirstEntry;
        const int32_t secondIdx = pair.mSecondEntry;
        const size_t entryCount = mNamedEntries.size();
        if (firstIdx < 0 || static_cast<size_t>(firstIdx) >= entryCount) continue;
        if (secondIdx < 0 || static_cast<size_t>(secondIdx) >= entryCount) continue;

        const TSObjectNamedEntry &firstEntry = mNamedEntries[static_cast<size_t>(firstIdx)];
        nTSWorld::WorldPoint firstPos = {-1.0f, -1.0f, 0};
        if (!GetNamedEntryWorldPosition(&firstEntry, &firstPos)) continue;

        const uint16_t firstRoom =
            static_cast<uint16_t>(partitions->GetRoomAtPosition(&firstPos.x, kRoomKind, true));
        if (firstRoom != roomA && firstRoom != roomB) continue;

        const TSObjectNamedEntry &secondEntry = mNamedEntries[static_cast<size_t>(secondIdx)];
        nTSWorld::WorldPoint secondPos = {-1.0f, -1.0f, 0};
        if (!GetNamedEntryWorldPosition(&secondEntry, &secondPos)) continue;

        const uint16_t secondRoom =
            static_cast<uint16_t>(partitions->GetRoomAtPosition(&secondPos.x, kRoomKind, true));
        if (firstRoom == roomA && secondRoom == roomB) {
            *outObjA = static_cast<uint16_t>(firstEntry.mObjectId);
            *outSlotA = static_cast<uint16_t>(firstEntry.mSlotIndex);
            *outObjB = static_cast<uint16_t>(secondEntry.mObjectId);
            *outSlotB = static_cast<uint16_t>(secondEntry.mSlotIndex);
            return true;
        }
        if (firstRoom == roomB && secondRoom == roomA) {
            *outObjA = static_cast<uint16_t>(secondEntry.mObjectId);
            *outSlotA = static_cast<uint16_t>(secondEntry.mSlotIndex);
            *outObjB = static_cast<uint16_t>(firstEntry.mObjectId);
            *outSlotB = static_cast<uint16_t>(firstEntry.mSlotIndex);
            return true;
        }
    }
    return false;
}

// ---- slot 231 (0x5adca0) ----

int16_t cTSObject::FindRoutingSlotIndex(cITSRoutingSlot *routingSlot)
{
    if (!routingSlot || !routingSlot->IsSeatSlot()) return 0;

    cRZString name;
    auto *const self = As<ifaces::cTSObject>(this);
    if (!self->GetSlotName(routingSlot->AsSlot(), 0, &name, 0)) return 0;
    if (!routingSlot->IsContainerSlot()) return 0;
    return static_cast<int16_t>(FindContainmentSlotIndexByName(self, name.ToChar()));
}

// ---- 0x5adda0: FindContainmentSlotIndexByName ----

int32_t cTSObject::FindContainmentSlotIndexByName(ifaces::cTSObject *object, const char *name)
{
    if (!object) return 0;
    const int32_t count = static_cast<int32_t>(object->GetSlotCount());
    for (int32_t i = 0; i < count; ++i) {
        auto *const slot = static_cast<cITSObjectSlot *>(object->GetSlot(i));
        if (!slot) continue;
        cRZString slotName;
        if (object->GetSlotName(slot->AsSlot(), 0, &slotName, 0) && slotName.mString == name) {
            return i + 1;
        }
    }
    return 0;
}

// ---- 0x5aeb50: FindNamedEntryIndex ----

int16_t cTSObject::FindNamedEntryIndex(const char *name)
{
    for (int32_t i = static_cast<int32_t>(mNamedEntries.size()) - 1; i >= 0; --i) {
        if (mNamedEntries[static_cast<size_t>(i)].mName.mString == name) {
            return static_cast<int16_t>(i);
        }
    }
    return -1;
}

// ---- slot 347 (0x5ac9f0) ----

void cTSObject::CollectNamedLinks(cTSObject *target)
{
    auto *const self = As<ifaces::cTSObject>(this);
    auto *const targetFace = As<ifaces::cTSObject>(target);
    if (self->ObjectKind() == kKindStairsOrPortalC) {
        const cRZAutoRefCount<ifaces::cTSObject> sibling(self->FindGroupSibling());
        if (sibling) {
            targetFace->CollectRoutingSlotLinks(self);
            targetFace->CollectRoutingSlotLinks(sibling.Get());
        }
    } else {
        targetFace->CollectRoutingSlotLinks(self);
    }
    target->CollectLinkedObjectPortal(self, true);
    target->CollectLinkedObjectPortal(self, false);
}

// ---- 0x5aed30: OppositeDirectionName ----

bool __cdecl cTSObject::OppositeDirectionName(const cRZString *name, cRZString *out)
{
    cRZString lower(*name);
    rzstring::LowerCase(lower);

    for (const OppositeSuffix &rule : kOppositeSuffixes) {
        if (rzstring::EndsWith(lower, rule.suffix, rule.suffixLen, true)) {
            cRZString replacement(rule.opposite);
            out->mString = lower.mString;
            cIGZString *const outIface = out;
            outIface->Erase(lower.Strlen() - rule.suffixLen, rule.suffixLen);
            outIface->Append(replacement);
            return true;
        }
    }
    return false;
}

// ---- slot 348 (0x5acfb0) ----

void cTSObject::CollectRoutingSlotLinks(ifaces::cTSObject *source)
{
    if (!source || !mInitialized) return;

    const int32_t slotCount = static_cast<int32_t>(source->GetRoutingSlotCount());
    for (int32_t i = 0; i < slotCount; ++i) {
        auto *const routingSlot = static_cast<cITSRoutingSlot *>(source->GetRoutingSlot(i));
        if (!routingSlot) continue;

        if (routingSlot->IsSeatSlot()) {
            cRZString primaryName;
            cRZString linkedName;
            const bool hasLinked = source->GetSlotName(routingSlot->AsSlot(), 1, &linkedName, 0) != 0;
            if (hasLinked) {
                rzstring::LowerCase(linkedName);
            }

            if (source->GetSlotName(routingSlot->AsSlot(), 0, &primaryName, 0)) {
                rzstring::LowerCase(primaryName);
                const int16_t existing = FindNamedEntryIndex(primaryName.ToChar());
                if (existing < 0) {
                    TSObjectNamedEntry entry;
                    entry.mName.mString = primaryName.mString;
                    entry.mSlotIndex = i;
                    entry.mObjectId = static_cast<int16_t>(source->GetObjectId());
                    source->GetRoutingSlotOffset(entry.mOffset, static_cast<uint32_t>(i), 0.0f);
                    int32_t facing = source->GetSlotFacing(routingSlot->AsSlot(), 0);
                    if (routingSlot->NegatesActorRadius()) {
                        facing = (facing + 4) % 8;
                    }
                    entry.mFacing = facing;

                    uint16_t flags = 0;
                    if (!routingSlot->TestsFlagBit22()) flags |= kEntryFlagBit0;
                    if (!routingSlot->TestsFlagBit23()) flags |= kEntryFlagBit1;
                    if (routingSlot->NegatesActorRadius()) flags |= kEntryFlagNegatesRadius;
                    if (routingSlot->IgnoresActorRadius()) flags |= kEntryFlagIgnoresRadius;
                    entry.mFlags = flags;

                    if (routingSlot->IsContainerSlot()) {
                        entry.mContainmentSlot =
                            static_cast<int16_t>(FindContainmentSlotIndexByName(source, primaryName.ToChar()));
                        if (entry.mContainmentSlot != 0) {
                            mNamedEntries.push_back(entry);
                        }
                    } else {
                        entry.mContainmentSlot = 0;
                        mNamedEntries.push_back(entry);
                    }

                    if (hasLinked) {
                        TSObjectNamedPair pair;
                        pair.mFirstEntry = static_cast<int32_t>(mNamedEntries.size()) - 1;
                        pair.mSecond.mString = linkedName.mString;
                        mNamedPairs.push_back(pair);
                    }
                } else if (hasLinked) {
                    TSObjectNamedPair pair;
                    pair.mFirstEntry = FindNamedEntryIndex(primaryName.ToChar());
                    pair.mSecond.mString = linkedName.mString;
                    mNamedPairs.push_back(pair);
                }
            }
        } else {
            if (source->ObjectKind() != kKindArchOrPortalA && source->ObjectKind() != kKindDoor &&
                source->ObjectKind() != kKindStairsOrPortalB && source->ObjectKind() != kKindStairsOrPortalC) {
                continue;
            }

            cRZString primaryName;
            if (source->GetSlotName(routingSlot->AsSlot(), 0, &primaryName, 0)) {
                rzstring::LowerCase(primaryName);
                const int16_t existing = FindNamedEntryIndex(primaryName.ToChar());
                if (existing < 0) {
                    TSObjectNamedEntry entry;
                    entry.mName.mString = primaryName.mString;
                    entry.mSlotIndex = i;
                    entry.mObjectId = static_cast<int16_t>(source->GetObjectId());
                    source->GetRoutingSlotOffset(entry.mOffset, static_cast<uint32_t>(i), 0.0f);
                    int32_t facing = source->GetSlotFacing(routingSlot->AsSlot(), 0);
                    if (routingSlot->NegatesActorRadius()) {
                        facing = (facing + 4) % 8;
                    }
                    entry.mFacing = facing;

                    uint16_t flags = kEntryFlagBit0 | kEntryFlagBit1;
                    if (routingSlot->NegatesActorRadius()) flags |= kEntryFlagNegatesRadius;
                    if (routingSlot->IgnoresActorRadius()) flags |= kEntryFlagIgnoresRadius;
                    entry.mFlags = flags;
                    entry.mContainmentSlot = 0;
                    mNamedEntries.push_back(entry);

                    TSObjectNamedPair pair;
                    if (OppositeDirectionName(&primaryName, &pair.mSecond)) {
                        pair.mFirstEntry = static_cast<int32_t>(mNamedEntries.size()) - 1;
                        pair.mFirst.mString = primaryName.mString;
                        mNamedPairs.push_back(pair);
                    }
                } else if (source->ObjectKind() == kKindDoor && source->IsClosestTileForRoutingSlot(i)) {
                    TSObjectNamedEntry &entry = mNamedEntries[static_cast<size_t>(existing)];
                    entry.mObjectId = static_cast<int16_t>(source->GetObjectId());
                    source->GetRoutingSlotOffset(entry.mOffset, static_cast<uint32_t>(i), 0.0f);
                    entry.mFacing = source->GetSlotFacing(routingSlot->AsSlot(), 0);
                    entry.mContainmentSlot = 0;
                }
            }
        }
    }
}

// ---- 0x5acab0: CollectLinkedObjectPortal ----

void cTSObject::CollectLinkedObjectPortal(ifaces::cTSObject *source, bool isFirstLink)
{
    if (!source) return;

    const uint16_t targetId = source->GetAttribute(isFirstLink ? kAttrIopl1TargetId : kAttrIopl2TargetId);
    if (targetId == 0) return;

    auto *const objectTable = As<ifaces::cITSGlobals>(mContext.Get())->GetObjectTable();
    const int16_t sourceSlotIdx =
        static_cast<int16_t>(source->GetAttribute(isFirstLink ? kAttrIopl1SourceSlot : kAttrIopl2SourceSlot));
    if (sourceSlotIdx < 0 || sourceSlotIdx >= static_cast<int32_t>(source->GetRoutingSlotCount())) return;

    const cRZAutoRefCount<ifaces::cTSObject> target(
        As<ifaces::cTSObject>(objectTable->FindObject(static_cast<int32_t>(static_cast<int16_t>(targetId)))));
    if (!target) return;

    const uint32_t guid = static_cast<uint32_t>(As<cITSObjectSelector>(target->GetObjectInfo())->GetGUID());
    if (static_cast<uint16_t>(guid >> 16) != source->GetAttribute(isFirstLink ? kAttrIopl1GuidHigh : kAttrIopl2GuidHigh))
        return;
    if (static_cast<uint16_t>(guid & 0xffffu) !=
        source->GetAttribute(isFirstLink ? kAttrIopl1GuidLow : kAttrIopl2GuidLow))
        return;

    const int16_t targetSlotIdx =
        static_cast<int16_t>(source->GetAttribute(isFirstLink ? kAttrIopl1TargetSlot : kAttrIopl2TargetSlot));
    if (targetSlotIdx < 0 || targetSlotIdx >= static_cast<int32_t>(target->GetRoutingSlotCount())) return;

    auto *const sourceSlot = static_cast<cITSRoutingSlot *>(source->GetRoutingSlot(static_cast<uint32_t>(sourceSlotIdx)));
    const char *const sourceName = isFirstLink ? "#IOPL1" : "#IOPL2";
    const char *const targetName = isFirstLink ? "#IOPL1 linked object" : "#IOPL2 linked object";

    TSObjectNamedPair pair;
    if (sourceSlot) {
        TSObjectNamedEntry entry;
        entry.mName.mString.assign(sourceName);
        entry.mSlotIndex = sourceSlotIdx;
        entry.mObjectId = static_cast<int16_t>(source->GetObjectId());
        source->GetRoutingSlotOffset(entry.mOffset, static_cast<uint32_t>(sourceSlotIdx), 0.0f);
        int32_t facing = source->GetSlotFacing(sourceSlot->AsSlot(), 0);
        if (sourceSlot->NegatesActorRadius()) {
            facing = (facing + 4) % 8;
        }
        entry.mFacing = facing;
        entry.mFlags = 0;
        entry.mContainmentSlot = 0;
        if (sourceSlot->IsContainerSlot()) {
            entry.mContainmentSlot = source->FindRoutingSlotIndex(sourceSlot);
        }
        mNamedEntries.push_back(entry);
        pair.mFirstEntry = static_cast<int32_t>(mNamedEntries.size()) - 1;
    }

    auto *const targetSlot = static_cast<cITSRoutingSlot *>(target->GetRoutingSlot(static_cast<uint32_t>(targetSlotIdx)));
    if (targetSlot) {
        TSObjectNamedEntry entry;
        entry.mName.mString.assign(targetName);
        entry.mSlotIndex = targetSlotIdx;
        entry.mObjectId = static_cast<int16_t>(target->GetObjectId());
        target->GetRoutingSlotOffset(entry.mOffset, static_cast<uint32_t>(targetSlotIdx), 0.0f);
        int32_t facing = target->GetSlotFacing(targetSlot->AsSlot(), 0);
        entry.mFlags = 0;
        entry.mContainmentSlot = 0;
        // ORIGINAL-BUG: 0x5acecb tests sourceSlot->NegatesActorRadius() instead of targetSlot's, and would
        // dereference null if sourceSlot were null while targetSlot were non-null.
        if (sourceSlot && sourceSlot->NegatesActorRadius()) {
            facing = (facing + 4) % 8;
        }
        entry.mFacing = facing;
        if (targetSlot->IsContainerSlot()) {
            entry.mContainmentSlot = target->FindRoutingSlotIndex(targetSlot);
        }
        mNamedEntries.push_back(entry);
        pair.mSecondEntry = static_cast<int32_t>(mNamedEntries.size()) - 1;
    }

    pair.mIsLinkedObject = 1;
    mNamedPairs.push_back(pair);
}

// ---- slot 349 (0x5ae550) ----

void cTSObject::AppendRoomPortalLinks(std::vector<TSRoomPortalLink> *outLinks, uint32_t portalOwnerId)
{
    RebuildNamedLinks();
    nTSWorld::cIPartitionManager *const partitions = worldsvc::CachedWorldDB()->GetPartitions();

    auto *const self = As<ifaces::cTSObject>(this);
    const bool isKind8Wall = self->IsKind8WithPlacementFlags50();
    const int32_t kind = self->ObjectKind();
    int32_t directions = 2;
    if (kind != kKindStairsOrPortalC && self->ForwardsPrimitives() && !isKind8Wall) {
        directions = 1;
    }

    for (const TSObjectNamedPair &pair : mNamedPairs) {
        const int32_t firstIdx = pair.mFirstEntry;
        const int32_t secondIdx = pair.mSecondEntry;
        const size_t entryCount = mNamedEntries.size();
        if (firstIdx < 0 || static_cast<size_t>(firstIdx) >= entryCount) continue;
        if (secondIdx < 0 || static_cast<size_t>(secondIdx) >= entryCount) continue;

        uint16_t firstRoom = kNoRoom;
        nTSWorld::WorldPoint firstPos = {-1.0f, -1.0f, 0};
        if (GetNamedEntryWorldPosition(&mNamedEntries[static_cast<size_t>(firstIdx)], &firstPos)) {
            firstRoom = static_cast<uint16_t>(partitions->GetRoomAtPosition(&firstPos.x, kRoomKind, true));
        }

        uint16_t secondRoom = kNoRoom;
        nTSWorld::WorldPoint secondPos = {-1.0f, -1.0f, 0};
        if (GetNamedEntryWorldPosition(&mNamedEntries[static_cast<size_t>(secondIdx)], &secondPos)) {
            secondRoom = static_cast<uint16_t>(partitions->GetRoomAtPosition(&secondPos.x, kRoomKind, true));
        }

        if (firstRoom == kNoRoom || secondRoom == kNoRoom || firstRoom == secondRoom) continue;

        for (int32_t dir = 0; dir < directions; ++dir) {
            const bool forward = (dir == 0);
            const uint16_t fromRoom = forward ? firstRoom : secondRoom;
            const uint16_t toRoom = forward ? secondRoom : firstRoom;
            const int32_t fromLevel = (forward ? firstPos.level : secondPos.level) + 1;
            const int32_t toLevel = (forward ? secondPos.level : firstPos.level) + 1;
            const TSObjectNamedEntry &fromEntry = mNamedEntries[static_cast<size_t>(forward ? firstIdx : secondIdx)];
            const TSObjectNamedEntry &toEntry = mNamedEntries[static_cast<size_t>(forward ? secondIdx : firstIdx)];

            TSRoomPortalLink link{};
            link.mFromRoom = static_cast<int16_t>(fromRoom);
            link.mToRoom = static_cast<int16_t>(toRoom);
            link.mOwnerObjectId = static_cast<uint16_t>(portalOwnerId);
            link.mFromEntryObjectId = static_cast<uint16_t>(fromEntry.mObjectId);
            link.mToEntryObjectId = static_cast<uint16_t>(toEntry.mObjectId);
            link.mFromLevel = static_cast<uint16_t>(fromLevel);
            link.mToLevel = static_cast<uint16_t>(toLevel);
            link.mFromSlotIndex = static_cast<uint16_t>(fromEntry.mSlotIndex);
            link.mToSlotIndex = static_cast<uint16_t>(toEntry.mSlotIndex);
            link.mFromEntryObjectId2 = static_cast<uint16_t>(fromEntry.mObjectId);
            link.mToEntryObjectId2 = static_cast<uint16_t>(toEntry.mObjectId);
            link.mObjectId = static_cast<int16_t>(self->GetObjectId());
            outLinks->push_back(link);
        }
    }
}
