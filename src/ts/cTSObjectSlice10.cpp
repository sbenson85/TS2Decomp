// A cTSObject's placement in the world: turning it (slot 170), moving it (171), putting it into a container's slot and
// taking it out again (174 / 175), its fixed position (197), its height offset (172) and the partition flags of the
// tile it stands on (193); the facing flags of the objects around a tile; reading its file (263), remapping its ids
// (288), its snap messages (194) and its name and description (299 / 300). Field map and conventions:
// src/ts/cTSObject.h. Calls on the object's slots go through its vtable, as the original's do; its non-virtual helpers
// (RemoveFromContainerSlot, UpdateNeighbourFacingFlags) are called directly.
#include "ts/cTSObject.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cIGZSerializable.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TokenStringOwner.h"
#include "ifaces/cEdithObject.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cITSEnvironmentScoreManager.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSStringSet.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/FootprintRects.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/SimGeometry.h"
#include "simantics/cEdithObjectIterator.h"
#include "simantics/cTSBehavior.h"
#include "ts/DataTableValue.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSSlot.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectFootprint.h"
#include "world/PersistService.h"
#include "world/WorldHeights.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"

#include <cstdint>
#include <map>
#include <vector>

namespace {

// The messages the placement slots send.
constexpr uint32_t kMessageFacingChanged = 0xec2a854d;
constexpr uint32_t kMessageMoved = 0xac2a8525;
constexpr uint32_t kMessagePutInContainer = 0xcc2a8530;
constexpr uint32_t kMessageRemovedFromWorld = 0xec2a8551;
constexpr uint32_t kMessageFloorVisibility = 0xeb425393;
constexpr uint32_t kFloorVisibilityKind = 3; // the floor visibility message's first data word

constexpr uint32_t kFacingAttribute = 1;
constexpr uint32_t kFlagsAttribute = 8;
constexpr uint16_t kFacedFlag = 0x100;      // attribute 8: something on a neighbouring tile faces this tile
constexpr uint32_t kFacingChangeTree = 0x19; // the entry tree an object with a changed faced flag must have
constexpr uint16_t kVertexLayerFlag = 0x2000; // data word 0x2a: the object lives in the world's vertex layer
constexpr uint16_t kHeldFlag = 0x100;         // data word 8: cleared when the object leaves its container
constexpr uint32_t kContainerKeepsNotifyFlag = 0x10000; // TestFlags: a container that is not told its contents changed
constexpr int32_t kNoPosition = static_cast<int32_t>(0xffff0000); // 16.16 -1, a position nowhere
constexpr uint16_t kNoSlot = 0xffff;
constexpr int8_t kAllSegments = 0xf;
constexpr uint32_t kEventPartitionFlags = 6;
constexpr uint32_t kEventRemovedFromWorld = 10;
constexpr int32_t kRoomKind = 2;

// The persist keys and interfaces.
constexpr uint32_t kSnapStringsType = 0x2026960b;
constexpr uint32_t kSnapMessageInstanceBits = 0x980000;
constexpr uint32_t kStringIid = 0x089b7dc8;
constexpr uint32_t kDataTablesType = 0x3053cf74;
constexpr uint32_t kDataTablesIid = 0x3053cf67;
constexpr uint32_t kDataTablesResource = 0x099c7f5a;
constexpr uint32_t kCatalogStringsType = 0x43545353;
constexpr uint32_t kCatalogStringsInstance = 0x7d0;
constexpr uint32_t kStringSetIid = 0xfb4cb0de;
constexpr uint32_t kUnownedNameString = 3; // the catalog string used for an owned object without an owner name
constexpr int32_t kDefaultLanguage = -1;

constexpr uint32_t kOwnedField = 0x2b; // definition field: 1 for an object named after its owner
constexpr int32_t kNameTable = 1;      // the data table with the object's own texts
constexpr int32_t kNameKey = 3;
constexpr int32_t kDescriptionKey = 4;
constexpr int32_t kDescriptionExtraKey = 5;

// Old saves (before version 0x84) of portal-like objects (kinds 8, 9, 10 and 12) carry portal data the object no
// longer reads: a cTSOldPortalReader reads the object's own part and skips the rest.
constexpr int32_t kPortalDataDroppedVersion = 0x84;
constexpr uint32_t kObjectSerializableIid = 0x5a6216f6;
constexpr uint32_t kOldPortalReaderClsid = 0x444f4f52;
constexpr uint32_t kSerializableIid = 0xe4fda3d4;
constexpr uint32_t kUnknownIid = 1;

const char kObjectIdChangeTree[] = "CT - Handle Object ID Change";
constexpr uint32_t kObjectIdChangeMode = 3;

// The attributes slot 288 rewrites. 2 and 0xb are the container's and the object's own ids; 0x13 also takes the
// object's own id and 0x5a / 0x5f hold object ids remapped through the id map (their meaning is not known).
constexpr uint32_t kContainerIdAttribute = 2;
constexpr uint32_t kObjectIdAttribute = 0xb;
constexpr uint32_t kOwnIdAttribute13 = 0x13;
constexpr uint32_t kObjectIdAttribute5a = 0x5a;
constexpr uint32_t kObjectIdAttribute5f = 0x5f;

// The global world database getter (0x20e0b2 ::GetWorldDB), as the original's placement slots call it.
nTSWorld::cIWorldDB *WorldDB() { return static_cast<nTSWorld::cIWorldDB *>(::GetWorldDB()); }

// The object's id as a message word: sign-extended from its word.
uint32_t MessageId(uint16_t id) { return static_cast<uint32_t>(static_cast<int16_t>(id)); }

// The tile in front of (y, x) for facing `notch` gets its facing flags refreshed.
void RefreshTileInFront(ifaces::SimServiceC *service, int16_t notch, int32_t y, int32_t x, int32_t level)
{
    const int32_t dx = service->GetDirectionDeltaX(notch);
    const int32_t dy = service->GetDirectionDeltaY(notch);
    cTSObject::UpdateNeighbourFacingFlags(service, dy + y, dx + x, level);
}

// Reads the object part of an old portal save and skips the portal data after it. Lives on the reading slot's stack.
// The game's reader (Release 0x53cc80) deletes itself when Release finds a count below 2; nothing in slot 263 drops
// it that low, so ours never deletes.
class cTSOldPortalReader : public cIGZSerializable {
public:
    ~cTSOldPortalReader()
    {
        if (mObject) mObject->Release();
    }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != kSerializableIid && iid != kUnknownIid) return false;
        *out = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override { return --mRefCount; }

    bool Write(ifaces::cIGZOStream * /*stream*/) override { return false; }
    bool Read(ifaces::cIGZIStream *in) override
    {
        mObject->Read(in);
        As<ifaces::cIGZVariant>(in->GetMetadata())->AsUint32Ref();
        // The original leaves the count uninitialized when the read fails; zero skips nothing instead.
        int32_t count = 0;
        in->GetSint32(&count);
        for (int32_t i = 0; i < count; ++i) {
            float skipped = 0.0f;
            in->GetFloat32(&skipped);
        }
        return in->GetError() == 0;
    }
    uint32_t GetGZCLSID() override { return kOldPortalReaderClsid; }

    cIGZSerializable *mObject = nullptr; // the object's own serializable face, counted
    uint32_t mRefCount = 0;
};

// A counted-pointer vector on the allocator service that releases its elements and frees its block when it goes.
struct LocalRefVector : ServiceRefVector {
    LocalRefVector() { mFirst = mLast = mEnd = nullptr; }
    LocalRefVector(const LocalRefVector &) = delete;
    LocalRefVector &operator=(const LocalRefVector &) = delete;
    ~LocalRefVector() { ReleaseAndFree(); }
};

} // namespace

// ---- facing flags around a tile ----

void __cdecl cTSObject::UpdateNeighbourFacingFlags(ifaces::SimServiceC *service, int32_t y, int32_t x, int32_t level)
{
    nTSWorld::cIWorldDB *const world = WorldDB();
    const uint8_t bytes[3] = {static_cast<uint8_t>(y), static_cast<uint8_t>(x), static_cast<uint8_t>(level)};
    nTSWorld::WorldTile tile{};
    simgeom::TileFromBytes(&tile.x, bytes);
    if (!world->IsInside(&tile)) return;
    ifaces::cTSObject *const first = worldobjects::FirstObjectOnTile(&tile, 0);
    if (!first) return;

    // Whether an object on one of the four side neighbours faces back at this tile.
    bool faced = false;
    for (uint32_t direction = 0; direction < 8 && !faced; direction += 2) {
        const int32_t dy = service->GetDirectionDeltaY(direction);
        const int32_t dx = service->GetDirectionDeltaX(direction);
        const uint8_t near[3] = {static_cast<uint8_t>(dy + y), static_cast<uint8_t>(dx + x),
                                 static_cast<uint8_t>(level)};
        nTSWorld::WorldTile neighbour{};
        simgeom::TileFromBytes(&neighbour.x, near);
        if (!world->IsInside(&neighbour)) continue;
        const int32_t count = world->CountObjects(&neighbour);
        if (count <= 0) continue;
        // The topmost object that is not slot 144's kind; else the bottom one.
        ifaces::cTSObject *object = nullptr;
        for (int32_t i = count - 1; i >= 0; --i) {
            object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(i, &neighbour, 0));
            if (object && !object->UnidentifiedSlot144()) break;
        }
        if (object && object->HasSlotFlag1A() &&
            static_cast<int16_t>(object->GetAttribute(kFacingAttribute)) == static_cast<int32_t>((direction - 4) & 7))
            faced = true;
    }

    LocalRefVector changed;
    cEdithObjectIterator it(first); // lives until the notifications are done
    for (; !it.IsEmpty(); it.Advance()) {
        ifaces::cTSObject *const object = it.GetObject();
        const bool wasFaced = (object->GetAttribute(kFlagsAttribute) & kFacedFlag) != 0;
        uint16_t flags = object->GetAttribute(kFlagsAttribute);
        if (faced)
            flags |= kFacedFlag;
        else
            flags &= ~kFacedFlag;
        object->SetAttribute(kFlagsAttribute, flags);
        if (wasFaced != faced && static_cast<int16_t>(object->GetEntryTreeId(kFacingChangeTree)) != 0)
        {
            const cRZAutoRefCount<ifaces::cTSObject> held(object);
            changed.PushBack(held.Get());
        }
    }
    for (void *const *at = changed.mFirst; at != changed.mLast; ++at) {
        auto *const object = static_cast<ifaces::cTSObject *>(*at);
        if (object->IsAvailable()) object->NotifyEvent9AndRoutingOwner();
    }
}

// ---- slot 170 ----

void cTSObject::SetFacing(int32_t *facing, uint32_t flag)
{
    auto *const self = As<ifaces::cTSObject>(this);
    const int32_t *const position = static_cast<const int32_t *>(self->GetFixedPosition());
    const int32_t fixedX = position[0];
    const int32_t fixedY = position[1];
    const int32_t level = self->GetCategory();
    const uint16_t oldNotch = mData[1];
    self->BeginPlacementChange();

    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard());
    message->SetType(kMessageFacingChanged);
    message->SetData1(MessageId(self->GetObjectId()));
    message->SetData2(static_cast<uint32_t>(*facing));
    server->MessageSend(message.Get());

    self->SetModelFacing(facing, flag);
    const uint16_t notch = static_cast<uint16_t>(FacingPointerToNotch(facing));
    mData[1] = notch;
    const uint16_t turn = static_cast<uint16_t>(notch - oldNotch);
    if (turn != 0) {
        // Everything held in the object's slots, and in theirs, turns with it.
        std::vector<ifaces::cTSObject *> pending{self};
        while (!pending.empty()) {
            ifaces::cTSObject *const holder = pending.back();
            pending.pop_back();
            const int32_t slots = static_cast<int32_t>(holder->GetSlotCount());
            for (int32_t i = 0; i < slots; ++i) {
                ifaces::cTSObject *const held = holder->GetSlotObject(i);
                if (!held) continue;
                held->SetAttribute(kFacingAttribute, uint32_t{held->GetAttribute(kFacingAttribute)} + turn);
                pending.push_back(held);
            }
        }
        if (self->HasSlotFlag1A()) {
            auto *const service = As<ifaces::SimServiceC>(mServiceC.Get());
            RefreshTileInFront(service, static_cast<int16_t>(oldNotch), fixedY >> 16, fixedX >> 16, level);
            RefreshTileInFront(service, static_cast<int16_t>(notch), fixedY >> 16, fixedX >> 16, level);
        }
    }
    self->SetAvailablePlacement(0);
    if (!self->ForwardsPrimitives()) self->NotifyEvent9AndRoutingOwner();
    self->EndPlacementChange();
}

// ---- slot 171 ----

void cTSObject::SetPosition(nTSWorld::WorldPoint *position, float height, uint32_t flags)
{
    auto *const self = As<ifaces::cTSObject>(this);
    self->BeginPlacementChange();
    cTSObject::RemoveFromContainerSlot(true, false);

    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard());
    message->SetType(kMessageMoved);
    message->SetData1(MessageId(self->GetObjectId()));
    nTSWorld::WorldPoint sent = *position;
    message->SetVoid2(&sent);
    server->MessageSend(message.Get());

    self->MoveModelTo(&position->x, height, flags);
    int32_t fixed[2];
    worldmath::FloatsToFixed16(fixed, &position->x);
    self->SetFixedPosition(fixed, position->level + 1, 0);
    const int32_t y = static_cast<const int32_t *>(self->GetFixedPosition())[1] >> 16;
    const int32_t x = static_cast<const int32_t *>(self->GetFixedPosition())[0] >> 16;
    mStandingHeight = height;

    if (self->IsAvailable()) {
        nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
        if (!(mData[0x2a] & kVertexLayerFlag)) {
            if (self->UnidentifiedSlot107()) {
                int32_t notch = self->GetFacingNotch();
                const auto *const rects =
                    static_cast<const FootprintRects *>(self->GetFootprintRects(&position->x, &notch));
                world->AddObjectRects(static_cast<int16_t>(self->GetObjectId()), rects, position->level);
            } else {
                world->AddObjectAt(static_cast<int16_t>(self->GetObjectId()), position);
            }
        } else {
            nTSWorld::LayerVertex vertex;
            vertex.x = position->x;
            vertex.y = position->y;
            vertex.level = position->level;
            world->SetObjectVertex(static_cast<int16_t>(self->GetObjectId()), &vertex);
        }
        if (self->NotifiesWorldOnUnplace()) {
            nTSWorld::WorldTile tile{};
            worldmath::PositionToTile(&tile.x, &position->x);
            tile.segments = kAllSegments;
            world->SetFloorVisibility(0, &tile);
        }
    }
    auto *const service = As<ifaces::SimServiceC>(mServiceC.Get());
    UpdateNeighbourFacingFlags(service, y, x, static_cast<int32_t>(mLevel));
    if (self->HasSlotFlag1A())
        RefreshTileInFront(service, static_cast<int16_t>(mData[1]), y, x, static_cast<int32_t>(mLevel));
    self->SetAvailablePlacement(0);
    if (!self->ForwardsPrimitives()) self->NotifyEvent9AndRoutingOwner();
    self->EndPlacementChange();
}

// ---- slot 172 ----

void cTSObject::SetHeightOffset(float height)
{
    if (!As<ifaces::cTSObject>(this)->GetCastsShadow()) {
        mHeightOffset = height;
        return;
    }
    // Kept between the floor (the object's bottom resting on it) and the wall top (its top touching it).
    const float lowest = -mExtentBottom;
    const float highest = worldsvc::CachedWorldDB()->GetWallHeight() - mExtentTop;
    const float raised = height > lowest ? height : lowest;
    mHeightOffset = raised < highest ? raised : highest;
}

// ---- slot 174 ----

void cTSObject::PutInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t flag)
{
    auto *const self = As<ifaces::cTSObject>(this);
    cTSObject::RemoveFromContainerSlot(true, false);

    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard());
    message->SetType(kMessagePutInContainer);
    message->SetData1(MessageId(self->GetObjectId()));
    message->SetData2(MessageId(container->GetObjectId()));
    message->SetData3(static_cast<uint32_t>(slot));
    float where[3];
    container->GetDefinitionKey(where);
    message->SetVoid4(where);
    server->MessageSend(message.Get());

    self->PutModelInContainerSlot(container, slot, flag);
    if (auto *const held = static_cast<cITSObjectSlot *>(container->GetSlot(slot)))
        held->SetOccupantId(static_cast<int16_t>(self->GetObjectId()));
    mData[2] = container->GetObjectId();
    mData[3] = static_cast<uint16_t>(slot);
    const int32_t level = container->GetCategory();
    self->SetFixedPosition(container->GetFixedPosition(), static_cast<uint32_t>(level), 0);
    int32_t facing;
    if (self->GetModelFacing(&facing))
        mData[1] = static_cast<uint16_t>(FacingPointerToNotch(&facing));
    else
        mData[1] = container->GetAttribute(kFacingAttribute);
    self->SetAvailablePlacement(0);
    if (mCompanionObjectId) self->RemoveCompanionObject();
    if (!self->ForwardsPrimitives()) self->NotifyEvent9AndRoutingOwner();
    container->NotifyEvent9AndRoutingOwner();
}

// ---- slot 175 ----

void cTSObject::RemoveFromContainerSlot(bool unplace, bool partOnly)
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (!partOnly) self->BeginPlacementChange();
    const int32_t *const position = static_cast<const int32_t *>(self->GetFixedPosition());
    const int32_t fixedX = position[0];
    const int32_t fixedY = position[1];
    const int32_t level = self->GetCategory();
    const bool available = self->IsAvailable() != 0;
    const uint16_t oldNotch = mData[1];
    const bool linked = self->HasLinkedObject() != 0;
    ifaces::cTSObject *const container = self->GetLinkedObject();
    const uint16_t containerSlot = static_cast<uint16_t>(self->GetContainerSlot());

    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard());
    message->SetType(kMessageRemovedFromWorld);
    message->SetData1(MessageId(self->GetObjectId()));
    server->MessageSend(message.Get());

    if (unplace) {
        self->UnplaceModel();
        if (!partOnly && !self->ForwardsPrimitives()) {
            int32_t facing = simgeom::FacingToNotchOffset(oldNotch);
            self->SetFacing(&facing, 0);
        }
    }
    if (!partOnly && !self->ForwardsPrimitives()) self->NotifyObjectEvent(kEventRemovedFromWorld, 0, nullptr, 0, 0);

    if (!linked && available) {
        const int8_t bytes[3] = {static_cast<int8_t>(fixedY >> 16), static_cast<int8_t>(fixedX >> 16),
                                 static_cast<int8_t>(level)};
        nTSWorld::WorldPoint point;
        worldmath::TileBytesToFloats(&point.x, bytes);
        nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
        if (!(mData[0x2a] & kVertexLayerFlag)) {
            if (self->UnidentifiedSlot107())
                world->RemoveObject(static_cast<int16_t>(self->GetObjectId()));
            else
                world->RemoveObjectAt(static_cast<int16_t>(self->GetObjectId()), &point);
        } else {
            nTSWorld::LayerVertex vertex;
            vertex.x = point.x;
            vertex.y = point.y;
            vertex.level = point.level;
            world->RemoveObjectVertex(static_cast<int16_t>(self->GetObjectId()), &vertex);
        }
        if (self->NotifiesWorldOnUnplace()) {
            // Each quadrant of the tile no other such object stands on loses its floor, unless it is a ground-level
            // quadrant below a deck's foundation.
            nTSWorld::cIWorldDB *const cached = worldsvc::CachedWorldDB();
            nTSWorld::WorldTile tile{};
            worldmath::PositionToTile(&tile.x, &point.x);
            for (uint8_t quadrant = 1; quadrant <= 8; quadrant <<= 1) {
                nTSWorld::WorldTile part = tile;
                part.segments = static_cast<int8_t>(quadrant);
                const worldmath::TileQuadrant asQuadrant = {tile.x, tile.y, tile.level, quadrant};
                const int32_t count = cached->CountObjects(&tile);
                bool covered = false;
                for (int32_t i = 0; i < count && !covered; ++i) {
                    auto *const other = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(i, &tile, 1));
                    covered = other && other != self && other->NotifiesWorldOnUnplace();
                }
                if (!covered && (tile.level != 0 || !worldheights::IsLevelBelowDeckFoundation(&asQuadrant)))
                    cached->SetFloorVisibility(1, &part);
            }
            if (auto *const notifier = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())) {
                const cRZAutoRefCount<cRZMessage2Standard> floor(new cRZMessage2Standard());
                floor->SetType(kMessageFloorVisibility);
                floor->SetData1(kFloorVisibilityKind);
                notifier->MessageSend(floor.Get());
            }
        }
    }

    if (partOnly) return;
    if (container) {
        if (auto *const held = static_cast<cITSObjectSlot *>(container->GetSlot(static_cast<int16_t>(containerSlot))))
            held->SetOccupantId(0);
    }
    mData[2] = 0;
    mData[3] = kNoSlot;
    int32_t nowhere[2] = {kNoPosition, kNoPosition};
    self->SetFixedPosition(nowhere, 1, 0);
    mData[8] &= ~kHeldFlag;
    if (self->HasSlotFlag1A()) {
        RefreshTileInFront(As<ifaces::SimServiceC>(mServiceC.Get()), static_cast<int16_t>(oldNotch),
                           fixedY >> 16, fixedX >> 16, level);
    }
    if (container && !container->TestFlags(kContainerKeepsNotifyFlag)) container->NotifyEvent9AndRoutingOwner();
    self->EndPlacementChange();
}

// ---- slot 193 ----

void cTSObject::SetAvailablePlacement(bool force)
{
    auto *const self = As<ifaces::cTSObject>(this);
    uint8_t bytes[4];
    nTSWorld::WorldTile tile{};
    simgeom::TileFromBytes(&tile.x, self->GetTileBytes(bytes));
    if (!force && !self->HasTree6()) return;

    uint16_t flags = mData[5] & 0xff00;
    // The original asks for the world DB here and never uses it.
    ::GetWorldDB();
    const uint32_t rotation = static_cast<uint32_t>(-(static_cast<int16_t>(mData[1]) / 2)) & 3;
    const uint32_t mask = worldheights::PartitionMaskRotated(&tile, rotation);
    if (mask & 0x01) flags |= 0x01;
    if (mask & 0x02) flags |= 0x04;
    if (mask & 0x04) flags |= 0x02;
    if (mask & 0x08) flags |= 0x08;
    if (mask & 0x10) flags |= 0x40;
    if (mask & 0x20) flags |= 0x80;
    if (self->GetCategory() < 1) {
        // On the ground floor the level above counts too.
        ++tile.level;
        const uint32_t above = worldheights::PartitionMaskRotated(&tile, rotation);
        if (above & 0x01) flags |= 0x10;
        if (above & 0x04) flags |= 0x20;
    }
    if (flags != mData[5]) {
        mData[5] = flags;
        self->NotifyObjectEvent(kEventPartitionFlags, 0, nullptr, 0, 0);
    }
}

// ---- slot 194 ----

bool cTSObject::LookupSnapMessageByCode(uint32_t code, cRZAutoRefCount<cIGZString> *out)
{
    ifaces::TokenObjectInfo *const info = As<ifaces::cTSObject>(this)->GetObjectInfo();
    if (!info) return false;
    // The object's own strings first, then its semi-global's.
    const uint32_t key[4] = {kSnapStringsType, info->GetStringGroup(), code | kSnapMessageInstanceBits, 0};
    cRZAutoRefCount<cIGZString> text(new cRZString());
    auto *resources = static_cast<ifaces::cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    if (resources->GetResource(key, kStringIid, text.AsPPVoid(), 0, 0)) {
        *out = new cRZString(*text.Get());
        return true;
    }
    ifaces::TokenStringOwner *const owner = info->GetSemiGlobalOwner();
    if (!owner) return false;
    const uint32_t ownerKey[4] = {kSnapStringsType, owner->GetPrivateGroup(), code | kSnapMessageInstanceBits, 0};
    resources = static_cast<ifaces::cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    if (!resources->GetResource(ownerKey, kStringIid, text.AsPPVoid(), 0, 0)) return false;
    *out = new cRZString(*text.Get());
    return true;
}

// ---- slot 197 ----

void cTSObject::SetFixedPosition(int32_t *fixed, uint32_t level, uint32_t /*flag: the original ignores it*/)
{
    auto *const self = As<ifaces::cTSObject>(this);
    self->BeginPlacementChange();
    mPosition[1] = fixed[1];
    mPosition[0] = fixed[0];
    self->SetLevel(level);
    const int32_t copy[2] = {fixed[0], fixed[1]};
    float point[3];
    simgeom::PositionToFloats(point, copy, static_cast<int32_t>(level));

    auto *const world = WorldDB();
    cITSGlobals *const globals = TSGlobals();
    const uint16_t room = static_cast<uint16_t>(world->GetPartitions()->GetRoomAtPosition(point, kRoomKind, true));
    int32_t roomId = -1;
    if (globals) {
        if (auto *const scores = static_cast<ifaces::cITSEnvironmentScoreManager *>(globals->GetEnvironmentScoreManager()))
            roomId = scores->GetRoomId(static_cast<int16_t>(room), point);
    }
    self->SetOwner(room, static_cast<uint32_t>(roomId), 0);

    // What the object holds moves with it.
    const int32_t slots = static_cast<int32_t>(self->GetSlotCount());
    for (int32_t i = 0; i < slots; ++i)
        if (ifaces::cTSObject *const held = self->GetSlotObject(i)) held->SetFixedPosition(fixed, level, 1);
    self->EndPlacementChange();
}

// ---- slot 263 ----

bool cTSObject::ReadFromFileRef(cITSObjectFileRef *fileRef, int32_t version)
{
    auto *const self = As<ifaces::cTSObject>(this);
    cITSPersistSystem *const persist = nTSWorld::PersistSystem();
    const int32_t kind = version < kPortalDataDroppedVersion ? self->ObjectKind() : 0;
    if (version < kPortalDataDroppedVersion && (kind == 8 || kind == 9 || kind == 10 || kind == 12)) {
        cTSOldPortalReader reader;
        void *face = nullptr;
        self->QueryInterface(kObjectSerializableIid, &face);
        reader.mObject = static_cast<cIGZSerializable *>(face);
        persist->ReadResourceFromSegment(&reader, fileRef, mObjectId, static_cast<uint32_t>(version));
    } else {
        persist->ReadResourceFromSegment(this, fileRef, mObjectId, static_cast<uint32_t>(version));
    }

    const uint32_t instance = static_cast<uint32_t>(static_cast<int16_t>(mObjectId));
    const uint32_t key[4] = {kDataTablesType, fileRef->GetGroup(), instance, kDataTablesResource};
    if (mDataTables) {
        cITSDataTables *const old = mDataTables;
        mDataTables = nullptr;
        old->Release();
    }
    void *tables = nullptr;
    persist->GetResource(key, kDataTablesIid, &tables, 0, 0);
    mDataTables = static_cast<cITSDataTables *>(tables);
    As<ifaces::cEdithObject>(static_cast<cEdithObject *>(this))->LoadFromFileRef(fileRef);
    return true;
}

// ---- slot 288 ----

bool cTSObject::RemapObjectIds(std::map<int16_t, int16_t> *idMap, int16_t offset, bool runTree)
{
    auto *const self = As<ifaces::cTSObject>(this);
    self->SetAttribute(kObjectIdAttribute, mObjectId);
    self->SetAttribute(kOwnIdAttribute13, mObjectId);
    for (const uint32_t attribute : {kContainerIdAttribute, kObjectIdAttribute5a, kObjectIdAttribute5f}) {
        const int16_t id = static_cast<int16_t>(self->GetAttribute(attribute));
        self->SetAttribute(attribute, static_cast<uint16_t>((*idMap)[id]));
    }
    mData[0x19] = 0;
    mData[0x3e] = 0;
    mCompanionObjectId = 0;
    const int32_t slots = static_cast<int32_t>(self->GetSlotCount());
    for (int32_t i = 0; i < slots; ++i) {
        auto *const slot = static_cast<cITSObjectSlot *>(self->GetSlot(i));
        if (slot && slot->GetOccupantId() != 0) slot->SetOccupantId((*idMap)[slot->GetOccupantId()]);
    }
    if (!runTree) return true;

    cRZString name(kObjectIdChangeTree);
    const uint16_t tree =
        static_cast<uint16_t>(As<cITSBehavior>(self->GetTreeOwner())->FindTree(&name, false, false));
    if (!tree) return true;
    // The tree hears each change twice: (old id, new id) for every entry, then (new id, id in the map) for every entry.
    auto *const treeSim = As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this));
    for (const auto &[from, to] : *idMap) {
        if (from == to) continue;
        uint16_t args[8] = {static_cast<uint16_t>(from), static_cast<uint16_t>(offset + to)};
        treeSim->CallTree(self->GetTreeOwner(), mObjectId, tree, mObjectId, kObjectIdChangeMode, args, 0, 0);
    }
    for (const auto &[from, to] : *idMap) {
        if (from == to) continue;
        uint16_t args[8] = {static_cast<uint16_t>(offset + to), static_cast<uint16_t>(to)};
        treeSim->CallTree(self->GetTreeOwner(), mObjectId, tree, mObjectId, kObjectIdChangeMode, args, 0, 0);
    }
    return true;
}

// ---- slots 299 / 300 ----

bool cTSObject::IsOwnedByNeighbour()
{
    auto *const info = As<ifaces::cTSObject>(this)->GetObjectInfo();
    return info->GetLinkedInfo()->GetDefinition()->GetField(kOwnedField) == 1;
}

void cTSObject::FormatOwnedText(cIGZString *text, const cRZString &format, bool firstNameOnly)
{
    auto *const self = As<ifaces::cTSObject>(this);
    const int32_t ownerId = self->GetOwnerWord(1);
    ifaces::cITSNeighborManager *const neighbours = mContext->GetNeighborManager();
    ifaces::cITSNeighbor *const owner = neighbours->GetNeighbor(ownerId, 1);
    if (owner) {
        cRZString name;
        const bool named = firstNameOnly ? owner->GetPersonData()->GetFirstName(&name) : owner->GetDisplayName(&name);
        if (named) {
            text->Sprintf(format.Data(), name.Data());
            return;
        }
    }
    // No owner (or no name): the catalog's string for an unowned object.
    cITSPersistSystem *const persist = nTSWorld::PersistSystem();
    const uint32_t key[4] = {kCatalogStringsType, self->GetObjectInfo()->GetStringGroup(), kCatalogStringsInstance, 0};
    cRZAutoRefCount<ifaces::cITSStringSet> strings;
    text->Erase(0, 0xffffffff);
    if (static_cast<uint8_t>(persist->GetResource(key, kStringSetIid, strings.AsPPVoid(), 0, 0)))
        strings->GetStringInto(text, kUnownedNameString, kDefaultLanguage);
}

void cTSObject::GetNameInto(cIGZString *text, bool skipOwner)
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (!skipOwner && IsOwnedByNeighbour()) {
        cRZString format;
        self->GetObjectInfo()->GetLinkedInfo()->GetNameInto(&format);
        FormatOwnedText(text, format, false);
        return;
    }
    DataTableValue key;
    DataTableValue value;
    const cRZAutoRefCount<cITSDataTables> tables(static_cast<cITSDataTables *>(self->GetDataTables()));
    key.SetInt(kNameKey);
    if (tables.Get() && tables->GetValue(kNameTable, key, &value)) {
        text->Sprintf(value.GetString());
        if (text->Strlen() == 0) self->GetObjectInfo()->GetLinkedInfo()->GetNameInto(text);
    } else {
        self->GetObjectInfo()->GetLinkedInfo()->GetNameInto(text);
    }
}

void cTSObject::GetDescriptionInto(cIGZString *text, bool withExtra)
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (IsOwnedByNeighbour()) {
        cRZString format;
        self->GetObjectInfo()->GetLinkedInfo()->GetDescriptionInto(&format);
        FormatOwnedText(text, format, true);
        return;
    }
    DataTableValue key;
    DataTableValue value;
    const cRZAutoRefCount<cITSDataTables> tables(static_cast<cITSDataTables *>(self->GetDataTables()));
    key.SetInt(kDescriptionKey);
    if (!tables.Get() || !tables->GetValue(kNameTable, key, &value)) {
        self->GetObjectInfo()->GetLinkedInfo()->GetDescriptionInto(text);
        return;
    }
    text->Sprintf(value.GetString());
    if (text->Strlen() == 0) self->GetObjectInfo()->GetLinkedInfo()->GetDescriptionInto(text);
    if (!withExtra) return;
    key.SetInt(kDescriptionExtraKey);
    if (!tables->GetValue(kNameTable, key, &value)) return;
    const cRZString extra(value.GetString());
    if (extra.Strlen() == 0) return;
    text->Append(cRZString("\n"));
    text->Append(extra);
}
