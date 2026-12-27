#pragma once
#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "sg/cChannelFunction.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cChannelFunctionHair (lane 261118a, row AN-2e; real C++ inheritance since lane 261123c): the
// per-instance hair function channel, a cChannelFunction that reads its settings from a cSharedChannelFunctionHair (the
// Init argument's hair face) and moves hair points with a damped spring each update. RVAs are 1.18.0.187.
//
// The RTTI's bases: cChannelFunction (at 0, with its virtual cIChannelFunction and cIGZUnknown), then virtual
// cIChannelFunctionHair. The object is 0xac bytes, from the class's own fixed-size pool (0x9f1080 / 0x9f1100):
//   +0x00 primary vtable 0xe64400: 0 deleting destructor, 1 ZeroBelow, 2 Clamp, 3 SpringAxis, 4 Integrate
//   +0x04 vbptr 0xe64450 {-4, 0x94, 0x9c, 0xa4}: word 1 the cIGZUnknown face (+0x98), word 2 the cIChannelFunction
//         face (+0xa0), word 3 the hair interface's part (+0xa8, a vbptr only)
//   +0x08..+0x1b cChannelFunction's members (sg/cChannelFunction.h)
//   +0x1c..+0x93 this class's members (below)
//   +0x94 vtordisp, +0x98 the cIGZUnknown face (vtable 0xe64418), +0x9c vtordisp, +0xa0 the cIChannelFunction face
//   (vtable 0xe64428, 10 slots: 0-2 this class's, 3-9 thunks to cChannelFunction's bodies), +0xa4 the cIChannelFunction
//   part's vbptr 0xe64460, +0xa8 the hair part's vbptr 0xe64468.
// The image's face bodies take `this` as the face at its static place (+0x98, +0xa0); the hook rows take the adapters.
namespace nGZSceneDBAnim {

// The hair function's pool globals (.data: element size, block size, block list, free list).
struct cChannelFunctionHairPool {
    uint32_t elementSize;
    uint32_t blockSize;
    void *blocks;
    void *freeList;
};

// Typed views for the unidentified receivers used by cChannelFunctionHair (exact Win32 vtable slot order).
class cISharedHairSettingsView {
public:
    virtual void UnidentifiedSlot0() = 0; virtual void UnidentifiedSlot1() = 0; virtual void UnidentifiedSlot2() = 0; virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0; virtual void UnidentifiedSlot5() = 0; virtual void UnidentifiedSlot6() = 0; virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0; virtual void UnidentifiedSlot9() = 0;
    virtual int32_t Mode() = 0;                        // slot 10 (+0x84)
    virtual double Mass() = 0;                         // slot 11 (+0x88, st0)
    virtual const float *Placement() = 0;              // slot 12 (+0x8c: offset, rotation)
    virtual const float *MinBounds() = 0;              // slot 13
    virtual const float *MaxBounds() = 0;              // slot 14
    virtual const float *Anchor() = 0;                 // slot 15 (+0xc0)
    virtual const void *VecCC() = 0;                   // slot 16 (+0xcc, unused)
    virtual const void *VecD8() = 0;                   // slot 17 (+0xd8, unused)
    virtual bool UsesNoise() = 0;                      // slot 18
    virtual bool Disabled() = 0;                       // slot 19 (+0xe5)
};

// Unidentified shared hair object's cIGZUnknown-rooted face (slot 21 returns the target id).
class cISharedHairIdView : public cIGZUnknown {
public:
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0; virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0;
    virtual uint32_t TargetId() = 0;                   // slot 21
};

class cIHairLimiterSourceView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0;
    virtual void *Limiter() = 0;                       // slot 14
};

class cIHairLimiterView {
public:
    virtual void UnidentifiedSlot0() = 0; virtual void UnidentifiedSlot1() = 0; virtual void UnidentifiedSlot2() = 0; virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0; virtual void UnidentifiedSlot5() = 0; virtual void UnidentifiedSlot6() = 0; virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0; virtual void UnidentifiedSlot9() = 0;
    virtual float Level() = 0;                         // slot 10
};

class cIHairNoiseServiceView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0; virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0; virtual void UnidentifiedSlot21() = 0; virtual void UnidentifiedSlot22() = 0; virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0; virtual void UnidentifiedSlot25() = 0; virtual void UnidentifiedSlot26() = 0; virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0; virtual void UnidentifiedSlot29() = 0; virtual void UnidentifiedSlot30() = 0; virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0; virtual void UnidentifiedSlot33() = 0; virtual void UnidentifiedSlot34() = 0; virtual void UnidentifiedSlot35() = 0;
    virtual void UnidentifiedSlot36() = 0; virtual void UnidentifiedSlot37() = 0; virtual void UnidentifiedSlot38() = 0; virtual void UnidentifiedSlot39() = 0;
    virtual void UnidentifiedSlot40() = 0; virtual void UnidentifiedSlot41() = 0; virtual void UnidentifiedSlot42() = 0;
    virtual void *NoiseSource() = 0;                   // slot 43
};

class cIHairNoiseSourceView {
public:
    virtual void UnidentifiedSlot0() = 0; virtual void UnidentifiedSlot1() = 0; virtual void UnidentifiedSlot2() = 0; virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0; virtual void UnidentifiedSlot5() = 0; virtual void UnidentifiedSlot6() = 0; virtual void UnidentifiedSlot7() = 0;
    virtual float Sample(int32_t step, float phase, float third, float fourth, uint32_t fifth) = 0; // slot 8
};

class cIHairTransformNodeView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0; virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0; virtual void UnidentifiedSlot21() = 0; virtual void UnidentifiedSlot22() = 0; virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0; virtual void UnidentifiedSlot25() = 0; virtual void UnidentifiedSlot26() = 0; virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0; virtual void UnidentifiedSlot29() = 0; virtual void UnidentifiedSlot30() = 0; virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0; virtual void UnidentifiedSlot33() = 0; virtual void UnidentifiedSlot34() = 0; virtual void UnidentifiedSlot35() = 0;
    virtual void UnidentifiedSlot36() = 0; virtual void UnidentifiedSlot37() = 0; virtual void UnidentifiedSlot38() = 0; virtual void UnidentifiedSlot39() = 0;
    virtual void UnidentifiedSlot40() = 0; virtual void UnidentifiedSlot41() = 0; virtual void UnidentifiedSlot42() = 0; virtual void UnidentifiedSlot43() = 0;
    virtual void UnidentifiedSlot44() = 0; virtual void UnidentifiedSlot45() = 0; virtual void UnidentifiedSlot46() = 0; virtual void UnidentifiedSlot47() = 0;
    virtual void UnidentifiedSlot48() = 0; virtual void UnidentifiedSlot49() = 0; virtual void UnidentifiedSlot50() = 0; virtual void UnidentifiedSlot51() = 0;
    virtual void UnidentifiedSlot52() = 0;
    virtual const nGZCompGeom::RigidTransform3 *GetTransform53(nGZCompGeom::RigidTransform3 *buffer) = 0; // slot 53
    virtual const nGZCompGeom::RigidTransform3 *GetTransform54(nGZCompGeom::RigidTransform3 *buffer) = 0; // slot 54
};

// Private target record layout written by cChannelFunctionHair::Update (rotation or position at +0xc8).
struct HairChannelTargetRecord {
    uint8_t pad[0xc8];
    float value[4];
};
static_assert(offsetof(HairChannelTargetRecord, value) == 0xc8, "HairChannelTargetRecord layout");

class cIHairChannelLinkView {
public:
    virtual void UnidentifiedSlot0() = 0; virtual void UnidentifiedSlot1() = 0; virtual void UnidentifiedSlot2() = 0; virtual void UnidentifiedSlot3() = 0;
    virtual HairChannelTargetRecord *RotationTarget() = 0; // slot 4
    virtual HairChannelTargetRecord *PositionTarget() = 0; // slot 5
};

// The hair function's interface: no slots of its own (iid 0xcc1e8548).
class cIChannelFunctionHair : public virtual cIChannelFunction {
public:
    static constexpr uint32_t kIid = 0xcc1e8548;
};

class cChannelFunctionHair : public cChannelFunction, public virtual cIChannelFunctionHair {
public:
    static constexpr uint32_t kSize = 0xac;
    static constexpr ptrdiff_t kUnknownFaceOffset = 0x98, kFunctionFaceOffset = 0xa0;

    static cIGZUnknown *Itself(void *object);
    static cIGZUnknown *UnknownOf(void *object);
    static void Assign(void *&slot, void *object, cIGZUnknown *(*unknown)(void *));

    // 0x9f0dd0 (ret 4, the most-derived flag): cChannelFunction's constructor, then the members: all zero but the
    // transform's rotation w, 1.0f.
    cChannelFunctionHair();
    // 0x9f0fa0: Detach, then the held objects Detach left (a callee may have put some back) released, then
    // cChannelFunction's destructor. Primary slot 0 is the deleting destructor (0x9f1120, back to the pool).
    ~cChannelFunctionHair() noexcept(false) override;
    cChannelFunctionHair(const cChannelFunctionHair &) = delete;
    cChannelFunctionHair &operator=(const cChannelFunctionHair &) = delete;

    // 0x9f1080 (cdecl; the size is not read): pops the pool's free list, first taking a new block from RZMemory::Malloc
    // when it is empty.
    static void *__cdecl PoolAlloc(uint32_t size);
    // 0x9f1100 (cdecl): pushes a block on the free list; null is ignored.
    static void __cdecl PoolFree(void *block);
    static void *operator new(size_t size) { return PoolAlloc(uint32_t(size)); }
    static void operator delete(void *block) { PoolFree(block); }
    // 0x9f2320 (cdecl, no arguments): a pooled object as its cIGZUnknown; null when the pool gives none.
    static cIGZUnknown *__cdecl Create();

    // Primary slot 1, 0x9f22c0 (ret 8; `this` unused): each component of `v` whose magnitude is below `threshold` set
    // to +0.
    virtual void ZeroBelow(float *v, float threshold);
    // Primary slot 2, 0x9f2250 (ret 0xc; `this` unused): each component of `v` above `max`'s set to it, else below
    // `min`'s set to that (NaNs compare false: left alone).
    virtual void Clamp(float *v, const float *min, const float *max);
    // Primary slot 3, 0x9f26f0 (ret 0x1c; `this` unused; returns out): the soft limit of a hair point's three offsets.
    // `out` is `a` copied; then each axis whose offset passes 0.75 of its bound (`hi` above, `lo` below) is bent back
    // along a quarter sine so it never passes the bound itself, and the axis's speed `d` limited to 0.15 of the matching
    // speed bound (`limHi` / `limLo`). All SSE; the sine is the CRT's double sin.
    virtual float *SpringAxis(float *out, const float *a, const float *lo, const float *hi, float *d, const float *limLo,
                              const float *limHi);
    // Primary slot 4, 0x9f2a80 (ret 0x10; returns out): one integration step of hair point `i` (0..2): the
    // acceleration clamped to the point's table bounds, the speed and the offset moved on by `dt` and clamped (the
    // offset to the shared settings' min / max, slots 13 / 14, times the 0xdc87d0 factor), then the spring (slot 3)
    // into `out`. Every own slot is called virtually, through the object's primary vtable.
    virtual float *Integrate(float *out, float dt, const float *accel, int32_t i);

    // ---- cIGZUnknown (this = object + 0x98) ----
    // 0x9f25e0 (ret 8): false with no ppv; iid 0xcc1e8548 gives the hair part, AddRef'd through the cIGZUnknown; any
    // other iid goes to cChannelFunction's.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // ---- cIChannelFunction (this = object + 0xa0) ----
    // Slot 0, 0x9f2390 (ret 8): cChannelFunction's Init, then the settings and the held objects (see the .cpp).
    // Returns whether the shared settings and both of the owner's objects were found.
    bool Init(void *owner, void *argument) override;
    // Slot 1, 0x9f2670: forgets the settings, releases the held objects (each cleared first), then cChannelFunction's.
    void Detach() override;
    // Slot 2, 0x9f1170 (ret 4; src/sg/cChannelFunctionHairUpdate.cpp): one step of the hair simulation at `time` (ms).
    // The owner's +0x24 transform's motion since the last step gives the velocities and accelerations; the settings'
    // pivot, mode, spring and mass turn them into a force, +0x78's noise adds to it, primary slot 4 integrates the hair
    // offset, and the result goes to the link's slot 5 object (mode 1: a position) or slot 4 object (modes 0 and 2: a
    // rotation). Ends with cChannelFunction's Update (the time stored), except on the early return for a step under 1 ms.
    void Update(int32_t time) override;

    // The shared settings' hair face (iid 0x8c1eb8e1; not held: Init releases what QueryInterface added).
    void *mShared = nullptr; // +0x1c
    // Two objects the owner's slot 52 gives (held, cIGZUnknown-style: AddRef / Release are slots 1 / 2): mTargetNode by
    // the settings' id, mDriverNode by 0xd08f50db (its slot 54 the transform the update follows).
    void *mTargetNode = nullptr; // +0x20
    void *mDriverNode = nullptr; // +0x24
    // The simulation state (the update's): the transform at the last step, its velocities, the hair offset and speed.
    nGZCompGeom::RigidTransform3 mTransform{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}; // +0x28
    float mLinearVelocity[3] = {};  // +0x44
    float mAngularVelocity[3] = {}; // +0x50
    float mOffset[3] = {};          // +0x5c
    float mSpeed[3] = {};           // +0x68
    // Two held objects reached through their vbptr's word 1: the owner's slot 54's slot 14 (a limiter), and a service
    // object's slot 43 (the noise source).
    void *mLimiter = nullptr;     // +0x74
    void *mNoiseSource = nullptr; // +0x78
    // The noise's phases: whole steps (Init: i * 319, i = 1..3) and the fractions (i * 0.2167).
    int32_t mSteps[3] = {};  // +0x7c
    float mScales[3] = {};   // +0x88
};
static_assert(offsetof(cChannelFunctionHair, mShared) == 0x1c && offsetof(cChannelFunctionHair, mDriverNode) == 0x24 &&
                  offsetof(cChannelFunctionHair, mTransform) == 0x28 &&
                  offsetof(cChannelFunctionHair, mLinearVelocity) == 0x44 &&
                  offsetof(cChannelFunctionHair, mAngularVelocity) == 0x50 &&
                  offsetof(cChannelFunctionHair, mOffset) == 0x5c && offsetof(cChannelFunctionHair, mSpeed) == 0x68 &&
                  offsetof(cChannelFunctionHair, mLimiter) == 0x74 && offsetof(cChannelFunctionHair, mSteps) == 0x7c &&
                  offsetof(cChannelFunctionHair, mScales) == 0x88 &&
                  sizeof(cChannelFunctionHair) == cChannelFunctionHair::kSize,
              "cChannelFunctionHair layout");

// The hook rows' entry points (as cChannelFunctionAdapters): the object for the destructors and the primary slots,
// the face at its static place for the face slots.
struct cChannelFunctionHairAdapters {
    static void __fastcall Destruct(cChannelFunctionHair *self, void *);                                         // 0x9f0fa0
    static cChannelFunctionHair *__fastcall DeletingDestructor(cChannelFunctionHair *self, void *, uint32_t flags); // 0x9f1120
    static void __fastcall ZeroBelow(cChannelFunctionHair *self, void *, float *v, float threshold);             // 0x9f22c0
    static void __fastcall Clamp(cChannelFunctionHair *self, void *, float *v, const float *min, const float *max); // 0x9f2250
    static float *__fastcall SpringAxis(cChannelFunctionHair *self, void *, float *out, const float *a, const float *lo,
                                        const float *hi, float *d, const float *limLo, const float *limHi); // 0x9f26f0
    static float *__fastcall Integrate(cChannelFunctionHair *self, void *, float *out, float dt, const float *accel,
                                       int32_t i);                                                    // 0x9f2a80
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);          // 0x9f25e0
    static bool __fastcall Init(void *face, void *, void *owner, void *argument);                     // 0x9f2390
    static void __fastcall Detach(void *face, void *);                                                // 0x9f2670
    static void __fastcall Update(void *face, void *, int32_t time);                                  // 0x9f1170
};

// Our compiler's constructor (thiscall, the most-derived flag on the stack), named for the hook row.
extern "C" const uint8_t AN_cChannelFunctionHair_Constructor;

} // namespace nGZSceneDBAnim

TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelFunctionHairPool, 1065514); // pool
TS2_OWNED_STATIC(float, 1065524);                                      // spring constant
TS2_OWNED_STATIC(float, 1065528);                                      // damping constant
TS2_OWNED_STATIC(float, 106552c);                                      // mode 1 spring constant
TS2_OWNED_STATIC(float, 1065530);                                      // mode 1 damping constant
TS2_OWNED_STATIC(float, 1065534)[3];                                   // noise periods (ms)
TS2_OWNED_STATIC(float, 1065540)[3];                                   // noise slot 8 arg 3
TS2_OWNED_STATIC(float, 106554c)[3];                                   // noise offset vec3
TS2_OWNED_STATIC(float, 1065558);                                      // noise slot 8 arg 4
TS2_OWNED_STATIC(uint32_t, 106555c);                                   // noise slot 8 arg 5
TS2_OWNED_STATIC(float, 10f5c68)[9];                                   // accel min bounds (3x vec3)
TS2_OWNED_STATIC(float, 10f5c8c)[9];                                   // accel max bounds (3x vec3)
TS2_OWNED_STATIC(float, 10f5cb0)[9];                                   // speed min bounds (3x vec3)
TS2_OWNED_STATIC(float, 10f5cd4)[9];                                   // speed max bounds (3x vec3)
