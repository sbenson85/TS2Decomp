#include "sg/cActiveAnimLoco.h"

#include "compgeom/ConvexMath.h"
#include "compgeom/Rigid.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/cIAnimResourceConst.h"
#include "ifaces/cIBlendFunction2.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIChoreoHandlerLoco.h"
#include "sg/cChoreoHandler.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "ifaces/cIChoreoRequestLoco.h"
#include "ifaces/cIPath.h"
#include "ifaces/cIGZCOM.h"
#include "sg/cLocoCycle.h"
#include "ifaces/cILocoSet.h"
#include "misc/X87.h"
#include "rz/RZAutoRef.h"
#include "rz/StaticGetters.h"
#include "sg/AnimPathsCommon.h" // paths::Add, Sub, Mul, Div: SSE in the original's operand order
#include "sg/SGUtilities.h"
#include "simantics/SimGeometry.h"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <emmintrin.h>
#include <memory>
#include <new>
#include "ifaces/cIActiveAnim.h"
#include "ifaces/cIChoreoHandler.h"

// The x87 helpers change MXCSR's rounding around their arithmetic: keep the compiler from moving or folding across it.
#pragma fenv_access(on)

// The constructor's code for the hook on 0x9f98b0 (cActiveAnimLoco.h).
#pragma comment(linker, "/alternatename:_AN_cActiveAnimLoco_Constructor=??0cActiveAnimLoco@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

using paths::Add;
using paths::Div;
using paths::Mul;
using paths::Sub;

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

// Object access helpers grouped as a lightweight view around virtual-base pointers.
namespace access {
inline cIGZUnknown *Unknown(void *p) { return reinterpret_cast<cIGZUnknown *>(paths::ThroughVbTable(Bytes(p) + 4, 1)); }
inline void ReleaseRef(void *p) noexcept
{
    RZAutoRef holder{p};
    holder.ReleaseVirtualBase();
}
inline void *Face(void *p) { return paths::ThroughVbTable(Bytes(p) + 4, 2); }
inline cILocoCycle *CycleAt(cActiveAnimLoco &anim, int32_t i)
{
    return reinterpret_cast<cILocoCycle *>(anim.Cycles()[size_t(i)].Get());
}
inline void *WordPtr(uint32_t word)
{
    void *p = nullptr;
    std::memcpy(&p, &word, sizeof(p));
    return p;
}
} // namespace access

uint32_t FloatBits(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}
float BitsFloat(uint32_t bits)
{
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// ---- SSE selections as the original's minss / maxss (a NaN or two zeros give the second operand; DAZ applies) ----
float MinS(float a, float b) { return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a), _mm_set_ss(b))); }
float MaxS(float a, float b) { return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a), _mm_set_ss(b))); }
// A weight clamped to [0, 1] as the original does: +0 below 0, else minss(1, w) (a NaN weight stays).
float Clamped(float w) { return 0.0f > w ? 0.0f : MinS(1.0f, w); }

// ---- the x87 (src/misc/X87.h) ----
// MXCSR rounding in the x87's direction and its denormal flushes off, for the scope (the x87 reads neither).
class X87Rounding {
public:
    X87Rounding() : mSaved(_mm_getcsr())
    {
        const unsigned rc = (x87::ControlWord() >> 10) & 3u;
        _mm_setcsr((mSaved & ~(0x6000u | 0x8040u)) | (rc << 13));
    }
    ~X87Rounding() { _mm_setcsr(mSaved); }
    X87Rounding(const X87Rounding &) = delete;
    X87Rounding &operator=(const X87Rounding &) = delete;

private:
    unsigned mSaved;
};
// Inside X87Rounding: one x87 result (exact, or rounded once to 53 bits in the x87's direction) at the thread's
// precision: at 24-bit its significand rounded in that direction, the exponent kept (the x87's range is wider).
double AtPrecision(double v)
{
    if (!x87::SinglePrecision() || v != v || v == 0.0 || v - v != 0.0) return v;
    int exponent = 0;
    const double significand = std::frexp(v, &exponent);
    return std::ldexp(static_cast<double>(_mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(significand)))),
                      exponent);
}
// Inside X87Rounding: `fstp dword` of that result (a float denormal rounds again).
float StoreFloat(double v) { return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(v))); }
// reg * mem + add on the x87 (`fmul dword [mem]`, `fadd dword [add]`, `fstp dword`), each step at the thread's
// precision. Its only caller fails on a NaN result, so two NaNs are not picked.
float MulAddStored(float reg, float mem, float add)
{
    const X87Rounding rounding;
    return StoreFloat(AtPrecision(AtPrecision(static_cast<double>(reg) * static_cast<double>(mem)) +
                                  static_cast<double>(add)));
}
// reg * mem on the x87, stored to a float (x87::MulStoredFromRegister), with the x87's pick of two NaNs: the larger
// significand, on a tie the positive one (the register's is quiet, as a float function's st0 result always is, so a
// signalling memory NaN never wins); the result quiet.
float MulKept(float reg, float mem)
{
    if (reg == reg || mem == mem) return x87::MulStoredFromRegister(reg, mem);
    const uint32_t r = FloatBits(reg), m = FloatBits(mem);
    const uint32_t sr = r & 0x007fffffu, sm = m & 0x007fffffu;
    const uint32_t picked = sr != sm ? (sm > sr ? m : r) : (r >> 31 ? m : r);
    return BitsFloat(picked | 0x00400000u);
}

constexpr uint32_t kCycleClass = 0xaac27e64; // cLocoCycle
constexpr uint32_t kCycleIid = 0xaac27e5d;   // cILocoCycle
constexpr uint32_t kSetIid = 0xdc1d0085;     // what face slot 0 asks of its slot 12 answer
constexpr uint32_t kOne = 0x3f800000, kMax = 0x7f7fffff; // 1.0f, FLT_MAX

uint32_t WordAt(const void *at)
{
    uint32_t w;
    std::memcpy(&w, at, 4);
    return w;
}
// A held node that is a choreography queue: a request's node (cChoreoQueue::AddRequest) or a handler's owner
// (cChoreoQueue's handler attach). Held as a counted cIUntypedFace (sg/cIUntypedFace.h).
nGZSceneDBAnim::cIChoreoQueue *QueueOf(const UntypedFaceRef &node)
{
    return reinterpret_cast<nGZSceneDBAnim::cIChoreoQueue *>(node.Get());
}
// comiss's a > b (unordered false; DAZ applies to both).
bool AboveS(float a, float b) { return _mm_comigt_ss(_mm_set_ss(a), _mm_set_ss(b)) != 0; }

// A new cycle from the framework into `cycle` (its out word emptied first; the answer not checked).
void CreateCycle(UntypedFaceRef &cycle)
{
    cIGZCOM *const framework = GZCOM();
    cycle.Reset();
    framework->GetClassObject(kCycleClass, kCycleIid, reinterpret_cast<void **>(cycle.Address()));
}

// cvtps2pd; sqrtsd; cvtsd2ss: the square root in double (the CRT's sqrt is called only below zero, which a sum of squares
// never is), a NaN kept (quieted).
float Root(float v) { return static_cast<float>(_mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(v)))); }

// The CRT's atan2 (0x831270, on the x87: atan2(st1, st0)) of two floats widened to double, stored to float. A NaN operand
// comes back as itself (quieted); of two, the x87's pick (the larger significand, equal ones the positive).
float Atan2(float y, float x)
{
    const double dy = y, dx = x;
    if (dy != dy && dx != dx) return static_cast<float>(nGZCompGeom::convex::X87Pick(dy, dx));
    if (dy != dy) return static_cast<float>(dy);
    if (dx != dx) return static_cast<float>(dx);
    return static_cast<float>(std::atan2(dy, dx));
}

} // namespace

// 0x1a7910.
float __cdecl HeadingOf(const float *q, const float *forward, const float *side)
{
    using nGZCompGeom::convex::AddS;
    using nGZCompGeom::convex::DivS;
    using nGZCompGeom::convex::MulS;
    using nGZCompGeom::convex::Negated;
    float f[3] = {forward[0], forward[1], forward[2]};
    simgeom::RotateByQuaternion(f, q);
    float s[3] = {side[0], side[1], side[2]};
    simgeom::RotateByQuaternion(s, q);
    const float forwardSquared = AddS(MulS(f[1], f[1]), MulS(f[0], f[0]));
    const float sideSquared = AddS(MulS(s[1], s[1]), MulS(s[0], s[0]));
    float x, y;
    if (!AboveS(sideSquared, MulS(forwardSquared, 100.0f))) {
        const float inverse = DivS(1.0f, Root(forwardSquared));
        x = MulS(f[0], inverse);
        y = MulS(f[1], inverse);
    } else {
        const float inverse = DivS(1.0f, Root(sideSquared));
        const float across[3] = {MulS(Negated(s[1]), inverse), MulS(s[0], inverse), 0.0f};
        const float dot = static_cast<float>(nGZCompGeom::Dot87(f, across));
        x = across[0];
        y = across[1];
        if (AboveS(0.0f, dot)) {
            x = Negated(x);
            y = Negated(y);
        }
    }
    return Atan2(Negated(x), y);
}

// 0x9faad0.
void *__cdecl cActiveAnimLoco::Create()
{
    cActiveAnimLoco *const object = new cActiveAnimLoco;
    return static_cast<cIGZUnknown *>(static_cast<cIActiveAnimLoco *>(object));
}

// 0x9f98b0: the members' initialisers (the header) after the base and the class's vtables.
cActiveAnimLoco::cActiveAnimLoco() {}

// 0x9f9a30.
cActiveAnimLoco::~cActiveAnimLoco() noexcept(false)
{
    cActiveAnimLoco::ClearChannels(0); // called directly
    for (unsigned i = kSlots; i-- > 0;) access::ReleaseRef(mSlotObjects[i]);
    access::ReleaseRef(mCycle);
    std::destroy_at(&Cycles());
}

// 0x9fda40.
void cActiveAnimLoco::ClearChannels(uint8_t release)
{
    cActiveAnim::ClearChannels(release);
    ClearCycles(); // the class's slots 9 and 10 (the vtable read for each)
    ClearSlots();
    if (void *const cycle = mCycle) {
        mCycle = nullptr;
        access::Unknown(cycle)->Release(); // Release (no frame here: a throw leaves); receiver: cIGZUnknown
    }
}

// 0x9fd970.
void cActiveAnimLoco::ClearCycles()
{
    for (int32_t i = int32_t(Cycles().size()) - 1; i >= 0; --i) {
        cILocoCycle *const cycle = access::CycleAt(*this, i);
        if (!cycle->Inner()) cycle->Clear(); // kept?, else Clear
    }
    Cycles().clear(); // the image's range destroy 0x245790 (library): each released through its virtual base
}

// 0x9fd9c0.
void cActiveAnimLoco::ClearSlots()
{
    for (unsigned i = 0; i < kSlots; ++i) {
        mSlotValues[i] = 0;
        if (void *const object = mSlotObjects[i]) {
            mSlotObjects[i] = nullptr; // nulled before the release
            access::Unknown(object)->Release();
        }
    }
}

// 0x9fa9b0.
float cActiveAnimLoco::FindCyclePair(float scale, uint32_t key, float from, float to, void **first, void **second,
                                     float *firstValue, float *firstRate, float *secondRate, uint8_t *found)
{
    // ORIGINAL-BUG: the word the table's slot 9 is handed (and this returns) is never set here: the original reserves
    // it with `push ecx`, so it starts as `this`'s bits.
    float result = BitsFloat(uint32_t(uintptr_t(this)));
    // FindPose (kind, heading, phase, out word, found byte, the index to start after) on the +0x44 cILocoSet
    int32_t index = As<ifaces::cILocoSet>(mCycle)->FindPose(int32_t(key), from, to, &result, found, -1);
    *first = nullptr;
    *second = nullptr;
    if (index == -1) return result;
    *first = As<ifaces::cILocoSet>(mCycle)->At(index);           // the entry's animation resource
    *firstValue = As<ifaces::cILocoSet>(mCycle)->ValueAt(index); // the entry's value
    // *first read again; receiver: cIAnimResourceConst (not a cILocoCycle)
    const float rate = MulKept(As<ifaces::cIAnimResourceConst>(*first)->Rate(), scale);
    *firstRate = rate;
    *secondRate = rate;
    uint8_t foundSecond = 0; // the second ask's found byte, not read
    index = As<ifaces::cILocoSet>(mCycle)->FindPose(int32_t(key), from, to, &result, &foundSecond, index);
    if (index == -1) return result;
    *second = As<ifaces::cILocoSet>(mCycle)->At(index);
    As<ifaces::cILocoSet>(mCycle)->ValueAt(index); // the second entry's value, not kept
    *secondRate = MulKept(As<ifaces::cIAnimResourceConst>(*second)->Rate(), scale); // *second read again
    return result;
}

// 0x9f9dd0.
bool cActiveAnimLoco::BlendPlace(void *from, void *to, float at, float low, float high, float *out)
{
    if (!from || !to || !(high > low)) return false;
    const float fromRate = As<ifaces::cIAnimResourceConst>(from)->Rate(); // receivers: cIAnimResourceConst
    const float toRate = As<ifaces::cIAnimResourceConst>(to)->Rate();
    if (!(toRate > fromRate)) return false;
    const float weight = Div(Sub(toRate, at), Sub(toRate, fromRate));
    if (!(weight >= 0.0f) || !(1.0f >= weight)) return false;
    const float toPart = x87::MulStoredFromRegister(As<ifaces::cIAnimResourceConst>(to)->Length(), Sub(1.0f, weight)); // to's length first
    const float blend = MulAddStored(As<ifaces::cIAnimResourceConst>(from)->Length(), weight, toPart);
    if (!(blend >= low) || !(high >= blend)) return false;
    *out = Div(Sub(high, blend), Sub(high, low));
    return true;
}

// 0x9f9ef0.
bool cActiveAnimLoco::BlendRates(void *from, void *to, float atLow, float atHigh, float *low, float *high)
{
    if (!from) {
        *low = 0.0f;
        *high = 0.0f;
        return false;
    }
    const float fromLength = As<ifaces::cIAnimResourceConst>(from)->Length(); // receivers: cIAnimResourceConst
    *low = fromLength;
    if (!(fromLength > 0.0f) || !to) {
        *high = fromLength;
        return false;
    }
    const float toLength = As<ifaces::cIAnimResourceConst>(to)->Length();
    if (!(toLength > fromLength)) return false;
    const float span = Sub(toLength, fromLength);
    const float lowWeight = Clamped(Div(Sub(toLength, atLow), span));
    const float fromRate = As<ifaces::cIAnimResourceConst>(from)->Rate(); // from's rate first
    const float toRate = As<ifaces::cIAnimResourceConst>(to)->Rate();
    *low = Add(Mul(Sub(1.0f, lowWeight), toRate), Mul(fromRate, lowWeight));
    const float highWeight = Clamped(Div(Sub(toLength, atHigh), span));
    *high = Add(Mul(Sub(1.0f, highWeight), toRate), Mul(fromRate, highWeight));
    return true;
}

// 0x9fa050.
bool cActiveAnimLoco::LengthWeight(void *from, void *to, float at, float *out)
{
    if (from) {
        const float fromLength = As<ifaces::cIAnimResourceConst>(from)->Length(); // receivers: cIAnimResourceConst
        if (fromLength > 0.0f && to) {
            const float toLength = As<ifaces::cIAnimResourceConst>(to)->Length();
            if (toLength > fromLength) {
                *out = Clamped(Div(Sub(toLength, at), Sub(toLength, fromLength)));
                return true;
            }
        }
    }
    *out = 1.0f;
    return false;
}

// 0x9fd460.
void *cActiveAnimLoco::AddCycle(CycleSettings settings)
{
    UntypedFaceRef cycle;
    CreateCycle(cycle);
    const uint32_t *const w = settings.words;
    // Each setter on the cycle as it is now (its word read again); receivers: cILocoCycle.
    auto cycleAt = [&] { return reinterpret_cast<cILocoCycle *>(cycle.Get()); };
    cycleAt()->SetResource(access::WordPtr(w[0]));
    cycleAt()->SetSecondaryResource(access::WordPtr(w[1]));
    cycleAt()->SetFade(BitsFloat(WordAt(&mBlend))); // the blend read here, after slot 4
    cycleAt()->SetBegin(BitsFloat(w[2]));
    cycleAt()->SetEnd(BitsFloat(w[3]));
    cycleAt()->SetStartSpeed(BitsFloat(w[4]));
    cycleAt()->SetEndSpeed(BitsFloat(w[5]));
    cycleAt()->SetLaps(w[6]);
    cycleAt()->SetWeightFrom(BitsFloat(w[7]));
    cycleAt()->SetWeightTo(BitsFloat(w[8]));
    cycleAt()->SetScale(BitsFloat(w[9]));
    cycleAt()->SetSpeedFrom(BitsFloat(w[10]));
    cycleAt()->SetSpeedTo(BitsFloat(w[11]));
    cycleAt()->SetChangeAt(BitsFloat(w[12]));
    cycleAt()->SetPhaseFrom(BitsFloat(w[13]));
    cycleAt()->SetPhaseTo(BitsFloat(w[14]));
    cycleAt()->SetFlipped(uint8_t(w[15]));
    cycleAt()->SetTurnAngle(BitsFloat(w[16])); // 27 before 23-26
    cycleAt()->SetChangePeriod(BitsFloat(w[17]));
    cycleAt()->SetRateFrom(BitsFloat(w[18]));
    cycleAt()->SetRateTo(BitsFloat(w[19]));
    cycleAt()->SetChangeLength(BitsFloat(w[20]));
    Cycles().push_back(cycle);
    return cycle.Get();
}

// 0x9fd6b0.
void *cActiveAnimLoco::AddSlotCycles(void *link, float rate, float length)
{
    void *last = link;
    for (unsigned i = 0; i < kSlots; ++i) {
        if (!AboveS(BitsFloat(mSlotValues[i]), 0.0f) || !mSlotObjects[i]) continue;
        UntypedFaceRef cycle;
        CreateCycle(cycle);
        // Receivers: cILocoCycle (the cycle as it is now).
        auto cycleAt = [&] { return reinterpret_cast<cILocoCycle *>(cycle.Get()); };
        cycleAt()->SetResource(mSlotObjects[i]); // the object read again
        cycleAt()->SetSecondaryResource(nullptr);
        cycleAt()->SetFade(BitsFloat(WordAt(&mBlend)));
        cycleAt()->SetBegin(rate);
        cycleAt()->SetEnd(length);
        cycleAt()->SetStartSpeed(0.0f);
        cycleAt()->SetEndSpeed(BitsFloat(kOne));
        cycleAt()->SetLaps(0xffffffffu);
        cycleAt()->SetWeightFrom(BitsFloat(kOne));
        cycleAt()->SetWeightTo(0.0f);
        cycleAt()->SetScale(BitsFloat(mSlotValues[i])); // the value read again
        cycleAt()->SetSpeedFrom(0.0f);
        cycleAt()->SetSpeedTo(0.0f);
        cycleAt()->SetChangeAt(BitsFloat(kMax));
        cycleAt()->SetPhaseFrom(0.0f);
        cycleAt()->SetPhaseTo(0.0f);
        cycleAt()->SetFlipped(0);
        cycleAt()->SetTurnAngle(0.0f);
        Cycles().push_back(cycle);             // pushed before the link
        reinterpret_cast<cILocoCycle *>(last)->SetLinked(cycleAt()); // linked after the last
        last = cycle.Get();                    // the cycle read after the link
    }
    return last;
}

// 0x9f9b80.
uint32_t cActiveAnimLoco::Advance(int32_t now)
{
    if (now == mTime) return 0;
    mTime = now;
    UntypedFaceRef set;
    void *const source = Owner(); // the object's face, through its vbptr
    set.Reset();
    void *queried = nullptr;
    access::Unknown(source)->QueryInterface(kSetIid, &queried);
    set.Adopt(static_cast<cIUntypedFace *>(queried));
    As<cIChoreoRequest>(access::Face(set.Get()))->Update(int32_t(now)); // the request's face
    void *const target = As<ifaces::cIChoreoHandler>(OwnerList())->Owner(); // the face's vbptr read again; receiver: the owner list
    uint8_t any = 0;
    size_t count = Cycles().size();
    for (size_t i = 0; i < count; ++i)
        any |= uint8_t(access::CycleAt(*this, int32_t(i))->Update(now, target, set.Get()));
    if (any) {
        static_cast<cIChoreoQueue *>(target)->Update(now, 0, true, false, 2);
        count = Cycles().size();
    }
    const uint8_t flag = As<cIChoreoRequest>(access::Face(set.Get()))->IsDone();
    bool found = false;
    for (size_t i = 0; i < count; ++i) {
        cILocoCycle *const cycle = access::CycleAt(*this, int32_t(i));
        const float weight = cycle->WeightOut();
        if ((AboveS(0.0f, weight) || flag) && !cycle->Inner()) cycle->Clear(); // not kept: cleared
        else if (cycle->Resource() || cycle->SecondaryResource()) found = true;
    }
    if (!found) {
        As<cIChoreoRequest>(access::Face(set.Get()))->SetEndMode(2); // 13 before 60
        As<cIChoreoRequest>(access::Face(set.Get()))->IsDone();
    }
    return 0;
}

// 0x9fd2e0.
void cActiveAnimLoco::MarkCycles(uint32_t pick)
{
    const int32_t last = int32_t(Cycles().size()) - 1;
    bool marking = true;
    float longest = 0.0f;
    void *picked = nullptr;
    for (int32_t i = last; i >= 0; --i) {
        cILocoCycle *const cycle = access::CycleAt(*this, i);
        if (cycle->Inner()) continue; // kept
        // the kind: the cycle's resource (asked twice) answering its Kind
        const uint32_t kind = cycle->Resource() ? As<ifaces::cIAnimResourceConst>(cycle->Resource())->Kind() : 0;
        if (marking) {
            cycle->SetMark(1);
            if (kind != 9) marking = kind == 10;
            longest = MaxS(cycle->Scale(), longest); // the length after the mark
        }
        if (uint8_t(pick) && !picked && kind - 100 <= 99) picked = cycle;
    }
    for (int32_t i = last; i >= 0; --i) {
        cILocoCycle *const cycle = access::CycleAt(*this, i);
        if (cycle->Mark() && longest > cycle->Scale()) cycle->SetMark(0);
    }
    if (!picked) return;
    for (int32_t i = last; i >= 0; --i) {
        cILocoCycle *const cycle = access::CycleAt(*this, i);
        if (cycle->Inner()) cycle->SetPickedCycle(picked); // the kept ones are handed the pick
    }
}

// 0x9feb50.
void cActiveAnimLoco::AddTime(int32_t delta)
{
    if (mTime != kNoTime) mTime = int32_t(uint32_t(mTime) + uint32_t(delta));
    const size_t count = Cycles().size();
    for (size_t i = 0; i < count; ++i) access::CycleAt(*this, int32_t(i))->AddToCounter(delta);
    cActiveAnim::AddTime(delta); // 0x300a0, called directly: an empty body
}

// 0x9fd900.
bool cActiveAnimLoco::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cActiveAnim::QueryInterface(riid, ppv);
    *ppv = static_cast<cIActiveAnimLoco *>(this);
    AddRef(); // the object's unknown
    return true;
}

// 0x9fd2c0.
void cActiveAnimLoco::Clear()
{
    ClearCycles(); // the primary vtable read again for slot 10
    ClearSlots();
}

// ---- slots 15 and 16: a turn in place and a short straight blend ----

namespace {

constexpr float kPi = 3.14159265f, kTwoPi = 6.28318531f;
constexpr float kQuarterPi = 0.785398185f;
constexpr float kWrapAbove = 2.984513f;       // the heading difference is wrapped into [-pi, 0.95 pi]
constexpr float kLongBlendOut = 233.33333f;   // ms, the source blend's in time, and its out time with no end key
constexpr float kShortBlendOut = 140.0f;      // ms, the source blend's out time with an end key
// Two .data floats only these slots read (0xa10668b0 and 0xa1066734; nothing in the image writes them): the turn's time
// per unit of the cycle's value, and the straight blend's time per unit of its cycles' times.
constexpr float kTurnTime = 1.6f, kBlendTime = 1.4f;

// a * b + add on the x87 with a in the register (a float function's result), b and add in memory (`fmul dword [b]`,
// `fadd dword [add]`, `fstp dword`), each step at the thread's precision; of two NaNs at a step, the x87's pick.
float MulAddKept(float reg, float mem, float add)
{
    using nGZCompGeom::convex::X87Pick;
    const X87Rounding rounding;
    const double r = reg, m = mem, a = add;
    const double product = r != r && m != m ? X87Pick(r, m) : AtPrecision(r * m);
    return StoreFloat(product != product && a != a ? X87Pick(product, a) : AtPrecision(product + a));
}

// Defined with Update's helpers below.
ifaces::cILocoSet *SetOf(cActiveAnimLoco &self);
cActiveAnimLoco::CycleSettings Settings(void *first, void *second, float a, float b, float c, float d, int32_t laps,
                                        float e, float f, float g, float h, float i, float j, float k, float l,
                                        uint32_t flag, float m, float n, float o, float p, float q);

} // namespace

// 0x9fa6d0.
bool cActiveAnimLoco::TurnToward(void *requestObject, float scale, float start, float phase)
{
    using ifaces::cIAnimResourceConst;
    auto *const request = As<ifaces::cIChoreoRequestLoco>(requestObject);
    const float endHeading = request->EndHeading();
    float turn = x87::SubStored(endHeading, request->StartHeading());
    while (AboveS(-kPi, turn)) turn = Add(turn, kTwoPi);
    while (AboveS(turn, kWrapAbove)) turn = Sub(turn, kTwoPi);
    void *first = nullptr, *second = nullptr;
    float value = 1.0f;
    float rate; // both rates into the one local, never read
    uint8_t found = 0;
    FindCyclePair(scale, 8, turn, 0.0f, &first, &second, &value, &rate, &rate, &found); // the answer dropped
    if (!first) return false;
    // ORIGINAL-BUG: the found flag is pushed as the whole stack word its byte lives in (the upper three bytes whatever
    // the stack held there); the new cycle's slot 21 reads the byte.
    void *const cycle = AddCycle(Settings(first, nullptr, start, start, phase, 1.0f, 1, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                          FLT_MAX, start, start, found, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f));
    AddSlotCycles(cycle, start, start);
    request->SetEndPhase(As<cIAnimResourceConst>(first)->Phase(found));
    const float time = Mul(kTurnTime, value);
    request->SetBlend(nullptr);
    request->SetDurationMs(time);
    UntypedFaceRef blend;
    auto *const face = As<cIChoreoRequest>(access::Face(requestObject));
    nGZSceneGraph::MakeAnimationBlend(reinterpret_cast<void **>(blend.Address()), first, MulKept(face->Rate(), time), 1,
                                      phase, 1.0f, 0, kLongBlendOut, kLongBlendOut, 0.001f, 1.0f, 0.001f);
    face->SetBlend(reinterpret_cast<cIBlendFunction2 *>(blend.Get()));
    face->SetWeight(0.001f);
    request->SetState(1);
    return true;
}

// 0x9fa0e0.
bool cActiveAnimLoco::BlendFromSource(void *requestObject, float scale, float start, float distance,
                                      const float *offset)
{
    using ifaces::cIAnimResourceConst;
    using nGZCompGeom::convex::Negated;
    auto *const request = As<ifaces::cIChoreoRequestLoco>(requestObject);
    int32_t taken = 0;
    float weights[2] = {}, firstRate[2] = {}, secondRate[2] = {}, signedTurn[2] = {}, value[2] = {1.0f, 1.0f};
    void *first[2] = {}, *second[2] = {};
    uint32_t state = 3;
    uint8_t flipped = 0;     // any taken pair's found byte
    float difference = 0.0f; // the first pair's turn from the heading, wrapped into [-pi, pi]
    float heading = Atan2(Negated(offset[0]), offset[1]);
    // Up to two pairs of kind 9: the first at the displacement's heading, the second (when the first pair's turn is
    // off by more than 0.01) at its turn plus or less a quarter turn.
    for (int i = 0; i < 2; ++i) {
        uint8_t found = 0;
        const float turn = FindCyclePair(scale, 9, heading, 0.0f, &first[i], &second[i], &value[i], &firstRate[i],
                                         &secondRate[i], &found);
        if (first[i]) {
            if (AboveS(distance, secondRate[i])) continue; // the pair cannot cover the distance
            ++taken;
            flipped |= found;
            weights[i] = 1.0f;
            signedTurn[i] = flipped ? Negated(turn) : turn;
            if (AboveS(firstRate[i], distance)) { // the first cycle overshoots: blend from the still pose
                state = 2;
                secondRate[i] = firstRate[i];
                int32_t still = mMark1;
                if (still == -1) still = mMark0;
                if (still == -1) {
                    second[i] = nullptr;
                } else {
                    second[i] = first[i];
                    first[i] = SetOf(*this)->At(still);
                    firstRate[i] = 0.0f;
                }
            }
        }
        if (i != 0) continue;
        difference = Sub(heading, turn);
        while (AboveS(difference, kPi)) difference = Sub(difference, kTwoPi);
        while (AboveS(-kPi, difference)) difference = Add(difference, kTwoPi);
        if (AboveS(-0.01f, difference)) {
            heading = Sub(turn, kQuarterPi);
        } else if (AboveS(difference, 0.01f)) {
            heading = Add(turn, kQuarterPi);
        } else {
            difference = 0.0f;
            break;
        }
    }
    if (taken == 0) return false;
    if (taken == 2) { // the pairs weighed by the first's turn off the heading, in quarter turns
        if (AboveS(0.0f, difference)) difference = Negated(difference);
        weights[1] = Div(difference, kQuarterPi);
        weights[0] = Sub(1.0f, weights[1]);
    }

    // Each weighted pair's cycles: the place of the distance between their rates as the second's weight; their times
    // summed by those weights.
    float ratio = 0.0f, time = 0.0f, weightSum = 0.0f;
    for (int i = 0; i < 2; ++i) {
        if (!AboveS(weights[i], 0.0f)) continue;
        float toSecond = 0.0f;
        if (firstRate[i] != secondRate[i]) toSecond = Div(Sub(distance, firstRate[i]), Sub(secondRate[i], firstRate[i]));
        const float toFirst = Sub(1.0f, toSecond);
        time = MulAddKept(As<cIAnimResourceConst>(first[i])->Time(), toFirst, time);
        weightSum = Add(toFirst, weightSum);
        if (second[i]) {
            time = MulAddKept(As<cIAnimResourceConst>(second[i])->Time(), toSecond, time);
            weightSum = Add(toSecond, weightSum);
        }
        if (ratio == 0.0f) ratio = value[i];
        const float end = Add(start, distance);
        // ORIGINAL-BUG: the flag goes as its whole stack word, as in slot 15.
        void *const cycle = AddCycle(Settings(first[i], second[i], start, end, 0.0f, 1.0f, 1, toFirst, toSecond,
                                              weights[i], distance, distance, FLT_MAX, start, end, flipped,
                                              signedTurn[i], 0.0f, 0.0f, 0.0f, 0.0f));
        AddSlotCycles(cycle, start, end);
        request->SetEndPhase(As<cIAnimResourceConst>(first[i])->Phase(flipped));
    }
    request->SetBlend(nullptr);
    float blendTime = Div(Mul(time, kBlendTime), weightSum);
    if (ratio != 0.0f) blendTime = Mul(blendTime, ratio);
    const float blendMs = Mul(blendTime, 1000.0f);
    request->SetDurationMs(blendMs);
    UntypedFaceRef blend;
    auto *const face = As<cIChoreoRequest>(access::Face(requestObject));
    const uint32_t spans = face->LoopCount();
    const float rate = face->Rate();
    nGZSceneGraph::MakeBlendForSource(reinterpret_cast<void **>(blend.Address()), distance, nullptr, blendMs, rate,
                                      int32_t(spans), 0.0f, 1.0f, 0, kLongBlendOut, kLongBlendOut, 0.001f, 1.0f,
                                      0.001f);
    face->SetBlend(reinterpret_cast<cIBlendFunction2 *>(blend.Get()));
    request->SetState(state);
    return true;
}

// ---- face slot 10, Update (0x9fab70), in its phases ----

namespace {

constexpr uint32_t kSourceIid = 0xdc152dbf; // what the owner list is asked for: the locomotion source (its slot 3: the set)
constexpr uint32_t kCheckIid = 0xe51c10f5;  // what the node's slot 18 answer is asked for (only its answer is read)
// The node's slot 77 answer under which the pairs' rates and lengths are not blended (slots 12-14 not asked) and the end
// pair's time is the blend of its two cycles'.
constexpr uint32_t kUnblended = 0x2fa18737;

// andps with 0x7fffffff (a NaN stays).
float Abs(float f) { return BitsFloat(FloatBits(f) & 0x7fffffffu); }
// cvttss2si (out of range or NaN: 0x80000000).
int32_t Truncated(float f) { return _mm_cvttss_si32(_mm_set_ss(f)); }
// mem / reg on the x87 (`fdivr dword [mem]`, `fstp dword`): the quotient rounded once in the x87's direction (at the
// default precision). No x87 pick between two NaNs: in Update and PlanFromRequest's speed factor the dividend is above
// zero, and in PlanFromRequest's end check a NaN quotient is only compared, so which NaN it is cannot be seen.
float DivStored(float mem, float reg)
{
    const X87Rounding rounding;
    return StoreFloat(AtPrecision(static_cast<double>(mem) / static_cast<double>(reg)));
}

// A counted member (an object counted through its virtual base) set to `object`: nothing when it is there already, else
// the new one counted, stored, then the old one released.
void SetCounted(void *&member, void *object)
{
    void *const old = member;
    if (object == old) return;
    if (object) access::Unknown(object)->AddRef();
    member = object;
    if (old) access::Unknown(old)->Release();
}

ifaces::cILocoSet *SetOf(cActiveAnimLoco &self) { return As<ifaces::cILocoSet>(self.mCycle); }
ifaces::cIAnimResourceConst *Resource(void *cycle) { return As<ifaces::cIAnimResourceConst>(cycle); }
float SlotValue(const cActiveAnimLoco &self, unsigned i) { return BitsFloat(self.mSlotValues[i]); }

// A pair of cycles slot 11 finds around a heading and phase (the start pair or the end pair).
struct CyclePair {
    void *first = nullptr, *second = nullptr;
    float value = 1.0f;                   // the first's value in the set
    float firstRate = 0.0f, secondRate = 0.0f; // each cycle's rate times the scale
    uint8_t flipped = 0;                  // the set's FindPose found byte (slot 21's byte of the new cycle)
};

// Per weighted slot: the moving cycles bracketing the speed (kind 100 + slot) and their scaled rates and lengths.
struct SlotBrackets {
    void *low[cActiveAnimLoco::kSlots] = {}, *high[cActiveAnimLoco::kSlots] = {};
    float lowRate[cActiveAnimLoco::kSlots] = {}, highRate[cActiveAnimLoco::kSlots] = {};
    float lowLength[cActiveAnimLoco::kSlots] = {}, highLength[cActiveAnimLoco::kSlots] = {};
};

// The plan's numbers, named by what they hold (distances along the path, rates as distance per cycle).
// "Rate" here is what a cycle's slot 39 answers times the node's scale: the distance one cycle covers.
struct LocoPlan {
    ifaces::cIChoreoRequestLoco *request = nullptr;
    cIChoreoRequest *requestFace = nullptr; // the request's cIChoreoRequest face (its vbptr, word 2)
    ifaces::cIPath *path = nullptr;
    bool unblended = false; // the node's slot 77 answered kUnblended
    float scale = 0.0f;     // the node's slot 67
    // The path (ReadPath).
    float pathLength = 0.0f;        // the path's slot 22
    float from = 0.0f, to = 0.0f;   // the request's start and end fractions along the path (its +0x2c, +0x30)
    uint32_t spans = 0;             // the times the path is walked (its +0x48)
    float distance = 0.0f;          // how far the walk goes
    float start = 0.0f, end = 0.0f; // where it starts and ends along the path
    float startHeading = 0.0f, endHeading = 0.0f; // the path's headings there plus the request block's own
    // The keys and the start and end pairs.
    bool startKeyed = false, endKeyed = false; // the request's start and end keys are set (>= 0)
    float startPhase = 0.0f;                   // the request's start phase
    float poseTarget = 0.0f;                   // the phase the pairs are looked up at (0 or 0.5), alternated later
    float endTurn = 0.0f;                      // the end pair's heading from the path's end heading
    CyclePair startPair, endPair;
    float speed = 0.0f;
    ifaces::cIBlendFunction2 *speedBlend = nullptr; // the request's speed blend (Update holds it)
    // The weighted slots' moving cycles.
    SlotBrackets brackets;
    bool weighted = false; // some bracketed slot has weight
    float lowRate = 0.0f, highRate = 0.0f, lowLength = 0.0f, highLength = 0.0f; // the slots' blends
    bool startBlended = false, endBlended = false; // slot 13 blended the pairs' rates over the slots' lengths
    float startBlendLow = 0.0f, startBlendHigh = 0.0f, endBlendLow = 0.0f, endBlendHigh = 0.0f;
    // The split of the distance.
    float firstSum = 0.0f, secondSum = 0.0f;    // the pairs' first rates summed, and their second rates
    float startWeight = 1.0f, endWeight = 1.0f; // the pairs' first cycles' weights
    float lowWeight = 1.0f, highWeight = 0.0f;  // the moving cycles' weights
    float startPart = 0.0f, endPart = 0.0f;     // the distance the start and end pairs cover
    float moveRate = 0.0f, moveLength = 0.0f;   // the moving cycles' blended rate and length
    float cycles = 0.0f;                        // the moving part in cycles (halves)
    float hold = 0.0f;                          // the cycles the moving part is held for
    float rest = 0.0f;                          // the distance left after the cycles (0 below 0.001)
    // The timing.
    float ratio = 1.0f, blendTime = 0.0f;
    float startTime = 0.0f, endTime = 0.0f; // the pairs' times
    float endRate = 0.0f;                   // the moving rate the end pair's weight blends
    float easeIn = 0.0f, easeOut = 0.0f, inTime = 0.0f, outTime = 0.0f;
    float firstPhase = 0.0f, lastPhase = 0.0f; // the moving cycles' phase at the start and at the end
    int32_t laps = 1;
};

cActiveAnimLoco::CycleSettings Settings(void *first, void *second, float a, float b, float c, float d, int32_t laps,
                                        float e, float f, float g, float h, float i, float j, float k, float l,
                                        uint32_t flag, float m, float n, float o, float p, float q)
{
    return {{uint32_t(uintptr_t(first)), uint32_t(uintptr_t(second)), FloatBits(a), FloatBits(b), FloatBits(c),
             FloatBits(d), uint32_t(laps), FloatBits(e), FloatBits(f), FloatBits(g), FloatBits(h), FloatBits(i),
             FloatBits(j), FloatBits(k), FloatBits(l), flag, FloatBits(m), FloatBits(n), FloatBits(o), FloatBits(p),
             FloatBits(q)}};
}

// The path's numbers from the request's face: where the walk starts and ends along the path and how far it goes, and the
// headings there (the path's slot 20 plus the request block's own heading; only for a path of positive length).
void ReadPath(LocoPlan &plan)
{
    const float length = static_cast<float>(plan.path->Length());
    const float from = plan.requestFace->Progress();
    const float to = plan.requestFace->ProgressEnd();
    const uint32_t spans = plan.requestFace->LoopCount();
    const float spanCount = static_cast<float>(static_cast<double>(spans));
    plan.distance = MaxS(0.0f, Mul(Sub(Add(Sub(to, from), spanCount), 1.0f), length));
    plan.start = Mul(from, length);
    plan.end = MaxS(0.0f, Sub(plan.distance, Mul(Sub(1.0f, to), length)));
    plan.pathLength = length;
    plan.spans = spans;
    plan.from = from;
    plan.to = to;
    const float *const block = reinterpret_cast<const float *>(plan.requestFace->AttachTransform());
    static const float kForward[3] = {0.0f, 1.0f, 0.0f}, kSide[3] = {1.0f, 0.0f, 0.0f};
    const float own = HeadingOf(block + 3, kForward, kSide);
    plan.startHeading = own;
    plan.endHeading = own;
    if (length > 0.0f) {
        plan.startHeading = x87::AddStored(plan.path->StrategyHeading(plan.start), own);
        plan.endHeading = x87::AddStored(plan.path->StrategyHeading(plan.end), own);
    }
}

// a - b on the x87 with a in the register (a float function's result) and b in memory (`fsub dword [b]`, `fstp dword`):
// x87::SubStoredFromRegister, with the x87's pick of two NaNs (the result is kept here).
float SubFromRegister(float a, float b)
{
    if (a != a && b != b) return static_cast<float>(nGZCompGeom::convex::X87Pick(a, b));
    return x87::SubStoredFromRegister(a, b);
}

// The slots' weights from the request (its slot 32, each added to the sum) and each slot's object (the set's entry of
// kind 200 + slot, counted), then the weights scaled to sum to 1 when the sum is above zero.
void WeighSlots(cActiveAnimLoco &self, const LocoPlan &plan)
{
    float sum = 0.0f;
    for (unsigned i = 0; i < cActiveAnimLoco::kSlots; ++i) {
        const float weight = plan.request->SlotWeight(int32_t(i));
        self.mSlotValues[i] = FloatBits(weight);
        sum = Add(weight, sum);
        const int32_t index = SetOf(self)->FindNext(int32_t(i) + 200, -1);
        if (index != -1) SetCounted(self.mSlotObjects[i], SetOf(self)->At(index));
    }
    if (!AboveS(sum, 0.0f)) return;
    const float inverse = Div(1.0f, sum);
    for (unsigned i = 0; i < cActiveAnimLoco::kSlots; ++i) self.mSlotValues[i] = FloatBits(Mul(SlotValue(self, i), inverse));
}

// A walk shorter than one unit along a straight single span, whose end heading is the start's (within 0.01 after the
// difference is wrapped): slot 16 blends it from the source, handed the path's displacement turned back by the request's
// turn. True when slot 16 took it.
bool StraightBlend(cActiveAnimLoco &self, const LocoPlan &plan)
{
    float first[3], second[3];
    plan.path->StrategyPosition(first, plan.start); // the point at `start`
    plan.path->StrategyPosition(second, plan.end);
    const float offset[3] = {Sub(second[0], first[0]), Sub(second[1], first[1]), Sub(second[2], first[2])};
    const float length =
        Root(Add(Add(Mul(offset[1], offset[1]), Mul(offset[0], offset[0])), Mul(offset[2], offset[2])));
    if (!AboveS(0.02f, Abs(Sub(length, plan.distance)))) return false;
    const float endHeading = plan.request->EndHeading();
    float turn = x87::SubStored(endHeading, plan.request->StartHeading());
    while (AboveS(-kPi, turn)) turn = Add(turn, kTwoPi);
    while (AboveS(turn, kWrapAbove)) turn = Sub(turn, kTwoPi);
    if (!AboveS(0.01f, Abs(turn))) return false;
    static const float kUp[3] = {0.0f, 0.0f, 1.0f};
    float rotation[4], turned[3];
    nGZSceneGraph::QuatFromAxisAngle(rotation, kUp, 1, nGZCompGeom::convex::Negated(plan.request->Turn()));
    nGZSceneGraph::QuatRotate(turned, offset, rotation);
    return self.BlendFromSource(plan.request, plan.scale, plan.start, plan.distance, turned);
}

// The start pair (kind 6, at the start's turn from the path when the walk starts at the path's start) unless the start is
// keyed, and the end pair (kind 7, at the end's turn when it ends at the path's end) unless the end is keyed; both at the
// pose phase 0, or 0.5 for a start phase in (0, 0.5].
void FindPairs(cActiveAnimLoco &self, LocoPlan &plan)
{
    plan.startPhase = plan.request->StartPhase();
    plan.poseTarget = (plan.startPhase == 0.0f || AboveS(plan.startPhase, 0.5f)) ? 0.0f : 0.5f;
    CyclePair &start = plan.startPair;
    if (!plan.startKeyed) {
        const float turn = plan.from == 0.0f ? x87::SubStored(plan.startHeading, plan.request->StartHeading()) : 0.0f;
        self.FindCyclePair(plan.scale, 6, turn, plan.poseTarget, &start.first, &start.second, &start.value,
                           &start.firstRate, &start.secondRate, &start.flipped);
    }
    CyclePair &end = plan.endPair;
    plan.endTurn = plan.to == 1.0f ? SubFromRegister(plan.request->EndHeading(), plan.endHeading) : 0.0f;
    if (!plan.endKeyed)
        self.FindCyclePair(plan.scale, 7, plan.endTurn, plan.poseTarget, &end.first, &end.second, &end.value,
                           &end.firstRate, &end.secondRate, &end.flipped);
}

// For slot 0 and each slot with weight (0 >= weight false: a NaN weight counts), the set's moving cycles of kind 100 +
// slot bracketing the speed (one, or two): each one's rate and length.
void BracketSlots(cActiveAnimLoco &self, LocoPlan &plan)
{
    SlotBrackets &b = plan.brackets;
    for (unsigned i = 0; i < cActiveAnimLoco::kSlots; ++i) {
        if (i != 0 && 0.0f >= SlotValue(self, i)) continue;
        int32_t low = -1, high = -1;
        SetOf(self)->Bracket(int32_t(i) + 100, plan.speed, &low, &high);
        if (low == -1) continue;
        ifaces::cIAnimResourceConst *const lowCycle = SetOf(self)->At(low);
        b.low[i] = lowCycle;
        b.lowRate[i] = b.highRate[i] = MulKept(lowCycle->Rate(), plan.scale);
        b.lowLength[i] = b.highLength[i] = lowCycle->Length();
        if (high == -1) continue;
        ifaces::cIAnimResourceConst *const highCycle = SetOf(self)->At(high);
        b.high[i] = highCycle;
        b.highRate[i] = MulKept(highCycle->Rate(), plan.scale);
        b.highLength[i] = highCycle->Length();
    }
}

// The bracketed slots' weights (a slot with no cycle loses its weight; with no weight left, slot 0 takes it all when it
// has a cycle) scaled to sum to 1, and the moving cycles' rates and lengths blended by them. Then, unless the node is
// unblended, each pair's rates blended over those lengths (slot 13).
void BlendSlots(cActiveAnimLoco &self, LocoPlan &plan)
{
    SlotBrackets &b = plan.brackets;
    float sum = 0.0f;
    for (unsigned k = 0; k < cActiveAnimLoco::kSlots; ++k) {
        if (b.low[k]) sum = Add(SlotValue(self, k), sum);
        else self.mSlotValues[k] = 0;
    }
    if (sum == 0.0f && b.low[0]) {
        self.mSlotValues[0] = kOne;
        sum = 1.0f;
    } else if (!AboveS(sum, 0.0f)) {
        return;
    }
    plan.weighted = true;
    const float inverse = Div(1.0f, sum);
    for (unsigned k = 0; k < cActiveAnimLoco::kSlots; ++k) {
        const float weight = Mul(inverse, SlotValue(self, k));
        self.mSlotValues[k] = FloatBits(weight);
        plan.lowRate = Add(plan.lowRate, Mul(weight, b.lowRate[k]));
        plan.highRate = Add(plan.highRate, Mul(weight, b.highRate[k]));
        plan.highLength = Add(plan.highLength, Mul(weight, b.highLength[k]));
        plan.lowLength = Add(plan.lowLength, Mul(weight, b.lowLength[k]));
    }
    if (!plan.unblended)
        plan.startBlended = self.BlendRates(plan.startPair.first, plan.startPair.second, plan.lowLength,
                                            plan.highLength, &plan.startBlendLow, &plan.startBlendHigh);
    if (!plan.unblended)
        plan.endBlended = self.BlendRates(plan.endPair.first, plan.endPair.second, plan.lowLength, plan.highLength,
                                          &plan.endBlendLow, &plan.endBlendHigh);
}

// A walk no longer than 0.9 of the pairs' second rates (state 5): the pairs alone, weighted toward their first cycles
// as the distance nears the first rates' sum; when it reaches that sum, the moving cycles' weights from where each
// pair's blend lies in the moving lengths (slot 12, both asked), else the distance shared in the parts' proportion.
void SplitShort(cActiveAnimLoco &self, LocoPlan &plan)
{
    plan.request->SetState(5);
    const CyclePair &start = plan.startPair, &end = plan.endPair;
    float weight = 1.0f;
    if (AboveS(plan.secondSum, plan.firstSum))
        weight = MinS(1.0f, Sub(1.0f, Div(Sub(plan.distance, plan.firstSum), Sub(plan.secondSum, plan.firstSum))));
    plan.startWeight = plan.endWeight = weight;
    plan.lowWeight = plan.highWeight = 0.0f;
    plan.startPart = Add(Mul(weight, start.firstRate), Mul(Sub(1.0f, weight), start.secondRate));
    plan.endPart = Add(Mul(weight, end.firstRate), Mul(Sub(1.0f, weight), end.secondRate));
    if (plan.distance >= plan.firstSum) {
        float startPlace = 0.0f, endPlace = 0.0f;
        const bool startPlaced = !plan.unblended && self.BlendPlace(start.first, start.second, plan.startPart,
                                                                     plan.lowLength, plan.highLength, &startPlace);
        const bool endPlaced = !plan.unblended && self.BlendPlace(end.first, end.second, plan.endPart, plan.lowLength,
                                                                   plan.highLength, &endPlace);
        if (startPlaced && endPlaced) {
            plan.lowWeight = Mul(Add(endPlace, startPlace), 0.5f);
            plan.highWeight = Sub(1.0f, plan.lowWeight);
            plan.moveRate = Add(Mul(plan.highRate, plan.highWeight), Mul(plan.lowRate, plan.lowWeight));
            plan.moveLength = Add(Mul(plan.highLength, plan.highWeight), Mul(plan.lowLength, plan.lowWeight));
        }
    } else {
        plan.startPart = Div(Mul(plan.startPart, plan.distance), Add(plan.endPart, plan.startPart));
        plan.endPart = Sub(plan.distance, plan.startPart);
    }
}

// A longer walk: the moving part between the pairs in half cycles (each pair's rates blended by slot 13 first), the
// end pair looked up again at the phase the halves leave (at most two more halves while the walk falls short), then the
// moving cycles' weights and the end pair's from where the distance lies between the low and high moving rates.
void SplitLong(cActiveAnimLoco &self, LocoPlan &plan)
{
    CyclePair &start = plan.startPair, &end = plan.endPair;
    if (plan.startBlended) {
        start.firstRate = plan.startBlendLow;
        start.secondRate = plan.startBlendHigh;
    }
    if (plan.endBlended) {
        end.firstRate = plan.endBlendLow;
        end.secondRate = plan.endBlendHigh;
    }
    const float rest = Sub(Sub(plan.distance, start.secondRate), end.secondRate);
    float startOffset = 0.0f;
    if (plan.startKeyed) {
        startOffset = Sub(1.0f, plan.startPhase);
        if (startOffset >= 0.5f) startOffset = Sub(startOffset, 0.5f);
    }
    float endOffset = 0.0f;
    if (plan.endKeyed) {
        float phase = plan.request->EndPhase();
        while (phase >= 0.5f) phase = Sub(phase, 0.5f);
        endOffset = phase;
    }
    const float halves =
        MaxS(0.0f, Div(Sub(rest, Mul(Add(endOffset, startOffset), plan.highRate)), Mul(plan.highRate, 0.5f)));
    int32_t count = Truncated(halves);
    if (!(Sub(halves, static_cast<float>(count)) == 0.0f)) ++count;
    plan.cycles = Add(Add(Mul(static_cast<float>(count), 0.5f), startOffset), endOffset);
    if (end.first) {
        for (int tries = 0; tries < 2; ++tries, ++count) {
            if (count & 1) plan.poseTarget = Abs(Sub(plan.poseTarget, 0.5f));
            self.FindCyclePair(plan.scale, 7, plan.endTurn, plan.poseTarget, &end.first, &end.second, &end.value,
                               &end.firstRate, &end.secondRate, &end.flipped);
            float low, high;
            if (!plan.unblended &&
                self.BlendRates(end.first, end.second, plan.lowLength, plan.highLength, &low, &high)) {
                end.firstRate = low;
                end.secondRate = high;
            }
            if (Add(Add(Mul(plan.cycles, plan.highRate), start.secondRate), end.secondRate) >= plan.distance) break;
            plan.cycles = Add(plan.cycles, 0.5f);
            plan.poseTarget = Abs(Sub(plan.poseTarget, 0.5f));
        }
    }
    plan.hold = plan.cycles;
    const float lowReach = Add(Add(Mul(plan.cycles, plan.lowRate), start.firstRate), end.firstRate);
    const float highReach = Add(Add(Mul(plan.cycles, plan.highRate), start.secondRate), end.secondRate);
    float lowWeight;
    if (AboveS(highReach, lowReach)) {
        const float place = Div(Sub(highReach, plan.distance), Sub(highReach, lowReach));
        float weight;
        if (AboveS(place, 0.3f) && plan.cycles >= 0.5f) {
            // Half a cycle fewer, the end pair eased toward its second cycle until the moving weight is not negative.
            plan.hold = Sub(plan.cycles, 0.5f);
            plan.endWeight = 1.0f;
            const float held = Add(plan.hold, 0.25f);
            const float heldHigh = Mul(held, plan.highRate);
            const float across =
                Add(Mul(Sub(plan.lowRate, plan.highRate), held), Sub(start.firstRate, start.secondRate));
            weight = Div(Sub(Sub(Sub(Sub(plan.distance, end.firstRate), start.secondRate), heldHigh),
                             Mul(plan.lowRate, 0.25f)),
                         across);
            for (int step = 1; AboveS(0.0f, weight) && step <= 10; ++step) {
                const float endWeight = Sub(1.0f, Div(static_cast<float>(step), 10.0f));
                plan.endWeight = endWeight;
                const float quarter =
                    Mul(Add(Mul(Sub(1.0f, endWeight), plan.highRate), Mul(plan.lowRate, endWeight)), 0.25f);
                const float endPart =
                    Add(Mul(endWeight, end.firstRate), Mul(Sub(1.0f, endWeight), end.secondRate));
                weight = Div(Sub(Sub(Sub(Sub(plan.distance, endPart), start.secondRate), heldHigh), quarter), across);
            }
        } else {
            plan.endWeight = place;
            weight = place;
        }
        lowWeight = MinS(1.0f, MaxS(0.0f, weight));
        plan.lowWeight = lowWeight;
        plan.highWeight = Sub(1.0f, lowWeight);
    } else {
        lowWeight = plan.lowWeight;
    }
    plan.startWeight = lowWeight;
    plan.moveRate = Add(Mul(plan.highRate, plan.highWeight), Mul(plan.lowRate, lowWeight));
    plan.moveLength = Add(Mul(plan.highLength, plan.highWeight), Mul(plan.lowLength, lowWeight));
    plan.startPart = Add(Mul(Sub(1.0f, lowWeight), start.secondRate), Mul(lowWeight, start.firstRate));
    plan.endPart = Add(Mul(Sub(1.0f, plan.endWeight), end.secondRate), Mul(plan.endWeight, end.firstRate));
    plan.rest = Sub(Sub(Sub(plan.distance, plan.startPart), Mul(plan.hold, plan.moveRate)), plan.endPart);
    if (_mm_comigt_sd(_mm_set_sd(0.001), _mm_set_sd(static_cast<double>(plan.rest)))) plan.rest = 0.0f;
}

// The time scale (the speed over the set's longest moving cycle's) and the blend time: the pairs' values times the
// set's longest still cycle's share, plus the speed's, by how far the distance goes past 0.9 of the second rates toward
// 4. The cycles' blend (+0xf0) is 0.2, or less for a short pair part.
void Timing(cActiveAnimLoco &self, LocoPlan &plan)
{
    plan.ratio = AboveS(plan.speed, 0.0f) ? DivStored(plan.speed, SetOf(self)->Longest100()) : 1.0f;
    const float near = Mul(plan.secondSum, 0.9f);
    const float past = Div(Sub(plan.distance, near), Sub(4.0f, near));
    float fraction;
    if (AboveS(0.0f, past)) {
        fraction = 0.0f;
        plan.ratio = Div(plan.ratio, Sub(1.0f, past));
    } else {
        fraction = MinS(1.0f, past);
    }
    const float still = SetOf(self)->LongestStill();
    self.mBlend = 0.2f;
    const float stillPart = MulKept(still, Sub(1.0f, fraction));
    plan.blendTime = Add(Mul(Mul(Add(plan.endPair.value, plan.startPair.value), stillPart), 0.5f),
                         Mul(fraction, plan.speed));
    float blend = 0.2f;
    if (plan.startPair.first) {
        const float part = Mul(plan.startPart, 0.95f);
        if (AboveS(0.2f, part)) self.mBlend = blend = part;
    }
    if (plan.endPair.first) {
        const float part = Mul(plan.endPart, 0.95f);
        if (AboveS(blend, part)) self.mBlend = part;
    }
}

// The start pair's cycle (its weight from where the moving length lies between its cycles, slot 14, unless unblended or
// in state 5) and the slot cycles after it, over the start part; and the start pair's time.
void AddStartCycles(cActiveAnimLoco &self, LocoPlan &plan)
{
    const CyclePair &start = plan.startPair;
    if (!start.first) return;
    float weight;
    if (!plan.unblended && plan.request->State() != 5 &&
        self.LengthWeight(start.first, start.second, plan.moveLength, &weight))
        plan.startWeight = weight;
    const float time = Resource(start.second ? start.second : start.first)->Time();
    plan.startTime = Mul(Mul(plan.ratio, start.value), time);
    const float end = Add(plan.startPart, plan.start);
    void *const cycle = self.AddCycle(Settings(start.first, start.second, plan.start, end, 0.0f, 1.0f, 1,
                                               plan.startWeight, Sub(1.0f, plan.startWeight), 1.0f, plan.startPart,
                                               plan.startPart, FLT_MAX, plan.start, end, start.flipped, 0.0f, 0.0f,
                                               0.0f, 0.0f, 0.0f));
    self.AddSlotCycles(cycle, plan.start, end);
}

// The end pair's weight (slot 14 over the moving length, or the end part's blend of the slots' lengths when a rest is
// left) and its time (for the unblended node, its two cycles' times blended by the weight on the x87).
void EndPairTime(cActiveAnimLoco &self, LocoPlan &plan)
{
    const CyclePair &end = plan.endPair;
    const float other = Sub(1.0f, plan.endWeight);
    plan.endRate = Add(Mul(other, plan.highRate), Mul(plan.lowRate, plan.endWeight));
    if (!end.first) return;
    if (!plan.unblended && plan.request->State() != 5) {
        const float length = plan.rest == 0.0f
                                 ? plan.moveLength
                                 : Add(Mul(other, plan.highLength), Mul(plan.lowLength, plan.endWeight));
        float weight;
        if (self.LengthWeight(end.first, end.second, length, &weight)) plan.endWeight = weight;
    }
    float time;
    if (end.second && plan.unblended) {
        const float secondPart = MulKept(Resource(end.second)->Time(), Sub(1.0f, plan.endWeight));
        time = MulAddStored(Resource(end.first)->Time(), plan.endWeight, secondPart);
    } else {
        time = Resource(end.second ? end.second : end.first)->Time();
    }
    plan.endTime = Mul(Mul(plan.ratio, end.value), time);
}

// The ease in and out: a keyed start or end eases between the speed blend's first start (or last end) and the blend
// time, over at most two moving cycles' distance (or the rest, at the end) and at most half of what the pairs leave;
// otherwise a walk of more than one cycle (or a rest, at the end) eases over the longest still cycle's share.
void Eases(cActiveAnimLoco &self, LocoPlan &plan)
{
    const float half = MinS(2.0f, Mul(plan.cycles, 0.5f));
    const auto moving = [&] { return AboveS(half, 0.0f) ? Mul(half, plan.moveRate) : Mul(plan.moveRate, 0.5f); };
    const auto apart = [](float a, float b) {
        return _mm_comigt_sd(_mm_set_sd(static_cast<double>(Abs(Sub(a, b)))), _mm_set_sd(1e-5)) != 0;
    };
    if (plan.startKeyed) {
        const float first = plan.speedBlend ? plan.speedBlend->FirstStart() : plan.blendTime;
        plan.inTime = first;
        if (apart(first, plan.blendTime)) {
            float reach = moving();
            const float most =
                Mul(Sub(Sub(Sub(plan.distance, plan.rest), plan.startPart), plan.endPart), 0.5f);
            if (AboveS(reach, most)) reach = MaxS(0.0f, most);
            plan.easeIn = Div(Add(reach, reach), Add(first, plan.blendTime));
        }
    } else if (AboveS(plan.cycles, 1.0f)) {
        plan.inTime = MulAddStored(SetOf(self)->LongestStill(), 0.3f, Mul(plan.blendTime, 0.7f));
        plan.easeIn = Div(Mul(Add(half, half), plan.moveRate), Add(plan.inTime, plan.blendTime));
    }
    if (plan.endKeyed) {
        const float last = plan.speedBlend ? plan.speedBlend->LastEnd() : plan.blendTime;
        plan.outTime = last;
        if (apart(last, plan.blendTime)) {
            float reach = AboveS(plan.rest, 0.0f) ? plan.rest : moving();
            const float most = Mul(Sub(Sub(plan.distance, plan.startPart), plan.endPart), 0.5f);
            if (AboveS(reach, most)) reach = MaxS(0.0f, most);
            plan.easeOut = Div(Add(reach, reach), Add(last, plan.blendTime));
        }
    } else if (AboveS(plan.rest, 0.0f) || AboveS(plan.cycles, 1.0f)) {
        plan.outTime = MulAddStored(SetOf(self)->LongestStill(), 0.3f, Mul(plan.blendTime, 0.7f));
        plan.easeOut = AboveS(plan.rest, 0.0f)
                           ? Div(Add(plan.rest, plan.rest), Add(plan.outTime, plan.blendTime))
                           : Div(Mul(Add(half, half), plan.moveRate), Add(plan.outTime, plan.blendTime));
    }
}

// The moving cycles' phase at the start (the start key's phase; else the start pair's first cycle's end phase, half a
// cycle on when it was found flipped; else 0.5) and at the end (after the cycles, wrapped into (0, 1], each wrap a lap).
void CyclePhases(LocoPlan &plan)
{
    float first = 0.5f;
    if (plan.startKeyed) {
        first = plan.request->StartPhase();
    } else if (plan.startPair.first) {
        const float phase = Resource(plan.startPair.first)->PhaseFraction();
        if (plan.startPair.flipped) {
            const float on = Add(phase, 0.5f);
            first = Sub(on, static_cast<float>(Truncated(on)));
        } else {
            first = phase;
        }
    }
    plan.firstPhase = first;
    float last = Add(first, plan.cycles);
    plan.laps = 1;
    while (AboveS(last, 1.0f)) {
        last = Sub(last, 1.0f);
        ++plan.laps;
    }
    plan.lastPhase = last;
}

// How far a pair's cycle turns, as a share of a half turn the other way: max(0, (pi - |its slot 34|) / pi).
float Straightness(void *cycle) { return MaxS(0.0f, Div(Sub(kPi, Abs(Resource(cycle)->TurnAngle())), kPi)); }

// The moving cycles, one per weighted slot with a cycle, between the pairs: each overlapped into the pairs by 0.09 of
// the pair's part less half the blend (times its straightness), its phases moved to match; then, for a slot with two
// cycles, the set's two entries of kind 300 + slot handed to the new cycle (its slots 4, 5).
void AddMovingCycles(cActiveAnimLoco &self, const LocoPlan &plan)
{
    const SlotBrackets &b = plan.brackets;
    for (unsigned k = 0; k < cActiveAnimLoco::kSlots; ++k) {
        if (!AboveS(SlotValue(self, k), 0.0f) || !b.low[k]) continue;
        const float endStart = Sub(Add(plan.start, plan.distance), plan.endPart);
        float begin = Add(plan.startPart, plan.start);
        float phase = plan.firstPhase;
        int32_t laps = plan.laps;
        float lastPhase = plan.lastPhase;
        float finish = endStart;
        const float restEnd = plan.rest == 0.0f ? FLT_MAX : Sub(endStart, plan.rest);
        const float startBack = Sub(begin, Mul(plan.firstPhase, plan.moveRate));
        const float endBack = Sub(endStart, Mul(plan.lastPhase, plan.endRate));
        if (plan.startPair.first) {
            const float overlap =
                Mul(Mul(Sub(plan.startPart, Mul(self.mBlend, 0.5f)), 0.09f), Straightness(plan.startPair.first));
            begin = Sub(begin, overlap);
            phase = Sub(plan.firstPhase, Div(overlap, plan.moveRate));
            while (AboveS(0.0f, phase)) {
                phase = Add(phase, 1.0f);
                ++laps;
            }
        }
        if (plan.endPair.first) {
            const float overlap =
                Mul(Mul(Sub(plan.endPart, Mul(self.mBlend, 0.5f)), 0.09f), Straightness(plan.endPair.first));
            finish = Add(overlap, endStart);
            lastPhase = Add(Div(overlap, plan.endRate), plan.lastPhase);
            while (AboveS(lastPhase, 1.0f)) {
                lastPhase = Sub(lastPhase, 1.0f);
                ++laps;
            }
        }
        void *const cycle = self.AddCycle(Settings(b.low[k], b.high[k], begin, finish, phase, lastPhase, laps,
                                                   plan.lowWeight, plan.highWeight, SlotValue(self, k), plan.moveRate,
                                                   plan.endRate, restEnd, startBack, endBack, 0, 0.0f, plan.rest,
                                                   plan.blendTime, plan.outTime, plan.easeOut));
        if (!b.high[k]) continue;
        const int32_t index = SetOf(self)->FindNext(int32_t(k) + 300, -1);
        if (index == -1) continue;
        ifaces::cIAnimResourceConst *const first = SetOf(self)->At(index);
        const int32_t next = SetOf(self)->FindNext(int32_t(k) + 300, index);
        if (next == -1) continue;
        reinterpret_cast<cILocoCycle *>(cycle)->SetSideResource0(first);
        reinterpret_cast<cILocoCycle *>(cycle)->SetSideResource1(SetOf(self)->At(next));
    }
}

// The end pair's cycle and the slot cycles after it, over the end part, and the request's end phase (the end pair's
// first cycle's, or the moving cycles' last phase).
void AddEndCycles(cActiveAnimLoco &self, const LocoPlan &plan)
{
    const CyclePair &end = plan.endPair;
    if (!end.first) {
        plan.request->SetEndPhase(plan.lastPhase);
        return;
    }
    const float finish = Add(plan.start, plan.distance);
    const float begin = Sub(finish, plan.endPart);
    void *const cycle = self.AddCycle(Settings(end.first, end.second, begin, finish, 0.0f, 1.0f, 1, plan.endWeight,
                                               Sub(1.0f, plan.endWeight), 1.0f, plan.endPart, plan.endPart, FLT_MAX,
                                               begin, finish, end.flipped, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f));
    self.AddSlotCycles(cycle, begin, finish);
    plan.request->SetEndPhase(Resource(end.first)->Phase(end.flipped));
}

} // namespace

// 0x9fab70.
void cActiveAnimLoco::Update()
{
    // The counted locals, released in the reverse order at every exit.
    UntypedFaceRef request; // the owner's locomotion request
    UntypedFaceRef node;    // the owner's node (its slot 28)
    cActiveAnim::Ref check;       // the node's answer to kCheckIid (only whether it answers)
    UntypedFaceRef source;  // the owner list's locomotion source
    UntypedFaceRef blend;   // the request's speed blend, then the transition blend made here
    UntypedFaceRef sourceBlend;

    void *const owner = Owner();
    request.Reset();
    void *queried = nullptr;
    access::Unknown(owner)->QueryInterface(kSetIid, &queried);
    request.Adopt(static_cast<cIUntypedFace *>(queried));
    LocoPlan plan;
    plan.request = As<ifaces::cIChoreoRequestLoco>(request.Get());
    plan.path = As<ifaces::cIPath>(plan.request->Path());
    if (!plan.path) return;
    node.Assign(static_cast<cIUntypedFace *>(As<cIChoreoRequest>(Owner())->Node())); // asked again
    // The request's node is the queue it was added to (cChoreoQueue::AddRequest).
    void *const answer = QueueOf(node)->GetOwner();
    check.Reset();
    if (!As<cIGZUnknown>(answer)->QueryInterface(kCheckIid, reinterpret_cast<void **>(check.Address()))) return;
    plan.unblended = QueueOf(node)->LookAtClassId() == kUnblended;
    plan.requestFace = As<cIChoreoRequest>(access::Face(request.Get()));
    ReadPath(plan);

    // The set (+0x44) from the owner list's source, its marks, and the slots.
    void *const list = OwnerList();
    source.Reset();
    void *queriedSource = nullptr;
    access::Unknown(list)->QueryInterface(kSourceIid, &queriedSource);
    source.Adopt(static_cast<cIUntypedFace *>(queriedSource));
    SetCounted(mCycle, As<ifaces::cIChoreoHandlerLoco>(source.Get())->LocoSet()); // the source (the handler)'s set
    if (!mCycle || SetOf(*this)->Count() == 0) return;
    mMark0 = SetOf(*this)->FindNext(1, -1);
    mMark1 = SetOf(*this)->FindNext(10, -1);
    WeighSlots(*this, plan);

    plan.request->SetState(6);
    plan.scale = QueueOf(node)->Scale();
    if (0.0f >= plan.distance) { // nowhere to go: a turn in place
        const float phase = plan.request->StartKey() >= 0.0f ? plan.request->StartPhase() : 0.0f;
        TurnToward(request.Get(), plan.scale, plan.start, phase);
        plan.request->SetState(1);
        MarkCycles(0);
        return;
    }
    plan.startKeyed = plan.request->StartKey() >= 0.0f;
    plan.endKeyed = plan.request->EndKey() >= 0.0f;
    if (!plan.startKeyed && 1.0f > plan.distance && plan.spans == 1 && StraightBlend(*this, plan)) {
        MarkCycles(0);
        return;
    }

    // The walk.
    FindPairs(*this, plan);
    plan.speed = plan.request->Speed();
    blend.Assign(reinterpret_cast<cIUntypedFace *>(plan.request->SpeedBlend()));
    plan.speedBlend = reinterpret_cast<ifaces::cIBlendFunction2 *>(blend.Get());
    if (plan.speedBlend) plan.speed = plan.speedBlend->Peak();
    BracketSlots(*this, plan);
    plan.startPart = plan.startPair.firstRate;
    plan.endPart = plan.endPair.firstRate;
    BlendSlots(*this, plan);
    plan.firstSum = Add(plan.endPair.firstRate, plan.startPair.firstRate);
    plan.moveLength = plan.lowLength;
    plan.moveRate = plan.lowRate;
    plan.secondSum = Add(plan.endPair.secondRate, plan.startPair.secondRate);
    if (!plan.startKeyed && Mul(plan.secondSum, 0.9f) >= plan.distance) SplitShort(*this, plan);
    else if (plan.weighted) SplitLong(*this, plan);

    Timing(*this, plan);
    AddStartCycles(*this, plan);
    EndPairTime(*this, plan);
    Eases(*this, plan);
    CyclePhases(plan);
    const bool moving = AboveS(Add(plan.highWeight, plan.lowWeight), 0.0f);
    if (moving && plan.distance >= plan.firstSum) AddMovingCycles(*this, plan);
    AddEndCycles(*this, plan);

    // The request's transition blend (times in ms) and its source blend over it.
    const float blendMs = Mul(plan.blendTime, 1000.0f);
    const float startMs = Mul(plan.startTime, 1000.0f);
    const float endMs = Mul(plan.endTime, 1000.0f);
    const float startSpeed = plan.startTime != 0.0f && !plan.startKeyed ? Div(plan.startPart, plan.startTime) : 0.0f;
    const float endSpeed = plan.endTime != 0.0f ? Div(plan.endPart, plan.endTime) : 0.0f;
    blend.Reset();
    const float rate = plan.requestFace->Rate();
    nGZSceneGraph::MakeTransitionBlend(reinterpret_cast<void **>(blend.Address()), plan.distance, 1, 0.0f, 1.0f, rate,
                                       startSpeed, endSpeed, startMs, blendMs, endMs, 1, plan.easeIn, plan.easeOut,
                                       Mul(plan.inTime, 1000.0f), Mul(plan.outTime, 1000.0f));
    plan.request->SetBlend(reinterpret_cast<ifaces::cIBlendFunction2 *>(blend.Get()));
    const float blendOut = plan.endKeyed ? kShortBlendOut : kLongBlendOut;
    const float sourceRate = plan.requestFace->Rate();
    nGZSceneGraph::MakeBlendForSource(reinterpret_cast<void **>(sourceBlend.Address()), plan.distance, blend.Get(),
                                      blendMs, sourceRate, 1, 0.0f, 1.0f, 1, kLongBlendOut, blendOut, 0.001f, 1.0f,
                                      0.001f);
    plan.requestFace->SetBlend(reinterpret_cast<cIBlendFunction2 *>(sourceBlend.Get()));
    MarkCycles(moving ? 1 : 0);
}

// ---- part slot 0, PlanFromRequest (0x9fdaa0) ----

namespace {

constexpr float kSixth = 0.166666672f;     // 0x3e2aaaab
constexpr float kTwoThirds = 0.666666687f; // 0x3f2aaaab

// The ease weight the next window gives the length blend: 0 unless the request's time is past the cycle's +0x48; then
// 4 times that excess over the cycle's +0x40 and +0x44 summed (each step on the x87, the quotient stored), clamped to
// [0, 1] with maxss then minss. The cycle is asked +0x48 again, then +0x44, then +0x40.
float EaseWeight(cILocoCycle *cycle, float time)
{
    using nGZCompGeom::convex::X87Pick;
    const float low = cycle->ChangeAt();
    if (!AboveS(time, low)) return 0.0f;
    const float again = cycle->ChangeAt();
    float excess;
    {
        const X87Rounding rounding;
        excess = StoreFloat(AtPrecision(AtPrecision(static_cast<double>(time) - static_cast<double>(again)) * 4.0));
    }
    const float f44 = cycle->SpeedTo();
    const float f40 = cycle->SpeedFrom();
    float quotient;
    {
        const X87Rounding rounding;
        const double a = f40, b = f44;
        // Of two NaNs in the sum, the x87's pick; the excess is never one (the time is above +0x48 there, and the second
        // read is the same cycle's).
        const double sum = a != a && b != b ? X87Pick(a, b) : AtPrecision(a + b);
        quotient = StoreFloat(AtPrecision(static_cast<double>(excess) / sum));
    }
    return MinS(1.0f, MaxS(0.0f, quotient));
}

// The cycle's float 2C and word 30 (the phase it runs to and its laps), then the same to its instance's face (slots 12
// and 18), the instance asked again before each.
void SetLaps(cILocoCycle *cycle, float phase, int32_t laps)
{
    cycle->SetEndSpeed(phase);
    cycle->SetLaps(uint32_t(laps));
    if (!cycle->MainInstance0()) return;
    static_cast<cIChoreoRequest *>(access::Face(cycle->MainInstance0()))->SetProgressEnd(phase);
    static_cast<cIChoreoRequest *>(access::Face(cycle->MainInstance0()))->SetLoopCount(laps);
}

} // namespace

// 0x9fdaa0 (the part's static place, as after the image's thunk 0x9fda98).
void cActiveAnimLoco::PlanFromRequest(bool toEndPose, bool addStill)
{
    // The counted locals, released in the reverse order at every exit.
    UntypedFaceRef request; // the owner's locomotion request
    UntypedFaceRef source;  // the owner list's locomotion source
    UntypedFaceRef node;    // the source's node (its face's slot 10, cIChoreoHandler::Owner: the queue)
    UntypedFaceRef chosen;  // the cycle the plan keeps

    void *const owner = Owner();
    request.Reset();
    void *queried = nullptr;
    access::Unknown(owner)->QueryInterface(kSetIid, &queried);
    request.Adopt(static_cast<cIUntypedFace *>(queried));
    void *const list = OwnerList();
    source.Reset();
    void *queriedSource = nullptr;
    access::Unknown(list)->QueryInterface(kSourceIid, &queriedSource);
    source.Adopt(static_cast<cIUntypedFace *>(queriedSource));
    node.Assign(static_cast<cIUntypedFace *>(static_cast<cIChoreoHandler *>(access::Face(source.Get()))->Owner()));
    auto *const loco = As<ifaces::cIChoreoRequestLoco>(request.Get());
    auto *const face = As<cIChoreoRequest>(access::Face(request.Get()));
    const uint32_t state = loco->State();
    if (state != 5 && state != 6 && face->HasStarted()) return;

    // The longest cycle not kept, with a resource, not slower than the request's time and (with an instance) whose
    // instance's face answers its slot 38 with 1 or more, marked 0. With no node or no fade the request stops instead.
    const uint32_t count = uint32_t(Cycles().size());
    float best = -1.0f;
    const float time = face->AnimTime();
    const float speed = loco->Speed();
    if (node.Get() && face->HasStarted()) {
        for (uint32_t i = 0; i < count; ++i) {
            cILocoCycle *const candidate = access::CycleAt(*this, int32_t(i));
            if (candidate->Inner() || !candidate->Resource()) continue;
            if (!(time >= candidate->Begin())) continue;
            if (!AboveS(candidate->End(), best)) continue;
            if (candidate->MainInstance0() &&
                static_cast<cIChoreoRequest *>(access::Face(candidate->MainInstance0()))->DurationTicks(false) < 1)
                continue;
            chosen.Assign(reinterpret_cast<cIUntypedFace *>(candidate));
            reinterpret_cast<cILocoCycle *>(chosen.Get())->SetMark(0);
            best = candidate->End();
        }
    } else {
        face->SetEndMode(2);
        face->IsDone(); // the answer dropped
        face->SetWeight(0.001f);
        face->SetBlend(nullptr);
        loco->SetBlend(nullptr);
    }

    // A moving cycle (kind 100-199) not yet at its end (going to the end pose), or a kind 7 cycle, leaves everything.
    cILocoCycle *const cycle = reinterpret_cast<cILocoCycle *>(chosen.Get());
    uint32_t kind = 0;
    if (cycle) {
        kind = As<ifaces::cIAnimResourceConst>(cycle->Resource())->Kind();
        if (toEndPose && kind - 100 <= 99) {
            const float end = cycle->ChangeAt();
            if (end == FLT_MAX) {
                const float left = Sub(cycle->End(), time);
                if (0.5f >= DivStored(left, cycle->SpeedFrom())) return;
            } else if (time >= end) {
                return;
            }
        }
        if (kind == 7) return;
    }
    // Every cycle not leading to the chosen one cleared and removed, last to first.
    for (int32_t i = int32_t(count) - 1; i >= 0; --i) {
        cILocoCycle *const other = access::CycleAt(*this, i);
        if (other->Innermost() == cycle) continue;
        other->Clear();
        Cycles().erase(Cycles().begin() + i);
    }

    if (cycle && mCycle) {
        float finish = time;                         // where the plan ends
        float length = SetOf(*this)->LongestStill(); // the time it takes
        float part = 0.0f;                           // the distance the end pair covers
        float phase = loco->StartPhase();
        float value = 1.0f;
        if (kind == 6) {
            phase = As<ifaces::cIAnimResourceConst>(cycle->Resource())->PhaseFraction();
            toEndPose = true;
        }
        if (toEndPose) {
            // The end pose: the end pair of kind 7 at the pose's phase (0 or 0.5).
            void *first = nullptr, *second = nullptr;
            float firstRate = 0.0f, secondRate = 0.0f;
            uint8_t found = 0;
            const uint8_t pose = phase == 0.0f || phase > 0.5f ? 1 : 0;
            const float target = cycle->Flipped() == pose ? 0.5f : 0.0f;
            const float scale = QueueOf(node)->Scale();
            FindCyclePair(scale, 7, 0.0f, target, &first, &second, &value, &firstRate, &secondRate, &found); // dropped
            if (!first) {
                loco->SetEndPhase(target);
            } else {
                float weight = cycle->WeightFrom();
                float start = best; // where the end pair starts
                if (kind != 6) {
                    // The chosen cycle runs on to its next half (0.5 or 1) before the pair.
                    float rest = 0.0f;
                    if (0.0f < phase) rest = 0.5f > phase ? Sub(0.5f, phase) : Sub(1.0f, phase);
                    const float each = cycle->SpeedFrom();
                    start = Add(Mul(each, rest), time);
                    cycle->SetEnd(Add(Mul(each, 0.05f), start));
                    float at = phase;
                    int32_t laps = 1;
                    if (0.0f < rest) {
                        at = target;
                        if (phase > target) laps = 2;
                    }
                    SetLaps(cycle, at, laps);
                    float span = As<ifaces::cIAnimResourceConst>(cycle->Resource())->Length();
                    if (cycle->SecondaryResource()) {
                        const float other = Resource(cycle->SecondaryResource())->Length();
                        span = MulAddKept(other, Sub(1.0f, weight), Mul(span, weight));
                    }
                    float out;
                    if (LengthWeight(first, second, span, &out)) weight = out;
                }
                const float rest = Sub(1.0f, weight);
                part = Add(Mul(weight, firstRate), Mul(rest, secondRate));
                const float end = Add(part, start);
                float pairTime = Resource(first)->Time();
                if (second) pairTime = Resource(second)->Time();
                pairTime = Mul(value, pairTime);
                if (kind != 6) {
                    const float factor = speed > 0.0f ? DivStored(speed, SetOf(*this)->Longest100()) : 1.0f;
                    pairTime = Mul(factor, pairTime);
                }
                // ORIGINAL-BUG: the found flag is pushed as the whole stack word its byte lives in, as in slot 15.
                void *const added = AddCycle(Settings(first, second, start, end, 0.0f, 1.0f, 1, weight, rest, 1.0f, part,
                                                      part, FLT_MAX, start, end, found, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f));
                AddSlotCycles(added, start, end);
                loco->SetEndPhase(Resource(first)->Phase(found));
                finish = end;
                length = pairTime;
            }
        } else {
            // The next window: the chosen cycle run on to phase 1/6 (a lap more when past it) or 2/3, its length eased
            // from +0x40 toward +0x44.
            float target = kTwoThirds, rest;
            int32_t laps = 1;
            if (kSixth >= phase || phase > kTwoThirds) {
                target = kSixth;
                rest = Sub(kSixth, phase);
                if (0.0f > rest) {
                    rest = Add(rest, 1.0f);
                    laps = 2;
                }
            } else {
                rest = Sub(kTwoThirds, phase);
            }
            SetLaps(cycle, target, laps);
            loco->SetEndPhase(target == kSixth ? 0.5f : 0.0f);
            const float weight = EaseWeight(cycle, time);
            const float low = MulKept(cycle->SpeedFrom(), Sub(1.0f, weight));
            const float span = MulAddKept(cycle->SpeedTo(), weight, low);
            finish = Add(Mul(span, rest), time);
            cycle->SetEnd(finish);
            cycle->SetSpeedFrom(span);
            cycle->SetSpeedTo(span);
            cycle->SetChangeAt(FLT_MAX);
            const float back = Sub(time, Mul(phase, span));
            cycle->SetPhaseFrom(back);
            cycle->SetPhaseTo(back);
        }

        // The still cycle after (mark 0), unless going to the end pose.
        if (addStill && !toEndPose && mMark0 != -1) {
            void *const still = AddCycle(Settings(SetOf(*this)->At(mMark0), nullptr, finish, finish, 0.0f, 1.0f, 1,
                                                  1.0f, 0.0f, 1.0f, 0.0f, 0.0f, FLT_MAX, finish, finish, 0, 0.0f, 0.0f,
                                                  0.0f, 0.0f, 0.0f));
            AddSlotCycles(still, finish, finish);
        }

        // The request's transition blend (times in ms; the first 25 ticks taken off when the distance allows), its
        // face's source blend over it, and the path's fraction covered.
        ifaces::cIBlendFunction2 *const speedBlend = loco->SpeedBlend();
        const float duration =
            speedBlend ? x87::MulStoredFromRegister(speedBlend->Peak(), 1000.0f) : loco->DurationMs(); // ms
        const float seconds = Mul(duration, 0.001f);
        const uint32_t started = face->StartTick();
        const uint32_t now = face->CurrentTick();
        float ticks = static_cast<float>(int32_t(now - started));
        float distance = time;
        if (ticks >= 25.0f) {
            const float left = Sub(time, Mul(Mul(seconds, 50.0f), 0.5f));
            if (left >= 0.0f) {
                ticks = Sub(ticks, 25.0f);
                distance = left;
            }
        }
        float startSpeed = 0.0f;
        if (ticks > 0.0f) startSpeed = Mul(Div(distance, ticks), 1000.0f);
        else ticks = 0.0f;
        const float lengthMs = Mul(length, 1000.0f);
        const float ratio = length != 0.0f ? Div(part, length) : 0.0f;
        {
            UntypedFaceRef blend, sourceBlend;
            const float rate = face->Rate();
            nGZSceneGraph::MakeTransitionBlend(reinterpret_cast<void **>(blend.Address()), finish, 1, 0.0f, 1.0f, rate,
                                               ticks, ratio, startSpeed, duration, lengthMs, 1, 0.0f, 0.0f, 0.0f, 0.0f);
            auto *const made = reinterpret_cast<ifaces::cIBlendFunction2 *>(blend.Get());
            loco->SetBlend(made);
            const float total = made->Length();
            const float covered = MinS(made->Integral(0.0f, total), finish);
            const float sourceRate = face->Rate();
            nGZSceneGraph::MakeBlendForSource(reinterpret_cast<void **>(sourceBlend.Address()), covered, made, duration,
                                              sourceRate, 1, 0.0f, 1.0f, 0, kLongBlendOut, kLongBlendOut, 0.001f, 1.0f,
                                              0.001f);
            face->SetBlend(reinterpret_cast<cIBlendFunction2 *>(sourceBlend.Get()));
            face->SetEndMode(4);
            void *const path = loco->Path();
            if (path) {
                const float pathLength = static_cast<float>(As<ifaces::cIPath>(path)->Length());
                if (pathLength > 0.0f) face->SetProgressEnd(MinS(1.0f, Div(covered, pathLength)));
            }
        }
    }
    MarkCycles(0);
}

// ---- the adapters ----

namespace {
cActiveAnimLoco *FromFace(void *face) { return reinterpret_cast<cActiveAnimLoco *>(Bytes(face) - cActiveAnimLoco::kFace); }
cActiveAnimLoco *FromUnknown(void *unknown)
{
    return reinterpret_cast<cActiveAnimLoco *>(Bytes(unknown) - cActiveAnimLoco::kUnknown);
}
cActiveAnimLoco *FromPart(void *part) { return reinterpret_cast<cActiveAnimLoco *>(Bytes(part) - cActiveAnimLoco::kPart); }
} // namespace

void __fastcall cActiveAnimLocoAdapters::Destruct(cActiveAnimLoco *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLoco::~cActiveAnimLoco();
}
// 0x9f9b10. Destruct, then the flag 1 frees the object (sized delete, 0x114).
cActiveAnimLoco *__fastcall cActiveAnimLocoAdapters::DeletingDestructor(cActiveAnimLoco *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLoco::~cActiveAnimLoco();
    if (flags & 1) ::operator delete(self, cActiveAnimLoco::kSize);
    return self;
}
void __fastcall cActiveAnimLocoAdapters::ClearCycles(cActiveAnimLoco *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLoco::ClearCycles();
}
void __fastcall cActiveAnimLocoAdapters::ClearSlots(cActiveAnimLoco *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLoco::ClearSlots();
}
float __fastcall cActiveAnimLocoAdapters::FindCyclePair(cActiveAnimLoco *self, void *, float scale, uint32_t key,
                                                        float from, float to, void **first, void **second,
                                                        float *firstValue, float *firstRate, float *secondRate,
                                                        uint8_t *found)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLoco::FindCyclePair(scale, key, from, to, first, second,
                                                                            firstValue, firstRate, secondRate, found);
}
bool __fastcall cActiveAnimLocoAdapters::BlendPlace(cActiveAnimLoco *self, void *, void *from, void *to, float at,
                                                    float low, float high, float *out)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLoco::BlendPlace(from, to, at, low, high, out);
}
bool __fastcall cActiveAnimLocoAdapters::BlendRates(cActiveAnimLoco *self, void *, void *from, void *to, float atLow,
                                                    float atHigh, float *low, float *high)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLoco::BlendRates(from, to, atLow, atHigh, low, high);
}
bool __fastcall cActiveAnimLocoAdapters::LengthWeight(cActiveAnimLoco *self, void *, void *from, void *to, float at,
                                                      float *out)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLoco::LengthWeight(from, to, at, out);
}
void *__fastcall cActiveAnimLocoAdapters::AddCycle(cActiveAnimLoco *self, void *, cActiveAnimLoco::CycleSettings settings)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLoco::AddCycle(settings);
}
void *__fastcall cActiveAnimLocoAdapters::AddSlotCycles(cActiveAnimLoco *self, void *, void *link, float rate,
                                                        float length)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLoco::AddSlotCycles(link, rate, length);
}
void __fastcall cActiveAnimLocoAdapters::MarkCycles(cActiveAnimLoco *self, void *, uint32_t pick)
{
    [[msvc::forceinline_calls]] self->cActiveAnimLoco::MarkCycles(pick);
}
bool __fastcall cActiveAnimLocoAdapters::TurnToward(cActiveAnimLoco *self, void *, void *request, float scale,
                                                    float start, float phase)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLoco::TurnToward(request, scale, start, phase);
}
bool __fastcall cActiveAnimLocoAdapters::BlendFromSource(cActiveAnimLoco *self, void *, void *request, float scale,
                                                         float start, float distance, const float *offset)
{
    [[msvc::forceinline_calls]] return self->cActiveAnimLoco::BlendFromSource(request, scale, start, distance, offset);
}
uint32_t __fastcall cActiveAnimLocoAdapters::Advance(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cActiveAnimLoco::Advance(now);
}
void __fastcall cActiveAnimLocoAdapters::AddTime(void *face, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimLoco::AddTime(delta);
}
void __fastcall cActiveAnimLocoAdapters::Update(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimLoco::Update();
}
void __fastcall cActiveAnimLocoAdapters::ClearChannels(void *face, void *, uint32_t release)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimLoco::ClearChannels(uint8_t(release));
}
bool __fastcall cActiveAnimLocoAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cActiveAnimLoco::QueryInterface(riid, ppv);
}
void __fastcall cActiveAnimLocoAdapters::Clear(void *part, void *)
{
    [[msvc::forceinline_calls]] FromPart(part)->cActiveAnimLoco::Clear();
}
void __fastcall cActiveAnimLocoAdapters::PlanFromRequest(void *part, void *, uint32_t toEndPose, uint32_t addStill)
{
    [[msvc::forceinline_calls]] FromPart(part)->cActiveAnimLoco::PlanFromRequest(uint8_t(toEndPose) != 0,
                                                                                 uint8_t(addStill) != 0);
}

} // namespace nGZSceneDBAnim
