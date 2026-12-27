// nGZSceneDBAnim::cAnimResource's face slot bodies (lane 261120b, row AN-5b; members since lane 261122q; the rest by
// lane 261124q). In the image each follows its vtordisp thunk (`sub ecx, [ecx - 4]; jmp body`); `this` is the face
// (object + 0xcc). The adapters below are the hooks of the first lanes' bodies. RVAs are 1.18.0.187.
#include "sg/cAnimResource.h"

#include "game/vtable.h"
#include "gz/cGZPersistResource.h"
#include "gz/cIGZString.h"
#include "ifaces/cIAnimTarget.h"
#include "ifaces/cISharedChannel.h"
#include "rz/cRZString.h"
#include "sg/EventKeyText.h"

#include <cstring>
#include <emmintrin.h>
#include <xmmintrin.h>

namespace nGZSceneDBAnim {

namespace {

constexpr char kPropertySeparator = '\n';
constexpr uint32_t kFlagBits = 3; // bit 0: set without bit 1's choice; bit 1: set with it
constexpr uint32_t kSizeKB = 0x32; // slot 56's constant

// Phase's constants (the image's, shared with cAnimResourceConst::Phase).
constexpr float kOctantBias = 0.39269909f; // pi / 8 (0xdc254c)
constexpr float kFour = 4.0f;              // 0xda03e4
constexpr float kPi = 3.1415927f;          // 0xda77d8
constexpr float kHalf = 0.5f;              // 0xd9c694

// SSE single-precision steps (the original's mulss / divss / subss / addss / cvttss2si / cvtdq2ps), kept as
// intrinsics so the compiler can neither fuse nor reorder them.
float MulS(float a, float b) { return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a), _mm_set_ss(b))); }
float DivS(float a, float b) { return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a), _mm_set_ss(b))); }
float SubS(float a, float b) { return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a), _mm_set_ss(b))); }
float AddS(float a, float b) { return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a), _mm_set_ss(b))); }
int32_t TruncateS(float a) { return _mm_cvtt_ss2si(_mm_set_ss(a)); }
float FromInt(int32_t v) { return _mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(v))); }

// PruneChannels' detail channels: the channel types (cISharedChannel slot 16) and names (compared without case),
// the same lists as cAnimResourceConst's slot 13 (cAnimResourceConstStats.cpp; the image keeps a copy per function).
constexpr uint32_t kBodyChannelType = 0xfb5b3383;
constexpr uint32_t kBodyChannelType2 = 0x9b5b3506;
constexpr uint32_t kFaceChannelType = 0x69c7eb40;
constexpr uint32_t kFaceTargetKind = 7; // a target's Kind (slot 28) for the face
constexpr const char *kBodyDetailNames[] = {
    "r_longsleeve", "r_shortsleeve", "l_longsleeve", "l_shortsleeve", "r_pantsleg", "r_shorts", "l_pantsleg",
    "l_shorts",     "dress",         "ponytail",     "breathe_trans", "r_thumb0",   "r_thumb1", "r_thumb2",
    "r_index0",     "r_index1",      "r_pinky0",     "r_pinky1",      "l_thumb0",   "l_thumb1", "l_thumb2",
    "l_index0",     "l_index1",      "l_pinky0",     "l_pinky1",      "r_toe",      "l_toe",
};
constexpr const char *kFaceDetailNames[] = {
    "r_eye",     "l_eye",     "r_brow",    "l_brow",    "r_scrunch", "l_scrunch", "pinch",   "r_zcorner", "l_zcorner",
    "r_ycorner", "l_ycorner", "r_xcorner", "l_xcorner", "zt_mouth",  "zb_mouth",  "y_mouth", "x_mouth",   "r_growl",
    "l_growl",   "x_nose",    "z_nose",    "y_nose",    "r_cheekpuff", "l_cheekpuff", "t_topgrow",
};
static_assert(sizeof(kBodyDetailNames) / sizeof(kBodyDetailNames[0]) == 27, "body detail names");
static_assert(sizeof(kFaceDetailNames) / sizeof(kFaceDetailNames[0]) == 25, "face detail names");

template <size_t N> bool NamedIn(const char *name, const char *const (&list)[N])
{
    for (const char *entry : list)
        if (_stricmp(name, entry) == 0) return true;
    return false;
}

// A target's channel `index` (its slot 13).
ifaces::cISharedChannel *ChannelAt(ifaces::cIAnimTarget *target, int32_t index)
{
    return static_cast<ifaces::cISharedChannel *>(target->ChannelsAtConst(static_cast<uint32_t>(index)));
}

cIGZString *AsString(cRZString &s) { return reinterpret_cast<cIGZString *>(&s); }

} // namespace

// 0xa10410 (slot 1, ret 4): the event text set to `text` through the string's own slot 4 (FromChar); with no text, the
// string's characters set empty directly (std::string::assign of the image's empty text). The image returns what the
// call leaves in eax (the string's characters, as in the empty case); ours returns the same.
void *cAnimResource::SetEventText(const char *text)
{
    if (text) {
        mEventText.FromChar(text);
        return &mEventText;
    }
    return &mEventText.mString.assign(ts2_rva_d9b9d0);
}

// 0xa10290 (slot 2, ret 8): the event text's property `key` set to `value` (removed when null), lines split by '\n'.
void cAnimResource::SetEventProperty(const char *key, const char *value)
{
    EventKeyText::SetProperty(AsString(mEventText), key, value, kPropertySeparator);
}

// 0xa10300 (slot 5, ret 4).
void cAnimResource::SetKind(uint32_t kind) { mKind = kind; }

// 0xa10440 (slot 11, ret 4): stored as passed (movss, no conversion).
void cAnimResource::SetTurnAngle(float value) { mTurnAngle = value; }

// 0xa10330 (slot 27, ret 4): the low byte.
void cAnimResource::SetHeaderFlagBit1(uint8_t value) { mHeaderFlagBit1 = value; }

// 0xa103a0 (slot 30, ret 4).
void cAnimResource::SetPreviousLink(cIAnimResource *value) { mPreviousLink = value; }

// 0xa102c0 (slot 31, ret 8): bits 0-1 cleared (stored); then, when `on` is set, bit 1 when `second` is set, else bit 0
// (stored again). Both tests read the low byte only.
void cAnimResource::SetFlagBits(uint8_t on, uint8_t second)
{
    const uint32_t flags = mFlags & ~kFlagBits;
    mFlags = flags;
    if (on == 0) return;
    mFlags = flags | (second != 0 ? 2u : 1u);
}

// 0xa105a0 (slot 33): the name's text, through the string's slot 5 (ToChar; a tail call).
const char *cAnimResource::NameText() { return AsString(mName)->ToChar(); }

// 0xa0f4d0 (slot 35, ret 8): the event text's property `key` (through its slot 5) copied into `out`.
void cAnimResource::GetProperty(const char *key, cIGZString *out)
{
    EventKeyText::GetProperty(AsString(mEventText)->ToChar(), key, out, kPropertySeparator);
}

// 0xa0f790 (slot 52): how many targets answer true to their slot 29; the count (slot 51) asked once and compared
// signed, each target fetched by index (slot 20), all through the face's vtable each time.
int32_t cAnimResource::CountValidTargets()
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    int32_t valid = 0;
    for (int32_t i = 0; i < count; ++i)
        if (GetTarget(static_cast<uint32_t>(i))->IsValidKind()) ++valid;
    return valid;
}

// 0xa0f570 (slot 57, al): whether either flag bit is set.
bool cAnimResource::HasFlagBits0To1() { return (mFlags & kFlagBits) != 0; }

// 0xa103f0 (slot 0, ret 4): the name's characters set (std::string::assign; the image tail-calls it).
void cAnimResource::SetResourceName(const char *name) { mName.mString.assign(name); }

// The plain fields' setters and getters. The image folds each body with other classes' (shared): ours are our own.
void cAnimResource::SetWord0AsFloat(float value) { mLengthTicks = value; }
void cAnimResource::SetRecordFloat1C(float value) { mHeadingOffset = value; }
void cAnimResource::SetRate(float value) { mRate = value; }
void cAnimResource::SetPhaseFraction(float value) { mPhaseFraction = value; }
void cAnimResource::SetLength(float value) { mLength = value; }
void cAnimResource::SetRecordFloat2C(float value) { mUnidentified94 = value; }
void cAnimResource::SetTime(float value) { mTime = value; }
void cAnimResource::SetRecordFloat38(float value) { mAuthoredScale = value; }
void cAnimResource::SetRecordFloat3C(float value) { mGrowthSide = value; }
void cAnimResource::SetRecordField8Bits8To11(uint32_t value) { mRecordBits8To11 = value; }
void cAnimResource::SetHeaderFlagBit0(uint8_t value) { mHeaderFlagBit0 = value; }
void *cAnimResource::EventChannel() { return mEventChannel; }
void *cAnimResource::EventChannelConst() { return mEventChannel; }
float cAnimResource::Word0AsFloat() { return mLengthTicks; }
float cAnimResource::RecordFloat1C() { return mHeadingOffset; }
uint32_t cAnimResource::Kind() { return mKind; }
float cAnimResource::PhaseFraction() { return mPhaseFraction; }
float cAnimResource::Length() { return mLength; }
float cAnimResource::RecordFloat2C() { return mUnidentified94; }
float cAnimResource::Time() { return mTime; }
float cAnimResource::RecordFloat38() { return mAuthoredScale; }
float cAnimResource::RecordFloat3C() { return mGrowthSide; }
uint32_t cAnimResource::RecordField8Bits8To11() { return mRecordBits8To11; }
uint8_t cAnimResource::HeaderFlagBit0() { return mHeaderFlagBit0; }
void *cAnimResource::Held() { return mHeld; }
// (end-begin)/4: the count of the vector's words.
uint32_t cAnimResource::TargetCount() { return static_cast<uint32_t>(mTargets.size()); }
// The target's word at `index`, unchecked (no at(): an index past the end reads past the vector).
ifaces::cIAnimTarget *cAnimResource::GetTarget(uint32_t index)
{
    return reinterpret_cast<ifaces::cIAnimTarget *>(mTargets.data()[index].Get());
}
ifaces::cIAnimTarget *cAnimResource::GetTargetConst(uint32_t index)
{
    return reinterpret_cast<ifaces::cIAnimTarget *>(mTargets.data()[index].Get());
}

// The class's own getters (each after its thunk; the image's bodies that only this class uses).
float cAnimResource::Rate() { return mRate; }                // 0xa0f600 (slot 39)
float cAnimResource::TurnAngle() { return mTurnAngle; }       // 0xa105e0 (slot 45)
uint8_t cAnimResource::HeaderFlagBit1() { return mHeaderFlagBit1; }     // 0xa0f5e0 (slot 54)
uint32_t cAnimResource::SizeKB() { return kSizeKB; }            // 0xa10480 (slot 56)
uint8_t cAnimResource::FlagBit0() { return mFlags & 1; }        // 0xa0f5a0 (slot 58)
uint8_t cAnimResource::FlagBit1() { return (mFlags >> 1) & 1; } // 0xa0f5c0 (slot 59): al only
cIAnimResource *cAnimResource::PreviousLink() { return mPreviousLink; }            // slot 61: folded (shared_vf_a04b37, 0xa04b40)

// 0xa105c0 (slot 34): the event text's characters, through the string's slot 5 (ToChar; a tail call).
const char *cAnimResource::PropertyText() { return AsString(mEventText)->ToChar(); }

// 0xa0f270 (slot 32, ret 4): the resource key (primary slot 3, GetKey) and its last two words (instance, resource)
// into `out`.
uint32_t *cAnimResource::InstanceAndResource(uint32_t *out)
{
    const cGZPersistResourceKey key = static_cast<cGZPersistResource *>(this)->GetKey();
    out[0] = key.instance;
    out[1] = key.resource;
    return out;
}

// 0xa0f330 (slot 22, ret 8): the first target from `start` (signed, up to TargetCount) whose Kind is `kind`, fetched
// again through slot 20 for the result; null if none.
ifaces::cIAnimTarget *cAnimResource::FindTargetByKind(uint32_t kind, int32_t start)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    for (int32_t i = start; i < count; ++i) {
        if (GetTarget(i)->Kind() == kind) return GetTarget(i);
    }
    return nullptr;
}

// 0xa0f2b0 (slot 23, ret 8): the same through slot 21.
ifaces::cIAnimTarget *cAnimResource::FindTargetByKindConst(uint32_t kind, int32_t start)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    for (int32_t i = start; i < count; ++i) {
        if (GetTargetConst(i)->Kind() == kind) return GetTargetConst(i);
    }
    return nullptr;
}

// 0xa10520 (slot 24, ret 4): the first target from `start` whose IsValidKind holds, fetched again through slot 20.
ifaces::cIAnimTarget *cAnimResource::FindValidTarget(int32_t start)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    for (int32_t i = start; i < count; ++i) {
        if (GetTarget(i)->IsValidKind()) return GetTarget(i);
    }
    return nullptr;
}

// 0xa104a0 (slot 25, ret 4): the same through slot 21.
ifaces::cIAnimTarget *cAnimResource::FindValidTargetConst(int32_t start)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    for (int32_t i = start; i < count; ++i) {
        if (GetTargetConst(i)->IsValidKind()) return GetTargetConst(i);
    }
    return nullptr;
}

// 0xa0f510 (slot 49, ret 4): the index of `target` among the vector's words (unsigned, up to TargetCount), or -1.
int32_t cAnimResource::TargetIndex(const void *target)
{
    const uint32_t count = TargetCount();
    if (count == 0) return -1;
    const TargetRef *const refs = mTargets.data();
    for (uint32_t i = 0; i < count; ++i) {
        if (refs[i].Get() == target) return static_cast<int32_t>(i);
    }
    return -1;
}

// 0xa0f720 (slot 50, ret 4): how many targets (slot 20, signed up to TargetCount) have Kind `kind`.
int32_t cAnimResource::CountTargetsOfKind(uint32_t kind)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    int32_t matches = 0;
    for (int32_t i = 0; i < count; ++i) {
        if (GetTarget(i)->Kind() == kind) ++matches;
    }
    return matches;
}

// 0xa0f3d0 (slot 55, ret 4): whether any target (slot 20) has an IK chain matching `value` (its slot 34).
bool cAnimResource::AnyTargetChainMatches(uint32_t value)
{
    const int32_t count = static_cast<int32_t>(TargetCount());
    for (int32_t i = 0; i < count; ++i) {
        if (GetTarget(i)->AnyChainMatches(value)) return true;
    }
    return false;
}

// 0xa0f610 (slot 43, ret 4): +0x8c (v), or frac(v + 0.5) when the flag differs from `flag`. The flag holds when the
// octant k = trunc(pi/8 - TurnAngle * 4 / pi) & 7 is 2 or 3 with v (re-read after TurnAngle) exactly 0, or 1
// or 2 with v exactly 0.5 (ordered compares: a NaN v never holds). cAnimResourceConst::Phase's rule over this class's
// field.
float cAnimResource::Phase(uint8_t flag)
{
    const float value = mPhaseFraction;
    const float angle = TurnAngle();
    const int32_t octant = TruncateS(SubS(kOctantBias, DivS(MulS(angle, kFour), kPi))) & 7;
    const float reread = mPhaseFraction;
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

// 0xa0fc10 (slot 28): once, while the +0xbc flag is set, every target's detail channels removed (the names
// cAnimResourceConst's slot 13 knows): a valid target's (slot 29) body channels (either body type; the type asked
// again for the second), a face target's (Kind 7) face channels, each target's channels walked from the last (signed)
// so a removal (the target's slot 11) leaves the rest in place. Then the flag cleared.
void cAnimResource::PruneChannels()
{
    if (!mPrunePending) return;
    const int32_t count = static_cast<int32_t>(TargetCount());
    for (int32_t i = 0; i < count; ++i) {
        ifaces::cIAnimTarget *const target = GetTargetConst(i);
        if (target->IsValidKind()) {
            for (int32_t j = static_cast<int32_t>(target->ChannelsCount()) - 1; j >= 0; --j) {
                ifaces::cISharedChannel *const channel = ChannelAt(target, j);
                if (channel->ChannelTypeId() != kBodyChannelType && channel->ChannelTypeId() != kBodyChannelType2)
                    continue;
                if (NamedIn(channel->GetName(), kBodyDetailNames)) target->RemoveChannel(j);
            }
        } else if (target->Kind() == kFaceTargetKind) {
            for (int32_t j = static_cast<int32_t>(target->ChannelsCount()) - 1; j >= 0; --j) {
                ifaces::cISharedChannel *const channel = ChannelAt(target, j);
                if (channel->ChannelTypeId() != kFaceChannelType) continue;
                if (NamedIn(channel->GetName(), kFaceDetailNames)) target->RemoveChannel(j);
            }
        }
    }
    mPrunePending = 0;
}

// ---- the adapters (the face's bodies, this = object + 0xcc) ----

namespace {
// The face is a virtual base (no static_cast down from it): its static distance.
cAnimResource *FromFace(void *face)
{
    return reinterpret_cast<cAnimResource *>(static_cast<uint8_t *>(face) - cAnimResource::kFaceOffset);
}
} // namespace

#define AR_FACE_ADAPTER(Ret, Name, Params, Args)                                                                       \
    Ret __fastcall cAnimResourceAdapters::Name(void *face, void * Params)                                              \
    {                                                                                                                  \
        __assume(face != nullptr); /* a slot's this is never null: no null test in the round trip */                   \
        [[msvc::forceinline_calls]] return FromFace(face)->cAnimResource::Name Args;                                   \
    }
#define AR_COMMA ,
AR_FACE_ADAPTER(void *, SetEventText, AR_COMMA const char *text, (text))
AR_FACE_ADAPTER(void, SetEventProperty, AR_COMMA const char *key AR_COMMA const char *value, (key, value))
AR_FACE_ADAPTER(void, SetKind, AR_COMMA uint32_t kind, (kind))
AR_FACE_ADAPTER(void, SetTurnAngle, AR_COMMA float value, (value))
AR_FACE_ADAPTER(void, SetHeaderFlagBit1, AR_COMMA uint8_t value, (value))
AR_FACE_ADAPTER(void, SetPreviousLink, AR_COMMA cIAnimResource *value, (value))
AR_FACE_ADAPTER(void, SetFlagBits, AR_COMMA uint8_t on AR_COMMA uint8_t second, (on, second))
AR_FACE_ADAPTER(const char *, NameText, , ())
AR_FACE_ADAPTER(void, GetProperty, AR_COMMA const char *key AR_COMMA cIGZString *out, (key, out))
AR_FACE_ADAPTER(int32_t, CountValidTargets, , ())
AR_FACE_ADAPTER(bool, HasFlagBits0To1, , ())
#undef AR_COMMA
#undef AR_FACE_ADAPTER

} // namespace nGZSceneDBAnim
