// nGZSceneDBAnim::cChannelFunctionHair: the constructor, destructor, pool, primary slots and the faces' bodies but the
// update (layout and RVAs: src/sg/cChannelFunctionHair.h; the update: cChannelFunctionHairUpdate.cpp).
#include "sg/cChannelFunctionHair.h"

#include "compgeom/ConvexMath.h"
#include "game/vtable.h"
#include "rz/RZMemory.h"
#include "rz/Singleton_20ddfb.h"

#include <cmath>
#include <cstring>
#include <new>
#include "ifaces/cIChoreoQueue.h"

// The constructor's hook target (cChannelFunctionHair.h).
#pragma comment(linker, \
                "/alternatename:_AN_cChannelFunctionHair_Constructor=??0cChannelFunctionHair@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kIidSharedHair = 0x8c1eb8e1; // the shared settings' hair face
constexpr uint32_t kOwnerId24 = 0xd08f50db;     // the owner's slot 52 for +0x24
constexpr uint32_t kServiceFirst = 0xbafeed76, kServiceSecond = 0xfafeed6c;
constexpr float kStepFactor = 319.0f;           // 0xe64478 (.rdata)
constexpr float kScaleFactor = 0.2167f;         // 0xe64474 (.rdata)

// Init's local reference to the service's object, released (ScopedRef::ReleaseObject) when the scope ends either way
// once the query has returned (a query that throws leaves it, as in the original). ReleaseObject swallows a C++
// exception from the Release, as the original's does.
struct ReleaseAtExit {
    ScopedRef &ref;
    ~ReleaseAtExit() { ref.ReleaseObject(); }
};

constexpr float kLimitScale = 1.4f; // 0xdc87d0 (.rdata): the factor on the shared settings' min / max
constexpr float kRest = 0.0001f;    // ZeroBelow's threshold (0x38d1b717)

// Owned static accessors (bound once to avoid bare ts2_rva_* names in logic).
inline cChannelFunctionHairPool &HairPool() { return ts2_rva_1065514; }
inline const float *HairAccelMinBounds() { return ts2_rva_10f5c68; }
inline const float *HairAccelMaxBounds() { return ts2_rva_10f5c8c; }
inline const float *HairSpeedMinBounds() { return ts2_rva_10f5cb0; }
inline const float *HairSpeedMaxBounds() { return ts2_rva_10f5cd4; }

// A vec3 copied as the original does (8 bytes, then 4), the bits kept.
void CopyVec3(float *to, const float *from)
{
    uint64_t low;
    std::memcpy(&low, from, 8);
    std::memcpy(to, &low, 8);
    uint32_t high;
    std::memcpy(&high, from + 2, 4);
    std::memcpy(to + 2, &high, 4);
}

} // namespace

// A held object's cIGZUnknown: `object` itself (the owner's slot 52 answers), or through the object's vbptr (+4) word 1
// (the limiter and the noise source, the shared settings).
cIGZUnknown *cChannelFunctionHair::Itself(void *object) { return static_cast<cIGZUnknown *>(object); }
cIGZUnknown *cChannelFunctionHair::UnknownOf(void *object)
{
    uint8_t *const vbptr = static_cast<uint8_t *>(object) + 4;
    return reinterpret_cast<cIGZUnknown *>(vbptr + (*reinterpret_cast<const int32_t *const *>(vbptr))[1]);
}

// A held pointer replaced: the new one AddRef'd (when not null), stored, the old one Released, unless they are the same.
// `unknown` gives the object's cIGZUnknown.
void cChannelFunctionHair::Assign(void *&slot, void *object, cIGZUnknown *(*unknown)(void *))
{
    void *const old = slot;
    if (object == old) return;
    if (object) unknown(object)->AddRef();
    slot = object;
    if (old) unknown(old)->Release();
}

// ---- cChannelFunctionHair ----

// 0x9f0dd0 (the compiler writes the vbptrs, the interfaces' tables, the base part, then the class's tables and the
// members).
cChannelFunctionHair::cChannelFunctionHair() = default;

// 0x9f0fa0. Detach clears the four held pointers, but a callee (the owner's slot 62) may have put some back: they are
// released here, then cChannelFunction's destructor runs. An exception from Detach leaves the destructor; one from the
// releases ends in std::terminate, as the original's unwind table makes that part noexcept. (The original's frame
// covers its call of the base's destructor too; ours leaves that call to the compiler, outside the noexcept part.)
cChannelFunctionHair::~cChannelFunctionHair() noexcept(false)
{
    cChannelFunctionHair::Detach();
    [this]() noexcept {
        if (mNoiseSource) UnknownOf(mNoiseSource)->Release();
        if (mLimiter) UnknownOf(mLimiter)->Release();
        if (mDriverNode) Itself(mDriverNode)->Release();
        if (mTargetNode) Itself(mTargetNode)->Release();
    }();
}

// 0x9f1080. Pops the free list; when it is empty, first takes a block from RZMemory::Malloc (block size + 8 bytes),
// links it into the block list (its first word) and threads its elements, from block + 4, into the free list. A Malloc
// failure is not checked (the original writes through null).
void *__cdecl cChannelFunctionHair::PoolAlloc(uint32_t)
{
    cChannelFunctionHairPool &pool = HairPool();
    uint8_t *item = static_cast<uint8_t *>(pool.freeList);
    if (!item) {
        const uint32_t blockSize = pool.blockSize;
        const uint32_t elementSize = pool.elementSize;
        void **const block = static_cast<void **>(RZMemory::Malloc(blockSize + 8));
        block[0] = pool.blocks;
        uint8_t *const first = reinterpret_cast<uint8_t *>(block + 1);
        pool.blocks = block;
        const uint32_t count = blockSize / elementSize;
        // With a count of 0 this is first - elementSize, as in the original (it is never so).
        uint8_t *const last = first + uint32_t((count - 1) * elementSize);
        for (uint8_t *p = first; p < last; p += elementSize) {
            void *next = p + elementSize;
            std::memcpy(p, &next, sizeof(next));
        }
        void *nullNext = nullptr;
        std::memcpy(last, &nullNext, sizeof(nullNext));
        item = first;
    }
    void *nextFree = nullptr;
    std::memcpy(&nextFree, item, sizeof(nextFree));
    pool.freeList = nextFree;
    return item;
}

// 0x9f1100.
void __cdecl cChannelFunctionHair::PoolFree(void *block)
{
    if (!block) return;
    cChannelFunctionHairPool &pool = HairPool();
    *static_cast<void **>(block) = pool.freeList;
    pool.freeList = block;
}

// 0x9f2320. The new object's cIGZUnknown, each step null-checked as in the original (never null: the pool does not
// fail).
cIGZUnknown *__cdecl cChannelFunctionHair::Create()
{
    void *const block = PoolAlloc(kSize);
    if (!block) return nullptr;
    return ::new (block) cChannelFunctionHair;
}

// 0x9f22c0. The magnitude is the bits with the sign cleared, so a NaN stays (its compare is false).
void cChannelFunctionHair::ZeroBelow(float *v, float threshold)
{
    for (int k = 0; k < 3; ++k) {
        uint32_t bits;
        std::memcpy(&bits, &v[k], 4);
        bits &= 0x7fffffffu;
        float magnitude;
        std::memcpy(&magnitude, &bits, 4);
        if (threshold > magnitude) {
            const uint32_t zero = 0;
            std::memcpy(&v[k], &zero, 4);
        }
    }
}

// 0x9f2250. The bound's bits are stored (a store of the float as read).
void cChannelFunctionHair::Clamp(float *v, const float *min, const float *max)
{
    for (int k = 0; k < 3; ++k) {
        if (v[k] > max[k]) std::memcpy(&v[k], &max[k], 4);
        else if (min[k] > v[k]) std::memcpy(&v[k], &min[k], 4);
    }
}

// 0x9f26f0. Per axis, the bound is read before the offset; past 0.75 of it the offset t + (a - t) becomes
// t + 0.25 bound * sin((a - t) * pi/2 / (0.65 bound)), so it ends below the bound. The speed limit is read after the
// axis's result is stored (they may alias). A NaN offset or bound takes neither branch.
float *cChannelFunctionHair::SpringAxis(float *out, const float *a, const float *lo, const float *hi, float *d,
                                        const float *limLo, const float *limHi)
{
    using namespace nGZCompGeom::convex;
    CopyVec3(out, a);
    for (int k = 0; k < 3; ++k) {
        const float high = hi[k];
        const float value = a[k];
        const float upper = MulS(high, 0.75f);
        if (value > upper) {
            const float x = DivS(MulS(SubS(value, upper), 1.5707964f), MulS(high, 0.65f));
            const float s = float(std::sin(double(x)));
            out[k] = AddS(MulS(s, MulS(hi[k], 0.25f)), upper);
            const float limit = MulS(limHi[k], 0.15f);
            if (d[k] > limit) d[k] = limit;
            continue;
        }
        const float low = lo[k];
        const float lower = MulS(low, 0.75f);
        if (lower > value) {
            const float x = DivS(MulS(SubS(value, lower), 1.5707964f), MulS(low, 0.65f));
            const float s = float(std::sin(double(x)));
            out[k] = AddS(MulS(s, MulS(lo[k], 0.25f)), lower);
            const float limit = MulS(limLo[k], 0.15f);
            if (limit > d[k]) d[k] = limit;
        }
    }
    return out;
}

// 0x9f2a80. Each update of the speed and the offset reads all three components before storing any. The shared settings'
// min (slot 13) and max (slot 14) are asked for in that order; their scaled copies bound the offset, the raw ones go to
// the spring.
float *cChannelFunctionHair::Integrate(float *out, float dt, const float *accel, int32_t i)
{
    using namespace nGZCompGeom::convex;
    const float *const accelMin = HairAccelMinBounds() + 3 * i;
    const float *const accelMax = HairAccelMaxBounds() + 3 * i;
    const float *const speedMin = HairSpeedMinBounds() + 3 * i;
    const float *const speedMax = HairSpeedMaxBounds() + 3 * i;

    float a[3];
    CopyVec3(a, accel);
    Clamp(a, accelMin, accelMax);
    float next[3];
    for (int k = 0; k < 3; ++k) next[k] = AddS(MulS(dt, a[k]), mSpeed[k]);
    for (int k = 0; k < 3; ++k) mSpeed[k] = next[k];
    Clamp(mSpeed, speedMin, speedMax);
    ZeroBelow(mSpeed, kRest);
    for (int k = 0; k < 3; ++k) next[k] = AddS(MulS(dt, mSpeed[k]), mOffset[k]);
    for (int k = 0; k < 3; ++k) mOffset[k] = next[k];

    const float *const min = static_cast<cISharedHairSettingsView *>(mShared)->MinBounds();
    const float *const max = static_cast<cISharedHairSettingsView *>(mShared)->MaxBounds();
    const float scale = kLimitScale;
    float maxScaled[3], minScaled[3];
    for (int k = 0; k < 3; ++k) maxScaled[k] = MulS(max[k], scale);
    for (int k = 0; k < 3; ++k) minScaled[k] = MulS(min[k], scale);
    Clamp(mOffset, minScaled, maxScaled);
    ZeroBelow(mOffset, kRest);
    SpringAxis(out, mOffset, min, max, mSpeed, speedMin, speedMax);
    return out;
}

// ---- the faces ----

// 0x9f25e0. The image also answers null for an object at 0 (the cIGZUnknown at 0x98); ours cannot meet one.
bool cChannelFunctionHair::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cIChannelFunctionHair::kIid) return cChannelFunction::QueryInterface(riid, ppv);
    *ppv = static_cast<cIChannelFunctionHair *>(this);
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0x9f2390. cChannelFunction's Init (its answer unused). With an argument whose cIGZUnknown answers the shared hair face
// (+0x1c; the reference QueryInterface added is dropped at once), the owner's slot 52 is asked for the object named by
// the hair face's slot 21 (+0x20) and, with that found, for 0xd08f50db (+0x24): the answer is whether that was found
// too. Then, whenever the owner's slot 54 gives an object, its slot 14 gives +0x74. With the answer true and the hair
// face's slot 18 true, a service object (ids 0xbafeed76 / 0xfafeed6c through the service's slot 5) gives +0x78 through
// its slot 43, and the noise phases are filled. Each held pointer is replaced as Assign does.
bool cChannelFunctionHair::Init(void *owner, void *argument)
{
    cChannelFunction::Init(owner, argument);
    bool found = false;
    if (argument && UnknownOf(argument)->QueryInterface(kIidSharedHair, &mShared)) {
        UnknownOf(mShared)->Release();
        const uint32_t id = static_cast<cISharedHairIdView *>(UnknownOf(mShared))->TargetId();
        Assign(mTargetNode, As<ifaces::cIChoreoQueue>(owner)->IKTargetNode(id), &Itself);
        if (mTargetNode) {
            Assign(mDriverNode, As<ifaces::cIChoreoQueue>(owner)->IKTargetNode(kOwnerId24), &Itself);
            found = mDriverNode != nullptr;
        }
    }
    if (As<ifaces::cIChoreoQueue>(owner)->GetManager()) {
        auto *const source = static_cast<cIHairLimiterSourceView *>(As<ifaces::cIChoreoQueue>(owner)->GetManager());
        Assign(mLimiter, source->Limiter(), &UnknownOf);
    }
    if (found && static_cast<cISharedHairSettingsView *>(mShared)->UsesNoise()) {
        ScopedRef service{nullptr};
        if (cIGZFrameWork *const services = RZFramework())
            services->GetSystemService(kServiceFirst, kServiceSecond, &service.mObject);
        ReleaseAtExit release{service};
        Assign(mNoiseSource, static_cast<cIHairNoiseServiceView *>(service.mObject)->NoiseSource(), &UnknownOf);
        for (int i = 1; i <= 3; ++i) {
            mSteps[i - 1] = int32_t(int64_t(float(i) * kStepFactor));
            mScales[i - 1] = float(i) * kScaleFactor;
        }
    }
    return found;
}

// 0x9f2670.
void cChannelFunctionHair::Detach()
{
    mShared = nullptr;
    if (void *const held = mTargetNode) {
        mTargetNode = nullptr;
        Itself(held)->Release();
    }
    if (void *const held = mDriverNode) {
        mDriverNode = nullptr;
        Itself(held)->Release();
    }
    if (void *const held = mLimiter) {
        mLimiter = nullptr;
        UnknownOf(held)->Release();
    }
    if (void *const held = mNoiseSource) {
        mNoiseSource = nullptr;
        UnknownOf(held)->Release();
    }
    cChannelFunction::Detach();
}

// ---- the hooks' adapters ----

using Hair = cChannelFunctionHair;
using A = cChannelFunctionHairAdapters;

void __fastcall A::Destruct(Hair *self, void *)
{
    [[msvc::forceinline_calls]] self->Hair::~cChannelFunctionHair();
}
// 0x9f1120. With the flag 4 too the image calls a sized delete that does nothing (0x140fe0 is a bare ret): the block is
// neither pooled nor freed.
Hair *__fastcall A::DeletingDestructor(Hair *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Hair::~cChannelFunctionHair();
    if ((flags & 1) && !(flags & 4)) Hair::PoolFree(self);
    return self;
}
void __fastcall A::ZeroBelow(Hair *self, void *, float *v, float threshold) { self->Hair::ZeroBelow(v, threshold); }
void __fastcall A::Clamp(Hair *self, void *, float *v, const float *min, const float *max)
{
    self->Hair::Clamp(v, min, max);
}
float *__fastcall A::SpringAxis(Hair *self, void *, float *out, const float *a, const float *lo, const float *hi,
                                float *d, const float *limLo, const float *limHi)
{
    return self->Hair::SpringAxis(out, a, lo, hi, d, limLo, limHi);
}
float *__fastcall A::Integrate(Hair *self, void *, float *out, float dt, const float *accel, int32_t i)
{
    return self->Hair::Integrate(out, dt, accel, i);
}
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    return reinterpret_cast<Hair *>(static_cast<uint8_t *>(unknown) - Hair::kUnknownFaceOffset)
        ->Hair::QueryInterface(riid, ppv);
}
bool __fastcall A::Init(void *face, void *, void *owner, void *argument)
{
    return reinterpret_cast<Hair *>(static_cast<uint8_t *>(face) - Hair::kFunctionFaceOffset)
        ->Hair::Init(owner, argument);
}
void __fastcall A::Detach(void *face, void *)
{
    reinterpret_cast<Hair *>(static_cast<uint8_t *>(face) - Hair::kFunctionFaceOffset)->Hair::Detach();
}
void __fastcall A::Update(void *face, void *, int32_t time)
{
    reinterpret_cast<Hair *>(static_cast<uint8_t *>(face) - Hair::kFunctionFaceOffset)->Hair::Update(time);
}

} // namespace nGZSceneDBAnim
