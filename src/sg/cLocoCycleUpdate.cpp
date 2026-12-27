// nGZSceneDBAnim::cLocoCycle's update (face slot 0, body 0xa0aba0 behind the image's vtordisp thunk 0xa0ab8e; lane
// 261119h, row AN-4d), and the counted pointer assignment it shares with cAnimatable (0x26bdc0). RVAs are 1.18.0.187.
//
// The steps run in the original's order; every member is read where the original reads it relative to the calls (a
// callee may change any of them; vtable pointers excepted: a virtual call reads its own after its arguments), every
// pointer it keeps across a call is kept here too. Float work is SSE scalar in the original's operand order
// (paths::Add, Sub, Mul, Div), except where a slot's x87 result (st0) is multiplied or reduced by a memory float before
// its fstp: those steps are modelled in double at the x87's precision and rounding.
// The cosine is the toolchain's CRT cos (the original calls the CRT's SSE2 entry _libm_sse2_cos_precise 0x8309c0, a
// library match); the square root is sqrtsd (the original's call to _libm_sse2_sqrt_precise 0x82fc60 is only taken for a
// negative argument, which the maxss before it rules out).
#include "sg/cLocoCycle.h"

#include "compgeom/ConvexMath.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChannelUberSampling.h" // uber::X87Rounding, X87Result, BothNaN (and fenv_access on)
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cIChoreoRequestLoco.h"

#include <cmath>
#include <cstring>
#include <emmintrin.h>

namespace nGZSceneDBAnim {

using paths::Add;
using paths::AddRefThrough;
using paths::Bytes;
using paths::Div;
using paths::Mul;
using paths::ReleaseThrough;
using paths::Sub;
using paths::ThroughVbTable;

namespace {

constexpr int32_t kNoCounter = 0x7fffff00;
constexpr int32_t kTimedMode = 1;        // the set's slot 22: weights from the clock (55 ms either side of a change)
constexpr int32_t kNoWordKind = 1;       // resource's kind 1: the first instance's a12 is -1; no side link
constexpr int32_t kNoA14Kind = 10;       // kind 10: the first instance's a14 is 0
constexpr int32_t kStillKindA = 6, kStillKindB = 7; // with kinds 100..199: the first instance told slot 3 (1)
constexpr uint32_t kRunKindFirst = 100, kRunKinds = 100;
constexpr float kPi = 3.14159274f;       // 0x40490fdb
constexpr float kHalfWindow = 55.0f, kWindow = 110.0f;
constexpr float kLeast = 0.001f;         // 0x3a83126f
constexpr float kMillis = 1000.0f;
constexpr float kDone = 0.500001f;       // 0x3f000011 (0xe65aa8)
constexpr double kSameSpeeds = 1e-05;    // 0x3ee4f8b588e368f1

// ---- float helpers ----
// fstp dword: st0 stored as a float in the x87's rounding (cvtsd2ss under uber::X87Rounding).
float Stored(double st)
{
    const uber::X87Rounding x87;
    return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(st)));
}
// fmul m / fsub m: st0 op a memory float at the x87's precision and rounding; of two NaNs the x87's pick.
double X87Mul(double st, float m)
{
    const uber::X87Rounding x87;
    return uber::BothNaN(st, m) ? nGZCompGeom::convex::X87Pick(st, m) : uber::X87Result(st * double(m));
}
double X87Sub(double st, float m)
{
    const uber::X87Rounding x87;
    return uber::BothNaN(st, m) ? nGZCompGeom::convex::X87Pick(st, m) : uber::X87Result(st - double(m));
}
float StoredMul(double st, float m) { return Stored(X87Mul(st, m)); }
// maxss / minss a, b: b when either is a NaN.
float MaxS(float a, float b) { return a > b ? a : b; }
float MinS(float a, float b) { return a < b ? a : b; }
// andps / xorps with the sign mask: the sign bit only, NaNs too.
float Abs(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    bits &= 0x7fffffffu;
    std::memcpy(&v, &bits, 4);
    return v;
}
float FlipSign(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    bits ^= 0x80000000u;
    std::memcpy(&v, &bits, 4);
    return v;
}
// SSE2 double steps in operand order (every double here is a widened float or a result: quiet; the first NaN wins).
double DMul(double a, double b) { return a != a ? a : a * b; }
double DSub(double a, double b) { return a != a ? a : a - b; }
double DDiv(double a, double b) { return a != a ? a : a / b; }
float Narrow(double v) { return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(v))); } // cvtsd2ss (MXCSR)
double SquareRoot(double v) { return _mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(v))); }
// cvttss2si (0x80000000 for a NaN or out of range), then cvtdq2ps.
float Truncated(float v) { return static_cast<float>(_mm_cvttss_si32(_mm_set_ss(v))); }

// ---- typed interface views ----
// A COM pointer's face: through its own vbptr at +4, word 2.
void *FaceOf(void *p) { return ThroughVbTable(Bytes(p) + 4, 2); }
cIChoreoRequest *RequestFaceOf(void *p) { return reinterpret_cast<cIChoreoRequest *>(FaceOf(p)); }
cIChoreoRequestLoco *LocoOf(void *p) { return static_cast<cIChoreoRequestLoco *>(p); }
cIChoreoRequestAnim *AnimReqOf(void *p) { return static_cast<cIChoreoRequestAnim *>(p); }
cIChoreoQueue *QueueOf(void *p) { return static_cast<cIChoreoQueue *>(p); }
cIAnimResourceConst *ResourceOf(void *p) { return static_cast<cIAnimResourceConst *>(p); }

// One update's state: the original's locals, named.
struct Step {
    cLocoCycle &cycle;
    int32_t now;
    void *target;   // handed to PlayAnimation as its target; slot 67 its speed factor
    void *set;      // the cycle set asking: primary slots, and its face (vbtable word 2) for the times

    float time = 0, sinceBegin = 0, untilEnd = 0; // the set's time (face slot 62), its distance from mBegin, to mEnd
    bool stay = false;   // the set's face slot 60
    int32_t mode = 0;    // the set's slot 22
    float rate = 0;      // the set's slot 24
    float blend = 0;     // 0..1 through the speed change (mChangeAt on, mChangeLength long)
    float speed = 0;     // the speed at that point
    float ratio = 1.0f;  // mSecondaryResource against mResource
    float share0 = 0, share1 = 0;     // mScale split by the ratio
    float period = 0, period2 = 0;    // mResource's slot 36, and that or the speed's period when 0
    float perSpeed = 0;  // the speed over the rate (or the period when the rate is 0)
    float scale0 = 0, scale1 = 0;     // the instances' speed scales
    int32_t kind = 0;    // mResource's slot 38
    float side = 0;      // the share of the side pair (mInstances[2], mInstances[3])
    bool turnSign = false;
    float weight0 = 0, weight1 = 0;   // the set's slot 44 times the shares, times mWeightIn
    float main0 = 0, main1 = 0;       // the main pair's weights
    int32_t start = 0;
    float rateOut = 0;   // to the set's slot 9: its slot 27, or the first instance's slot 40
    int32_t wordOut = 0; // to the set's slot 12: its slot 29, or the first instance's slot 38 (1)

    cIChoreoRequest *SetFace() const { return RequestFaceOf(set); }
    // The inline counted store after a PlayAnimation: the old pointer read after the call.
    void StoreCounted(void *&slot, void *p)
    {
        void *const old = slot;
        if (p == old) return;
        if (p) AddRefThrough(p);
        slot = p;
        if (old) ReleaseThrough(old);
    }
    // A side instance's removal: its face's slot 28 asked whether to stop it (slot 6), then nulled and released.
    void Stop(void *&slot);

    bool Setup();
    void InnerWeights();
    void OwnWeights();
    void Blend();
    void Ratio();
    void Periods();
    void SideShare();
    void InstanceWeights();
    void StartMain();
    void DropSides();
    void StartSide(void *&at, void *&from, void *&animationAt, float scale);
    void SideWeights();
    void MainUpdates();
    void Phase(float ratioDone);
    void Tell();
    bool Done();
};

// ---- steps ----

// The set's time; nothing more without mResource or while more than half the fade before mBegin.
bool Step::Setup()
{
    time = Stored(SetFace()->AnimTime()); // receiver: the cycle set's face (its time)
    sinceBegin = Sub(time, cycle.mBegin);
    if (!cycle.mResource) return false;
    if (Mul(cycle.mFade, -0.5f) > sinceBegin) return false;
    untilEnd = Sub(cycle.mEnd, time);
    stay = SetFace()->IsDone(); // receiver: the cycle set's face
    mode = static_cast<int32_t>(LocoOf(set)->LocoState()); // receiver: the cycle set (primary)
    return true;
}

// With an inner cycle: the innermost cycle's own weights, shared out against mPickedCycle's.
void Step::InnerWeights()
{
    cILocoCycle *const innermost = this->cycle.Innermost();
    cycle.mWeightIn = Stored(innermost->WeightIn());   // receiver: cILocoCycle (the innermost)
    cycle.mWeightOut = Stored(innermost->WeightOut()); // receiver: the same
    void *const other = cycle.mPickedCycle;
    if (!other) return;
    const float otherIn = Stored(static_cast<cILocoCycle *>(other)->WeightIn()); // receiver: cILocoCycle (mPickedCycle)
    const float in = cycle.mWeightIn;
    const float sum = Add(in, otherIn);
    if (!(sum > 0.0f)) return;
    const float keep = Sub(1.0f, Div(otherIn, sum));
    cycle.mWeightIn = Mul(in, keep);
    cycle.mWeightOut = Mul(keep, cycle.mWeightOut);
}

// Without one: weights from the clock (timed mode), the fade, or the begin and end; eased in by a half cosine.
void Step::OwnWeights()
{
    cycle.mWeightIn = 1.0f;
    cycle.mWeightOut = 1.0f;
    float in, out;
    if (mode == kTimedMode) {
        const int32_t since = int32_t(uint32_t(now) - uint32_t(SetFace()->StartTick())); // receiver: the set's face
        in = Div(Add(static_cast<float>(since), kHalfWindow), kWindow);
        cycle.mWeightIn = in;
        const int32_t counter = cycle.mCounter;
        if (counter != kNoCounter) {
            out = Div(Add(static_cast<float>(int32_t(uint32_t(counter) - uint32_t(now))), kHalfWindow), kWindow);
            cycle.mWeightOut = out;
        } else {
            out = cycle.mWeightOut;
        }
    } else if (const float fade = cycle.mFade; fade > 0.0f) {
        const float half = Mul(fade, 0.5f);
        in = Div(Add(half, sinceBegin), fade);
        out = Div(Add(half, untilEnd), fade);
        cycle.mWeightIn = in;
        cycle.mWeightOut = out;
    } else {
        in = out = 1.0f;
        if (0.0f > sinceBegin) cycle.mWeightIn = in = 0.0f;
        if (0.0f > untilEnd) cycle.mWeightOut = out = 0.0f;
    }
    if (in > out) in = out;
    if (0.0f > in) in = 0.0f;
    if (in > 1.0f) in = 1.0f;
    const float c = static_cast<float>(std::cos(static_cast<double>(Mul(in, kPi))));
    cycle.mWeightIn = Sub(1.0f, Mul(Add(c, 1.0f), 0.5f));
    if (stay && !static_cast<cILocoCycle *>(&cycle)->Mark()) cycle.mWeightIn = -1.0f;
}

// The set's rate, and the blend position through the speed change: the time at which the speed, changing linearly
// from mRateFrom to mRateTo over mChangeLength, has covered the distance since mChangeAt (a quadratic's root; the mean
// speed when the two are all but the same).
void Step::Blend()
{
    rate = Stored(LocoOf(set)->Speed()); // receiver: the cycle set (primary)
    blend = 0.0f;
    const float at = cycle.mChangeAt;
    if (time > at) {
        const float a = cycle.mRateFrom, b = cycle.mRateTo;
        float x;
        if (kSameSpeeds > static_cast<double>(Abs(Sub(a, b)))) {
            const float d = Sub(time, at);
            x = Div(Add(d, d), Add(b, a));
        } else {
            const double accel = static_cast<double>(Div(Mul(Sub(b, a), 0.5f), cycle.mChangeLength));
            const double aa = static_cast<double>(Mul(a, a));
            const double back = static_cast<double>(FlipSign(Sub(time, at)));
            const float disc = Narrow(DSub(aa, DMul(back, DMul(accel, 4.0))));
            const float root = Narrow(SquareRoot(static_cast<double>(MaxS(0.0f, disc))));
            const double twice = accel + accel;
            x = Narrow(DDiv(static_cast<double>(Sub(root, a)), twice));
            if (0.0f > x) x = Narrow(DDiv(static_cast<double>(Sub(FlipSign(a), root)), twice));
        }
        blend = MinS(1.0f, MaxS(0.0f, Div(x, cycle.mChangeLength)));
    }
    speed = Add(Mul(Sub(1.0f, blend), cycle.mSpeedFrom), Mul(blend, cycle.mSpeedTo));
}

// How far mSecondaryResource has come against mResource (each's slot 39), with the target's factor (slot 67); mScale
// split by it.
void Step::Ratio()
{
    const float factor = Stored(QueueOf(target)->Scale()); // receiver: the target (primary)
    ratio = 1.0f;
    if (void *const second = cycle.mSecondaryResource) {
        void *const first = cycle.mResource;
        const float reached = Stored(X87Sub(X87Mul(ResourceOf(second)->Rate(), factor), speed)); // receiver: second
        const float secondAt = Stored(ResourceOf(second)->Rate()); // receiver: second (again)
        const float firstAt = Stored(ResourceOf(first)->Rate());   // receiver: first (read before the calls)
        ratio = MinS(1.0f, MaxS(0.0f, Div(reached, Mul(Sub(secondAt, firstAt), factor))));
    }
    void *const first = cycle.mResource;
    const float scale = cycle.mScale;
    share0 = Mul(scale, ratio);
    share1 = Mul(scale, Sub(1.0f, ratio));
    period = Stored(ResourceOf(first)->Word0AsFloat()); // receiver: first
}

// The speed per rate and the instances' speed scales; mResource's kind.
void Step::Periods()
{
    perSpeed = rate == 0.0f ? period : Div(speed, rate);
    period2 = period == 0.0f ? perSpeed : period;
    if (perSpeed != 0.0f) scale0 = Div(period2, perSpeed); // also for a NaN
    else if (mode == kTimedMode) scale0 = Mul(rate, kMillis);
    else scale0 = 1.0f;
    scale1 = scale0;
    if (void *const second = cycle.mSecondaryResource) {
        const float secondPeriod = Stored(ResourceOf(second)->Word0AsFloat()); // receiver: second
        scale1 = perSpeed == 0.0f ? 1.0f : Div(secondPeriod, perSpeed);
    }
    kind = static_cast<int32_t>(ResourceOf(cycle.mResource)->Kind()); // receiver: mResource
}

// The side pair's share: mSideResource1's turn (slot 45) against what the set allows (its slot 38 with 1).
void Step::SideShare()
{
    side = 0.0f;
    turnSign = false;
    void *const turn = cycle.mSideResource1;
    if (!turn) return;
    const float wanted = Stored(ResourceOf(turn)->TurnAngle()); // receiver: mSideResource1
    const float wantedAbs = Abs(wanted);
    const float allowed = Stored(LocoOf(set)->PathTurn(true, wantedAbs)); // receiver: the cycle set (primary)
    turnSign = 0.0f > Mul(allowed, wanted);
    side = wantedAbs > Abs(allowed) ? Div(Abs(allowed), wantedAbs) : 1.0f;
}

// The set's slot 44 times each share, times the in-weight; the main pair's part of them (at least 0.001, or 0 when the
// in-weight is negative).
void Step::InstanceWeights()
{
    // mWeightIn read after each call.
    const float first = StoredMul(SetFace()->Weight(), share0); // receiver: the set's face
    weight0 = Mul(first, cycle.mWeightIn);
    const float second = StoredMul(SetFace()->Weight(), share1); // receiver: the set's face
    weight1 = Mul(second, cycle.mWeightIn);
    const float rest = Sub(1.0f, side);
    main0 = Mul(rest, weight0);
    if (kLeast > main0) main0 = 0.0f > cycle.mWeightIn ? 0.0f : kLeast;
    main1 = Mul(rest, weight1);
    if (kLeast > main1) main1 = 0.0f > cycle.mWeightIn ? 0.0f : kLeast;
}

// The main pair, when the first instance is missing: mResource's animation (and mSecondaryResource's when set) started
// at the begin time.
void Step::StartMain()
{
    cIChoreoRequest *const sf = SetFace();
    if (cycle.mBegin == 0.0f) start = sf->StartTick();
    else start = sf->TicksToTime(FlipSign(sinceBegin)) + now; // receiver: the set's face
    {
        const uint32_t a12 = kind == kNoWordKind ? 0xffffffffu : cycle.mLaps;
        const float a14 = kind == kNoA14Kind ? 0.0f : cycle.mTurnAngle;
        void *const animation = cycle.mResource;
        cIChoreoRequest *const rf = SetFace();
        const float a13 = StoredMul(rf->Rate(), scale0); // receiver: the set's face
        const uint32_t a11 = cycle.mFlipped;
        const uint32_t a9 = rf->Rank();
        // receiver: cLocoCycle (primary slot 1)
        StoreCounted(cycle.mInstances[0], cycle.PlayAnimation(target, set, animation, now, start, cycle.mStartSpeed,
                                               cycle.mEndSpeed, 1, a9, main0, a11, a12, a13, a14));
    }
    if (kind == kStillKindA || kind == kStillKindB || uint32_t(kind) - kRunKindFirst < kRunKinds)
        AnimReqOf(cycle.mInstances[0])->SetHoldTime(true); // receiver: the first instance (primary)
    void *const second = cycle.mSecondaryResource;
    if (!second) return;
    cIChoreoRequest *const rf = SetFace();
    const float a14 = cycle.mTurnAngle;
    const float a13 = StoredMul(rf->Rate(), scale1); // receiver: the set's face
    const uint32_t a12 = cycle.mLaps;
    const uint32_t a11 = cycle.mFlipped;
    const uint32_t a9 = rf->Rank();
    // receiver: cLocoCycle (primary slot 1)
    StoreCounted(cycle.mInstances[1], cycle.PlayAnimation(target, set, second, now, start, cycle.mStartSpeed,
                                           cycle.mEndSpeed, 1, a9, main1, a11, a12, a13, a14));
}

void Step::Stop(void *&slot)
{
    if (RequestFaceOf(slot)->Node()) RequestFaceOf(slot)->Cancel();
    if (void *const p = slot) {
        slot = nullptr;
        ReleaseThrough(p);
    }
}

// The turn changed direction (the fourth instance's face slot 46 against the sign): the side pair stopped and dropped.
// The fourth is asked without a null check after the third's removal (as in the original).
void Step::DropSides()
{
    void *const fourth = cycle.mInstances[3];
    if (!fourth) return;
    if (uint8_t(RequestFaceOf(fourth)->IsMirrored()) == uint8_t(turnSign)) return;
    if (cycle.mInstances[2]) Stop(cycle.mInstances[2]);
    Stop(cycle.mInstances[3]);
}

// A side instance (at `at`) for the main one at `from`: started at the later of the main one's start (its face slot
// 35) and now, then with the main one's slot 40 as a6; linked to the main one (slot 8) and, for a negative turn, told
// slot 4 (0.5). The animation pointer is read before the scale's call, mSideResource1's even when it is null.
void Step::StartSide(void *&at, void *&from, void *&animationAt, float scale)
{
    float a6 = cycle.mStartSpeed;
    const int32_t began = RequestFaceOf(from)->StartTick();
    int32_t startAt = began;
    if (now > began) {
        startAt = now;
        a6 = Stored(RequestFaceOf(from)->Progress()); // receiver: the main instance's face
    }
    void *const animation = animationAt;
    void *const main = from;
    cIChoreoRequest *const rf = SetFace();
    cIChoreoRequest *const mainFace = RequestFaceOf(main);
    const float a14 = cycle.mTurnAngle;
    const float a13 = StoredMul(rf->Rate(), scale); // receiver: the set's face
    const uint32_t a12 = uint32_t(mainFace->LoopCount());
    // ORIGINAL-BUG: the original pushes the whole dword holding the sign byte; its upper three bytes are uninitialised
    // stack. Ours are 0.
    const uint32_t a11 = turnSign ? 1u : 0u;
    const uint32_t a9 = rf->Rank();
    // receiver: cLocoCycle (primary slot 1)
    StoreCounted(at, cycle.PlayAnimation(target, set, animation, now, startAt, a6, cycle.mEndSpeed, 1, a9, 0.0f, a11,
                          a12, a13, a14));
    void *const linkTo = from ? RequestFaceOf(from) : nullptr;
    RequestFaceOf(at)->SetSource(linkTo);
    if (turnSign) AnimReqOf(at)->SetPhase(0.5f); // receiver: the side instance (primary)
}

// The side pair's weights: each main weight times the side share (0 under 0.001).
void Step::SideWeights()
{
    if (void *const third = cycle.mInstances[2]) {
        float w = Mul(weight0, side);
        if (kLeast > w) w = 0.0f;
        RequestFaceOf(third)->SetWeight(w);
    }
    if (void *const fourth = cycle.mInstances[3]) {
        float w = Mul(weight1, side);
        if (kLeast > w) w = 0.0f;
        RequestFaceOf(fourth)->SetWeight(w);
    }
}

// The main pair's weights (slot 15) and speeds (slot 19: the set's face slot 49 times the scale); the first one's clock
// (slot 2), phase and results.
void Step::MainUpdates()
{
    if (cycle.mInstances[0]) {
        RequestFaceOf(cycle.mInstances[0])->SetWeight(main0);
        void *const first = cycle.mInstances[0];
        const float s = StoredMul(SetFace()->Rate(), scale0); // receiver: the set's face
        RequestFaceOf(first)->SetRate(s); // receiver: the instance's face
    }
    if (cycle.mInstances[1]) {
        RequestFaceOf(cycle.mInstances[1])->SetWeight(main1);
        void *const second = cycle.mInstances[1];
        const float s = StoredMul(SetFace()->Rate(), scale1); // receiver: the set's face
        RequestFaceOf(second)->SetRate(s); // receiver: the instance's face
    }
    rateOut = Stored(LocoOf(set)->StartPhase()); // receiver: the cycle set (primary)
    wordOut = LocoOf(set)->TurnTicks();          // receiver: the cycle set (primary)
    if (!cycle.mInstances[0]) return;
    RequestFaceOf(cycle.mInstances[0])->Update(now);
    // receiver: the first instance (primary slot 9: whether it runs)
    if (AnimReqOf(cycle.mInstances[0])->HoldTime()) {
        const float end = cycle.mEnd, begin = cycle.mBegin;
        if (end > begin) Phase(Div(sinceBegin, Sub(end, begin)));
    }
    rateOut = Stored(RequestFaceOf(cycle.mInstances[0])->Progress()); // receiver: the instance's face
    wordOut = RequestFaceOf(cycle.mInstances[0])->DurationTicks(true);
    RequestFaceOf(cycle.mInstances[0])->SetSource(nullptr);
    if (void *const second = cycle.mInstances[1]; second && kind != kNoWordKind) {
        void *const linkTo = cycle.mInstances[0] ? RequestFaceOf(cycle.mInstances[0]) : nullptr;
        RequestFaceOf(second)->SetSource(linkTo);
    }
    if (mode == kTimedMode && cycle.mCounter == kNoCounter)
        cycle.mCounter = RequestFaceOf(cycle.mInstances[0])->EndTickEstimate(true);
}

// The first instance's phase (slot 11): for kinds 100..199 from the speed change's times (its fraction, wrapped into
// 0..1); else the part of mBegin..mEnd covered, clamped. Then its slot 26: the phase (reversed for a negative speed
// scale) times the period.
void Step::Phase(float covered)
{
    float phase;
    if (uint32_t(kind) - kRunKindFirst < kRunKinds) {
        if (blend == 0.0f) {
            phase = Div(Sub(time, cycle.mPhaseFrom), cycle.mSpeedFrom);
        } else if (blend == 1.0f) {
            phase = Div(Sub(time, cycle.mPhaseTo), cycle.mSpeedTo);
        } else {
            const float changed = Div(Mul(Sub(time, cycle.mChangeAt), 0.5f), cycle.mChangePeriod);
            phase = Add(changed, Div(Sub(cycle.mChangeAt, cycle.mPhaseFrom), cycle.mSpeedFrom));
        }
        phase = Sub(phase, Truncated(phase));
        if (0.0f > phase) phase = Add(phase, 1.0f);
    } else {
        phase = 0.0f > covered ? 0.0f : MinS(1.0f, covered);
    }
    RequestFaceOf(cycle.mInstances[0])->SetProgress(phase);
    const float s = StoredMul(SetFace()->Rate(), scale0); // receiver: the set's face
    const float along = 0.0f > s ? Sub(1.0f, phase) : phase;
    RequestFaceOf(cycle.mInstances[0])->SetAnimTime(Mul(along, period2));
}

// The set told the ratio (slot 8), the rate (9), the in-weight (11, at least +0) and the word (12).
void Step::Tell()
{
    LocoOf(set)->SetStartKey(ratio);                        // receiver: the cycle set (primary)
    LocoOf(set)->SetStartPhase(rateOut);                    // receiver: the cycle set (primary)
    LocoOf(set)->SetStartWeight(MaxS(cycle.mWeightIn, 0.0f)); // receiver: the cycle set (primary)
    LocoOf(set)->SetTurnTicks(wordOut);                     // receiver: the cycle set (primary)
}

// Done when the innermost cycle's Mark answers, nothing is linked, and either the cycle stays or its out-weight is
// down to 0.500001.
bool Step::Done()
{
    cILocoCycle *const innermost = this->cycle.Innermost();
    if (!innermost->Mark()) return false;
    if (cycle.mLinked) return false;
    if (stay) return true;
    return kDone >= cycle.mWeightOut;
}

} // namespace

// 0xa0aba0 (after its vtordisp thunk 0xa0ab8e).
bool cLocoCycle::Update(int32_t now, void *target, void *set)
{
    Step step{*this, now, target, set};
    if (!step.Setup()) return false;
    if (step.cycle.mInner) step.InnerWeights();
    else step.OwnWeights();
    step.Blend();
    step.Ratio();
    step.Periods();
    step.SideShare();
    step.InstanceWeights();
    if (!step.cycle.mInstances[0]) step.StartMain();
    if (step.side > 0.0f) {
        step.DropSides();
        if (!step.cycle.mInstances[2] && step.cycle.mSideResource0 && step.cycle.mInstances[0])
            step.StartSide(step.cycle.mInstances[2], step.cycle.mInstances[0], step.cycle.mSideResource0, step.scale0);
        if (!step.cycle.mInstances[3] && step.cycle.mInstances[1])
            step.StartSide(step.cycle.mInstances[3], step.cycle.mInstances[1], step.cycle.mSideResource1, step.scale1);
        step.SideWeights();
    }
    step.MainUpdates();
    step.Tell();
    return step.Done();
}

// 0x26bdc0.
CountedPointer *CountedPointer::Assign(void *p)
{
    void *const old = mPointer;
    if (p != old) {
        if (p) AddRefThrough(p);
        mPointer = p;
        if (old) ReleaseThrough(old);
    }
    return this;
}

} // namespace nGZSceneDBAnim
