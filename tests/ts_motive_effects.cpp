// Differential tests for cTSMotiveEffects (src/ts/cTSMotiveEffects.h/.cpp): standalone-shape 2-face MI class
// (+0 cTSMotiveCurveArray<16> / cITSMotiveCurveSet vtable 0xdd8314, 12 slots; +0x14 cITSMotiveEffects vtable
// 0xdd8348, 10 slots), constructor/destructor/deleting destructor (0x5b0490, 0x5b04f0, 0x5b0560), QueryInterface/
// AddRef/Release and their +0x14 adjustor thunks (0x5b0c00, 0x5b05f0, 0x5b0c40, 0x5b0c31, 0x5b05f5, 0x5b0c45),
// folded AsCurveSet (0x500cb0), and all six cITSMotiveEffects slots (0x5b0af0, 0x5b0c50, 0x5b06d0, 0x5b07d0,
// 0x5b08e0, 0x5b0600).
//
// Shared coverage note:
// - Original side objects are constructed by the original constructor (0x5b0490) and called through the original
//   vtables (0xdd8314 / 0xdd8348).
// - Our side objects are constructed by our C++ constructor / adapters and every virtual slot (on both faces) is
//   invoked through our compiler-emitted vtables (CallSlot / cITSMotiveCurveSet * / cITSMotiveEffects *); only the
//   two vtable words (+0 and +0x14) are normalised via vtpair.
//
// Covered RVAs:
//   0x5b0490, 0x5b04f0, 0x5b0560, 0x5b05f0, 0x5b05f5, 0x5b0600, 0x5b06d0, 0x5b07d0, 0x5b08e0, 0x5b0af0,
//   0x5b0c00, 0x5b0c31, 0x5b0c40, 0x5b0c45, 0x5b0c50, 0x500cb0, 0x146a40, 0x47eb20.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"

#include "ifaces/cITSMotiveCurveStub.h"
#include "ifaces/cITSMotivesStub.h"
#include "ifaces/cITSPersonStub.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cTSMotiveEffects.h"
#include "ts/cTSMotives.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

uint32_t gEffectsTrapHits = 0;

template <typename Fn, typename... Args> auto CallSlot(void *obj, uint32_t slot, Args &&...args)
{
    void *const fnPtr = shape::VTableAt(obj, 0)[slot];
    return reinterpret_cast<Fn>(fnPtr)(obj, std::forward<Args>(args)...);
}

template <size_t FaceOffset> const void *MotiveEffectsOwnVTable()
{
    alignas(cTSMotiveEffects) uint8_t storage[sizeof(cTSMotiveEffects)]{};
    cTSMotiveEffects *const obj = ::new (storage) cTSMotiveEffects();
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(obj) + FaceOffset, sizeof(vt));
    obj->~cTSMotiveEffects();
    return vt;
}

const vtpair::Entry kMotiveEffectsVtPairs[] = {
    {"cTSMotiveEffects", cTSMotiveEffects::kPrimaryVTable, &MotiveEffectsOwnVTable<0>},
    {"cTSMotiveEffects+20", cTSMotiveEffects::kEffectsVTable, &MotiveEffectsOwnVTable<0x14>},
};
REGISTER_VT_PAIRS(kMotiveEffectsVtPairs);

struct Event {
    std::string mTag;
    uint32_t mA = 0;
    uint32_t mB = 0;
    uint32_t mC = 0;
    bool operator==(const Event &o) const { return mTag == o.mTag && mA == o.mA && mB == o.mB && mC == o.mC; }
};

uint32_t FloatBits(float f)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &f, 4);
    return bits;
}

class FakeMotives : public ifaces::cITSMotivesStub<FakeMotives> {
public:
    uint32_t mId = 0;
    uint32_t mRefCount = 0;
    float mValues[18]{};
    bool mValid[18]{};
    std::vector<Event> *mLog = nullptr;

    FakeMotives()
    {
        for (bool &v : mValid) v = true;
    }

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    uint32_t AddRef() override
    {
        ++mRefCount;
        if (mLog) mLog->push_back({"motives.AddRef", mId, mRefCount, 0});
        return mRefCount;
    }
    uint32_t Release() override
    {
        --mRefCount;
        if (mLog) mLog->push_back({"motives.Release", mId, mRefCount, 0});
        return mRefCount;
    }
    bool IsMotiveValid(uint32_t motive) override
    {
        const bool v = (motive < 18u) ? mValid[motive] : false;
        if (mLog) mLog->push_back({"motives.IsValid", mId, motive, v ? 1u : 0u});
        return v;
    }
    float GetMotive(uint32_t motive) override
    {
        const float val = (motive < 18u) ? mValues[motive] : 0.0f;
        if (mLog) mLog->push_back({"motives.Get", mId, motive, FloatBits(val)});
        return val;
    }
    void SetMotive(uint32_t motive, float value) override
    {
        if (motive < 18u) mValues[motive] = value;
        if (mLog) mLog->push_back({"motives.Set", mId, motive, FloatBits(value)});
    }
};

class FakePerson : public ifaces::cITSPersonStub<FakePerson> {
public:
    uint32_t mId = 0;
    uint32_t mRefCount = 0;
    uint8_t mIsHuman = 1;
    ifaces::cITSMotives *mMotives = nullptr;
    std::vector<Event> *mLog = nullptr;

    FakePerson()
    {
        static constexpr size_t kPersonVTableSlots = 172; // exact virtual slot count of ifaces::cITSPerson
        static void *sVTable[kPersonVTableSlots];
        static bool sInit = false;
        if (!sInit) {
            std::memcpy(sVTable, shape::VTableAt(this, 0), sizeof(sVTable));
            sVTable[17] = reinterpret_cast<void *>(&GetMotivesThunk);
            sInit = true;
        }
        shape::VTableAt(this, 0) = sVTable;
    }

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    static ifaces::cITSMotives *__fastcall GetMotivesThunk(FakePerson *self, void *)
    {
        if (self->mLog) self->mLog->push_back({"person.GetMotives", self->mId, self->mMotives ? 1u : 0u, 0});
        return self->mMotives;
    }

    uint32_t AddRef() override
    {
        ++mRefCount;
        if (mLog) mLog->push_back({"person.AddRef", mId, mRefCount, 0});
        return mRefCount;
    }
    uint32_t Release() override
    {
        --mRefCount;
        if (mLog) mLog->push_back({"person.Release", mId, mRefCount, 0});
        return mRefCount;
    }
    uint8_t IsHuman() override
    {
        if (mLog) mLog->push_back({"person.IsHuman", mId, mIsHuman, 0});
        return mIsHuman;
    }
};

class FakeTreeTableEntry : public cTSTreeTableEntry {
public:
    float mAdValues[18]{};
    void *mExpectedPerson = nullptr;
    std::vector<Event> *mLog = nullptr;

    float GetAdValue(void *person, uint32_t motive) override
    {
        const float val = (motive < 18u) ? mAdValues[motive] : 0.0f;
        if (mLog) mLog->push_back({"entry.GetAd", person == mExpectedPerson ? 1u : 0u, motive, FloatBits(val)});
        return val;
    }
};

class FakePiecewise : public cITSMotivePiecewiseFunction {
public:
    uint32_t mIndex = 0;
    std::vector<Event> *mLog = nullptr;
    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    void Reset(int32_t capacity) override
    {
        if (mLog) mLog->push_back({"fn.Reset", mIndex, static_cast<uint32_t>(capacity), 0});
    }
    void AddPoint(const MotiveCurvePoint *pt) override
    {
        if (mLog) mLog->push_back({"fn.AddPoint", mIndex, FloatBits(pt->mX), FloatBits(pt->mY)});
    }
};

class FakeCurve : public ifaces::cITSMotiveCurveStub<FakeCurve> {
public:
    uint32_t mIndex = 0;
    float mA = 0.01f;
    float mB = 0.5f;
    float mC = 1.0f;
    FakePiecewise mFn;
    std::vector<Event> *mLog = nullptr;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }

    void *GetFunction() override
    {
        mFn.mIndex = mIndex;
        mFn.mLog = mLog;
        if (mLog) mLog->push_back({"curve.GetFn", mIndex, 0, 0});
        return &mFn;
    }
    void SetMotiveIndex(int32_t motive) override
    {
        if (mLog) mLog->push_back({"curve.SetIdx", mIndex, static_cast<uint32_t>(motive), 0});
    }
    float Evaluate(float x) override
    {
        // Quadratic curve so f(x+1) - f(x) depends nonlinearly on x and has non-zero asymmetric derivative!
        const float y = mA * x * x + mB * x + mC;
        if (mLog) mLog->push_back({"curve.Eval", mIndex, FloatBits(x), FloatBits(y)});
        return y;
    }
};

struct CurveOverrideCtx {
    int32_t mCount = 16;
    FakeCurve mCurves[18];
    std::vector<Event> *mLog = nullptr;
};
CurveOverrideCtx *gCurveOverride = nullptr;

int32_t __fastcall OverrideGetCurveCount(void *, void *)
{
    return gCurveOverride ? gCurveOverride->mCount : 0;
}
ifaces::cITSMotiveCurve *__fastcall OverrideGetCurve(void *, void *, int32_t index)
{
    if (gCurveOverride && index >= 0 && index < 18) return &gCurveOverride->mCurves[index];
    return nullptr;
}

void ConfigureNonlinearCurves(CurveOverrideCtx &ctx, int32_t count, std::vector<Event> *log)
{
    ctx.mCount = count;
    ctx.mLog = log;
    for (int32_t i = 0; i < 18; ++i) {
        ctx.mCurves[i].mIndex = static_cast<uint32_t>(i);
        ctx.mCurves[i].mA = 0.003f * static_cast<float>((i % 4) + 1);
        ctx.mCurves[i].mB = 0.75f + 0.05f * static_cast<float>(i);
        ctx.mCurves[i].mC = -2.0f + 0.25f * static_cast<float>(i);
        ctx.mCurves[i].mLog = log;
    }
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// 1. Construct, Destruct, Deleting Destructor, Both Faces (QI / AddRef / Release +0 & +0x14 thunks, AsCurveSet, slots)
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(MotiveEffects_ConstructDestructAndFaces, 0x5b0490)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    using QIFn = bool(__thiscall *)(void *, uint32_t, void **);
    using AddRefFn = uint32_t(__thiscall *)(void *);
    using ReleaseFn = uint32_t(__thiscall *)(void *);
    using AsSetFn = void *(__thiscall *)(void *);
    using CountFn = int32_t(__thiscall *)(void *);
    using GetCurveFn = void *(__thiscall *)(void *, int32_t);

    auto origCtor = ctx.Original<CtorFn>(0x5b0490);
    auto origDtor = ctx.Original<DtorFn>(0x5b04f0);

    // A) Stack construct, verify vtables, mRefCount == 0, mPerson == null, mMotives == null, curve count == 16.
    alignas(cTSMotiveEffects) uint8_t origBuf[cTSMotiveEffects::kSize]{};
    alignas(cTSMotiveEffects) uint8_t oursBuf[cTSMotiveEffects::kSize]{};
    origCtor(origBuf);
    cTSMotiveEffects *const ours = cTSMotiveEffectsAdapters::Construct(oursBuf, nullptr);

    if (!vtpair::Same(vtpair::WordAt(origBuf, 0), vtpair::WordAt(oursBuf, 0)) ||
        !vtpair::Same(vtpair::WordAt(origBuf, 0x14), vtpair::WordAt(oursBuf, 0x14))) {
        ctx.Fail("Construct vtable pair mismatch");
        return;
    }
    if (std::memcmp(origBuf + 0x10, oursBuf + 0x10, 4) != 0 || std::memcmp(origBuf + 0x18, oursBuf + 0x18, 8) != 0) {
        ctx.Fail("Construct scalar fields mismatch");
        return;
    }

    // Inherited +0 slots 8/9/10
    if (CallSlot<CountFn>(origBuf, 8) != CallSlot<CountFn>(ours, 8) ||
        CallSlot<CountFn>(ours, 8) != 16) {
        ctx.Fail("GetCurveCount mismatch");
        return;
    }
    for (int32_t idx : {-1, 0, 5, 15, 16}) {
        void *c1 = CallSlot<GetCurveFn>(origBuf, 9, idx);
        void *c2 = CallSlot<GetCurveFn>(ours, 9, idx);
        void *m1 = CallSlot<GetCurveFn>(origBuf, 10, idx);
        void *m2 = CallSlot<GetCurveFn>(ours, 10, idx);
        if ((c1 == nullptr) != (c2 == nullptr) || (m1 == nullptr) != (m2 == nullptr) || c1 != m1 || c2 != m2) {
            ctx.Fail("GetCurveConst/GetCurve(%d) nullability mismatch", idx);
            return;
        }
    }

    // +0x14 slot 3: AsCurveSet (0x500cb0)
    void *const origFace20 = origBuf + 0x14;
    void *const oursFace20 = static_cast<cITSMotiveEffects *>(ours);
    if (CallSlot<AsSetFn>(origFace20, 3) != origBuf || CallSlot<AsSetFn>(oursFace20, 3) != oursBuf) {
        ctx.Fail("AsCurveSet (0x500cb0) mismatch");
        return;
    }

    // QueryInterface on BOTH faces (+0: 0x5b0c00, +0x14 thunk: 0x5b0c31)
    const uint32_t iids[] = {0x00000001u, cITSMotiveCurveSet::kIid, cITSMotiveEffects::kIid, 0u, 0xbadc0deu};
    for (int face = 0; face < 2; ++face) {
        void *const oTarget = (face == 0) ? static_cast<void *>(origBuf) : origFace20;
        void *const uTarget = (face == 0) ? static_cast<void *>(oursBuf) : oursFace20;
        for (uint32_t iid : iids) {
            void *origOut = reinterpret_cast<void *>(0x11223344u);
            void *oursOut = reinterpret_cast<void *>(0x11223344u);
            const bool r1 = CallSlot<QIFn>(oTarget, 0, iid, &origOut);
            const bool r2 = CallSlot<QIFn>(uTarget, 0, iid, &oursOut);
            if (r1 != r2) {
                ctx.Fail("QI face=%d iid=0x%x bool mismatch", face, iid);
                return;
            }
            if (r1) {
                const ptrdiff_t d1 = static_cast<uint8_t *>(origOut) - origBuf;
                const ptrdiff_t d2 = static_cast<uint8_t *>(oursOut) - oursBuf;
                if (d1 != d2) {
                    ctx.Fail("QI face=%d iid=0x%x face offset mismatch (%td vs %td)", face, iid, d1, d2);
                    return;
                }
            } else if (origOut != reinterpret_cast<void *>(0x11223344u) ||
                       oursOut != reinterpret_cast<void *>(0x11223344u)) {
                ctx.Fail("QI face=%d iid=0x%x clobbered out on failure", face, iid);
                return;
            }
        }
    }

    // AddRef & Release through both faces (+0: 0x5b05f0/0x5b0c40; +0x14 thunks: 0x5b05f5/0x5b0c45)
    for (int face = 0; face < 2; ++face) {
        void *const oTarget = (face == 0) ? static_cast<void *>(origBuf) : origFace20;
        void *const uTarget = (face == 0) ? static_cast<void *>(oursBuf) : oursFace20;
        if (CallSlot<AddRefFn>(oTarget, 1) != CallSlot<AddRefFn>(uTarget, 1)) {
            ctx.Fail("AddRef face=%d mismatch", face);
            return;
        }
        if (CallSlot<ReleaseFn>(oTarget, 2) != CallSlot<ReleaseFn>(uTarget, 2)) {
            ctx.Fail("Release face=%d mismatch", face);
            return;
        }
    }

    // Destruct with both mPerson and mMotives populated -> verify exact Release order (mMotives THEN mPerson!)
    {
        std::vector<Event> origLog, oursLog;
        FakePerson pOrig, pOurs;
        FakeMotives mOrig, mOurs;
        pOrig.mId = pOurs.mId = 1;
        mOrig.mId = mOurs.mId = 2;
        pOrig.mRefCount = pOurs.mRefCount = 3;
        mOrig.mRefCount = mOurs.mRefCount = 4;
        pOrig.mLog = mOrig.mLog = &origLog;
        pOurs.mLog = mOurs.mLog = &oursLog;

        auto *po = static_cast<ifaces::cITSPerson *>(&pOrig);
        auto *mo = static_cast<ifaces::cITSMotives *>(&mOrig);
        std::memcpy(origBuf + 0x18, &po, 4);
        std::memcpy(origBuf + 0x1c, &mo, 4);
        ours->mPerson = &pOurs;
        ours->mMotives = &mOurs;

        origDtor(origBuf);
        cTSMotiveEffectsAdapters::Destruct(ours, nullptr);
        if (origLog != oursLog || origLog.size() != 2 || origLog[0].mTag != "motives.Release" ||
            origLog[1].mTag != "person.Release") {
            ctx.Fail("Destruct release order mismatch");
            return;
        }
    }

    // Adapter trap-vtable test: Destruct adapter on original-built object with trap vtables must not dispatch virtually.
    {
        gEffectsTrapHits = 0;
        void *trapVt[12];
        for (auto &slot : trapVt) slot = shape::TrapFor<shape::Count<gEffectsTrapHits>>(0);
        alignas(cTSMotiveEffects) uint8_t trapBuf[cTSMotiveEffects::kSize]{};
        origCtor(trapBuf);
        shape::VTableAt(trapBuf, 0) = trapVt;
        shape::VTableAt(trapBuf, 0x14) = trapVt;
        cTSMotiveEffectsAdapters::Destruct(reinterpret_cast<cTSMotiveEffects *>(trapBuf), nullptr);
        if (gEffectsTrapHits != 0) {
            ctx.Fail("cTSMotiveEffectsAdapters::Destruct dispatched virtually (%u hits)", gEffectsTrapHits);
            return;
        }
    }

    // Heap Release to 0 through +0 AND +0x14 thunk -> calls deleting destructor (0x5b0560) with flags=1, size=0x20.
    for (int face = 0; face < 2; ++face) {
        void *const oMem = ::operator new(cTSMotiveEffects::kSize);
        origCtor(oMem);
        cTSMotiveEffects *const uObj = new cTSMotiveEffects();

        void *const oTarget = (face == 0) ? oMem : static_cast<uint8_t *>(oMem) + 0x14;
        void *const uTarget = (face == 0) ? static_cast<void *>(uObj) : static_cast<cITSMotiveEffects *>(uObj);
        CallSlot<AddRefFn>(oTarget, 1);
        CallSlot<AddRefFn>(uTarget, 1);

        shape::DeleteRecorder delRec;
        delRec.Begin();
        const uint32_t r1 = CallSlot<ReleaseFn>(oTarget, 2);
        delRec.End();
        const bool d1Ok = (delRec.Count() >= 1 && delRec.Is(delRec.Count() - 1, oMem, cTSMotiveEffects::kSize));
        delRec.Release();

        delRec.Begin();
        const uint32_t r2 = CallSlot<ReleaseFn>(uTarget, 2);
        delRec.End();
        const bool d2Ok = (delRec.Count() >= 1 && delRec.Is(delRec.Count() - 1, uObj, cTSMotiveEffects::kSize));
        delRec.Release();

        if (r1 != 0 || r2 != 0 || !d1Ok || !d2Ok) {
            ctx.Fail("Heap Release-to-0 face=%d mismatch", face);
            return;
        }
    }

    // Deleting destructor with flags=0 (must not free object itself)
    {
        alignas(cTSMotiveEffects) uint8_t oBuf[cTSMotiveEffects::kSize]{};
        alignas(cTSMotiveEffects) uint8_t uBuf[cTSMotiveEffects::kSize]{};
        origCtor(oBuf);
        cTSMotiveEffects *const u = ::new (uBuf) cTSMotiveEffects();

        shape::DeleteRecorder delRec;
        delRec.Begin();
        void *ret1 = CallSlot<DelDtorFn>(oBuf, 11, 0u);
        delRec.End();
        const bool oFreedSelf = delRec.Deleted(oBuf);
        delRec.Release();

        delRec.Begin();
        void *ret2 = CallSlot<DelDtorFn>(u, 11, 0u);
        delRec.End();
        const bool uFreedSelf = delRec.Deleted(uBuf);
        delRec.Release();

        if (ret1 != oBuf || ret2 != uBuf || oFreedSelf || uFreedSelf) {
            ctx.Fail("Deleting dtor (flags=0) mismatch");
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 2. AttachPerson (0x5b0af0) and DetachPerson (0x5b0c50)
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(MotiveEffects_AttachAndDetach, 0x5b0af0)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using AttachFn = bool(__thiscall *)(void *, ifaces::cITSPerson *);
    using DetachFn = bool(__thiscall *)(void *);

    auto origCtor = ctx.Original<CtorFn>(0x5b0490);
    auto origDtor = ctx.Original<DtorFn>(0x5b04f0);

    alignas(cTSMotiveEffects) uint8_t origBuf[cTSMotiveEffects::kSize]{};
    alignas(cTSMotiveEffects) uint8_t oursBuf[cTSMotiveEffects::kSize]{};
    origCtor(origBuf);
    cTSMotiveEffects *const ours = ::new (oursBuf) cTSMotiveEffects();

    void *const origFace20 = origBuf + 0x14;
    void *const oursFace20 = static_cast<cITSMotiveEffects *>(ours);

    // Override +0 slots 8/10 to log every curve init call in AttachPerson!
    void *origVt0[12];
    void *oursVt0[12];
    std::memcpy(origVt0, shape::VTableAt(origBuf, 0), sizeof(origVt0));
    std::memcpy(oursVt0, shape::VTableAt(oursBuf, 0), sizeof(oursVt0));
    origVt0[8] = oursVt0[8] = reinterpret_cast<void *>(&OverrideGetCurveCount);
    origVt0[10] = oursVt0[10] = reinterpret_cast<void *>(&OverrideGetCurve);
    void **savedOrigVt0 = shape::VTableAt(origBuf, 0);
    void **savedOursVt0 = shape::VTableAt(oursBuf, 0);

    std::vector<Event> origLog, oursLog;
    FakeMotives m1Orig, m1Ours, m2Orig, m2Ours;
    FakePerson p1Orig, p1Ours, p2Orig, p2Ours, p3Orig, p3Ours;
    m1Orig.mId = m1Ours.mId = 10;
    m2Orig.mId = m2Ours.mId = 20;
    p1Orig.mId = p1Ours.mId = 1;
    p2Orig.mId = p2Ours.mId = 2;
    p3Orig.mId = p3Ours.mId = 3;
    p1Orig.mRefCount = p1Ours.mRefCount = 5;
    p2Orig.mRefCount = p2Ours.mRefCount = 5;
    p3Orig.mRefCount = p3Ours.mRefCount = 5;
    m1Orig.mRefCount = m1Ours.mRefCount = 5;
    m2Orig.mRefCount = m2Ours.mRefCount = 5;
    p1Orig.mMotives = &m1Orig;
    p1Ours.mMotives = &m1Ours;
    p2Orig.mMotives = nullptr;
    p2Ours.mMotives = nullptr;
    p3Orig.mMotives = &m2Orig;
    p3Ours.mMotives = &m2Ours;
    p1Orig.mLog = p2Orig.mLog = p3Orig.mLog = m1Orig.mLog = m2Orig.mLog = &origLog;
    p1Ours.mLog = p2Ours.mLog = p3Ours.mLog = m1Ours.mLog = m2Ours.mLog = &oursLog;

    CurveOverrideCtx curveCtx;
    auto runAttach = [&](ifaces::cITSPerson *po, ifaces::cITSPerson *pu, int32_t curveCount, const char *label) -> bool {
        origLog.clear();
        oursLog.clear();
        shape::VTableAt(origBuf, 0) = origVt0;
        shape::VTableAt(oursBuf, 0) = oursVt0;

        ConfigureNonlinearCurves(curveCtx, curveCount, &origLog);
        gCurveOverride = &curveCtx;
        const bool r1 = CallSlot<AttachFn>(origFace20, 4, po);

        ConfigureNonlinearCurves(curveCtx, curveCount, &oursLog);
        gCurveOverride = &curveCtx;
        const bool r2 = CallSlot<AttachFn>(oursFace20, 4, pu);
        gCurveOverride = nullptr;

        shape::VTableAt(origBuf, 0) = savedOrigVt0;
        shape::VTableAt(oursBuf, 0) = savedOursVt0;

        if (r1 != r2 || origLog != oursLog) {
            ctx.Fail("AttachPerson(%s) mismatch: r=%d/%d log=%zu/%zu", label, r1, r2, origLog.size(), oursLog.size());
            return false;
        }
        return true;
    };

    if (!runAttach(nullptr, nullptr, 3, "null") ||
        !runAttach(&p1Orig, &p1Ours, 3, "p1-with-m1") ||
        !runAttach(&p1Orig, &p1Ours, 0, "p1-same-count0") ||
        !runAttach(&p2Orig, &p2Ours, 2, "p2-null-motives") ||
        !runAttach(&p3Orig, &p3Ours, 2, "p3-with-m2")) {
        return;
    }

    // DetachPerson (non-null -> null, then null -> null no-op)
    for (int step = 0; step < 2; ++step) {
        origLog.clear();
        oursLog.clear();
        const bool d1 = CallSlot<DetachFn>(origFace20, 5);
        const bool d2 = CallSlot<DetachFn>(oursFace20, 5);
        if (d1 != d2 || origLog != oursLog || std::memcmp(origBuf + 0x18, oursBuf + 0x18, 8) != 0) {
            ctx.Fail("DetachPerson step %d mismatch", step);
            return;
        }
    }

    origDtor(origBuf);
    ours->~cTSMotiveEffects();
}

// ---------------------------------------------------------------------------------------------------------------------
// 3. GetAverageHappiness (0x5b06d0) and ScoreEntry (0x5b07d0)
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(MotiveEffects_HappinessAndScoreEntry, 0x5b06d0)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using HappyFn = float(__thiscall *)(void *);
    using ScoreFn = float(__thiscall *)(void *, cITSTreeTableEntry *);

    auto origCtor = ctx.Original<CtorFn>(0x5b0490);
    auto origDtor = ctx.Original<DtorFn>(0x5b04f0);

    alignas(cTSMotiveEffects) uint8_t origBuf[cTSMotiveEffects::kSize]{};
    alignas(cTSMotiveEffects) uint8_t oursBuf[cTSMotiveEffects::kSize]{};
    origCtor(origBuf);
    cTSMotiveEffects *const ours = ::new (oursBuf) cTSMotiveEffects();

    void *const origFace20 = origBuf + 0x14;
    void *const oursFace20 = static_cast<cITSMotiveEffects *>(ours);

    void *origVt0[12];
    void *oursVt0[12];
    std::memcpy(origVt0, shape::VTableAt(origBuf, 0), sizeof(origVt0));
    std::memcpy(oursVt0, shape::VTableAt(oursBuf, 0), sizeof(oursVt0));
    origVt0[8] = oursVt0[8] = reinterpret_cast<void *>(&OverrideGetCurveCount);
    origVt0[9] = oursVt0[9] = reinterpret_cast<void *>(&OverrideGetCurve);
    void **savedOrigVt0 = shape::VTableAt(origBuf, 0);
    void **savedOursVt0 = shape::VTableAt(oursBuf, 0);

    FakePerson pOrig, pOurs;
    FakeMotives mOrig, mOurs;
    pOrig.mId = pOurs.mId = 1;
    mOrig.mId = mOurs.mId = 2;
    pOrig.mRefCount = pOurs.mRefCount = 5;
    mOrig.mRefCount = mOurs.mRefCount = 5;
    for (int i = 0; i < 18; ++i) {
        mOrig.mValues[i] = mOurs.mValues[i] = -75.0f + 9.25f * static_cast<float>(i);
    }

    auto *po = static_cast<ifaces::cITSPerson *>(&pOrig);
    auto *mo = static_cast<ifaces::cITSMotives *>(&mOrig);
    std::memcpy(origBuf + 0x18, &po, 4);
    std::memcpy(origBuf + 0x1c, &mo, 4);
    ours->mPerson = &pOurs;
    ours->mMotives = &mOurs;

    FakeTreeTableEntry entryOrig, entryOurs;
    entryOrig.mExpectedPerson = &pOrig;
    entryOurs.mExpectedPerson = &pOurs;
    for (int i = 0; i < 18; ++i) {
        entryOrig.mAdValues[i] = entryOurs.mAdValues[i] = -12.5f + 3.5f * static_cast<float>(i);
    }

    CurveOverrideCtx curveCtx;
    for (uint8_t human : {uint8_t(0), uint8_t(1)}) {
        pOrig.mIsHuman = pOurs.mIsHuman = human;
        for (int32_t count : {0, 16, 18}) {
            std::vector<Event> origLog, oursLog;
            pOrig.mLog = mOrig.mLog = entryOrig.mLog = &origLog;
            pOurs.mLog = mOurs.mLog = entryOurs.mLog = &oursLog;

            shape::VTableAt(origBuf, 0) = origVt0;
            shape::VTableAt(oursBuf, 0) = oursVt0;

            ConfigureNonlinearCurves(curveCtx, count, &origLog);
            gCurveOverride = &curveCtx;
            const float h1 = CallSlot<HappyFn>(origFace20, 6);
            const float s1 = CallSlot<ScoreFn>(origFace20, 7, &entryOrig);

            ConfigureNonlinearCurves(curveCtx, count, &oursLog);
            gCurveOverride = &curveCtx;
            const float h2 = CallSlot<HappyFn>(oursFace20, 6);
            const float s2 = CallSlot<ScoreFn>(oursFace20, 7, &entryOurs);
            gCurveOverride = nullptr;

            shape::VTableAt(origBuf, 0) = savedOrigVt0;
            shape::VTableAt(oursBuf, 0) = savedOursVt0;

            if (origLog != oursLog || FloatBits(h1) != FloatBits(h2) || FloatBits(s1) != FloatBits(s2)) {
                ctx.Fail("Happiness/ScoreEntry (human=%u count=%d) mismatch: h=%f/%f s=%f/%f", human, count, h1, h2,
                         s1, s2);
                return;
            }
        }
    }

    pOrig.mLog = pOurs.mLog = mOrig.mLog = mOurs.mLog = nullptr;
    origDtor(origBuf);
    ours->~cTSMotiveEffects();
}

// ---------------------------------------------------------------------------------------------------------------------
// 4. SelectWorstMotiveMask (0x5b08e0)
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(MotiveEffects_SelectWorstMotiveMask, 0x5b08e0)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using WorstFn = uint32_t(__thiscall *)(void *, int32_t, const uint32_t *, uint32_t);

    auto origCtor = ctx.Original<CtorFn>(0x5b0490);
    auto origDtor = ctx.Original<DtorFn>(0x5b04f0);

    alignas(cTSMotiveEffects) uint8_t origBuf[cTSMotiveEffects::kSize]{};
    alignas(cTSMotiveEffects) uint8_t oursBuf[cTSMotiveEffects::kSize]{};
    origCtor(origBuf);
    cTSMotiveEffects *const ours = ::new (oursBuf) cTSMotiveEffects();

    void *const origFace20 = origBuf + 0x14;
    void *const oursFace20 = static_cast<cITSMotiveEffects *>(ours);

    void *origVt0[12];
    void *oursVt0[12];
    std::memcpy(origVt0, shape::VTableAt(origBuf, 0), sizeof(origVt0));
    std::memcpy(oursVt0, shape::VTableAt(oursBuf, 0), sizeof(oursVt0));
    origVt0[8] = oursVt0[8] = reinterpret_cast<void *>(&OverrideGetCurveCount);
    void **savedOrigVt0 = shape::VTableAt(origBuf, 0);
    void **savedOursVt0 = shape::VTableAt(oursBuf, 0);

    FakePerson pOrig, pOurs;
    FakeMotives mOrig, mOurs;
    pOrig.mId = pOurs.mId = 1;
    mOrig.mId = mOurs.mId = 2;
    pOrig.mRefCount = pOurs.mRefCount = 5;
    mOrig.mRefCount = mOurs.mRefCount = 5;

    auto *po = static_cast<ifaces::cITSPerson *>(&pOrig);
    auto *mo = static_cast<ifaces::cITSMotives *>(&mOrig);
    std::memcpy(origBuf + 0x18, &po, 4);
    std::memcpy(origBuf + 0x1c, &mo, 4);
    ours->mPerson = &pOurs;
    ours->mMotives = &mOurs;

    std::mt19937 rng(0x5b08e0u);
    CurveOverrideCtx curveCtx;

    struct WorstCase {
        uint8_t human;
        int32_t count;
        int32_t maxCount;
        uint32_t excludedMask;
        bool sparseEnabled;
        int tieMode; // 0: distinct, 1: all -100 (clamped tie), 2: paired ties, 3: all +100
    };
    const WorstCase cases[] = {
        {1, 0, 3, 0u, false, 0},
        {1, 16, 0, 0u, false, 0},
        {1, 16, 1, 0u, false, 0},
        {1, 16, 3, 0u, false, 0},
        {0, 16, 3, 0u, false, 0},
        {1, 16, 3, 0x000080a1u, false, 0},
        {0, 16, 3, 0x00000022u, true, 0},
        {1, 16, 16, 0u, true, 0},
        {1, 16, 4, 0xffffffffu, false, 0},
        {1, 18, 5, 0u, false, 0},
        {1, 16, 3, 0u, false, 1}, // all motives clamped at -100.0f (full tie)
        {1, 16, 3, 0u, true, 1},  // full tie with sparse enabled filter
        {0, 16, 4, 0u, false, 2}, // paired ties across pet motives
        {1, 16, 2, 0u, false, 3}, // all motives clamped at +100.0f (full tie)
    };

    for (size_t idx = 0; idx < sizeof(cases) / sizeof(cases[0]); ++idx) {
        const WorstCase &c = cases[idx];
        pOrig.mIsHuman = pOurs.mIsHuman = c.human;

        uint32_t enabled[18]{};
        for (int i = 0; i < 18; ++i) {
            float val = 0.0f;
            if (c.tieMode == 1) {
                val = -100.0f;
            } else if (c.tieMode == 2) {
                val = static_cast<float>((i / 2) * 15 - 60);
            } else if (c.tieMode == 3) {
                val = 100.0f;
            } else {
                val = static_cast<float>(static_cast<int32_t>((rng() % 200) - 100)) + 0.01f * static_cast<float>(i);
            }
            mOrig.mValues[i] = mOurs.mValues[i] = val;
            enabled[i] = c.sparseEnabled ? ((i % 2 == 0) ? 1u : 0u) : 1u;
        }
        // Make motive 3 and 4 the lowest possible to verify they are excluded!
        mOrig.mValues[3] = mOurs.mValues[3] = -999.0f;
        mOrig.mValues[4] = mOurs.mValues[4] = -998.0f;

        std::vector<Event> origLog, oursLog;
        pOrig.mLog = mOrig.mLog = &origLog;
        pOurs.mLog = mOurs.mLog = &oursLog;

        shape::VTableAt(origBuf, 0) = origVt0;
        shape::VTableAt(oursBuf, 0) = oursVt0;

        ConfigureNonlinearCurves(curveCtx, c.count, &origLog);
        gCurveOverride = &curveCtx;
        const uint32_t r1 = CallSlot<WorstFn>(origFace20, 8, c.maxCount, enabled, c.excludedMask);

        ConfigureNonlinearCurves(curveCtx, c.count, &oursLog);
        gCurveOverride = &curveCtx;
        const uint32_t r2 = CallSlot<WorstFn>(oursFace20, 8, c.maxCount, enabled, c.excludedMask);
        gCurveOverride = nullptr;

        shape::VTableAt(origBuf, 0) = savedOrigVt0;
        shape::VTableAt(oursBuf, 0) = savedOursVt0;

        if (r1 != r2 || origLog != oursLog) {
            ctx.Fail("SelectWorstMotiveMask case %zu mismatch: 0x%x vs 0x%x", idx, r1, r2);
            return;
        }
    }

    pOrig.mLog = pOurs.mLog = mOrig.mLog = mOurs.mLog = nullptr;
    origDtor(origBuf);
    ours->~cTSMotiveEffects();
}

// ---------------------------------------------------------------------------------------------------------------------
// 5. ComputeMotiveDerivatives (0x5b0600)
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(MotiveEffects_ComputeMotiveDerivatives, 0x5b0600)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DerivFn = void(__thiscall *)(void *, ifaces::cITSMotives *);

    auto origCtor = ctx.Original<CtorFn>(0x5b0490);
    auto origDtor = ctx.Original<DtorFn>(0x5b04f0);

    alignas(cTSMotiveEffects) uint8_t origBuf[cTSMotiveEffects::kSize]{};
    alignas(cTSMotiveEffects) uint8_t oursBuf[cTSMotiveEffects::kSize]{};
    origCtor(origBuf);
    cTSMotiveEffects *const ours = ::new (oursBuf) cTSMotiveEffects();

    void *const origFace20 = origBuf + 0x14;
    void *const oursFace20 = static_cast<cITSMotiveEffects *>(ours);

    void *origVt0[12];
    void *oursVt0[12];
    std::memcpy(origVt0, shape::VTableAt(origBuf, 0), sizeof(origVt0));
    std::memcpy(oursVt0, shape::VTableAt(oursBuf, 0), sizeof(oursVt0));
    origVt0[8] = oursVt0[8] = reinterpret_cast<void *>(&OverrideGetCurveCount);
    origVt0[9] = oursVt0[9] = reinterpret_cast<void *>(&OverrideGetCurve);
    void **savedOrigVt0 = shape::VTableAt(origBuf, 0);
    void **savedOursVt0 = shape::VTableAt(oursBuf, 0);

    FakePerson pOrig, pOurs;
    FakeMotives srcOrig, srcOurs;
    pOrig.mId = pOurs.mId = 1;
    srcOrig.mId = srcOurs.mId = 2;
    pOrig.mRefCount = pOurs.mRefCount = 5;
    srcOrig.mRefCount = srcOurs.mRefCount = 5;
    for (int i = 0; i < 18; ++i) {
        srcOrig.mValues[i] = srcOurs.mValues[i] = -60.0f + 8.5f * static_cast<float>(i);
    }

    auto *po = static_cast<ifaces::cITSPerson *>(&pOrig);
    auto *mo = static_cast<ifaces::cITSMotives *>(&srcOrig);
    std::memcpy(origBuf + 0x18, &po, 4);
    std::memcpy(origBuf + 0x1c, &mo, 4);
    ours->mPerson = &pOurs;
    ours->mMotives = &srcOurs;

    CurveOverrideCtx curveCtx;
    for (int32_t count : {0, 16}) {
        FakeMotives outOrig, outOurs;
        outOrig.mId = outOurs.mId = 99;
        for (int i = 0; i < 18; ++i) {
            // Keep 3 and 4 marked valid so the explicit i != 4 && i != 3 guard is exercised!
            const bool valid = (i != 2 && i != 10 && i != 11 && i != 12);
            outOrig.mValid[i] = outOurs.mValid[i] = valid;
            outOrig.mValues[i] = outOurs.mValues[i] = 1234.0f;
        }

        std::vector<Event> origLog, oursLog;
        srcOrig.mLog = outOrig.mLog = &origLog;
        srcOurs.mLog = outOurs.mLog = &oursLog;

        shape::VTableAt(origBuf, 0) = origVt0;
        shape::VTableAt(oursBuf, 0) = oursVt0;

        ConfigureNonlinearCurves(curveCtx, count, &origLog);
        gCurveOverride = &curveCtx;
        CallSlot<DerivFn>(origFace20, 9, &outOrig);

        ConfigureNonlinearCurves(curveCtx, count, &oursLog);
        gCurveOverride = &curveCtx;
        CallSlot<DerivFn>(oursFace20, 9, &outOurs);
        gCurveOverride = nullptr;

        shape::VTableAt(origBuf, 0) = savedOrigVt0;
        shape::VTableAt(oursBuf, 0) = savedOursVt0;

        if (origLog != oursLog) {
            ctx.Fail("ComputeMotiveDerivatives(count=%d) log mismatch", count);
            return;
        }
        for (int i = 0; i < 18; ++i) {
            if (FloatBits(outOrig.mValues[i]) != FloatBits(outOurs.mValues[i])) {
                ctx.Fail("ComputeMotiveDerivatives(count=%d) out[%d] mismatch: %f vs %f", count, i, outOrig.mValues[i],
                         outOurs.mValues[i]);
                return;
            }
        }
    }

    srcOrig.mLog = srcOurs.mLog = nullptr;
    origDtor(origBuf);
    ours->~cTSMotiveEffects();
}
