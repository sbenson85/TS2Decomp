#pragma once
#include "gz/cIGZUnknown.h"
#include "sg/AnimPathsCommon.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cLocoCycle (lane 261119e, row AN-4d; real C++ inheritance since lane 261214zh): one cycle of a
// locomotion set: the animations it plays (four counted animation instances), the interfaces it holds (counted, each
// reaching its cIGZUnknown through its own vbptr at +4), the cycle linked to it and the floats its update (face slot 0,
// 0xa0aba0) works with. RVAs are 1.18.0.187.
// Objects come from the class's own pool (0xa0aaa0, 0xa8-byte elements, the same code as cWayPoint's at 0x1067bcc).
//
// Layout (0xa8 bytes, from the compiler, checked below):
//   +0x00 primary vtable (0xe65980 in the image): 0 the deleting destructor 0xa0ab40, 1 PlayAnimation 0xa0c6b0
//   +0x04 vbptr (0xe65a94): word 1 the cIGZUnknown (+0x98), word 2 the face (+0xa0), relative to +4
//   +0x08..+0x93 members
//   +0x94 vtordisp of +0x98
//   +0x98 cIGZUnknown (0xe6598c: QueryInterface 0xa0bf90, AddRef 0xa0ab80, Release 0xa0c020)
//   +0x9c vtordisp of +0xa0
//   +0xa0 cILocoCycle face (iid 0xaac27e5d, 0xe6599c, 62 slots)
//   +0xa4 cILocoCycle vbptr (0xe65aa0): its cIGZUnknown
//
// Every face slot and cIGZUnknown slot in the image is a vtordisp thunk `sub ecx, [ecx - 4]; jmp body`.
// Hooks reach our overrides through cLocoCycleAdapters (the constructor by its C name AN_cLocoCycle_Constructor).
namespace nGZSceneDBAnim {

class cILocoCycle : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xaac27e5d;

    virtual bool Update(int32_t now, void *target, void *set) = 0; // 0
    virtual void AddToCounter(int32_t delta) = 0;                  // 1
    virtual void Clear() = 0;                                      // 2
    virtual void SetResource(void *resource) = 0;                  // 3
    virtual void SetSecondaryResource(void *resource) = 0;         // 4
    virtual void SetSideResource0(void *resource) = 0;             // 5
    virtual void SetSideResource1(void *resource) = 0;             // 6
    virtual void SetFade(float value) = 0;                         // 7
    virtual void SetBegin(float value) = 0;                        // 8
    virtual void SetEnd(float value) = 0;                          // 9
    virtual void SetStartSpeed(float value) = 0;                   // 10
    virtual void SetEndSpeed(float value) = 0;                     // 11
    virtual void SetLaps(uint32_t value) = 0;                      // 12
    virtual void SetWeightFrom(float value) = 0;                   // 13
    virtual void SetWeightTo(float value) = 0;                     // 14
    virtual void SetScale(float value) = 0;                        // 15
    virtual void SetSpeedFrom(float value) = 0;                    // 16
    virtual void SetSpeedTo(float value) = 0;                      // 17
    virtual void SetChangeAt(float value) = 0;                     // 18
    virtual void SetPhaseFrom(float value) = 0;                    // 19
    virtual void SetPhaseTo(float value) = 0;                      // 20
    virtual void SetFlipped(uint8_t value) = 0;                    // 21
    virtual void SetMark(uint8_t value) = 0;                       // 22
    virtual void SetChangePeriod(float value) = 0;                 // 23
    virtual void SetRateFrom(float value) = 0;                     // 24
    virtual void SetRateTo(float value) = 0;                       // 25
    virtual void SetChangeLength(float value) = 0;                 // 26
    virtual void SetTurnAngle(float value) = 0;                    // 27
    virtual void SetMainInstance0(void *instance) = 0;             // 28
    virtual void SetMainInstance1(void *instance) = 0;             // 29
    virtual void SetPickedCycle(void *cycle) = 0;                  // 30
    virtual void SetLinked(cILocoCycle *cycle) = 0;                // 31
    virtual void SetInner(cILocoCycle *cycle) = 0;                 // 32
    virtual cILocoCycle *Linked() = 0;                             // 33
    virtual cILocoCycle *Inner() = 0;                              // 34
    virtual cILocoCycle *Innermost() = 0;                          // 35
    virtual void *Resource() = 0;                                  // 36
    virtual void *SecondaryResource() = 0;                         // 37
    virtual void *SideResource0() = 0;                             // 38
    virtual void *SideResource1() = 0;                             // 39
    virtual float Fade() = 0;                                      // 40
    virtual float Begin() = 0;                                     // 41
    virtual float End() = 0;                                       // 42
    virtual float StartSpeed() = 0;                                // 43
    virtual float EndSpeed() = 0;                                  // 44
    virtual uint32_t Laps() = 0;                                   // 45
    virtual float WeightFrom() = 0;                                // 46
    virtual float WeightTo() = 0;                                  // 47
    virtual float Scale() = 0;                                     // 48
    virtual float WeightIn() = 0;                                  // 49
    virtual float WeightOut() = 0;                                 // 50
    virtual float SpeedFrom() = 0;                                 // 51
    virtual float SpeedTo() = 0;                                   // 52
    virtual float ChangeAt() = 0;                                  // 53
    virtual float PhaseFrom() = 0;                                 // 54
    virtual float PhaseTo() = 0;                                   // 55
    virtual uint8_t Flipped() = 0;                                 // 56
    virtual void *PickedCycle() = 0;                               // 57
    virtual uint8_t Mark() = 0;                                    // 58
    virtual float TurnAngle() = 0;                                 // 59
    virtual void *MainInstance0() = 0;                             // 60
    virtual void *MainInstance1() = 0;                             // 61
};

class cLocoCycle : public virtual cILocoCycle {
public:
    static constexpr uint32_t kSize = 0xa8;
    static constexpr uint32_t kClassId = 0xaac27e64;
    static constexpr int32_t kUnknownOffset = 0x98;
    static constexpr int32_t kFaceOffset = 0xa0;
    static constexpr int32_t kNoCounter = 0x7fffff00;

    // 0xa0a740 (__thiscall, ret 4: the most-derived flag).
    cLocoCycle();
    // 0xa0a900: Clear (called directly), then every counted member released (not nulled), from +0x80 down to +0xc.
    virtual ~cLocoCycle() noexcept(false); // primary slot 0: deleting destructor 0xa0ab40
    cLocoCycle(const cLocoCycle &) = delete;
    cLocoCycle &operator=(const cLocoCycle &) = delete;

    // 0xa0c6b0, primary slot 1 (`this` not read, ret 0x38): an animation instance for `animation` attached to `target`
    // (nGZSceneGraph::AttachAnimation, 0xae1f50); its pointer returned uncounted (the reference made is released).
    virtual void *PlayAnimation(void *target, void *cycleSet, void *animation, int32_t now, int32_t start, float a6,
                                float a7, uint32_t a8, uint32_t a9, float a10, uint32_t a11, uint32_t a12, float a13,
                                float a14);

    // 0xa0beb0 (__cdecl): a new cycle from the pool, constructed most-derived; its cIGZUnknown.
    static void *__cdecl Create();
    // 0xa0bf20 (__cdecl): the class id.
    static uint32_t __cdecl ClassId();
    // 0xa0aaa0 (__cdecl, the size not read): an element of the pool.
    static void *__cdecl PoolAlloc(uint32_t size);
    // 0xa0ab20 (__cdecl): an element back to the pool (null ignored).
    static void __cdecl PoolFree(void *element);
    static void *operator new(size_t size) { return PoolAlloc(uint32_t(size)); }
    static void operator delete(void *element) { PoolFree(element); }

    // ---- cIGZUnknown (this = object + 0x98) ----
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0xa0bf90
    uint32_t AddRef() override;                              // slot 1, 0xa0ab80
    uint32_t Release() override;                             // slot 2, 0xa0c020

    // ---- cILocoCycle (this = object + 0xa0) ----
    // slot 0, 0xa0aba0 (lane 261119h; sg/cLocoCycleUpdate.cpp): one step of the cycle at time `now` for `target`, with
    // `set` the cycle set asking (its face, vbtable word 2, gives the times).
    bool Update(int32_t now, void *target, void *set) override;
    void AddToCounter(int32_t delta) override;          // slot 1, 0xa0c670: not while it is 0x7fffff00
    void Clear() override;                              // slot 2, 0xa0c470
    void SetResource(void *resource) override;          // slot 3 (shared)
    void SetSecondaryResource(void *resource) override; // slot 4, 0xa0c2c0
    void SetSideResource0(void *resource) override;     // slot 5, 0xa0c110
    void SetSideResource1(void *resource) override;     // slot 6, 0xa0c160
    void SetFade(float value) override;                 // slot 7 (shared)
    void SetBegin(float value) override;                // slot 8 (shared)
    void SetEnd(float value) override;                  // slot 9, 0xa0c1f0
    void SetStartSpeed(float value) override;           // slot 10 (shared)
    void SetEndSpeed(float value) override;             // slot 11 (shared)
    void SetLaps(uint32_t value) override;              // slot 12 (shared)
    void SetWeightFrom(float value) override;           // slot 13 (shared)
    void SetWeightTo(float value) override;             // slot 14 (shared)
    void SetScale(float value) override;                // slot 15, 0xa0c050
    void SetSpeedFrom(float value) override;            // slot 16, 0xa0c310
    void SetSpeedTo(float value) override;              // slot 17, 0xa0c1b0
    void SetChangeAt(float value) override;             // slot 18 (shared)
    void SetPhaseFrom(float value) override;            // slot 19 (shared)
    void SetPhaseTo(float value) override;              // slot 20 (shared)
    void SetFlipped(uint8_t value) override;            // slot 21 (shared)
    void SetMark(uint8_t value) override;               // slot 22 (shared)
    void SetChangePeriod(float value) override;         // slot 23 (shared)
    void SetRateFrom(float value) override;             // slot 24 (shared)
    void SetRateTo(float value) override;               // slot 25 (shared)
    void SetChangeLength(float value) override;         // slot 26 (shared)
    void SetTurnAngle(float value) override;            // slot 27 (shared)
    void SetMainInstance0(void *instance) override;     // slot 28, 0xa0c070
    void SetMainInstance1(void *instance) override;     // slot 29, 0xa0c0c0
    void SetPickedCycle(void *cycle) override;          // slot 30, 0xa0c230
    void SetLinked(cILocoCycle *cycle) override;        // slot 31, 0xa0c350
    void SetInner(cILocoCycle *cycle) override;         // slot 32 (shared)
    cILocoCycle *Linked() override;                     // slot 33 (shared)
    cILocoCycle *Inner() override;                      // slot 34 (shared)
    cILocoCycle *Innermost() override;                  // slot 35, 0xa0be80
    void *Resource() override;                          // slot 36 (shared)
    void *SecondaryResource() override;                 // slot 37, 0xa0bf60
    void *SideResource0() override;                     // slot 38 (shared)
    void *SideResource1() override;                     // slot 39 (shared)
    float Fade() override;                              // slot 40 (shared)
    float Begin() override;                             // slot 41 (shared)
    float End() override;                               // slot 42 (shared)
    float StartSpeed() override;                        // slot 43 (shared)
    float EndSpeed() override;                          // slot 44 (shared)
    uint32_t Laps() override;                           // slot 45 (shared)
    float WeightFrom() override;                        // slot 46 (shared)
    float WeightTo() override;                          // slot 47 (shared)
    float Scale() override;                             // slot 48 (shared)
    float WeightIn() override;                          // slot 49 (shared)
    float WeightOut() override;                         // slot 50 (shared)
    float SpeedFrom() override;                         // slot 51 (shared)
    float SpeedTo() override;                           // slot 52 (shared)
    float ChangeAt() override;                          // slot 53 (shared)
    float PhaseFrom() override;                         // slot 54 (shared)
    float PhaseTo() override;                           // slot 55 (shared)
    uint8_t Flipped() override;                         // slot 56 (shared)
    void *PickedCycle() override;                       // slot 57 (shared)
    uint8_t Mark() override;                            // slot 58 (shared)
    float TurnAngle() override;                         // slot 59 (shared)
    void *MainInstance0() override;                     // slot 60 (shared)
    void *MainInstance1() override;                     // slot 61 (shared)

    uint32_t mRefCount = 0;            // +0x08
    void *mResource = nullptr;         // +0x0c (counted)
    void *mSecondaryResource = nullptr; // +0x10 (counted)
    void *mSideResource0 = nullptr;    // +0x14 (counted)
    void *mSideResource1 = nullptr;    // +0x18 (counted)
    float mFade = 0.0f;                // +0x1c
    float mBegin = 0.0f;               // +0x20
    float mEnd = 0.0f;                 // +0x24
    float mStartSpeed = 0.0f;          // +0x28
    float mEndSpeed = 1.0f;            // +0x2c
    uint32_t mLaps = 1;                // +0x30
    float mWeightFrom = 0.0f;          // +0x34
    float mWeightTo = 0.0f;            // +0x38
    float mScale = 1.0f;               // +0x3c
    float mSpeedFrom = 0.0f;           // +0x40
    float mSpeedTo = 0.0f;             // +0x44
    float mChangeAt = 0.0f;            // +0x48
    float mPhaseFrom = 0.0f;           // +0x4c
    float mPhaseTo = 0.0f;             // +0x50
    uint8_t mFlipped = 0;              // +0x54
    uint8_t mMark = 0;                 // +0x55
    uint16_t mHeaderPad;               // +0x56 (not written at construction)
    float mChangePeriod = 0.0f;        // +0x58
    float mRateFrom = 0.0f;            // +0x5c
    float mRateTo = 0.0f;              // +0x60
    float mChangeLength = 0.0f;        // +0x64
    float mTurnAngle = 0.0f;           // +0x68
    void *mInstances[4] = {};          // +0x6c..+0x78 (counted animation instances)
    void *mPickedCycle = nullptr;      // +0x7c (counted; MarkCycles hands the picked cycle)
    void *mLinked = nullptr;           // +0x80 (counted; linked cycle's face)
    void *mInner = nullptr;            // +0x84 (uncounted; inner cycle's face)
    int32_t mCounter = kNoCounter;     // +0x88 (0x7fffff00 = none)
    float mWeightIn = 0.0f;            // +0x8c
    float mWeightOut = 0.0f;           // +0x90
};
static_assert(offsetof(cLocoCycle, mRefCount) == 0x08 && offsetof(cLocoCycle, mResource) == 0x0c &&
                  offsetof(cLocoCycle, mSecondaryResource) == 0x10 && offsetof(cLocoCycle, mEndSpeed) == 0x2c &&
                  offsetof(cLocoCycle, mLaps) == 0x30 && offsetof(cLocoCycle, mScale) == 0x3c &&
                  offsetof(cLocoCycle, mFlipped) == 0x54 && offsetof(cLocoCycle, mMark) == 0x55 &&
                  offsetof(cLocoCycle, mChangePeriod) == 0x58 && offsetof(cLocoCycle, mInstances) == 0x6c &&
                  offsetof(cLocoCycle, mPickedCycle) == 0x7c && offsetof(cLocoCycle, mLinked) == 0x80 &&
                  offsetof(cLocoCycle, mInner) == 0x84 && offsetof(cLocoCycle, mCounter) == 0x88 &&
                  offsetof(cLocoCycle, mWeightIn) == 0x8c && offsetof(cLocoCycle, mWeightOut) == 0x90 &&
                  sizeof(cLocoCycle) == cLocoCycle::kSize,
              "cLocoCycle layout");

// The RVA hooks' entry points (src/hook/tables/AnimPaths.cpp): each the class's member, called qualified, `this` from
// the static place the image's body takes.
struct cLocoCycleAdapters {
    static void __fastcall Destruct(cLocoCycle *self, void *);
    static cLocoCycle *__fastcall DeletingDestructor(cLocoCycle *self, void *, uint32_t flags);
    static void *__fastcall PlayAnimation(cLocoCycle *self, void *, void *target, void *cycleSet, void *animation,
                                          int32_t now, int32_t start, float a6, float a7, uint32_t a8, uint32_t a9,
                                          float a10, uint32_t a11, uint32_t a12, float a13, float a14);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static uint32_t __fastcall AddRef(void *unknown, void *);
    static uint32_t __fastcall Release(void *unknown, void *);
    static bool __fastcall Update(void *face, void *, int32_t now, void *target, void *set);
    static void __fastcall AddToCounter(void *face, void *, int32_t delta);
    static void __fastcall Clear(void *face, void *);
    static void __fastcall SetSecondaryResource(void *face, void *, void *resource);
    static void __fastcall SetSideResource0(void *face, void *, void *resource);
    static void __fastcall SetSideResource1(void *face, void *, void *resource);
    static void __fastcall SetEnd(void *face, void *, float value);
    static void __fastcall SetScale(void *face, void *, float value);
    static void __fastcall SetSpeedFrom(void *face, void *, float value);
    static void __fastcall SetSpeedTo(void *face, void *, float value);
    static void __fastcall SetMainInstance0(void *face, void *, void *instance);
    static void __fastcall SetMainInstance1(void *face, void *, void *instance);
    static void __fastcall SetPickedCycle(void *face, void *, void *cycle);
    static void __fastcall SetLinked(void *face, void *, cILocoCycle *cycle);
    static cILocoCycle *__fastcall Innermost(void *face, void *);
    static void *__fastcall SecondaryResource(void *face, void *);
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4).
extern "C" const uint8_t AN_cLocoCycle_Constructor; // 0xa0a740

// 0x26bdc0 (__thiscall, ret 4; lane 261119h): a counted pointer's assignment, shared with cAnimatable (0x276090,
// 0x276ed0). The old pointer read first; the same pointer leaves everything alone; else the new one AddRef'd (when set;
// its cIGZUnknown through its own vbptr, word 1), stored, the old one released (when set). Returns this.
class CountedPointer {
public:
    CountedPointer *Assign(void *p);
    void *mPointer;
};

} // namespace nGZSceneDBAnim
