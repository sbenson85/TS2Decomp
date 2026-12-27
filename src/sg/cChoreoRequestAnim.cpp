#include "sg/cChoreoRequestAnim.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "sg/cAnimResourceConst.h" // cIAnimResource

#include <cmath>
#include <cstdint>

// The compiler's constructor is the hook target for 0x9d7600 (it takes the most-derived flag, as the image's does).
#pragma comment(linker, "/alternatename:_AN_cChoreoRequestAnim_Constructor=??0cChoreoRequestAnim@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {
constexpr uint32_t kMagic = 0xc9de69b6, kVersion = 2; // version 2 added the phase
constexpr float kProgressSlack = 1e-6f;
constexpr nGZCompGeom::RigidTransform3 kNoTransform = {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};

// The progress at which a request counts as at its end (as the base's).
float EndThreshold(float progressEnd) { return static_cast<float>(double(progressEnd) - double(kProgressSlack)); }

// An animation's length: its resource's first word (the request's Animation() is a cIAnimResource face).
float Length(void *animation) { return static_cast<cIAnimResource *>(animation)->Word0AsFloat(); }

// A loop count as the image widens it: unsigned, through double.
float LoopsAsFloat(int32_t loops) { return static_cast<float>(double(static_cast<uint32_t>(loops))); }

// The part of the progress left to play, subtracted at the x87's precision and stored once.
float ProgressLeft(cIChoreoRequest *request)
{
    const float end = request->ProgressEnd();
    return static_cast<float>(double(end) - double(request->Progress()));
}
} // namespace

// 0x9d83c0.
void *cChoreoRequestAnim::Create()
{
    cChoreoRequestAnim *const object = new cChoreoRequestAnim;
    return static_cast<cIGZUnknown *>(object);
}

// 0x9d7600.
cChoreoRequestAnim::cChoreoRequestAnim() {}

// 0x9d7750.
cChoreoRequestAnim::~cChoreoRequestAnim()
{
    while (cChoreoRequestAnim::TargetCount()) cChoreoRequestAnim::RemoveTarget(0);
    mLocoRequest = 0;
}

// 0x9d84f0.
bool cChoreoRequestAnim::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cIChoreoRequestAnim::kIid) return cChoreoRequest::QueryInterface(riid, ppv);
    *ppv = static_cast<cIChoreoRequestAnim *>(this);
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0x9d8450. The version is read into the stream argument's own slot, so a version the stream fails to give compares
// as the pointer (above 1) and the phase is read; ours starts above 1 for the same result.
bool cChoreoRequestAnim::Read(ifaces::cIGZIStream *stream)
{
    uint32_t magic = 0, version = kVersion;
    stream->GetUint32(&magic);
    stream->GetUint32(&version);
    const bool read = cChoreoRequest::Read(stream);
    if (version > 1) stream->GetFloat32(&mPhase);
    return read;
}

// 0x9d8bf0.
bool cChoreoRequestAnim::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kMagic);
    stream->SetUint32(kVersion);
    const bool written = cChoreoRequest::Write(stream);
    stream->SetFloat32(mPhase);
    return written;
}

// 0x9d7980. Once a tick: unless the time is held, the clip's time and progress move on (following the source when there
// is one), then the weight follows the blend; the base does the rest every call.
void cChoreoRequestAnim::Update(int32_t now)
{
    if (CurrentTick() != now) {
        const int32_t elapsed = now - StartTick();
        if (!mHoldTime) {
            const float length = Animation() ? Length(Animation()) : 0.0f;
            if (Source()) {
                // Follow the source: its progress, moved on by the phase and wrapped into 0..1, and its clip's speed
                // scaled to this clip's length.
                static_cast<cIChoreoRequest *>(Source())->Update(now);
                float progress = static_cast<cIChoreoRequest *>(Source())->Progress();
                if (!(mPhase == 0.0f)) {
                    progress = mPhase + progress;
                    while (0.0f > progress) progress += 1.0f;
                    while (progress > 1.0f) progress -= 1.0f;
                }
                if (static_cast<cIChoreoRequest *>(Source())->Animation()) {
                    if (Length(static_cast<cIChoreoRequest *>(Source())->Animation()) > 0.0f) {
                        cIChoreoRequest *const source = static_cast<cIChoreoRequest *>(Source());
                        void *const sourceAnimation = static_cast<cIChoreoRequest *>(Source())->Animation();
                        const float scaled = source->Rate() * length;
                        SetRate(scaled / Length(sourceAnimation));
                    }
                }
                SetAnimTime((0.0f > Rate() ? 1.0f - progress : progress) * length);
                SetProgress(progress);
            } else if (!(float(elapsed) < 0.0f)) {
                const int32_t from = HasStarted() ? CurrentTick() : StartTick();
                if (!(0.0f < length)) {
                    // No clip length: only the loops count down with the time, and the progress is at its end.
                    if (LoopCount() != -1) {
                        const float speed = 0.0f > Rate() ? -Rate() : Rate();
                        const float left = LoopsAsFloat(LoopCount()) - float(now - from) * speed;
                        SetLoopCount(static_cast<int32_t>(static_cast<int64_t>(1.0f > left ? 1.0f : left)));
                    }
                    SetProgress(1.0f);
                } else {
                    bool ranOut = false;
                    const float step = Rate() * float(now - from);
                    SetAnimTime(AnimTime() + step);
                    if (Repeats()) {
                        // ORIGINAL-BUG: a time so large that adding or taking away the length leaves it unchanged
                        // never wraps: the loop never ends.
                        int32_t left = LoopCount();
                        while (0.0f > AnimTime()) {
                            SetAnimTime(AnimTime() + length);
                            --left;
                        }
                        while (AnimTime() > length) {
                            SetAnimTime(AnimTime() - length);
                            --left;
                        }
                        if (LoopCount() != -1) {
                            SetLoopCount(left < 1 ? 1 : left);
                            ranOut = left < 1;
                        }
                    }
                    float progress = 1.0f;
                    if (0.0f > Rate()) {
                        if (AnimTime() > 0.0f)
                            progress = static_cast<float>((double(length) - double(AnimTime())) / double(length));
                    } else if (length > AnimTime()) {
                        progress = AnimTime() / length;
                    }
                    if (!Repeats() && (progress >= EndThreshold(ProgressEnd()) || ranOut)) {
                        progress = ProgressEnd();
                        SetAnimTime((0.0f > Rate() ? 1.0f - progress : progress) * length);
                    }
                    SetProgress(progress);
                }
            }
        }
        if (Blend()) SetWeight(Blend()->Evaluate(float(elapsed)));
    }
    cChoreoRequest::Update(now);
}

// shared_vf_2bc28f.
uint32_t cChoreoRequestAnim::Kind() { return kKind; }

// 0x9d8290. The tick the request will end at: its end tick once it has one, else now plus what DurationTicks says is
// left (its start when there is no clip); never when it cannot end (no rate, not started, or looping for ever).
int32_t cChoreoRequestAnim::EndTickEstimate(bool forever)
{
    if (EndTick() != kNoEnd) return EndTick();
    if (Rate() == 0.0f) return kNoEnd;
    if (CurrentTick() == kNoTick) return kNoEnd;
    if (!forever && LoopCount() == -1) return kNoEnd;
    if (!Animation()) return StartTick();
    const int32_t left = DurationTicks(forever);
    return left + CurrentTick();
}

// 0x9d8550. The ticks to play `time` (clip time) of what is left, capped at what is left when the loops are counted,
// plus the ticks until the start; 0 when the request has ended, never when it cannot move.
int32_t cChoreoRequestAnim::TicksToTime(float time)
{
    if (0.0f >= time) return 0;
    if (EndTick() != kNoEnd) return 0;
    const float rate = Rate();
    if (rate == 0.0f) return kNoEnd;
    if (CurrentTick() == kNoTick) return kNoEnd;
    const int32_t current = CurrentTick();
    const int32_t start = StartTick();
    const float ahead = float(start - current);
    const float lead = 0.0f > ahead ? 0.0f : ahead;
    if (!Animation()) return static_cast<int32_t>(lead + 0.5f);
    const float rest = ProgressLeft(this);
    float left = (LoopsAsFloat(LoopCount()) + rest) - 1.0f;
    if (0.0f > left) return 0;
    const float length = Length(Animation());
    if (length > 0.0f) left = length * left;
    const float played = LoopCount() != -1 ? (left < time ? left : time) : time;
    return static_cast<int32_t>((played / std::fabs(rate) + lead) + 0.5f);
}

// 0x9d87d0. The ticks still to play: the progress left (all the loops left unless `forever`) at the rate, plus the
// ticks since the start when the current tick is behind it; 0 once ended, never when it cannot move.
int32_t cChoreoRequestAnim::DurationTicks(bool forever)
{
    if (EndTick() != kNoEnd) return 0;
    const float rate = Rate();
    if (rate == 0.0f) return kNoEnd;
    if (CurrentTick() == kNoTick) return kNoEnd;
    if (!forever && LoopCount() == -1) return kNoEnd;
    const int32_t current = CurrentTick();
    const int32_t start = StartTick();
    const float behind = float(current - start);
    const float lead = 0.0f > behind ? -behind : 0.0f;
    if (!Animation()) return static_cast<int32_t>(lead + 0.5f);
    const float length = Length(Animation());
    const float end = LoopCount() == 1 ? ProgressEnd() : 1.0f;
    const float speed = std::fabs(rate);
    if (forever) {
        const float span = ((end - Progress()) / speed) * length;
        if (span > 0.0f) return static_cast<int32_t>(span + lead + 0.5f);
    } else {
        float span;
        if (length == 0.0f) {
            span = LoopsAsFloat(LoopCount() - 1);
        } else {
            const float rest = ProgressLeft(this);
            span = ((LoopsAsFloat(LoopCount()) + rest) - 1.0f) * length;
        }
        if (span > 0.0f) return static_cast<int32_t>(span / speed + lead + 0.5f);
    }
    return static_cast<int32_t>(lead + 0.5f);
}

// 0x9d7840.
void cChoreoRequestAnim::AddTarget(cIGZUnknown *object, const nGZCompGeom::RigidTransform3 *transform)
{
    {
        const fx::CountedRef<cIGZUnknown> held(object); // let go before the transform goes in
        mTargets.push_back(held);
    }
    mTargetTransforms.push_back(transform ? *transform : kNoTransform);
}

// 0x9d8b10. Not bounds-checked: `index` must be below TargetCount().
void cChoreoRequestAnim::RemoveTarget(int32_t index)
{
    mTargets.erase(mTargets.begin() + index);
    mTargetTransforms.erase(mTargetTransforms.begin() + index);
}

void cChoreoRequestAnim::SetLocoRequest(uint32_t value) { mLocoRequest = value; }
// 0x9d8c40.
void cChoreoRequestAnim::SetHoldTime(bool value) { mHoldTime = value; }
void cChoreoRequestAnim::SetPhase(float phase) { mPhase = phase; }
// 0x9d84d0.
cIGZUnknown *cChoreoRequestAnim::Target(int32_t index) { return mTargets.data()[index].Get(); }
// 0x9d84b0.
const nGZCompGeom::RigidTransform3 *cChoreoRequestAnim::TargetTransform(int32_t index)
{
    return mTargetTransforms.data() + index;
}
// 0x9d84a0.
int32_t cChoreoRequestAnim::TargetCount() { return static_cast<int32_t>(mTargets.size()); }
uint32_t cChoreoRequestAnim::LocoRequest() { return mLocoRequest; }
bool cChoreoRequestAnim::HoldTime() { return mHoldTime; }
float cChoreoRequestAnim::Phase() { return mPhase; }

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cChoreoRequestAnim *FromUnknown(void *unknown)
{
    return reinterpret_cast<cChoreoRequestAnim *>(Bytes(unknown) - cChoreoRequestAnim::kUnknown);
}
cChoreoRequestAnim *FromFace(void *face)
{
    return reinterpret_cast<cChoreoRequestAnim *>(Bytes(face) - cChoreoRequestAnim::kFace);
}
cChoreoRequestAnim *FromAnimFace(void *anim)
{
    return reinterpret_cast<cChoreoRequestAnim *>(Bytes(anim) - cChoreoRequestAnim::kAnimFace);
}
} // namespace

void __fastcall cChoreoRequestAnimAdapters::Destruct(cChoreoRequestAnim *self, void *)
{
    [[msvc::forceinline_calls]] self->cChoreoRequestAnim::~cChoreoRequestAnim();
}
// 0x9d7810.
cChoreoRequestAnim *__fastcall cChoreoRequestAnimAdapters::DeletingDestructor(cChoreoRequestAnim *self, void *,
                                                                              uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChoreoRequestAnim::~cChoreoRequestAnim();
    if (flags & 1) ::operator delete(self, cChoreoRequestAnim::kSize);
    return self;
}
bool __fastcall cChoreoRequestAnimAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoRequestAnim::QueryInterface(riid, ppv);
}
bool __fastcall cChoreoRequestAnimAdapters::Read(void *face, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestAnim::Read(stream);
}
bool __fastcall cChoreoRequestAnimAdapters::Write(void *face, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestAnim::Write(stream);
}
void __fastcall cChoreoRequestAnimAdapters::Update(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequestAnim::Update(now);
}
int32_t __fastcall cChoreoRequestAnimAdapters::EndTickEstimate(void *face, void *, bool forever)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestAnim::EndTickEstimate(forever);
}
int32_t __fastcall cChoreoRequestAnimAdapters::TicksToTime(void *face, void *, float time)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestAnim::TicksToTime(time);
}
int32_t __fastcall cChoreoRequestAnimAdapters::DurationTicks(void *face, void *, bool forever)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestAnim::DurationTicks(forever);
}
void __fastcall cChoreoRequestAnimAdapters::AddTarget(void *anim, void *, cIGZUnknown *object,
                                                      const nGZCompGeom::RigidTransform3 *t)
{
    [[msvc::forceinline_calls]] FromAnimFace(anim)->cChoreoRequestAnim::AddTarget(object, t);
}
void __fastcall cChoreoRequestAnimAdapters::RemoveTarget(void *anim, void *, int32_t index)
{
    [[msvc::forceinline_calls]] FromAnimFace(anim)->cChoreoRequestAnim::RemoveTarget(index);
}
void __fastcall cChoreoRequestAnimAdapters::SetHoldTime(void *anim, void *, bool value)
{
    [[msvc::forceinline_calls]] FromAnimFace(anim)->cChoreoRequestAnim::SetHoldTime(value);
}
cIGZUnknown *__fastcall cChoreoRequestAnimAdapters::Target(void *anim, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return FromAnimFace(anim)->cChoreoRequestAnim::Target(index);
}
const nGZCompGeom::RigidTransform3 *__fastcall cChoreoRequestAnimAdapters::TargetTransform(void *anim, void *,
                                                                                          int32_t index)
{
    [[msvc::forceinline_calls]] return FromAnimFace(anim)->cChoreoRequestAnim::TargetTransform(index);
}
int32_t __fastcall cChoreoRequestAnimAdapters::TargetCount(void *anim, void *)
{
    [[msvc::forceinline_calls]] return FromAnimFace(anim)->cChoreoRequestAnim::TargetCount();
}

} // namespace nGZSceneDBAnim
