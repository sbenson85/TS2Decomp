// cEdithMTObject, the multi-tile subclass of cTSObject: its overrides of the object's slots and its cIEdithMTObject face.
// Calls on another part go through its face or object interface; a part's own cTSObject body is called qualified where
// the original calls it directly.
#include "ts/cEdithMTObject.h"

#include "game/vtable.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cTSObject.h"
#include "ifaces/GscObjectTable.h"
#include "rz/StaticGetters.h"
#include "rz/cRZVariant.h"
#include "simantics/SimGeometry.h"
#include "ts/cTSObjectSelector.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"

namespace {

// The eight tiles round a part, clockwise from facing 0.
struct TileStep {
    int8_t x, y;
};
constexpr TileStep kRing[8] = {{-1, 0}, {-1, 1}, {0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}};

// The part behind `face`, asked for by its class id (counted while held).
cRZAutoRefCount<cEdithMTObject> QueryPart(cIEdithMTObject *face)
{
    cRZAutoRefCount<cEdithMTObject> part;
    face->QueryInterface(cEdithMTObject::kIidEdithMTObject, part.AsPPVoid());
    return part;
}

// The tile bytes (y, x, level + 1) as the world database takes a tile.
nTSWorld::WorldTile TileAt(int32_t y, int32_t x, int32_t level)
{
    const uint8_t bytes[3] = {static_cast<uint8_t>(y), static_cast<uint8_t>(x), static_cast<uint8_t>(level)};
    nTSWorld::WorldTile tile{};
    simgeom::TileFromBytes(&tile.x, bytes);
    return tile;
}

nTSWorld::cIWorldDB *WorldDatabase() { return static_cast<nTSWorld::cIWorldDB *>(::GetWorldDB()); }

} // namespace

// ---- primary vtable ----

bool cEdithMTObject::Write(ifaces::cIGZOStream *stream)
{
    int32_t y, x, level, altY, altX, altLevel;
    GetTilePosition(&y, &x, &level);
    GetAltTilePosition(&altY, &altX, &altLevel);
    cTSObject::Write(stream);
    cIGZOStream *const out = As<cIGZOStream>(stream);
    out->SetSint32(altY);
    out->SetSint32(altX);
    out->SetSint32(altLevel);
    out->SetSint32(y);
    out->SetSint32(x);
    out->SetSint32(level);
    uint16_t leadId = 0;
    if (GetHost()) leadId = GetHost()->GetMainObject()->GetObjectId();
    out->SetSint16(static_cast<int16_t>(leadId));
    return static_cast<uint8_t>(out->GetError()) == 0;
}

bool cEdithMTObject::Read(ifaces::cIGZIStream *stream)
{
    cTSObject::Read(stream);
    cIGZIStream *const in = As<cIGZIStream>(stream);
    const uint32_t version = *in->GetOwner()->AsUint32Ref();
    // DEVIATION(init): 0x5488b0 leaves the words an older stream does not hold uninitialised; here they are 0.
    int32_t alt[3] = {};
    int32_t tile[3] = {};
    in->GetSint32(&alt[0]);
    in->GetSint32(&alt[1]);
    if (version >= 0x3a) in->GetSint32(&alt[2]);
    if (version >= 0x28) {
        in->GetSint32(&tile[0]);
        in->GetSint32(&tile[1]);
        in->GetSint32(&tile[2]);
    }
    SetTilePosition(tile[0], tile[1], tile[2]);
    SetAltTilePosition(alt[0], alt[1], alt[2]);

    int16_t leadId = 0;
    in->GetSint16(&leadId);
    if (leadId != 0) {
        void *const object = As<ifaces::cITSGlobals>(mContext.Get())->GetObjectTable()->FindObject(leadId);
        cRZAutoRefCount<cIEdithMTObject> lead;
        // ORIGINAL-BUG: a saved lead id that names no object is used unchecked and crashes (0x548991).
        As<cIGZUnknown>(object)->QueryInterface(kIidEdithMTObjectFace, lead.AsPPVoid());
        JoinGroup(lead.Get(), true);
    }
    LoadOrQueueModel();
    return static_cast<uint8_t>(in->GetError()) == 0;
}

uint32_t cEdithMTObject::GetGZCLSID() { return kClsidMaterialObject; }

uint8_t cEdithMTObject::QueryModelInterface(uint32_t classId, uint32_t iid, void **out)
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        if (host->GetMainObject()->GetEdithObject()->QueryComponent(classId, iid, out)) return 1;
    }
    return 0;
}

int32_t cEdithMTObject::GetDefinitionField12()
{
    auto *const definition = As<ifaces::cITSObjectDefinition>(GetObjectInfo()->GetMaster()->GetDefinition());
    return static_cast<int16_t>(definition->GetWordField(0x12));
}

float *cEdithMTObject::GetLeadTileOffset(float *out)
{
    out[0] = out[1] = out[2] = 0.0f;
    cIEdithMTObject *const lead = GetHost();
    if (lead != static_cast<cIEdithMTObject *>(this)) {
        int32_t y, x, level, leadY, leadX, leadLevel;
        GetTilePosition(&y, &x, &level);
        lead->GetTilePosition(&leadY, &leadX, &leadLevel);
        const int32_t fixed[2] = {static_cast<int32_t>(static_cast<uint32_t>(y - leadY) << 16),
                                  static_cast<int32_t>(static_cast<uint32_t>(leadX - x) << 16)};
        float offset[2];
        worldmath::Fixed16ToFloats(offset, fixed);
        out[0] = offset[0];
        out[1] = offset[1];
    }
    return out;
}

const cITSObject *cEdithMTObject::GetObjectKeyConst() const
{
    cEdithMTObject *const self = const_cast<cEdithMTObject *>(this);
    const int16_t master = static_cast<int16_t>(self->GetAttributeTable()->GetWordField(8));
    if (master > 0) {
        const int32_t wanted = static_cast<int16_t>(-master);
        for (cIEdithMTObject *host = self->GetHost(); host; host = host->GetNextHost()) {
            if (host->GetMainObject()->GetAttributeTable()->GetField(8) == wanted) return host->GetMainObject();
        }
    }
    return this;
}

cITSObject *cEdithMTObject::GetObjectKey()
{
    const int16_t master = static_cast<int16_t>(GetAttributeTable()->GetWordField(0x1f));
    if (master > 0) {
        const int16_t wanted = static_cast<int16_t>(-master);
        for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
            cITSObject *const part = host->GetMainObject();
            if (static_cast<int16_t>(part->GetAttributeTable()->GetWordField(0x1f)) == wanted)
                return host->GetMainObject();
        }
    }
    return this;
}

uint32_t cEdithMTObject::UnidentifiedSlot105()
{
    uint32_t parts = 0;
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) ++parts;
    return parts;
}

int32_t cEdithMTObject::GetScaledAttribute29Or69()
{
    cIEdithMTObject *host = GetHost();
    int32_t value = host->GetMainObject()->GetAttribute29Or69();
    bool halved = false;
    do {
        if (!halved && host->GetMainObject()->HasAttributeF()) halved = true;
        host = host->GetNextHost();
    } while (host);
    return halved ? value / 2 : value;
}

uint32_t cEdithMTObject::HasActiveAnimationState()
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        if (static_cast<uint8_t>(host->GetPart()->cTSObject::HasActiveAnimationState())) return 1;
    }
    return 0;
}

uint32_t cEdithMTObject::IsSlotBlocked1B()
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        if (static_cast<uint8_t>(host->GetPart()->cTSObject::IsSlotBlocked1B())) return 1;
    }
    return 0;
}

uint32_t cEdithMTObject::IsMultiSlotSeat()
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        if (static_cast<uint8_t>(host->GetPart()->cTSObject::IsMultiSlotSeat())) return 1;
    }
    return 0;
}

uint32_t cEdithMTObject::HasPlacementQuadFlags()
{
    if (static_cast<uint8_t>(cTSObject::HasPlacementQuadFlags())) return 1;
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        if (host->GetMainObject()->GetPlacementFlags() & 0x5f) return 1;
    }
    return 0;
}

void cEdithMTObject::SetFacing(int32_t *facing, uint32_t flag)
{
    BeginPlacementChange();
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetPart()->cTSObject::SetFacing(facing, flag);
    UpdateAltTilePositions();
    if (GetHost() == static_cast<cIEdithMTObject *>(this)) {
        float position[3];
        GetDefinitionKey(position);
        const float height = GetStandingHeight();
        SetPosition(reinterpret_cast<nTSWorld::WorldPoint *>(position), height, flag);
    }
    EndPlacementChange();
}

void cEdithMTObject::SetPosition(nTSWorld::WorldPoint *position, float height, uint32_t flags)
{
    BeginPlacementChange();
    cIEdithMTObject *const lead = GetHost();
    int32_t altY, altX, altLevel;
    GetAltTilePosition(&altY, &altX, &altLevel);
    const float baseX = position->x - static_cast<float>(altX);
    const float baseY = position->y - static_cast<float>(altY);
    const int32_t baseLevel = position->level - altLevel;
    for (cIEdithMTObject *host = lead; host; host = host->GetNextHost()) {
        int32_t y, x, level;
        host->GetAltTilePosition(&y, &x, &level);
        nTSWorld::WorldPoint point{static_cast<float>(x) + baseX, static_cast<float>(y) + baseY, level + baseLevel};
        nTSWorld::WorldTile tile{};
        worldmath::PositionToTile(&tile.x, &point.x);
        if (!worldsvc::CachedWorldDB()->IsInside(&tile))
            host->GetPart()->cTSObject::RemoveFromContainerSlot(false, false);
        else
            host->GetPart()->cTSObject::SetPosition(&point, height, flags);
    }
    for (cIEdithMTObject *host = lead; host; host = host->GetNextHost())
        host->GetMainObject()->NotifyEvent9AndRoutingOwner();
    EndPlacementChange();
}

void cEdithMTObject::PutInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t flag)
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetPart()->cTSObject::PutInContainerSlot(container, slot, flag);
}

void cEdithMTObject::RemoveFromContainerSlot(bool unplace, bool partOnly)
{
    if (partOnly) {
        cTSObject::RemoveFromContainerSlot(unplace, partOnly);
        return;
    }
    BeginPlacementChange();
    cIEdithMTObject *const lead = GetHost();
    for (cIEdithMTObject *host = lead; host; host = host->GetNextHost())
        host->GetMainObject()->NotifyObjectEvent(0xa, 0, nullptr, 0, false);
    for (cIEdithMTObject *host = lead; host; host = host->GetNextHost())
        host->GetPart()->cTSObject::RemoveFromContainerSlot(unplace, false);
    EndPlacementChange();
}

bool cEdithMTObject::SharesGroupWith(cITSObject *other)
{
    if (!other || !other->ForwardsPrimitives()) return false;
    cRZAutoRefCount<cEdithMTObject> part;
    other->QueryInterface(kIidEdithMTObject, part.AsPPVoid());
    return part && static_cast<cIEdithMTObject *>(part.Get())->GetHost() == GetHost();
}

void cEdithMTObject::SetFacingAndNotify(uint32_t facing)
{
    cTSObject::SetFacingAndNotify(facing);
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetMainObject()->NotifyTransformChanged();
}

void cEdithMTObject::NoteWorldPosition(uint32_t position, float value)
{
    cTSObject::NoteWorldPosition(position, value);
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetMainObject()->NotifyTransformChanged();
    if (HasAdjacencyTree()) AttachToNeighbours();
}

void cEdithMTObject::NotifyEvent12()
{
    if (HasAdjacencyTree()) LeaveGroupAndRefreshAdjacency();
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetMainObject()->NotifyObjectEvent(0xc, 0, nullptr, 0, false);
}

void cEdithMTObject::NotifyEvent50()
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetMainObject()->NotifyObjectEvent(0x32, 0, nullptr, 0, false);
}

uint8_t cEdithMTObject::GetSpatialFootprint(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5,
                                            uint32_t a6)
{
    cIEdithMTObject *const lead = GetHost();
    if (!lead) return 0;
    if (lead == static_cast<cIEdithMTObject *>(this))
        return cTSObject::GetSpatialFootprint(a1, a2, a3, a4, a5, a6);
    return lead->GetMainObject()->GetSpatialFootprint(a1, a2, a3, a4, a5, a6);
}

uint32_t cEdithMTObject::GetTileFootprintRects(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5)
{
    cIEdithMTObject *const lead = GetHost();
    if (!lead) return 0;
    if (lead == static_cast<cIEdithMTObject *>(this)) return cTSObject::GetTileFootprintRects(a1, a2, a3, a4, a5);
    return lead->GetMainObject()->GetTileFootprintRects(a1, a2, a3, a4, a5);
}

void cEdithMTObject::InitializeObject(uint32_t argument)
{
    BeginPlacementChange();
    cTSObject::InitializeObject(argument);
    int32_t y, x;
    GetAttributeTable()->GetMultiTileSubIndex(&y, &x);
    const int32_t level = GetAttributeTable()->GetField(0x38);
    SetTilePosition(y, x, level);
    // The original reads mHost itself here rather than calling the face's GetHost (0x547da3).
    const uint16_t leadId = cEdithMTObject::GetHost()->GetMainObject()->GetObjectId();
    GetMainObject()->SetAttribute(0x13, leadId);
    EndPlacementChange();
}

// ---- the face ----

void cEdithMTObject::GetTilePosition(int32_t *y, int32_t *x, int32_t *level)
{
    *y = mTilePosition[0];
    *x = mTilePosition[1];
    *level = mTilePosition[2];
}

void cEdithMTObject::GetAltTilePosition(int32_t *y, int32_t *x, int32_t *level)
{
    *y = mAltTilePosition[0];
    *x = mAltTilePosition[1];
    *level = mAltTilePosition[2];
}

void cEdithMTObject::SetTilePosition(int32_t y, int32_t x, int32_t level)
{
    mTilePosition[0] = y;
    mTilePosition[1] = x;
    mTilePosition[2] = level;
}

void cEdithMTObject::SetAltTilePosition(int32_t y, int32_t x, int32_t level)
{
    mAltTilePosition[0] = y;
    mAltTilePosition[1] = x;
    mAltTilePosition[2] = level;
}

void cEdithMTObject::SetAttributeOnParts(uint32_t index, uint32_t value)
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetMainObject()->SetAttribute(static_cast<uint16_t>(index), static_cast<uint16_t>(value));
}

void cEdithMTObject::UpdateAltTilePositions()
{
    cIEdithMTObject *const lead = GetHost();
    int32_t leadY, leadX, leadLevel;
    lead->GetTilePosition(&leadY, &leadX, &leadLevel);
    const int32_t facing = static_cast<int16_t>(lead->GetMainObject()->GetAttribute(1)) & 7;
    for (cIEdithMTObject *host = lead; host; host = host->GetNextHost()) {
        int32_t y, x, level;
        host->GetTilePosition(&y, &x, &level);
        const int32_t dy = y - leadY;
        const int32_t dx = x - leadX;
        int32_t turnedY = 0, turnedX = 0;
        switch (facing) {
        case 0: turnedY = dy, turnedX = dx; break;
        case 2: turnedY = -dx, turnedX = dy; break;
        case 4: turnedY = -dy, turnedX = -dx; break;
        case 6: turnedY = dx, turnedX = -dy; break;
        }
        const cRZAutoRefCount<cEdithMTObject> part = QueryPart(host);
        static_cast<cIEdithMTObject *>(part.Get())->SetAltTilePosition(turnedY, turnedX, level - leadLevel);
    }
}

bool cEdithMTObject::HasAdjacencyTree()
{
    return static_cast<uint16_t>(GetEntryTreeId(8)) != 0;
}

void cEdithMTObject::AttachToNeighbours()
{
    const int32_t *const position = GetFixedPosition();
    const int32_t x = position[0] >> 16;
    const int32_t y = position[1] >> 16;
    const uint8_t level = static_cast<uint8_t>(GetCategory());
    cITSObjectSelector *const info = GetObjectInfo();
    for (int32_t i = 0; i < 8; i += 2) {
        const nTSWorld::WorldTile tile = TileAt(y + kRing[i].y, x + kRing[i].x, level);
        const int32_t count = WorldDatabase()->CountObjects(&tile);
        for (int32_t index = 0; index < count; ++index) {
            auto *const object = static_cast<cITSObject *>(worldobjects::TileObject(index, &tile, 0));
            if (object && object->GetObjectInfo() == info) {
                cRZAutoRefCount<cIEdithMTObject> face;
                // Preserves the original's QueryInterface/Release refcount traffic on matching neighbours.
                object->QueryInterface(kIidEdithMTObjectFace, face.AsPPVoid());
                // DEVIATION(ub-fix): 0x547bc4 calls GetHost through the word at face + 0x2f0, past the end of the
                // neighbour object, and drops the answer; not done. It then merges the two groups only when this
                // object's GetHost answers null, which it never does (0x547be0..0x547c92, not reproduced).
            }
        }
    }
    UpdateGroupAdjacency();
}

void cEdithMTObject::LeaveGroupAndRefreshAdjacency()
{
    cIEdithMTObject *host = GetHost();
    if (host == static_cast<cIEdithMTObject *>(this)) host = GetNextHost();
    LeaveGroup();
    if (host) QueryPart(host)->UpdateGroupAdjacency();
    if (IsAvailable()) UpdateGroupAdjacency();
}

void cEdithMTObject::JoinGroup(cIEdithMTObject *lead, bool append)
{
    SetLeadHost(lead);
    if (!lead) return;
    cIEdithMTObject *const self = this;
    if (GetHost() == self) return;
    if (append) {
        cIEdithMTObject *last = GetHost();
        while (last->GetNextHost()) last = last->GetNextHost();
        const cRZAutoRefCount<cEdithMTObject> part = QueryPart(last);
        part->SetNextHost(self);
    } else {
        const cRZAutoRefCount<cEdithMTObject> part = QueryPart(GetHost());
        SetNextHost(static_cast<cIEdithMTObject *>(part.Get())->GetNextHost());
        part->SetNextHost(self);
    }
}

// ---- helpers ----

void cEdithMTObject::LeaveGroup()
{
    cIEdithMTObject *const self = this;
    if (GetHost() == self) {
        if (cIEdithMTObject *const next = GetNextHost()) {
            for (cIEdithMTObject *host = next; host; host = host->GetNextHost())
                QueryPart(host)->SetLeadHost(next);
            QueryPart(next)->SetLeadHost(nullptr);
        }
    } else {
        cIEdithMTObject *previous = GetHost();
        while (previous->GetNextHost() != self) previous = previous->GetNextHost();
        const cRZAutoRefCount<cEdithMTObject> part = QueryPart(previous);
        part->SetNextHost(GetNextHost());
    }
    SetNextHost(nullptr);
    SetLeadHost(nullptr);
}

void cEdithMTObject::UpdateGroupAdjacency()
{
    if (!IsAvailable()) return;
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) QueryPart(host)->UpdateAdjacency();
}

void cEdithMTObject::UpdateAdjacency()
{
    if (!IsAvailable()) return;
    uint16_t mask = 0;
    for (int32_t i = 0; i < 8; ++i) {
        const TileStep step = kRing[(static_cast<int16_t>(GetAttribute(1)) + i) & 7];
        const int32_t *const position = GetFixedPosition();
        const int32_t y = ((step.y << 16) + position[1]) >> 16;
        const int32_t x = ((step.x << 16) + position[0]) >> 16;
        const nTSWorld::WorldTile tile = TileAt(y, x, GetCategory());
        const int32_t count = WorldDatabase()->CountObjects(&tile);
        for (int32_t index = 0; index < count; ++index) {
            auto *const object = static_cast<cITSObject *>(worldobjects::TileObject(index, &tile, 0));
            if (SharesGroupWith(object)) mask |= static_cast<uint16_t>(1 << i);
        }
    }
    uint16_t args[4] = {mask, 0, 0, 0};
    NotifyObjectEvent(8, 0, args, 0, false);
}
