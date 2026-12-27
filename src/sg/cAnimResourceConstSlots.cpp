// nGZSceneDBAnim::cAnimResourceConst's face slots over the target records (lane 261120a, row AN-5a): the searches and
// counts that walk the records through the face's own slots 20 / 21 (GetTarget) and 51 (TargetCount), the resource
// key's group and instance, the header's property text, its word +0 and the phase (slot 43); members since lane 261122m. RVAs
// are 1.18.0.187.
#include "sg/cAnimResourceConst.h"

#include "gz/cGZPersistResource.h"
#include "ifaces/cIAnimTarget.h"
#include "sg/EventKeyText.h"

#include <cstring>
#include <xmmintrin.h>
#include <emmintrin.h>

namespace nGZSceneDBAnim {

namespace {

constexpr float kOctantBias = 0.39269909f;  // pi / 8 (0xdc254c)
constexpr float kFour = 4.0f;               // 0xda03e4
constexpr float kPi = 3.1415927f;           // 0xda77d8
constexpr float kHalf = 0.5f;               // 0xd9c694
constexpr char kPropertySeparator = '\n';   // slot 35's separator (push 0xa)

// The header's float at +0x24 (in the header's unnamed tail).
float HeaderFloat24(const image::Header *header)
{
    float value;
    std::memcpy(&value, reinterpret_cast<const uint8_t *>(header) + 0x24, 4);
    return value;
}

// SSE single-precision steps (the original's mulss / divss / subss / addss / cvttss2si / cvtdq2ps), kept as
// intrinsics so the compiler can neither fuse nor reorder them.
float MulS(float a, float b) { return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a), _mm_set_ss(b))); }
float DivS(float a, float b) { return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a), _mm_set_ss(b))); }
float SubS(float a, float b) { return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a), _mm_set_ss(b))); }
float AddS(float a, float b) { return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a), _mm_set_ss(b))); }
int32_t TruncateS(float a) { return _mm_cvtt_ss2si(_mm_set_ss(a)); }
float FromInt(int32_t v) { return _mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(v))); }

} // namespace

// 0xa10e10 (ret 8): the first target from `start` (signed, up to TargetCount) whose Kind is `kind`, fetched again
// through slot 20 for the result; null if none.
ifaces::cIAnimTarget *cAnimResourceConst::FindTargetByKind(uint32_t kind, int32_t start)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    for (int32_t i = start; i < count; ++i) {
        if (GetTarget(i)->Kind() == kind) return GetTarget(i);
    }
    return nullptr;
}

// 0xa10dc0 (ret 8): the same through slot 21.
ifaces::cIAnimTarget *cAnimResourceConst::FindTargetByKindConst(uint32_t kind, int32_t start)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    for (int32_t i = start; i < count; ++i) {
        if (GetTargetConst(i)->Kind() == kind) return GetTargetConst(i);
    }
    return nullptr;
}

// 0xa17720 (ret 4): the first target from `start` whose IsValidKind holds, fetched again through slot 20.
ifaces::cIAnimTarget *cAnimResourceConst::FindValidTarget(int32_t start)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    for (int32_t i = start; i < count; ++i) {
        if (GetTarget(i)->IsValidKind()) return GetTarget(i);
    }
    return nullptr;
}

// 0xa176d0 (ret 4): the same through slot 21.
ifaces::cIAnimTarget *cAnimResourceConst::FindValidTargetConst(int32_t start)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    for (int32_t i = start; i < count; ++i) {
        if (GetTargetConst(i)->IsValidKind()) return GetTargetConst(i);
    }
    return nullptr;
}

// 0xa10d70 (ret 4): the resource key (primary slot 3, GetKey) and its last two words (instance, resource) into `out`.
uint32_t *cAnimResourceConst::InstanceAndResource(uint32_t *out)
{
    const cGZPersistResourceKey key = static_cast<cGZPersistResource *>(this)->GetKey();
    out[0] = key.instance;
    out[1] = key.resource;
    return out;
}

// 0xa115e0 (ret 8): the property `key` from the header's second string (lines separated by '\n').
void cAnimResourceConst::GetProperty(const char *key, cIGZString *out)
{
    EventKeyText::GetProperty(mHeader->name2, key, out, kPropertySeparator);
}

// 0xa11190: the header's word +0 as a float (rounded to single through memory).
float cAnimResourceConst::Word0AsFloat()
{
    volatile float value = static_cast<float>(static_cast<int32_t>(mHeader->lengthTicks));
    return value;
}

// 0xa163b0 (ret 4): the header's float +0x24 (v), or frac(v + 0.5) when the flag differs from `flag`. The flag holds
// when the octant k = trunc(pi/8 - TurnAngle * 4 / pi) & 7 is 2 or 3 with v (re-read) exactly 0, or 1 or 2 with v
// exactly 0.5 (ordered compares: a NaN v never holds). The fraction is v + 0.5 minus its truncation (so negative for a
// negative sum, and for a sum out of int range the truncation is 0x80000000 as a float).
float cAnimResourceConst::Phase(uint8_t flag)
{
    const float value = HeaderFloat24(mHeader);
    const float angle = TurnAngle();
    const int32_t octant = TruncateS(SubS(kOctantBias, DivS(MulS(angle, kFour), kPi))) & 7;
    const float reread = HeaderFloat24(mHeader);
    bool holds = false;
    if (reread == 0.0f && (octant == 2 || octant == 3)) {
        holds = true;
    } else if (reread == kHalf && (octant == 1 || octant == 2)) {
        holds = true;
    }
    if (static_cast<uint8_t>(holds) == flag) return value;
    const float sum = AddS(value, kHalf);
    return SubS(sum, FromInt(TruncateS(sum)));
}

// 0xa12600 (ret 4): the index of `target` among the records (read once from the face, stride 0x1c, unsigned up to
// TargetCount), or -1.
int32_t cAnimResourceConst::TargetIndex(const void *target)
{
    const uint32_t count = TargetCount();
    if (count == 0) return -1;
    const uint8_t *record = reinterpret_cast<const uint8_t *>(mRecords);
    for (uint32_t i = 0; i < count; ++i, record += sizeof(image::ChannelRecord)) {
        if (record == target) return static_cast<int32_t>(i);
    }
    return -1;
}

// 0xa164e0 (ret 4): how many targets (slot 20, signed up to TargetCount) have Kind `kind`.
int32_t cAnimResourceConst::CountTargetsOfKind(uint32_t kind)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    int32_t matches = 0;
    for (int32_t i = 0; i < count; ++i) {
        if (GetTarget(i)->Kind() == kind) ++matches;
    }
    return matches;
}

// 0xa16540: how many targets (slot 20) have IsValidKind.
int32_t cAnimResourceConst::CountValidTargets()
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    int32_t matches = 0;
    for (int32_t i = 0; i < count; ++i) {
        if (GetTarget(i)->IsValidKind()) ++matches;
    }
    return matches;
}

// 0xa11140 (ret 4): whether any target (slot 20) has an IK chain matching `value` (its slot 34).
bool cAnimResourceConst::AnyTargetChainMatches(uint32_t value)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    for (int32_t i = 0; i < count; ++i) {
        if (GetTarget(i)->AnyChainMatches(value)) return true;
    }
    return false;
}

} // namespace nGZSceneDBAnim
