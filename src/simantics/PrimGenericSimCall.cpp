#include "rz/RZMessageServer.h"
#include "simantics/SimGeometry.h"
#include "simantics/PrimGenericSimCall.h"
#include "cas/cTSSkinBase.h"

#include "game/original.h"
#include "world/WorldObjectQueries.h"
#include "simantics/PrimGenericSimCallHelpers.h"
#include "simantics/PrimGenericSimCallOriginals.h"
#include "simantics/PrimGenericSimCallOriginalsB.h"
#include "simantics/PrimXCommon.h"
#include "misc/HexParse.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "world/WorldService.h"
#include "world/WorldTileRects.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "world/ObjectPlacement.h"
#include "ifaces/cTSTreeStackElem.h"

using primX::Call;

// SimAntics opcode 0x01, GenericSimCall: the skeleton (prologue, switch, shared helpers). The cases live in
// PrimGenericSimCall<Group>.cpp. See PrimGenericSimCall.h for the status.

uint32_t PrimGscObject::GenericSimCall(void *frame, const PrimParamView *param)
{
    ::GenericSimCall call(this, frame, param);
    return call.Run();
}

GenericSimCall::GenericSimCall(PrimGscObject *self, void *frame, const PrimParamView *param)
    : mSelf(self), mFrame(frame), mParam(param)
{
}

int16_t GenericSimCall::Arg(int32_t i)
{
    return As<ifaces::cTSObject>(mSelf)->GetArgument(i);
}

void GenericSimCall::SetArg(int32_t i, uint32_t value)
{
    As<ifaces::cTSObject>(mSelf)->SetArgument(i, value);
}

void *GenericSimCall::Context()
{
    return mSelf->mContext;
}

void *GenericSimCall::ContextSlot(int slot)
{
    return Call<void *>(Context(), slot);
}

ifaces::cTSObject *GenericSimCall::StackObject()
{
    // The frame's slot 12 returns the id word; the object table (kept from the prologue) finds the object.
    void *obj = ObjectTable()->FindObject(static_cast<int32_t>(static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(mFrame)->GetStackObjectId())));
    if (!obj) Throw(0xa);
    return As<ifaces::cTSObject>(obj);
}

void GenericSimCall::Throw(int16_t code)
{
    throw code;
}

bool GenericSimCall::CheckAttribute(int32_t a, int32_t b)
{
    return gscorig::CheckAttribute(a, b);
}

uint32_t GenericSimCall::Run()
{
    // Prologue: four calls on the context holder, in this order; the results stay for the whole call.
    mEntryTable = ContextSlot(9);
    mPeopleTable = ContextSlot(10);
    mObjectTable = ContextSlot(26);
    mObjectDefTable = ContextSlot(24);
    // The word at param +4 (through the identity helper 0x141120 and the +4 helper 0x18ea60), sign-extended.
    const int32_t which = static_cast<int16_t>(mParam->mOperands[0]);
    return Dispatch(which);
}

// ---- the original functions the cases call (declared in PrimGenericSimCallOriginals.h) ----------------------------------

namespace gscorig {

bool CheckAttribute(int32_t a, int32_t b)
{
    return gschelpers::GscHelperAdapters::CheckAttribute(a, b) != 0; // ours
}

void *CachedObject211da3()
{
    return nTSSG::GetCachedStateService(); // ours
}

void *MessageServer()
{
    return GetCachedMessageServer();
}

void ConstructList(void *bytes)
{
    gschelpers::GscHelperAdapters::ConstructRectList(static_cast<RectBuffer *>(bytes), nullptr);
}

void DestructList(void *bytes)
{
    gschelpers::GscHelperAdapters::DestructRectList(static_cast<RectBuffer *>(bytes), nullptr);
}

void ParseGuid(void *out16, const char *text)
{
    hexparse::ParseGuidText(out16, text);
}

} // namespace gscorig

namespace gscorig {

const uint8_t *NullGuid()
{
    return reinterpret_cast<const uint8_t *>(nTSCASCore::GetZeroResourceKey());
}

void *TileService()
{
    return worldsvc::GetWorldDB();
}

void NotchQuaternion(float *quaternion, uint32_t notch)
{
    simgeom::NotchQuaternion(quaternion, static_cast<int32_t>(notch));
}

void RotateVector(float *vector, const float *quaternion)
{
    simgeom::RotateByQuaternion(vector, quaternion);
}

const int32_t *FirstTileOfBox(int32_t *scratch, const float *box)
{
    return reinterpret_cast<const int32_t *>(worldrect::SegmentToQuadrants(reinterpret_cast<worldmath::TileQuadrant *>(scratch), box));
}

const int32_t *SecondTileOfBox(int32_t *scratch, const float *box)
{
    return reinterpret_cast<const int32_t *>(worldrect::ReversedSegmentToQuadrants(reinterpret_cast<worldmath::TileQuadrant *>(scratch), box));
}

void *ObjectOnTile(const int32_t *tile, int32_t mode)
{
    return worldobjects::FirstObjectOnTile(reinterpret_cast<const nTSWorld::WorldTile *>(tile), mode);
}

bool PositionBlocked(const float *position, float radius, int32_t flagA, int32_t flagB)
{
    return ObjectPlacement::PositionBlocked(position, radius, (flagA & 0xff) != 0, (flagB & 0xff) != 0);
}

float SineOf(float angle)
{
    return simgeom::SineOfFloat(angle);
}

float CosineOf(float angle)
{
    return simgeom::CosineOfFloat(angle);
}

} // namespace gscorig
