#include "audio/cEMObjectQualityEffect.h"

#include "audio/cEventModifierSupport.h"
#include "rz/cRZString.h"

using namespace eventmodifier;

namespace {

// A curve from `start` at 0 to `end` at 1.
void LoadCurve(startupobj::ZeroedVector20 &curve, double start, double end)
{
    cRZString text;
    text.Sprintf("0.0, %.2f, 1.0, %.2f", start, end);
    curve.ParseFromString(text);
}

// The value a curve gives, through a float and a 64-bit truncation.
uint32_t CurveValue(const startupobj::ZeroedVector20 &curve, float x)
{
    const float value = curve.Evaluate(x);
    return static_cast<uint32_t>(static_cast<int64_t>(value));
}

} // namespace

cEMObjectQualityEffect::cEMObjectQualityEffect() = default;
cEMObjectQualityEffect::~cEMObjectQualityEffect() noexcept = default;

bool cEMObjectQualityEffect::Init()
{
    if (!cEventModifierBase::Init()) return false;
    LoadCurve(mLowCurve, 900.0, 20000.0);
    LoadCurve(mHighCurve, 700.0, 0.0);
    return true;
}

bool cEMObjectQualityEffect::ModifyEvent(cITSAudioEvent *event, uint32_t *)
{
    const ObjectRef object = FindEventObject(*event);
    if (!object) return false;
    ts2_rva_ff6cb0 = ts2_rva_ff6cb0 == 0;
    const float quality = static_cast<float>(ts2_rva_ff6cb0);
    const uint32_t low = CurveValue(mLowCurve, quality);
    const uint32_t high = CurveValue(mHighCurve, quality);
    event->SetUint32(soundevent::kLowFilter, low);
    event->SetUint32(soundevent::kHighFilter, high);
    return true;
}
