#pragma once
#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "sg/cEventKey.h"

#include <cstddef>
#include <cstdint>

class cIGZString;

// Animation channel classes of nGZSceneDBAnim (RVAs are 1.18.0.187). Each class's primary vtable is at object +0.
// Slot N is at byte offset 4N.
//
// Converted to real C++ inheritance with compiler-emitted vtables (lane 261214zf): the game's tables and ours are
// registered as vtable pairs in tests/vt_pairs.cpp; the hook rows use AN_*_Constructor (/alternatename) and static
// __fastcall *Adapters making qualified calls.
// Sizes come from the sized deletes: cChannelUber 0xc4, cChannelUberXYZ 0xd4, cChannelUberAttribute 0xdc,
// cChannelUberQ 0x164.
//
// Object kinds the channels point at (their classes are not identified yet):
//   - "V" reference: a pointer to an object with a virtual base. The object has a vfptr at +0 and a vbptr at +4;
//     the interface that AddRef/Release are called on is at (object + 4) + vbtable[1]. Released with slot 2.
//   - "D" reference: a pointer to an object whose own vtable (at +0) has Release in slot 2.
//   - raw: a pointer the channel does not own (not released by the destructor).
namespace nGZSceneDBAnim {

class cIActiveAnim; // sg/cActiveAnim.h
class cIChannelFunction; // sg/cChannelFunction.h
class cChannelUberQ;
class cChannelUberXYZ;
class cChannelUberAttribute;

// A pooled Uber channel's globals (.data: element size, block size, block list, free list).
struct cChannelUberPool {
    uint32_t elementSize;
    uint32_t blockSize;
    void *blocks;
    void *freeList;
};

// Base channel. Vtable 0xe67c44 (9 slots; slots 4-8 are pure virtual).
class cChannelUber : public cIGZUnknown {
public:
    static constexpr uint32_t kVTable = 0xe67c44;
    static constexpr uint32_t kSize = 0xc4;

    // 0xa26250 (sg/cChannelUber.cpp): the base constructor. Sets the defaults, then gives ref28_ a new cChannelData
    // typed cChannelTypeF1 (the weight curve).
    cChannelUber();
    // 0xa264a0: the base destructor body; slot 3 (0xa266a0) is the deleting destructor.
    virtual ~cChannelUber(); // slot 3, 0xa266a0: ret 4
    cChannelUber(const cChannelUber &) = delete;
    cChannelUber &operator=(const cChannelUber &) = delete;

    // Slots 0-2 (cIGZUnknown).
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0xa266d0: ret 8, al only
    uint32_t AddRef() override;                              // slot 1: the shared body of 0x148fb0 / 0x146a50
    uint32_t Release() override;                             // slot 2, 0x2386b0: decrements; at 0 calls slot 3 with 1

    // Slots 4-8 are pure virtual (_purecall); derived classes override 4/5/6 with ReturnThis/null and 7/8 with evaluators.
    virtual cChannelUberQ *AsQ() = 0;                                             // slot 4
    virtual cChannelUberXYZ *AsXYZ() = 0;                                         // slot 5
    virtual cChannelUberAttribute *AsAttribute() = 0;                             // slot 6
    virtual float EvaluateBlended(uint32_t time, uint8_t *out, float *blend) = 0; // slot 7
    virtual float EvaluateUnblended(uint32_t time, uint8_t *out) = 0;             // slot 8

    // 0xa267b0 (ret 4): the shared weight evaluator the slots 7 and 8 start with. Asks the target (+0x18) for its
    // context and reads a float from it, then (modes 4-6) blends it with the curve at +0x28. *blend, when not null,
    // receives the complementary weight. Returns the weight as a float in st0.
    float Evaluate(float *blend);

    // 0xa26700 (ret 4; defined in sg/cActiveAnim.cpp): the channel's animation (+0x18, its face) and, asked of it, its
    // cIActiveAnimIK (+0x1c, borrowed: QueryInterface counted it and it is released at once), else null.
    void SetActiveAnim(cIActiveAnim *face);

    // 0xa26750 (ret 4; defined in sg/cChannelUber.cpp): detaches the previous function's back-link (SetLink(nullptr)),
    // swaps the counted reference at +0x14, and attaches the new function's back-link (SetLink(this)).
    void SetFunction(cIChannelFunction *function);

    // Shared helpers for the channel constructors, destructors and pools.
    static void *VBase(void *object, int index);
    static void CallAddRef(cIGZUnknown *object);
    static void ReleaseV(void *object);
    static void ReleaseD(void *object);
    static void ClearAndReleaseV(void *&field);
    static void ClearAndReleaseD(void *&field);
    static void ReleaseFieldV(void *const &field);
    static void ReleaseFieldD(void *const &field);
    static void *PoolTake(cChannelUberPool &pool);
    static void PushFreeList(cChannelUberPool &pool, void *object);

    uint32_t refCount_;    // +0x04
    void *outlet_;         // +0x08  V reference (cIChannelUberOutlet)
    uint8_t flagC_;        // +0x0c  1 after construction
    uint8_t padD_[3];
    int32_t mode_;         // +0x10  evaluators switch on mode - 1 and test mode == 2
    void *ref14_;          // +0x14  V reference
    void *target_;         // +0x18  raw; slot 12 returns the context, slot 0 of its vbase 1 is QueryInterface
    void *raw1c_;          // +0x1c  raw
    void *ref20_;          // +0x20  D reference
    int32_t axis24_;       // +0x24  3 after construction
    void *ref28_;          // +0x28  V reference; slot 6 (int) returns a float curve value
    void *ref2c_;          // +0x2c  D reference; slot 18 (float) is a setter
    uint8_t flag30_;       // +0x30
    uint8_t pad31_[3];
    uint32_t sourceKey_[4]; // +0x34  key state passed to ref20_ in Sample/Fetch
    uint32_t key44_;       // +0x44  (&key44_ is passed to the context's slot 62)
    void *ref48_;          // +0x48  D reference
    void *ref4c_;          // +0x4c  D reference
    uint32_t key50_[4];    // +0x50
    uint32_t key60_;       // +0x60
    void *ref64_;          // +0x64  D reference
    void *ref68_;          // +0x68  D reference
    nGZCompGeom::RigidTransform3 placement_; // +0x6c  0x1c bytes; rotation.w is 1.0 after construction
    void *raw88_;          // +0x88  raw
    uint8_t flag8c_;       // +0x8c  negate component index90_ of the result
    uint8_t pad8d_[3];
    int32_t index90_;      // +0x90
    int32_t i94_;          // +0x94  1 after construction
    int32_t i98_;          // +0x98  3 after construction
    float f9c_;            // +0x9c  1.0
    float fa0_;            // +0xa0  -1.0
    float fa4_;            // +0xa4  1.0
    void *rawA8_;          // +0xa8  raw
    uint8_t flagAC_;       // +0xac
    uint8_t flagAD_;       // +0xad
    uint8_t padAE_[2];
    float quatB0_[4];      // +0xb0  0, 0, 0, 1 after construction
    void *refC0_;          // +0xc0  D reference
};
static_assert(sizeof(void *) == 4, "the game is 32-bit");
static_assert(sizeof(cChannelUber) == cChannelUber::kSize, "cChannelUber layout");
static_assert(offsetof(cChannelUber, mode_) == 0x10 && offsetof(cChannelUber, target_) == 0x18, "cChannelUber layout");
static_assert(offsetof(cChannelUber, ref28_) == 0x28 && offsetof(cChannelUber, flag30_) == 0x30, "cChannelUber layout");
static_assert(offsetof(cChannelUber, key44_) == 0x44 && offsetof(cChannelUber, ref4c_) == 0x4c, "cChannelUber layout");
static_assert(offsetof(cChannelUber, ref68_) == 0x68 && offsetof(cChannelUber, placement_) == 0x6c &&
                  sizeof(cChannelUber::placement_) == 0x1c,
              "cChannelUber layout");
static_assert(offsetof(cChannelUber, flag8c_) == 0x8c && offsetof(cChannelUber, rawA8_) == 0xa8, "cChannelUber layout");
static_assert(offsetof(cChannelUber, quatB0_) == 0xb0 && offsetof(cChannelUber, refC0_) == 0xc0, "cChannelUber layout");

// cChannelUber with a Q-type evaluator. Vtable 0xe6431c (9 slots).
class cChannelUberQ : public cChannelUber {
public:
    static constexpr uint32_t kVTable = 0xe6431c;
    static constexpr uint32_t kSize = 0x164;
    static constexpr uint32_t kPoolHeadRva = 0x1064bf4; // free list of dead objects

    cChannelUberQ();                                    // 0x9eed10: refC4_ is a new cChannelData typed cChannelTypeQ
    ~cChannelUberQ() override;                          // 0x9eef80; slot 3 (0x9ef0d0) returns block to pool
    static void *operator new(size_t size) noexcept { return PoolAlloc(static_cast<uint32_t>(size)); }
    static void operator delete(void *block);

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x9efd10: riid 1, 0xac704952, 0xec70498e
    cChannelUberQ *AsQ() override;                           // slot 4: 0x1413e0 (returns this)
    cChannelUberXYZ *AsXYZ() override;                       // slot 5: 0x6c6b0 (returns null)
    cChannelUberAttribute *AsAttribute() override;           // slot 6: 0x6c6b0 (returns null)
    // Slots 7 / 8 (lane IC): the weight, Evaluate(blend) unless mode 2 (then 1.0); when it is positive or the mode is 2,
    // the rotation sampler (Sample) fills out + 0xc, and a failed sample makes the weight 0. Slot 8 passes no blend.
    float EvaluateBlended(uint32_t time, uint8_t *out, float *blend) override; // slot 7, 0x9efc40 (ret 0xc)
    float EvaluateUnblended(uint32_t time, uint8_t *out) override;             // slot 8, 0x9efbe0 (ret 8)

    static void __cdecl PoolFree(void *object);         // 0x9ef0b0: the class's operator delete (free-list push)
    static void *__cdecl PoolAlloc(uint32_t size);      // 0x9ef030 (the size is not read)
    static cChannelUberQ *__cdecl Create();             // 0x9efca0
    // sg/cChannelUberSamplerQ.cpp, 0x9ef110 (ret 8; lane 261118c): the rotation sample into out (a quaternion); false
    // when the channel has nothing to sample. The time is read only by mode 2 (raw1c_'s slot 0 or 1).
    bool Sample(uint32_t time, float *out);

    void *channelData_;     // +0x0c4  V reference (cChannelData typed cChannelTypeQ)
    float quatC8_[4];       // +0x0c8  0, 0, 0, 1
    float angles_[3];       // +0x0d8  the angles trig_ is for (mode 2); mode 4/6/7's keyed source writes here too
    float trig_[6];         // +0x0e4  sin, cos of half of each angle (s0, c0, s1, c1, s2, c2)
    float quatFC_[4];       // +0x0fc  mode 2's rotation from trig_
    float block10c_[13];    // +0x10c  (0x11c, 0x124, 0x12c and 0x13c are 1.0 after construction)
    float quat140_[4];      // +0x140  modes 4/6/7: the keyed source's rotation (w 1.0 after construction)
    void *ref150_;          // +0x150  D reference
    int32_t i154_;          // +0x154  mode 2 asks raw1c_'s slot 1 from 5 up, else its slot 0
    float newAngles_[3];    // +0x158  mode 2's angles, compared with angles_
};
static_assert(sizeof(cChannelUberQ) == cChannelUberQ::kSize, "cChannelUberQ layout");
static_assert(offsetof(cChannelUberQ, channelData_) == 0xc4 && offsetof(cChannelUberQ, trig_) == 0xe4, "cChannelUberQ layout");
static_assert(offsetof(cChannelUberQ, block10c_) == 0x10c && offsetof(cChannelUberQ, ref150_) == 0x150, "cChannelUberQ layout");
static_assert(offsetof(cChannelUberQ, newAngles_) == 0x158 && offsetof(cChannelUberQ, quat140_) == 0x140,
              "cChannelUberQ layout");

// cChannelUber with an XYZ evaluator. Vtable 0xe64354 (9 slots).
class cChannelUberXYZ : public cChannelUber {
public:
    static constexpr uint32_t kVTable = 0xe64354;
    static constexpr uint32_t kSize = 0xd4;
    static constexpr uint32_t kPoolHeadRva = 0x1064ee4;

    cChannelUberXYZ();                                  // 0x9efd50: refC4_ is a new cChannelData typed cChannelTypeXYZ
    ~cChannelUberXYZ() override;                        // 0x9efe60; slot 3 (0x9eff80) returns block to pool
    static void *operator new(size_t size) noexcept { return PoolAlloc(static_cast<uint32_t>(size)); }
    static void operator delete(void *block);

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x9f0840: riid 1, 0xcc70496e, 0xec70498e
    cChannelUberQ *AsQ() override;                           // slot 4: 0x6c6b0 (returns null)
    cChannelUberXYZ *AsXYZ() override;                       // slot 5: 0x1413e0 (returns this)
    cChannelUberAttribute *AsAttribute() override;           // slot 6: 0x6c6b0 (returns null)
    // Slots 7 / 8 (lane IC): the weight, Evaluate(blend) unless mode 2 (then 1.0); when it is positive or the mode is 2,
    // the position sampler 0x9effc0 fills out + 0x1c, and a failed sample makes the weight 0. Slot 8 passes no blend.
    float EvaluateBlended(uint32_t time, uint8_t *out, float *blend) override; // slot 7, 0x9f0770 (ret 0xc)
    float EvaluateUnblended(uint32_t time, uint8_t *out) override;             // slot 8, 0x9f0710 (ret 8)

    static void __cdecl PoolFree(void *object);         // 0x9eff60
    static void *__cdecl PoolAlloc(uint32_t size);      // 0x9efee0 (the size is not read)
    static cChannelUberXYZ *__cdecl Create();           // 0x9f07d0
    // sg/cChannelUberSamplers.cpp, 0x9effc0 (ret 8): the position sample into out (3 floats); false when the channel
    // has nothing to sample. The first argument is not read.
    bool Sample(uint32_t unused, float *out);

    void *channelData_;     // +0x0c4  V reference (cChannelData typed cChannelTypeXYZ)
    float position_[3];     // +0x0c8
};
static_assert(sizeof(cChannelUberXYZ) == cChannelUberXYZ::kSize, "cChannelUberXYZ layout");

// cChannelUber with an Attribute evaluator. Vtable 0xe6438c (9 slots).
class cChannelUberAttribute : public cChannelUber {
public:
    static constexpr uint32_t kVTable = 0xe6438c;
    static constexpr uint32_t kSize = 0xdc;
    static constexpr uint32_t kPoolHeadRva = 0x10651d4;

    cChannelUberAttribute();                            // 0x9f0870: no data (MakeData builds it)
    ~cChannelUberAttribute() override;                  // 0x9f08f0; slot 3 (0x9f0a10) returns block to pool
    static void *operator new(size_t size) noexcept { return PoolAlloc(static_cast<uint32_t>(size)); }
    static void operator delete(void *block);

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x9f0c70: riid 1, 0x6ce2e072, 0xec70498e
    cChannelUberQ *AsQ() override;                           // slot 4: 0x6c6b0 (returns null)
    cChannelUberXYZ *AsXYZ() override;                       // slot 5: 0x6c6b0 (returns null)
    cChannelUberAttribute *AsAttribute() override;           // slot 6: 0x1413e0 (returns this)
    float EvaluateBlended(uint32_t time, uint8_t *out, float *blend) override; // slot 7, 0x9f0bb0: ret 0xc
    float EvaluateUnblended(uint32_t time, uint8_t *out) override;             // slot 8, 0x9f0b60: ret 8

    static void __cdecl PoolFree(void *object);              // 0x9f09f0
    static void *__cdecl PoolAlloc(uint32_t size);           // 0x9f0970 (the size is not read)
    static cChannelUberAttribute *__cdecl Create();          // 0x9f0c00

    // 0x9f0a50 (ret 8): copies the attribute's values (count_ floats) into `dest`. The first parameter is unused.
    // Modes 1 and 5 copy the values stored in the channel (+0xcc), mode 9 does too but needs ref14_, mode 4 asks the
    // context for a key and the data object (ref_) for the values, and every other mode fails.
    bool Fetch(float time, float *dest);

    int32_t count_;         // +0xc4  number of floats
    void *ref_;             // +0xc8  V reference
    float values_[4];       // +0xcc
};
static_assert(sizeof(cChannelUberAttribute) == cChannelUberAttribute::kSize, "cChannelUberAttribute layout");
static_assert(offsetof(cChannelUberAttribute, count_) == 0xc4 && offsetof(cChannelUberAttribute, values_) == 0xcc,
              "cChannelUberAttribute layout");

// nGZSceneDBAnim::cEventKeyConst (primary vtable 0xe67f00, 15 slots). Real C++ class deriving from cIEventKey.
class cEventKeyConst : public cIEventKey {
public:
    static constexpr uint32_t kVTable = 0xe67f00;

    cEventKeyConst();  // 0xa29140
    ~cEventKeyConst(); // 0xa29150

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0xa29200: ret 8, al only
    uint32_t AddRef() override;                              // slot 1, 0x15e510: returns 1
    uint32_t Release() override;                             // slot 2, 0x15e510: returns 1
    void Read(ifaces::cIGZPersistReader *reader) override;   // slot 3, 0x300a0
    ::cPersistTypeInfo GetTypeInfo() override;               // slot 4, 0xa29270: ret 4
    void Write(ifaces::cIGZPersistWriter *writer) override;  // slot 5, 0x300a0
    cIEventKey *Clone() override;                            // slot 6, 0xa29160: pooled cEventKey
    void SetTime(float time) override;                       // slot 7, 0x300a0
    void SetValue(int32_t value) override;                   // slot 8, 0x300a0
    void SetName(const char *name) override;                 // slot 9, 0x300a0
    void SetProperty(const char *key, const char *value) override; // slot 10, 0x1b9a50
    float GetTime() override;                                // slot 11, 0xa29240: unsigned word at +4 as float
    int32_t GetValue() override;                             // slot 12, 0xa29260: signed word at +6
    const char *GetName() override;                          // slot 13, 0xa29230: unaligned dword at +0xa
    const char *GetName() const;
    void GetProperty(const char *key, cIGZString *out) override; // slot 14, 0xa291e0

    uint16_t time_;             // +0x04  key time (unsigned word, returned as float)
    int16_t value_;             // +0x06  key value (signed word)
    uint8_t nameLengthBytes_[2]; // +0x08  unaligned uint16_t length of name string (written by BuildEvents)
    uint8_t namePtrBytes_[4];   // +0x0a  unaligned const char * pointer, read/written via memcpy
};
static_assert(offsetof(cEventKeyConst, time_) == 4 && offsetof(cEventKeyConst, value_) == 6, "cEventKeyConst layout");
static_assert(offsetof(cEventKeyConst, nameLengthBytes_) == 8 && offsetof(cEventKeyConst, namePtrBytes_) == 0xa,
              "cEventKeyConst layout");

// Hook table adapters: static __fastcall entry points making qualified calls (never MemberAddress on virtuals).
struct cChannelUberAdapters {
    static bool __fastcall QueryInterface(cChannelUber *self, void *, uint32_t riid, void **ppv);
    static void __fastcall Destruct(cChannelUber *self, void *);
    static cChannelUber *__fastcall DeletingDestructor(cChannelUber *self, void *, uint32_t flags);
    static float __fastcall Evaluate(cChannelUber *self, void *, float *blend);
    static void __fastcall SetFunction(cChannelUber *self, void *, cIChannelFunction *function);
};

struct cChannelUberQAdapters {
    static bool __fastcall QueryInterface(cChannelUberQ *self, void *, uint32_t riid, void **ppv);
    static void __fastcall Destruct(cChannelUberQ *self, void *);
    static cChannelUberQ *__fastcall DeletingDestructor(cChannelUberQ *self, void *, uint32_t flags);
    static float __fastcall EvaluateBlended(cChannelUberQ *self, void *, uint32_t time, uint8_t *out, float *blend);
    static float __fastcall EvaluateUnblended(cChannelUberQ *self, void *, uint32_t time, uint8_t *out);
    static bool __fastcall Sample(cChannelUberQ *self, void *, uint32_t time, float *out);
};

struct cChannelUberXYZAdapters {
    static bool __fastcall QueryInterface(cChannelUberXYZ *self, void *, uint32_t riid, void **ppv);
    static void __fastcall Destruct(cChannelUberXYZ *self, void *);
    static cChannelUberXYZ *__fastcall DeletingDestructor(cChannelUberXYZ *self, void *, uint32_t flags);
    static float __fastcall EvaluateBlended(cChannelUberXYZ *self, void *, uint32_t time, uint8_t *out, float *blend);
    static float __fastcall EvaluateUnblended(cChannelUberXYZ *self, void *, uint32_t time, uint8_t *out);
    static bool __fastcall Sample(cChannelUberXYZ *self, void *, uint32_t unused, float *out);
};

struct cChannelUberAttributeAdapters {
    static bool __fastcall QueryInterface(cChannelUberAttribute *self, void *, uint32_t riid, void **ppv);
    static void __fastcall Destruct(cChannelUberAttribute *self, void *);
    static cChannelUberAttribute *__fastcall DeletingDestructor(cChannelUberAttribute *self, void *, uint32_t flags);
    static float __fastcall EvaluateBlended(cChannelUberAttribute *self, void *, uint32_t time, uint8_t *out, float *blend);
    static float __fastcall EvaluateUnblended(cChannelUberAttribute *self, void *, uint32_t time, uint8_t *out);
    static bool __fastcall Fetch(cChannelUberAttribute *self, void *, float time, float *dest);
};

struct cEventKeyConstAdapters {
    static void __fastcall Destruct(cEventKeyConst *self, void *);
    static bool __fastcall QueryInterface(cEventKeyConst *self, void *, uint32_t riid, void **ppv);
    static SharedChannelTypeName *__fastcall GetTypeInfo(cEventKeyConst *self, void *, SharedChannelTypeName *out);
    static cIEventKey *__fastcall Clone(cEventKeyConst *self, void *);
    static float __fastcall GetTime(cEventKeyConst *self, void *);
    static void __fastcall GetProperty(cEventKeyConst *self, void *, const char *key, cIGZString *out);
};

extern "C" const uint8_t AN_cChannelUber_Constructor;
extern "C" const uint8_t AN_cChannelUberQ_Constructor;
extern "C" const uint8_t AN_cChannelUberXYZ_Constructor;
extern "C" const uint8_t AN_cChannelUberAttribute_Constructor;
extern "C" const uint8_t AN_cEventKeyConst_Constructor;

} // namespace nGZSceneDBAnim

TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelUberPool, 1064be8); // cChannelUberQ pool
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelUberPool, 1064ed8); // cChannelUberXYZ pool
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelUberPool, 10651c8); // cChannelUberAttribute pool
