#include "misc/ClassesRound3.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cIGZIStream.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZOStream.h"
#include "rz/Singleton_20ddfb.h"
#include "game/game.h"

// Speed-built members of src/misc/ClassesRound3.h.

[[msvc::forceinline_calls]] cTSTripleAdapters::Self *__fastcall cTSTripleAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

// ---- nTSWorld::tRoofObject ----

namespace {
// The original's float-to-int rounding: add 1.5 * 2^23 and take the low bits of the sum.
__forceinline int32_t RoundToInt(float value)
{
    float biased = value + 12582912.0f;
    int32_t bits;
    std::memcpy(&bits, &biased, sizeof(bits));
    return bits - 0x4b400000;
}
} // namespace

float nTSWorld::tRoofObject::GetMaxX() const
{
    float x = std::max(mX0, mX1);
    if (mHasEaves) {
        if (mType == 1 && !mRidgeAlongX && mNoEavesX) return x;
        if (mType == 0x12 && !mRidgeAlongX && mNoEavesX) return x;
        if (mType == 2 && mRidgeAlongX && mNoEavesX) return x;
        x += mEavesX;
    }
    return x;
}

float nTSWorld::tRoofObject::GetMinX() const
{
    float x = std::min(mX0, mX1);
    if (mHasEaves) {
        if (mType == 1 && !mRidgeAlongX && !mNoEavesX) return x;
        if (mType == 0x12 && !mRidgeAlongX && !mNoEavesX) return x;
        if (mType == 2 && mRidgeAlongX && !mNoEavesX) return x;
        x -= mEavesX;
    }
    return x;
}

float nTSWorld::tRoofObject::GetMaxY() const
{
    float y = std::max(mY0, mY1);
    if (mHasEaves) {
        if (mType == 1 && mRidgeAlongX && mNoEavesY) return y;
        if (mType == 0x12 && mRidgeAlongX && mNoEavesY) return y;
        if (mType == 2 && !mRidgeAlongX && mNoEavesY) return y;
        y += mEavesY;
    }
    return y;
}

float nTSWorld::tRoofObject::GetMinY() const
{
    float y = std::min(mY0, mY1);
    if (mHasEaves) {
        if (mType == 1 && mRidgeAlongX && !mNoEavesY) return y;
        if (mType == 0x12 && mRidgeAlongX && !mNoEavesY) return y;
        if (mType == 2 && !mRidgeAlongX && !mNoEavesY) return y;
        y -= mEavesY;
    }
    return y;
}

int32_t nTSWorld::tRoofObject::XVertexCount() const
{
    float extent = GetMaxX() - GetMinX();
    return RoundToInt(extent + extent) + 1;
}

int32_t nTSWorld::tRoofObject::YVertexCount() const
{
    float extent = GetMaxY() - GetMinY();
    return RoundToInt(extent + extent) + 1;
}

// ---- cHitSem (speed-built slot) ----

uint32_t cHitSem::Release()
{
    if (mRefCount == 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cTSPerson::cMotiveInc, cTSPerson::cObjectRecord ----

bool cTSPersonMotiveInc::Write(ifaces::cIGZOStream *stream) const
{
    stream->SetSint32(mMotive);
    stream->SetFloat32(mRate);
    stream->SetFloat32(mTarget);
    return !stream->GetError();
}

bool cTSPersonMotiveInc::Read(ifaces::cIGZIStream *stream)
{
    int32_t motive = 0; // zero where the original's is uninitialised: a silent stream gives motive 0
    stream->GetSint32(&motive);
    mMotive = static_cast<int16_t>(motive);
    stream->GetFloat32(&mRate);
    stream->GetFloat32(&mTarget);
    return !stream->GetError();
}

bool cTSPersonObjectRecord::Write(ifaces::cIGZOStream *stream) const
{
    TSGlobals()->GetObjectTable()->WriteObjectRef(stream, mObject);
    stream->SetSint32(mFrame);
    stream->SetUint8(mSetsGroupObject);
    return !stream->GetError();
}

bool cTSPersonObjectRecord::Read(ifaces::cIGZIStream *stream)
{
    ifaces::GscObjectTable *table = TSGlobals()->GetObjectTable();
    cIGZUnknown *object = mObject;
    table->ReadObjectRef(stream, &object);
    cIGZUnknown *fresh = object; // the counted assignment: new reference first, then the old one released
    cIGZUnknown *old = mObject;
    if (fresh != old) {
        if (fresh) fresh->AddRef();
        mObject = fresh;
        if (old) old->Release();
    }
    int32_t value = 0; // both start at 0 (uninitialised in the original): a silent stream stores 0 and false
    stream->GetSint32(&value);
    uint8_t flag = 0;
    stream->GetUint8(&flag);
    mFrame = static_cast<int16_t>(value);
    mSetsGroupObject = flag != 0;
    return !stream->GetError();
}

// ---- deleting destructors ----

[[msvc::forceinline_calls]] cHitSem *__fastcall ClassesRound3Adapters::HitSem(cHitSem *self, void *, uint32_t flags)
{
    self->cHitSem::~cHitSem();
    if (flags & 1) ::operator delete(self, sizeof(cHitSem));
    return self;
}

cRZFTPClientLowLevel *__fastcall ClassesRound3Adapters::LowLevel(cRZFTPClientLowLevel *self, void *, uint32_t flags)
{
    self->cRZFTPClientLowLevel::~cRZFTPClientLowLevel();
    if (flags & 1) ::operator delete(self, sizeof(cRZFTPClientLowLevel));
    return self;
}

cRZFTPClient *__fastcall ClassesRound3Adapters::Client(cRZFTPClient *self, void *, uint32_t flags)
{
    self->cRZFTPClient::~cRZFTPClient();
    if (flags & 1) ::operator delete(self, sizeof(cRZFTPClient));
    return self;
}

nTSSG::cDisplayListDynamicRenderStrategyState *__fastcall ClassesRound3Adapters::State(
    nTSSG::cDisplayListDynamicRenderStrategyState *self, void *, uint32_t flags)
{
    nTSSG::DestroyDynamicStrategyState(self); // 0x36f5c0, ours
    if (flags & 1) ::operator delete(self, sizeof(nTSSG::cDisplayListDynamicRenderStrategyState));
    return self;
}
