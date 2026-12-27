#include "audio/cTSAudioAmbiencePrimitiveAggregate.h"

#include "misc/StartupObjects.h" // ZeroedVector20

#include <algorithm>

// ---- cTSAudioAmbiencePrimitiveAggregate -----------------------------------------------------------------------------------

// It answers for no interface but cIGZUnknown.
bool cTSAudioAmbiencePrimitiveAggregate::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSAudioAmbiencePrimitiveAggregate::AddRef() { return ++mRefCount; }

// The last one deletes it: the destructor 0x243ab0 lets the primitives go.
uint32_t cTSAudioAmbiencePrimitiveAggregate::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

bool cTSAudioAmbiencePrimitiveAggregate::Init() { return true; }

bool cTSAudioAmbiencePrimitiveAggregate::Shutdown()
{
    Clear();
    return true;
}

uint32_t cTSAudioAmbiencePrimitiveAggregate::GetId() { return 0; }

void cTSAudioAmbiencePrimitiveAggregate::Update(uint32_t seconds)
{
    for (const auto &primitive : mPrimitives) primitive->Update(seconds);
}

float cTSAudioAmbiencePrimitiveAggregate::GetValue()
{
    if (mValid) return mValue;
    if (mPrimitives.empty()) return mValueWhenEmpty;
    mValue = 1.0f;
    for (const auto &primitive : mPrimitives) mValue *= primitive->GetValue();
    mValid = true;
    return mValue;
}

bool cTSAudioAmbiencePrimitiveAggregate::Add(cITSAudioAmbienceGlobalPrimitive *primitive)
{
    const auto isThis = [primitive](const auto &held) { return held.Get() == primitive; };
    if (std::any_of(mPrimitives.begin(), mPrimitives.end(), isThis)) return false;
    mPrimitives.emplace_back(primitive);
    return true;
}

void cTSAudioAmbiencePrimitiveAggregate::Clear() { mPrimitives.clear(); }
void cTSAudioAmbiencePrimitiveAggregate::Invalidate() { mValid = false; }

// ---- cTSAudioAmbienceGlobalTuningPrimitive --------------------------------------------------------------------------------

bool cTSAudioAmbienceGlobalTuningPrimitive::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cITSAudioAmbiencePrimitive::kIID && riid != cITSAudioAmbienceGlobalPrimitive::kIID) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSAudioAmbienceGlobalTuningPrimitive::AddRef() { return ++mRefCount; }

// The last one deletes it: the destructor 0x243c67 lets the source and the curve (made by the constructor 0x243c31) go.
uint32_t cTSAudioAmbienceGlobalTuningPrimitive::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

bool cTSAudioAmbienceGlobalTuningPrimitive::Init() { return mSource && mSource->Init(); }

bool cTSAudioAmbienceGlobalTuningPrimitive::Shutdown()
{
    const bool done = mSource && mSource->Shutdown();
    mSource.Assign(nullptr);
    return done;
}

uint32_t cTSAudioAmbienceGlobalTuningPrimitive::GetId() { return mSource ? mSource->GetId() : 0; }

void cTSAudioAmbienceGlobalTuningPrimitive::Update(uint32_t seconds)
{
    if (mSource) mSource->Update(seconds);
}

float cTSAudioAmbienceGlobalTuningPrimitive::GetValue() { return mCurve.v.Evaluate(mSource->GetValue()); }

void cTSAudioAmbienceGlobalTuningPrimitive::SetSource(cIGZUnknown *primitive)
{
    primitive->QueryInterface(cITSAudioAmbienceGlobalPrimitive::kIID, mSource.AsPPVoid());
}

bool cTSAudioAmbienceGlobalTuningPrimitive::LoadCurve(const cRZString &points) { return mCurve.v.ParseFromString(points); }
