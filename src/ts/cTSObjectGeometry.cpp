// Where a cTSObject and its slots are: positions up the chain of containers, slot offsets and facings (field map and
// conventions: src/ts/cTSObject.h). Every call on an object goes through its vtable, as the original's do.
#include "ts/cTSObject.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cITSSlot.h"
#include "ifaces/cTSObject.h"
#include "rz/cRZString.h"
#include "simantics/SimGeometry.h"
#include "ts/cITSSlot.h"
#include "world/WorldHeights.h"
#include "world/WorldTileMath.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace {

constexpr uint32_t kNamedSlotFlag = 0x20000;      // cITSSlot flags (slot 8): the slot is a named model node
constexpr uint32_t kRoutingSlotIid = 0xfba4da4f;  // the routing face of a slot
constexpr float kRadiansPerNotch = 0.7853982f;    // 0xdb1dcc: pi / 4

// A slot's record: the cITSSlot face of a containment, routing or model slot (its slot 3). The slot lists hold untyped
// entries (RefPtrVector, and GetSlot / GetRoutingSlot / GetModelSlot answer void *), so this is the one place that
// names their face; typing the entries themselves is left to the slice that owns those vectors.
cITSSlot *SlotRecord(void *slot)
{
    return static_cast<cITSSlot *>(As<ifaces::cITSRoutingSlot>(slot)->GetSlotData());
}

bool IsNamedSlot(cITSSlot *record)
{
    return (As<ifaces::cITSSlot>(record)->GetFlags() & kNamedSlotFlag) != 0;
}

void Copy3(float *out, const float *in)
{
    out[0] = in[0];
    out[1] = in[1];
    out[2] = in[2];
}

void Add3(float *out, const float *v)
{
    out[0] = v[0] + out[0];
    out[1] = v[1] + out[1];
    out[2] = v[2] + out[2];
}

// The rotation about the z axis by `facing` notches: the axis (0, 0, 1) normalised (1 / sqrt(1) in float) times the
// sine of the half angle, the cosine last. NotchQuaternion (0x7dccd0) reduces its angle first; these callers do not.
// The products are kept because their bits are seen: x and y come out -0 for a negative sine, as the original's do.
struct FacingRotation {
    float inverseLength;
    float axisXY;
};

FacingRotation AxisZ()
{
    const float inverseLength = 1.0f / static_cast<float>(std::sqrt(1.0));
    return {inverseLength, inverseLength * 0.0f};
}

void FacingQuaternion(float *q, const FacingRotation &axis, int32_t facing)
{
    const double half = static_cast<double>(static_cast<float>(facing) * kRadiansPerNotch * 0.5f);
    const float s = static_cast<float>(std::sin(half));
    q[2] = axis.inverseLength * s;
    q[0] = s * axis.axisXY;
    q[1] = s * axis.axisXY;
    q[3] = static_cast<float>(std::cos(half));
}

} // namespace

float *cTSObject::GetPlacedPosition(float *out)
{
    auto *object = As<ifaces::cTSObject>(this);
    float key[3];
    object->GetDefinitionKey(key);
    worldmath::WithGroundHeight(out, key);
    if (!object->HasLinkedObject()) return out; // asked twice, as the original does (the calls are traced)
    while (object->HasLinkedObject()) {
        const int16_t slot = object->GetContainerSlot();
        ifaces::cTSObject *const container = object->GetLinkedObject();
        if (!container) break;
        float offset[3], rotation[4];
        container->GetSlotOffset(offset, static_cast<uint32_t>(slot));
        simgeom::NotchQuaternion(rotation, container->GetAttribute(1));
        simgeom::RotateByQuaternion(offset, rotation);
        Add3(out, offset);
        object = container;
    }
    return out;
}

float *cTSObject::GetWorldPosition(float *out)
{
    auto *object = As<ifaces::cTSObject>(this);
    float key[3];
    object->GetDefinitionKey(key);
    if (!object->HasLinkedObject()) {
        Copy3(out, key);
        return out;
    }
    float position[3];
    worldmath::WithGroundHeight(position, key);
    while (object->HasLinkedObject()) {
        const int16_t slot = object->GetContainerSlot();
        ifaces::cTSObject *const container = object->GetLinkedObject();
        if (!container) break;
        float offset[3], rotation[4];
        container->GetSlotOffset(offset, static_cast<uint32_t>(slot));
        simgeom::NotchQuaternion(rotation, container->GetAttribute(1));
        simgeom::RotateByQuaternion(offset, rotation);
        position[0] = offset[0] + position[0];
        position[1] = offset[1] + position[1];
        object = container;
    }
    // A contained object's answer is a WorldPoint (x, y, the level as an integer), not three floats.
    nTSWorld::WorldPoint point;
    worldheights::WithLevelOfGround(&point, position);
    static_assert(sizeof point == 3 * sizeof(float), "WorldPoint is the three words of out");
    std::memcpy(out, &point, sizeof point);
    return out;
}

float cTSObject::GetSlotStackHeight(int32_t slot)
{
    auto *object = As<ifaces::cTSObject>(this);
    if (slot < 0 || slot >= static_cast<int32_t>(object->GetSlotCount())) return 0.0f;
    float height = 0.0f;
    int32_t index = slot;
    do {
        if (void *const entry = object->GetSlot(index)) height = SlotRecord(entry)->GetZ() + height;
        ifaces::cTSObject *const container = object->GetLinkedObject();
        index = object->GetContainerSlot();
        object = container;
    } while (object);
    return height;
}

float *cTSObject::GetSlotOffset(float *out, uint32_t index)
{
    out[0] = out[1] = out[2] = 0.0f;
    auto *const object = As<ifaces::cTSObject>(this);
    if (index < object->GetSlotCount()) {
        cITSSlot *const record = SlotRecord(object->GetSlot(static_cast<int32_t>(index)));
        float offset[3];
        Copy3(out, object->GetSlotWorldOffset(offset, record, 0, 0.0f));
    }
    return out;
}

float *cTSObject::GetRoutingSlotOffset(float *out, uint32_t index, float radius)
{
    out[0] = out[1] = out[2] = 0.0f;
    auto *const object = As<ifaces::cTSObject>(this);
    if (index < object->GetRoutingSlotCount()) {
        auto *const routing = As<ifaces::cITSRoutingSlot>(object->GetRoutingSlot(index));
        float stepped = routing->IgnoresActorRadius() ? 0.0f : radius;
        if (routing->NegatesActorRadius()) stepped = -stepped;
        float offset[3];
        Copy3(out, object->GetSlotWorldOffset(offset, routing->GetSlotData(), 0, stepped));
    }
    return out;
}

float *cTSObject::GetTargetSlotOffset(float *out, uint32_t index)
{
    out[0] = out[1] = out[2] = 0.0f;
    auto *const object = As<ifaces::cTSObject>(this);
    if (index < object->GetModelSlotCount()) {
        float offset[3];
        Copy3(out, object->GetSlotWorldOffset(offset, SlotRecord(object->GetModelSlot(index)), 0, 0.0f));
    }
    return out;
}

float *cTSObject::GetSlotPosition(float *out, uint32_t index)
{
    out[0] = out[1] = out[2] = 0.0f;
    auto *const object = As<ifaces::cTSObject>(this);
    if (index < object->GetSlotCount()) {
        cITSSlot *const record = SlotRecord(object->GetSlot(static_cast<int32_t>(index)));
        if (!IsNamedSlot(record)) {
            float buffer[3], vector[3];
            const float *const lead = object->GetLeadTileOffset(buffer);
            simgeom::ReadObjectVector(vector, record);
            out[0] = vector[0] + lead[0];
            out[1] = vector[1] + lead[1];
            out[2] = vector[2] + lead[2];
        }
    }
    return out;
}

float *cTSObject::GetModelSlotPosition(float *out, uint32_t index)
{
    out[0] = out[1] = out[2] = 0.0f;
    auto *const object = As<ifaces::cTSObject>(this);
    if (index < object->GetModelSlotCount()) {
        cITSSlot *const record = SlotRecord(object->GetModelSlot(index));
        if (!IsNamedSlot(record)) {
            float buffer[3], vector[3];
            const float *const lead = object->GetLeadTileOffset(buffer);
            simgeom::ReadObjectVector(vector, record);
            out[0] = vector[0] + lead[0];
            out[1] = vector[1] + lead[1];
            out[2] = vector[2] + lead[2];
        }
    }
    return out;
}

float *cTSObject::GetBonePosition(float *out, uint32_t index, float radius)
{
    out[0] = out[1] = out[2] = 0.0f;
    auto *const object = As<ifaces::cTSObject>(this);
    if (index >= object->GetRoutingSlotCount()) return out;
    auto *const routing = As<ifaces::cITSRoutingSlot>(object->GetRoutingSlot(index));
    auto *const record = static_cast<cITSSlot *>(routing->GetSlotData());
    if (IsNamedSlot(record)) return out;
    float buffer[3], vector[3];
    const float *const lead = object->GetLeadTileOffset(buffer);
    simgeom::ReadObjectVector(vector, record);
    out[0] = vector[0] + lead[0];
    out[1] = vector[1] + lead[1];
    out[2] = vector[2] + lead[2];
    if (radius == 0.0f || routing->IgnoresActorRadius()) return out;

    const FacingRotation axis = AxisZ();
    float rotation[4];
    FacingQuaternion(rotation, axis, object->GetSlotFacing(record, 0));
    float step[3] = {0.0f, routing->NegatesActorRadius() ? radius : -radius, 0.0f};
    simgeom::RotateByQuaternion(step, rotation);
    Add3(out, step);
    return out;
}

float *cTSObject::GetSlotWorldOffset(float *out, cITSSlot *slot, int32_t index, float radius)
{
    auto *const object = As<ifaces::cTSObject>(this);
    if (IsNamedSlot(slot)) {
        cRZString name;
        if (object->GetSlotName(slot, static_cast<uint32_t>(index), &name, 0)) {
            float position[3];
            Copy3(out, object->QueryNodePositionInto(position, const_cast<char *>(name.ToChar()), radius));
        } else {
            std::memcpy(out, DefaultNodePositionLow(), 8);
            std::memcpy(out + 2, DefaultNodePositionHigh(), 4);
        }
        return out;
    }
    float vector[3];
    Copy3(out, simgeom::ReadObjectVector(vector, slot));
    if (radius == 0.0f) return out;

    const FacingRotation axis = AxisZ();
    float rotation[4];
    FacingQuaternion(rotation, axis, object->GetSlotFacing(slot, static_cast<uint32_t>(index)));
    float step[3] = {0.0f, -radius, 0.0f};
    simgeom::RotateByQuaternion(step, rotation);
    Add3(out, step);
    return out;
}

int32_t cTSObject::GetSlotFacing(cITSSlot *slot, uint32_t index)
{
    int32_t notch = worldmath::FacingToNotch(0);
    if (IsNamedSlot(slot)) {
        cRZString name;
        auto *const object = As<ifaces::cTSObject>(this);
        if (object->GetSlotName(slot, index, &name, 0))
            notch = object->QueryNodeFacingNotch(const_cast<char *>(name.ToChar()));
        return notch;
    }
    cRZAutoRefCount<cIGZUnknown> routing;
    if (slot->QueryInterface(kRoutingSlotIid, routing.AsPPVoid()))
        notch = worldmath::FacingToNotch(As<ifaces::cITSRoutingSlot>(routing.Get())->GetFacing());
    return notch;
}

float *cTSObject::GetGroundPosition(float *out)
{
    auto *const object = As<ifaces::cTSObject>(this);
    float position[3];
    if (object->QuerySpatialPosition(position)) {
        Copy3(out, position);
        return out;
    }
    float key[3];
    object->GetDefinitionKey(key);
    worldmath::WithGroundHeight(out, key);
    return out;
}

float cTSObject::GetDistanceScale(ifaces::cTSObject *other, float levelHeight)
{
    constexpr float kFixedToFloat = 1.0f / 65536.0f; // 0xdc87b8: the positions are 16.16 fixed point
    const int32_t *const mine = static_cast<const int32_t *>(As<ifaces::cTSObject>(this)->GetFixedPosition());
    const int32_t *const theirs = static_cast<const int32_t *>(other->GetFixedPosition());
    const float dy = static_cast<float>(mine[1]) * kFixedToFloat - static_cast<float>(theirs[1]) * kFixedToFloat;
    const float dx = static_cast<float>(mine[0]) * kFixedToFloat - static_cast<float>(theirs[0]) * kFixedToFloat;
    const float dz = static_cast<float>(other->GetCategory() - static_cast<int32_t>(mLevel)) * levelHeight;
    return static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy + dz * dz)));
}
