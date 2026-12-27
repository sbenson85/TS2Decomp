#include "sg/cObjectSlots.h"

#include "game/vtable.h"
#include "ifaces/cTSObject.h"
#include "misc/Quaternion.h"
#include "sg/cShadow.h"
#include "simantics/SimGeometry.h"

#include <cmath>
#include <cstdint>

namespace nTSSG {

namespace {

using nGZSceneGraph::cRigidTransform;

// The owner's attributes the object reads (ifaces::cTSObject slot 13).
constexpr uint32_t kAttributeOffsetX = 0x6c, kAttributeOffsetY = 0x6d, kAttributeOffsetZ = 0x6e;
constexpr uint32_t kAttributeRotation = 0x6f;
constexpr uint32_t kAttribute47 = 0x47;
constexpr float kHundredth = 0.01f;            // 0xda74e8: attribute units per unit of the offset
constexpr float kRadiansPerDegree = 0.017453292f; // 0xdb0998
// The turn's axis (0xff8208..0xff8210 in .data: written by nothing, read only by ApplyRotationAttribute).
constexpr float kAxisZ[3] = {0.0f, 0.0f, 1.0f};

constexpr int32_t kPersonKind = 2;            // ifaces::cTSObject::ObjectKind of a person
constexpr uint32_t kObjectKind = 0xfa1c39f7;  // the class a holder's slot 9 is asked for (cObject's creator's id)

constexpr uint32_t kFlagBit0 = 0x1, kFlagBit4 = 0x10;

cObjectMembers *Self(void *face) { return cObjectMembers::FromFace(face); }

float AttributeTimes(ifaces::cTSObject *owner, uint32_t index, float scale)
{
    return static_cast<float>(static_cast<int16_t>(owner->GetAttribute(index))) * scale;
}

} // namespace

// ---- the primary table ----

void __fastcall cObjectSlotBodies::ApplyTranslationAttributes(void *object, void *)
{
    cIObject *const face = static_cast<cObjectMembers *>(object)->Face();
    const cRigidTransform local = face->GetLocalTransform();
    float translation[3] = {local.Translation()[0], local.Translation()[1], local.Translation()[2]};
    ifaces::cTSObject *const owner = face->GetOwner();
    if (!owner) return;
    translation[0] += AttributeTimes(owner, kAttributeOffsetX, kHundredth);
    translation[1] += AttributeTimes(owner, kAttributeOffsetY, kHundredth);
    translation[2] += AttributeTimes(owner, kAttributeOffsetZ, kHundredth);
    face->SetTranslation(translation);
}

void __fastcall cObjectSlotBodies::ApplyRotationAttribute(void *object, void *)
{
    cIObject *const face = static_cast<cObjectMembers *>(object)->Face();
    ifaces::cTSObject *const owner = face->GetOwner();
    if (!owner) return;
    const cRigidTransform local = face->GetLocalTransform();
    const math::Quaternion rotation = {local.Rotation()[0], local.Rotation()[1], local.Rotation()[2],
                                       local.Rotation()[3]};
    const float radians = AttributeTimes(owner, kAttributeRotation, kRadiansPerDegree);
    math::Quaternion turn = math::Quaternion::FromAxisHalfAngle(kAxisZ, radians * 0.5f);
    const math::Quaternion turned = *turn.PreMultiplyNormalised(&rotation);
    face->SetRotation(&turned.x);
}

// ---- cIObject slots ----

void __fastcall cObjectSlotBodies::ResetOptions(void *face, void *)
{
    cObjectMembers *const self = Self(face);
    self->mAllOptionsShown = 1;
    self->mFullyShown = 1;
    self->mOptions.set();
}

void __fastcall cObjectSlotBodies::ZeroLastDetailFrame(void *face, void *)
{
    cObjectMembers *const self = Self(face);
    self->mLastDetailFrame = 0;
    self->Face()->Update();
}

void __fastcall cObjectSlotBodies::CallPrimary9(void *face, void *, const float *position, const uint32_t *facingNotch)
{
    Self(face)->Primary()->PlaceFootprint(position, reinterpret_cast<const int32_t *>(facingNotch), 0, 0);
}

int32_t __fastcall cObjectSlotBodies::LoadAttribute47(void *face, void *)
{
    cObjectMembers *const self = Self(face);
    self->mAttribute47 = static_cast<int16_t>(self->mOwner->GetAttribute(kAttribute47));
    return self->mAttribute47;
}

void __fastcall cObjectSlotBodies::SetOption(void *face, void *, uint32_t index, uint8_t on)
{
    Self(face)->mOptions.set(index, on != 0); // out_of_range past bit 8, as the original's
}

void __fastcall cObjectSlotBodies::ResetState(void *face, void *, bool flagBit0)
{
    cObjectMembers *const self = Self(face);
    self->mFade = 1.0f;
    self->mLastDetailFrame = -1;
    uint32_t flags = flagBit0 ? self->mFlags | kFlagBit0 : self->mFlags & ~kFlagBit0;
    self->mFlags = flags & ~kFlagBit4;
}

void __fastcall cObjectSlotBodies::SetUnidentified117(void *face, void *, uint8_t value) { Self(face)->mUnidentified117 = value; }

uint16_t __fastcall cObjectSlotBodies::GetHolderId(void *face, void *) { return Self(face)->mHolderId; }

// A changed word is stored (and the object marked dirty), then handed to each object the owner holds: the owner's
// slot 66 counts them, slot 69 (i) gives each one's holder, whose slot 9 answers its cObject (counted). A person
// hands its object id instead of the word.
void __fastcall cObjectSlotBodies::SetHolderId(void *face, void *, uint32_t value)
{
    cObjectMembers *const self = Self(face);
    if (static_cast<uint16_t>(value) == self->mHolderId) return;
    self->mHolderId = static_cast<uint16_t>(value);
    self->mDirty = 1;
    ifaces::cTSObject *const owner = self->Face()->GetOwner();
    if (!owner) return;
    uint32_t handed = value;
    if (owner->ObjectKind() == kPersonKind) handed = owner->GetObjectId();
    const int32_t count = static_cast<int32_t>(As<ifaces::cTSObject>(owner)->GetSlotCount());
    for (int32_t i = 0; i < count; ++i) {
        void *const holder = reinterpret_cast<void *>(As<ifaces::cTSObject>(owner)->GetSlotObject(i));
        if (!holder) continue;
        cIObject *child = nullptr;
        if (As<ifaces::cTSObject>(holder)->FindModelInterface(kObjectKind, cIObject::kIid, reinterpret_cast<void **>(&child)))
            child->SetHolderId(handed);
        if (child) static_cast<cIEdithObjectAggregate *>(child)->Release();
    }
}

void __fastcall cObjectSlotBodies::ClearHolderId(void *face, void *) { Self(face)->Face()->SetHolderId(0); }

uint8_t __fastcall cObjectSlotBodies::IsOutside(void *face, void *) { return Self(face)->mOutside; }

uint8_t __fastcall cObjectSlotBodies::GetOutsideSupport(void *face, void *) { return Self(face)->mOutsideSupport; }

void __fastcall cObjectSlotBodies::SetAllOptionsShown(void *face, void *, uint8_t value) { Self(face)->mAllOptionsShown = value; }

void __fastcall cObjectSlotBodies::InvalidateLastDetailFrame(void *face, void *) { Self(face)->mLastDetailFrame = -1; }

ifaces::cTSObject *__fastcall cObjectSlotBodies::GetOwner(void *face, void *) { return Self(face)->mOwner; }

// The object's heading about z: its y axis turned by the world rotation, as an angle in the x-y plane from +y,
// atan2(-x, y) (radians, counter-clockwise).
float __fastcall cObjectSlotBodies::GetWorldHeading(void *face, void *)
{
    const cRigidTransform world = Self(face)->Face()->GetWorldTransform();
    float axis[3] = {0.0f, 1.0f, 0.0f};
    simgeom::RotateByQuaternion(axis, world.Rotation());
    return static_cast<float>(std::atan2(static_cast<double>(-axis[0]), static_cast<double>(axis[1])));
}

bool __fastcall cObjectSlotBodies::HasName(void *face, void *) { return Self(face)->mHasName; }

const char *__fastcall cObjectSlotBodies::GetName(void *face, void *)
{
    cObjectMembers *const self = Self(face);
    return self->mHasName ? self->mName.mString.c_str() : nullptr;
}

bool __fastcall cObjectSlotBodies::GetFlagBit0(void *face, void *) { return (Self(face)->mFlags & kFlagBit0) != 0; }

bool __fastcall cObjectSlotBodies::TestOption(void *face, void *, uint32_t index)
{
    return Self(face)->mOptions.test(index); // out_of_range past bit 8, as the original's
}

cIShadow *__fastcall cObjectSlotBodies::GetShadow(void *face, void *) { return Self(face)->mShadow; }

// The shadow's IsEnabled (normalised), false without a shadow.
bool __fastcall cObjectSlotBodies::IsShadowEnabled(void *face, void *)
{
    cIShadow *const shadow = Self(face)->mShadow;
    return shadow && shadow->IsEnabled() != 0;
}

uint8_t __fastcall cObjectSlotBodies::GetAllOptionsShown(void *face, void *) { return Self(face)->mAllOptionsShown; }

bool __fastcall cObjectSlotBodies::HasHolderId(void *face, void *) { return Self(face)->Face()->GetHolderId() != 0; }

} // namespace nTSSG
