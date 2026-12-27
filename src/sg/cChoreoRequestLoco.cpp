#include "sg/cIChoreoQueue.h"
#include "sg/cChoreoRequestLoco.h"

#include "game/vtable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIPath.h"
#include "sg/cActiveAnim.h"     // cIActiveAnim
#include "sg/cActiveAnimLoco.h" // cIActiveAnimLoco
#include "sg/cChoreoHandler.h"  // cIChoreoHandler, ChoreoFace

#include <cmath>
#include <cstdint>

// The compiler's constructor is the hook target for 0xa1ff20 (it takes the most-derived flag, as the image's does).
#pragma comment(linker, "/alternatename:_AN_cChoreoRequestLoco_Constructor=??0cChoreoRequestLoco@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {
constexpr uint32_t kVersion = 1;
constexpr uint32_t kHandlerLocoIid = 0xdc152dbf; // the node's locomotion handler (cIChoreoHandlerLoco::kIid)
constexpr uint32_t kLocoAnimIid = 0x3c15313a; // cIActiveAnimLoco (cActiveAnimLoco::kIid)
constexpr float kProgressSlack = 1e-6f, kWeightGone = 0.001f;
constexpr float kRoundHalf = 0.5f;
constexpr float kTicksSlack = 0.01f;   // TicksToTime's room past the end of the last loop
constexpr float kWrapSlack = 1e-4f;    // how close to a path's end counts as at it
constexpr float kTurnSampleStep = 0.3f, kTurnSamples = 9.0f;
constexpr float kMinusPi = -3.1415927f, kTwoPi = 6.2831855f;
constexpr float kHeadingWrapHigh = 2.984513f; // the wrap's upper bound (0.95 pi, as the image has it)

// The progress at which a request counts as at its end (as the base's: in double, rounded once).
float EndThreshold(float progressEnd) { return static_cast<float>(double(progressEnd) - double(kProgressSlack)); }

ifaces::cIPath *AsPath(void *face) { return static_cast<ifaces::cIPath *>(face); }

// The node's locomotion handler's animation for this request, if it is a locomotion animation (counted into *out).
// The node and the handler it finds are counted for the lookup and released after.
template <class Fn> void WithLocoAnimation(void *node, void *request, Fn &&fn)
{
    if (node) AsChoreoFace(node)->AddRef();
    void *found = nullptr;
    if (node && static_cast<cIChoreoQueue *>(node)->FindHandler(kHandlerLocoIid, &found, 0)) {
        cIChoreoHandler *const handler = static_cast<cIChoreoHandler *>(AsChoreoFace(found)->Base(2));
        if (cIActiveAnim *const anim = handler->FindByOwner(request)) {
            cIActiveAnimLoco *loco = nullptr;
            if (static_cast<cIGZUnknown *>(anim)->QueryInterface(kLocoAnimIid, reinterpret_cast<void **>(&loco)))
                fn(loco);
            if (loco) static_cast<cIGZUnknown *>(loco)->Release();
        }
    }
    if (found) AsChoreoFace(found)->Release();
    if (node) AsChoreoFace(node)->Release();
}
} // namespace

// 0xa21150.
void *cChoreoRequestLoco::Create()
{
    cChoreoRequestLoco *const object = new cChoreoRequestLoco;
    return static_cast<cIGZUnknown *>(object);
}

// 0xa1ff20.
cChoreoRequestLoco::cChoreoRequestLoco() {}

// 0xa20140.
cChoreoRequestLoco::~cChoreoRequestLoco()
{
    mObjectCC.Reset();
    this->cChoreoRequestLoco::SetDisplayNode(nullptr);
    mSpeedBlend.Reset();
    mPath.Reset();
}

// 0xa216d0.
bool cChoreoRequestLoco::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cIChoreoRequestLoco::kIid) return cChoreoRequest::QueryInterface(riid, ppv);
    *ppv = static_cast<cIChoreoRequestLoco *>(this);
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0xa214e0. The magic and version are read and dropped (one scratch word each); the rest is the base's.
bool cChoreoRequestLoco::Read(ifaces::cIGZIStream *stream)
{
    uint32_t magic = 0, version = 0;
    stream->GetUint32(&magic);
    stream->GetUint32(&version);
    return cChoreoRequest::Read(stream);
}

// 0xa22010.
bool cChoreoRequestLoco::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kClassId);
    stream->SetUint32(kVersion);
    return cChoreoRequest::Write(stream);
}

// 0xa20330. On a new tick: the time (distance along the path) moves on by the speed (or the speed blend's integral)
// times the rate, wrapping round the path when it repeats, and the progress follows; a request with a source takes the
// source's progress, speed and rate instead. Then the weight from the blend, the heading and the point on the path,
// and the base's update.
void cChoreoRequestLoco::Update(int32_t now)
{
    if (CurrentTick() != now) {
        const uint32_t state = LocoState();
        // ORIGINAL-BUG: no null check: an update with no path reads through a null pointer.
        const float length = static_cast<float>(AsPath(mPath.Get())->Length());
        const int32_t elapsed = now - StartTick();
        if (Source()) {
            cIChoreoRequest *const source = static_cast<cIChoreoRequest *>(Source());
            source->Update(now);
            const float progress = static_cast<cIChoreoRequest *>(Source())->Progress();
            cIChoreoRequestLoco *other = nullptr;
            if (AsChoreoFace(Source())->Unknown()->QueryInterface(cIChoreoRequestLoco::kIid,
                                                                    reinterpret_cast<void **>(&other))) {
                SetSpeed(other->Speed());
                if (state != kTurnInPlace) {
                    void *const path = other->Path();
                    const float scaled = static_cast<cIChoreoRequest *>(other)->Rate() * length;
                    // ORIGINAL-BUG: a source path of length 0 divides by zero (an infinite or NaN rate).
                    SetRate(static_cast<float>(scaled / AsPath(path)->Length()));
                }
            }
            SetAnimTime((0.0f > Rate() ? 1.0f - progress : progress) * length);
            SetProgress(progress);
            if (other) static_cast<cIGZUnknown *>(other)->Release();
        } else if (float(elapsed) >= 0.0f) {
            const int32_t from = HasStarted() ? CurrentTick() : StartTick();
            const float rate = Rate();
            float distance;
            if (SpeedBlend()) {
                distance = SpeedBlend()->Integral(float(from - StartTick()), float(elapsed)) * rate;
                SetSpeed(SpeedBlend()->Evaluate(float(elapsed)));
            } else {
                distance = float(now - from) * mAbsSpeed * rate;
            }
            if (state == kTurnInPlace) {
                SetProgress(0.0f);
            } else {
                bool lastLoopDone = false;
                SetAnimTime(AnimTime() + distance);
                if (Repeats()) {
                    int32_t count = LoopCount();
                    // ORIGINAL-BUG: with no length (0 or less) a time out of range never wraps: the loops never end.
                    while (0.0f > AnimTime()) {
                        SetAnimTime(AnimTime() + length);
                        --count;
                    }
                    while (AnimTime() > length) {
                        SetAnimTime(AnimTime() - length);
                        --count;
                    }
                    if (LoopCount() != -1) {
                        SetLoopCount(count < 1 ? 1 : count);
                        lastLoopDone = count < 1;
                    }
                }
                float progress = 1.0f;
                if (0.0f > Rate()) {
                    if (AnimTime() > kWrapSlack)
                        progress = static_cast<float>((double(length) - double(AnimTime())) / double(length));
                } else if (length - kWrapSlack > AnimTime()) {
                    progress = AnimTime() / length;
                }
                if (Repeats()) {
                    SetProgress(progress);
                } else if (progress >= EndThreshold(ProgressEnd()) || lastLoopDone) {
                    const float end = ProgressEnd();
                    SetAnimTime((0.0f > Rate() ? 1.0f - end : end) * length);
                    SetProgress(end);
                } else {
                    SetProgress(progress);
                }
            }
        }
        if (Blend()) SetWeight(Blend()->Evaluate(float(elapsed)));

        mHeading = mStartHeading;
        if (length > 0.0f) {
            if (mLocoState != 2 && mLocoState != 3) mHeading = AsPath(mPath.Get())->StrategyHeading(AnimTime());
            mFinalHeading = (!Repeats() && Progress() >= EndThreshold(ProgressEnd())) ? mEndHeading : mHeading;
        } else {
            // No path to follow: the heading turns from the start heading to the end one (the short way) over the
            // time to the end.
            const int32_t end = EndTickEstimate(false);
            if (end != kNoEnd) {
                float turn = mEndHeading - mStartHeading;
                // ORIGINAL-BUG: an infinite or NaN turn never wraps into range: the loops never end (or pass NaN).
                while (kMinusPi > turn) turn += kTwoPi;
                while (turn > kHeadingWrapHigh) turn -= kTwoPi;
                const float share = float(elapsed) / float(end - StartTick());
                const float clamped = 0.0f > share ? 0.0f : (1.0f < share ? 1.0f : share);
                mHeading = clamped * turn + mStartHeading;
            }
            mFinalHeading = mHeading;
        }

        nGZCompGeom::Vec3 point;
        AsPath(mPath.Get())->StrategyPosition(&point.x, AnimTime());
        AttachTransform()->TransformPoint(&point);
        mPosition[0] = point.x;
        mPosition[1] = point.y;
        mPosition[2] = point.z;
    }
    cChoreoRequest::Update(now);
}

// 0xa21520. The base's, then the node's locomotion animation for this request clears its cycles and slots.
void cChoreoRequestLoco::Cancel()
{
    cChoreoRequest::Cancel();
    WithLocoAnimation(Node(), static_cast<cIChoreoRequest *>(this), [](cIActiveAnimLoco *anim) { anim->Clear(); });
}

// 0xa221e0: never set.
void cChoreoRequestLoco::SetMirrored(bool) { cChoreoRequest::SetMirrored(false); }

uint32_t cChoreoRequestLoco::Kind() { return kKind; }

// 0xa20fa0. The end tick once there is one; else, when the walk moves at all, now plus what is left (a turn in place's
// own length); never for an endless walk unless asked for `forever`.
int32_t cChoreoRequestLoco::EndTickEstimate(bool forever)
{
    if (EndTick() != kNoEnd) return EndTick();
    if (Rate() != 0.0f && (SpeedBlend() || mSpeed != 0.0f) && CurrentTick() != kNoTick) {
        if (!forever && LoopCount() == -1) return kNoEnd;
        if (LocoState() != kTurnInPlace) {
            int32_t left = DurationTicks(forever);
            if (left != kNoEnd) left += CurrentTick();
            return left;
        }
        if (mTurnTicks != kNoEnd) return CurrentTick() + mTurnTicks;
    }
    return kNoEnd;
}

// 0xa21750. The ticks until the walk has gone `distance` further along its path (no more than to the end of its last
// loop, and a little past), at its speed or along its speed blend; rounded.
int32_t cChoreoRequestLoco::TicksToTime(float distance)
{
    if (0.0f >= distance) return 0;
    if (EndTick() != kNoEnd) return 0;
    const float rate = fabsf(Rate());
    if (rate == 0.0f) return kNoEnd;
    if (!SpeedBlend() && mAbsSpeed == 0.0f) return kNoEnd;
    if (CurrentTick() == kNoTick) return kNoEnd;
    const float since = float(CurrentTick() - StartTick());
    const float done = 0.0f > since ? 0.0f : since;
    const float ahead = 0.0f > since ? -since : 0.0f;
    if (LocoState() == kTurnInPlace) return DurationTicks(false);
    if (!Path() || !(distance > 0.0f)) return static_cast<int32_t>(ahead + kRoundHalf);
    float left = ProgressEnd() - Progress();
    left = float(static_cast<uint32_t>(LoopCount())) + left - 1.0f;
    if (0.0f > left) return 0;
    const float length = static_cast<float>(AsPath(Path())->Length());
    if (length > 0.0f) left *= length;
    if (LoopCount() != -1) distance = left + kTicksSlack < distance ? left + kTicksSlack : distance;
    if (SpeedBlend()) {
        float at = 0.0f;
        if (SpeedBlend()->Solve(done, distance / rate, &at))
            return static_cast<int32_t>(((at - done) + ahead) + kRoundHalf);
        return static_cast<int32_t>((float(SpeedBlend()->Length() - done) + ahead) + kRoundHalf);
    }
    return static_cast<int32_t>((distance / (rate * mAbsSpeed) + ahead) + kRoundHalf);
}

// 0xa21b60. The ticks left to the end of the walk (to the end progress of its last loop; `forever` only to the end of
// this one), at its speed or along its speed blend; a turn in place's own length.
int32_t cChoreoRequestLoco::DurationTicks(bool forever)
{
    if (EndTick() != kNoEnd) return 0;
    const float rate = fabsf(Rate());
    if (rate == 0.0f) return kNoEnd;
    if (!SpeedBlend() && mAbsSpeed == 0.0f) return kNoEnd;
    if (CurrentTick() == kNoTick) return kNoEnd;
    if (!forever && LoopCount() == -1) return kNoEnd;
    const float since = float(CurrentTick() - StartTick());
    const float done = 0.0f > since ? 0.0f : since;
    const float ahead = 0.0f > since ? -since : 0.0f;
    if (LocoState() == kTurnInPlace) return mTurnTicks;
    float end = LoopCount() == 1 ? ProgressEnd() : 1.0f;
    if (Progress() > end) end = Progress();
    if (SpeedBlend()) {
        const float blendLeft = SpeedBlend()->Length() - done;
        if (forever) {
            ifaces::cIPath *const path = AsPath(mPath.Get());
            const float share = end - Progress();
            const float amount = static_cast<float>(double(path->Length()) * double(share) / double(rate));
            float at = 0.0f;
            if (SpeedBlend()->Solve(done, amount, &at)) return static_cast<int32_t>(((at - done) + ahead) + kRoundHalf);
        }
        return static_cast<int32_t>((blendLeft + ahead) + kRoundHalf);
    }
    if (forever) {
        ifaces::cIPath *const path = AsPath(mPath.Get());
        const float share = end - Progress();
        const float along = static_cast<float>(path->Length() * share);
        return static_cast<int32_t>((along / (rate * mAbsSpeed) + ahead) + kRoundHalf);
    }
    const float endProgress = ProgressEnd();
    const float length = static_cast<float>(AsPath(mPath.Get())->Length());
    const float share = endProgress - Progress();
    const int32_t loops = LoopCount();
    const float left = ((float(static_cast<uint32_t>(loops)) + share - 1.0f) / (rate * mAbsSpeed)) * length;
    if (left > 0.0f) return static_cast<int32_t>((left + ahead) + kRoundHalf);
    return static_cast<int32_t>(ahead + kRoundHalf);
}

// 0xa21220. Done once the state says so; else the end mode decides (a turn in place by its start phase and weight),
// and a request that has just become done takes the current tick as its end.
bool cChoreoRequestLoco::IsDone()
{
    if (State() == kDone) return true;
    if (!Repeats()) {
        float progress = Progress();
        float weight = Weight();
        if (LocoState() == kTurnInPlace) {
            progress = StartPhase();
            weight = StartWeight();
        }
        switch (EndMode()) {
        case 2:
            SetStateWord(kDone);
            break;
        case 3:
            if (progress >= EndThreshold(ProgressEnd())) SetStateWord(kDone);
            break;
        case 4:
            if (HasStarted() && kWeightGone >= weight) SetStateWord(kDone);
            break;
        case 5:
            if (kWeightGone >= weight && progress >= EndThreshold(ProgressEnd())) SetStateWord(kDone);
            break;
        default:
            break;
        }
    }
    if (EndTick() == kNoEnd && State() == kDone && CurrentTick() != kNoTick) SetEndTickWord(CurrentTick());
    return State() == kDone;
}

void cChoreoRequestLoco::SetPath(void *path) { mPath.Assign(AsChoreoFace(path)); }
// 0xa22260.
void cChoreoRequestLoco::SetStartHeading(float heading) { mStartHeading = heading; }
void cChoreoRequestLoco::SetEndHeading(float heading) { mEndHeading = heading; }
void cChoreoRequestLoco::SetTurn(float turn) { mTurn = turn; }
void cChoreoRequestLoco::SetLocoState(uint32_t state) { mLocoState = state; }
// 0xa222e0.
void cChoreoRequestLoco::SetDurationMs(float ms) { SetSpeed(ms * 0.001f); }
// 0xa22320.
void cChoreoRequestLoco::SetSpeed(float speed)
{
    mSpeed = speed;
    // Negated only below 0: -0 stays -0 (a fabs would clear its sign).
    float size = speed;
    if (0.0f > speed) size = -speed;
    mAbsSpeed = size;
}
// 0xa22290.
void cChoreoRequestLoco::SetSpeedBlend(cIBlendFunction2 *blend) { mSpeedBlend.Assign(blend); }
// 0xa220a0.
void cChoreoRequestLoco::SetStartKey(float key) { mStartKey = key; }
void cChoreoRequestLoco::SetStartPhase(float phase) { mStartPhase = phase; }
void cChoreoRequestLoco::SetEndKey(float key) { mEndKey = key; }
void cChoreoRequestLoco::SetStartWeight(float weight) { mStartWeight = weight; }
// 0xa22080.
void cChoreoRequestLoco::SetTurnTicks(int32_t ticks) { mTurnTicks = ticks; }
void cChoreoRequestLoco::SetEndPhase(float phase) { mEndPhase = phase; }
// 0xa221b0: unchecked.
void cChoreoRequestLoco::SetSlotWeight(int32_t index, float weight) { mSlotWeights[index] = weight; }
// 0xa22140.
void cChoreoRequestLoco::SetObjectCC(cIGZUnknown *object) { mObjectCC.Assign(object); }

// 0xa220c0. The node it replaces is taken out of its parent first (even when it is the same node).
void cChoreoRequestLoco::SetDisplayNode(nGZSceneGraph::cICompositionTreeNode *node)
{
    if (nGZSceneGraph::cICompositionTreeNode *const old = mDisplayNode.Get()) {
        if (old->GetParent()) mDisplayNode->GetParent()->RemoveChild(mDisplayNode.Get());
    }
    mDisplayNode.Assign(node);
}

// 0xa223b0. One more loop at most; a walk that is under way and still weighted has its locomotion animation plan the
// end (the state set again, without notifying); otherwise it ends now, weightless and without its blends.
void cChoreoRequestLoco::EndWalk(int32_t tick, bool toEndPose, bool addStill)
{
    SetLoopCount(1);
    if (HasStarted() && !(kWeightGone >= Weight())) {
        WithLocoAnimation(Node(), static_cast<cIChoreoRequest *>(this), [&](cIActiveAnimLoco *anim) {
            anim->PlanFromRequest(toEndPose, addStill);
            SetState(tick, State(), false);
        });
        return;
    }
    SetWeight(kWeightGone);
    SetBlend(nullptr);
    SetSpeedBlend(nullptr);
    SetState(tick, kDone, false);
}

void *cChoreoRequestLoco::Path() { return mPath.Get(); }
// 0xa22380.
float cChoreoRequestLoco::StartHeading() { return mStartHeading; }
float cChoreoRequestLoco::EndHeading() { return mEndHeading; }
float cChoreoRequestLoco::Turn() { return mTurn; }
uint32_t cChoreoRequestLoco::LocoState() { return mLocoState; }
// 0xa22640.
double cChoreoRequestLoco::DurationMs() { return double(mSpeed) * 1000.0f; }
float cChoreoRequestLoco::Speed() { return mSpeed; }
cIBlendFunction2 *cChoreoRequestLoco::SpeedBlend() { return mSpeedBlend.Get(); }
// 0xa20f80.
float cChoreoRequestLoco::StartKey() { return mStartKey; }
float cChoreoRequestLoco::StartPhase() { return mStartPhase; }
float cChoreoRequestLoco::StartWeight() { return mStartWeight; }
int32_t cChoreoRequestLoco::TurnTicks() { return mTurnTicks; }
float cChoreoRequestLoco::EndKey() { return mEndKey; }
float cChoreoRequestLoco::EndPhase() { return mEndPhase; }
// 0xa21140: unchecked.
float cChoreoRequestLoco::SlotWeight(int32_t index) { return mSlotWeights[index]; }
cIGZUnknown *cChoreoRequestLoco::ObjectCC() { return mObjectCC.Get(); }
nGZSceneGraph::cICompositionTreeNode *cChoreoRequestLoco::DisplayNode() { return mDisplayNode.Get(); }
float *cChoreoRequestLoco::Position() { return mPosition; }
float cChoreoRequestLoco::Heading() { return mHeading; }
float cChoreoRequestLoco::FinalHeading() { return mFinalHeading; }

// 0xa20e40. The path's turn at the request's time; `smooth` the mean of nine samples from a little before
// it to a little after, each held to [-limit, limit] (a NaN sample passes).
float cChoreoRequestLoco::PathTurn(bool smooth, float limit)
{
    if (!mPath.Get()) return 0.0f;
    if (!smooth) return AsPath(mPath.Get())->TurnAt(AnimTime());
    const float time = AnimTime();
    float sum = 0.0f;
    for (int32_t i = -8; i <= 0; ++i) {
        const float at = ((float(i) + 2.0f) * kTurnSampleStep) / kTurnSamples + time;
        const float turn = AsPath(mPath.Get())->TurnAt(at);
        sum += turn > limit ? limit : (-limit > turn ? -limit : turn);
    }
    return sum / kTurnSamples;
}

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cChoreoRequestLoco *FromUnknown(void *unknown)
{
    return reinterpret_cast<cChoreoRequestLoco *>(Bytes(unknown) - cChoreoRequestLoco::kUnknown);
}
cChoreoRequestLoco *FromFace(void *face) { return reinterpret_cast<cChoreoRequestLoco *>(Bytes(face) - cChoreoRequestLoco::kFace); }
cChoreoRequestLoco *FromLocoFace(void *face)
{
    return reinterpret_cast<cChoreoRequestLoco *>(Bytes(face) - cChoreoRequestLoco::kLocoFace);
}
} // namespace

// 0xa20140.
void __fastcall cChoreoRequestLocoAdapters::Destruct(cChoreoRequestLoco *self, void *)
{
    [[msvc::forceinline_calls]] self->cChoreoRequestLoco::~cChoreoRequestLoco();
}
// 0xa202b0.
cChoreoRequestLoco *__fastcall cChoreoRequestLocoAdapters::DeletingDestructor(cChoreoRequestLoco *self, void *,
                                                                               uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChoreoRequestLoco::~cChoreoRequestLoco();
    if (flags & 1) ::operator delete(self, cChoreoRequestLoco::kSize);
    return self;
}
bool __fastcall cChoreoRequestLocoAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoRequestLoco::QueryInterface(riid, ppv);
}
bool __fastcall cChoreoRequestLocoAdapters::Read(void *face, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestLoco::Read(stream);
}
bool __fastcall cChoreoRequestLocoAdapters::Write(void *face, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestLoco::Write(stream);
}
void __fastcall cChoreoRequestLocoAdapters::Update(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequestLoco::Update(now);
}
void __fastcall cChoreoRequestLocoAdapters::Cancel(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequestLoco::Cancel();
}
void __fastcall cChoreoRequestLocoAdapters::SetMirrored(void *face, void *, bool value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequestLoco::SetMirrored(value);
}
int32_t __fastcall cChoreoRequestLocoAdapters::EndTickEstimate(void *face, void *, bool forever)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestLoco::EndTickEstimate(forever);
}
int32_t __fastcall cChoreoRequestLocoAdapters::TicksToTime(void *face, void *, float time)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestLoco::TicksToTime(time);
}
int32_t __fastcall cChoreoRequestLocoAdapters::DurationTicks(void *face, void *, bool forever)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestLoco::DurationTicks(forever);
}
bool __fastcall cChoreoRequestLocoAdapters::IsDone(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cChoreoRequestLoco::IsDone();
}
void __fastcall cChoreoRequestLocoAdapters::SetStartHeading(void *loco, void *, float heading)
{
    [[msvc::forceinline_calls]] FromLocoFace(loco)->cChoreoRequestLoco::SetStartHeading(heading);
}
void __fastcall cChoreoRequestLocoAdapters::SetDurationMs(void *loco, void *, float ms)
{
    [[msvc::forceinline_calls]] FromLocoFace(loco)->cChoreoRequestLoco::SetDurationMs(ms);
}
void __fastcall cChoreoRequestLocoAdapters::SetSpeed(void *loco, void *, float speed)
{
    [[msvc::forceinline_calls]] FromLocoFace(loco)->cChoreoRequestLoco::SetSpeed(speed);
}
void __fastcall cChoreoRequestLocoAdapters::SetSpeedBlend(void *loco, void *, cIBlendFunction2 *blend)
{
    [[msvc::forceinline_calls]] FromLocoFace(loco)->cChoreoRequestLoco::SetSpeedBlend(blend);
}
void __fastcall cChoreoRequestLocoAdapters::SetStartKey(void *loco, void *, float key)
{
    [[msvc::forceinline_calls]] FromLocoFace(loco)->cChoreoRequestLoco::SetStartKey(key);
}
void __fastcall cChoreoRequestLocoAdapters::SetTurnTicks(void *loco, void *, int32_t ticks)
{
    [[msvc::forceinline_calls]] FromLocoFace(loco)->cChoreoRequestLoco::SetTurnTicks(ticks);
}
void __fastcall cChoreoRequestLocoAdapters::SetSlotWeight(void *loco, void *, int32_t index, float weight)
{
    [[msvc::forceinline_calls]] FromLocoFace(loco)->cChoreoRequestLoco::SetSlotWeight(index, weight);
}
void __fastcall cChoreoRequestLocoAdapters::SetObjectCC(void *loco, void *, cIGZUnknown *object)
{
    [[msvc::forceinline_calls]] FromLocoFace(loco)->cChoreoRequestLoco::SetObjectCC(object);
}
void __fastcall cChoreoRequestLocoAdapters::SetDisplayNode(void *loco, void *, nGZSceneGraph::cICompositionTreeNode *node)
{
    [[msvc::forceinline_calls]] FromLocoFace(loco)->cChoreoRequestLoco::SetDisplayNode(node);
}
void __fastcall cChoreoRequestLocoAdapters::EndWalk(void *loco, void *, int32_t tick, bool toEndPose, bool addStill)
{
    [[msvc::forceinline_calls]] FromLocoFace(loco)->cChoreoRequestLoco::EndWalk(tick, toEndPose, addStill);
}
float __fastcall cChoreoRequestLocoAdapters::StartHeading(void *loco, void *)
{
    [[msvc::forceinline_calls]] return FromLocoFace(loco)->cChoreoRequestLoco::StartHeading();
}
double __fastcall cChoreoRequestLocoAdapters::DurationMs(void *loco, void *)
{
    [[msvc::forceinline_calls]] return FromLocoFace(loco)->cChoreoRequestLoco::DurationMs();
}
float __fastcall cChoreoRequestLocoAdapters::StartKey(void *loco, void *)
{
    [[msvc::forceinline_calls]] return FromLocoFace(loco)->cChoreoRequestLoco::StartKey();
}
float __fastcall cChoreoRequestLocoAdapters::SlotWeight(void *loco, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return FromLocoFace(loco)->cChoreoRequestLoco::SlotWeight(index);
}
float __fastcall cChoreoRequestLocoAdapters::PathTurn(void *loco, void *, bool smooth, float limit)
{
    [[msvc::forceinline_calls]] return FromLocoFace(loco)->cChoreoRequestLoco::PathTurn(smooth, limit);
}

} // namespace nGZSceneDBAnim
