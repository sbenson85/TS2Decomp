#pragma once
#include "game/owned.h"
#include "sg/cChannelFunction.h"
#include "sg/cSharedChannelFunctionHair.h"

#include <cstddef>
#include <cstdint>

// nTSSG's function channel (lane 261124t): the clock hands and turning platforms of the game's objects. An animation's
// function channel names a cSharedChannelFunction (the shared, streamed half: just a kind), and each animated instance
// gets a cChannelFunction that reads the kind at Init and drives its link's rotation each Update:
//   kind 0  a clock's minute hand: the game clock's slot 15 with 5, times pi/30 about -y
//   kind 1  a clock's hour hand: the game clock's slot 15 with 0, (hour - 9) times pi/6 about -y
//   kind 2  a turning platform, its z angle moved down by the elapsed time times 0.00078539824 (pi/4 a second) and the
//           owner's two speed factors
//   kind 3  the same platform turning up
// RVAs are 1.18.0.187.
namespace nTSSG {

// ---- the instance's interface ----

// The pool globals (.data: element size, block size, block list, free list).
struct cChannelFunctionPool {
    uint32_t elementSize;
    uint32_t blockSize;
    void *blocks;
    void *freeList;
};

// nTSSG's cIChannelFunction (iid 0x2c35154a): no slots of its own; its part is a vbptr only.
class cIChannelFunction : public virtual nGZSceneDBAnim::cIChannelFunction {
public:
    static constexpr uint32_t kIid = 0x2c35154a;
};

// nTSSG::cChannelFunction (0x50 bytes, from its own fixed-size pool 0x2bc760 / 0x2bc7e0). The RTTI's bases:
// nGZSceneDBAnim::cChannelFunction at 0, then virtual nTSSG::cIChannelFunction. Layout (the compiler's, checked below):
//   +0x00 primary vtable 0xdb5064 (1 slot: the deleting destructor 0x2bc800)
//   +0x04 vbptr 0xdb50a4 {-4, 0x38, 0x40, 0x48}: the cIGZUnknown face (+0x3c), the cIChannelFunction face (+0x44), the
//         nTSSG part (+0x4c, a vbptr only)
//   +0x08..+0x1b nGZSceneDBAnim::cChannelFunction's members      +0x1c..+0x34 this class's (below)
//   +0x38 vtordisp, +0x3c the cIGZUnknown face (vtable 0xdb506c: QI 0x2bccf0, AddRef / Release the base's)
//   +0x40 vtordisp, +0x44 the cIChannelFunction face (vtable 0xdb507c, 10 slots: 0-2 this class's, 3-9 the base's)
//   +0x48 the cIChannelFunction part's vbptr 0xdb50b4, +0x4c the nTSSG part's vbptr 0xdb50bc
// The image's face bodies take `this` as the face at its static place (+0x3c, +0x44); the hook rows take the adapters.
class cChannelFunction : public nGZSceneDBAnim::cChannelFunction, public virtual cIChannelFunction {
public:
    static constexpr uint32_t kSize = 0x50;
    static constexpr uint32_t kClassId = 0x2c35154f; // the COM director's class id (Create's)
    static constexpr ptrdiff_t kUnknownFaceOffset = 0x3c, kFunctionFaceOffset = 0x44;

    // 0x2bc630 (ret 4, the most-derived flag): the base's constructor, then the members: all zero but mFirst, 1.
    cChannelFunction();
    // 0x2bc710: this class's Detach (called directly), then the base's destructor. Primary slot 0 is the deleting
    // destructor (0x2bc800, back to the pool).
    ~cChannelFunction() noexcept(false) override;
    cChannelFunction(const cChannelFunction &) = delete;
    cChannelFunction &operator=(const cChannelFunction &) = delete;

    // 0x2bc760 (cdecl; the size is not read): pops the pool's free list, first taking a new block from RZMemory::Malloc
    // when it is empty.
    static void *__cdecl PoolAlloc(uint32_t size);
    // 0x2bc7e0 (cdecl): pushes a block on the free list; null is ignored.
    static void __cdecl PoolFree(void *block);
    static void *operator new(size_t size) { return PoolAlloc(uint32_t(size)); }
    static void operator delete(void *block) { PoolFree(block); }
    // 0x2bcb10 (cdecl, no arguments; the COM director's factory for 0x2c35154f): a pooled object as its cIGZUnknown;
    // null when the pool gives none.
    static cIGZUnknown *__cdecl Create();

    static cIGZUnknown *UnknownOf(void *object);
    static float *RotationQuaternion(void *link);

    // ---- cIGZUnknown (this = object + 0x3c) ----
    // 0x2bccf0 (ret 8): false with no ppv; iid 0x2c35154a gives the nTSSG part, AddRef'd through the cIGZUnknown; any
    // other iid goes to the base's.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // ---- cIChannelFunction (this = object + 0x44) ----
    // Slot 0, 0x2bcb90 (ret 8): the base's Init, then the shared function face and what its kind needs (see the .cpp).
    bool Init(void *owner, void *argument) override;
    // Slot 1, 0x2bcd70: the speed source, the clock and the shared face forgotten (none held), then the base's.
    void Detach() override;
    // Slot 2, 0x2bc850 (ret 4): the link's rotation (its slot 4 object's +0xc8 quaternion) set for `time` (ms) by the
    // kind, then the base's Update (the time stored); nothing at all for a step under 1 ms once started.
    void Update(int32_t time) override;

    // The shared half's nTSSG face (iid 0xac3504d7; not held: Init releases what QueryInterface added).
    void *mShared = nullptr;      // +0x1c
    // Kinds 0 and 1: the game clock (the cached singleton's slot 3; not held).
    void *mClock = nullptr;       // +0x20
    // Kinds 2 and 3: the link's +0x18 object's slot 12, asked for once (slots 44 and 49 the two speed factors; not
    // held).
    void *mSpeedSource = nullptr; // +0x24
    // Kinds 2 and 3: the platform's Euler angles, from its rotation at Init; Update moves the z angle.
    float mAngles[3] = {};        // +0x28
    // Set until the first Update, which runs whatever the step.
    uint8_t mFirst = 1;           // +0x34
};
static_assert(offsetof(cChannelFunction, mShared) == 0x1c && offsetof(cChannelFunction, mClock) == 0x20 &&
                  offsetof(cChannelFunction, mSpeedSource) == 0x24 && offsetof(cChannelFunction, mAngles) == 0x28 &&
                  offsetof(cChannelFunction, mFirst) == 0x34 && sizeof(cChannelFunction) == cChannelFunction::kSize,
              "nTSSG::cChannelFunction layout");

// The hook rows' entry points: the object for the destructors, the face at its static place for the face slots.
struct cChannelFunctionAdapters {
    static void __fastcall Destruct(cChannelFunction *self, void *);                                     // 0x2bc710
    static cChannelFunction *__fastcall DeletingDestructor(cChannelFunction *self, void *, uint32_t flags); // 0x2bc800
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);            // 0x2bccf0
    static bool __fastcall Init(void *face, void *, void *owner, void *argument);                      // 0x2bcb90
    static void __fastcall Detach(void *face, void *);                                                 // 0x2bcd70
    static void __fastcall Update(void *face, void *, int32_t time);                                   // 0x2bc850
};

// Our compiler's constructor (thiscall, the most-derived flag on the stack), named for the hook row.
extern "C" const uint8_t AN_nTSSG_cChannelFunction_Constructor;

// ---- the shared half ----

// nTSSG's cISharedChannelFunction (iid 0xac3504d7): the kind, on the virtual nGZSceneDBAnim::cISharedChannelFunction.
// The image's own tables: 0xdb52e8 (this one).
class cISharedChannelFunction : public virtual nGZSceneDBAnim::cISharedChannelFunction {
public:
    static constexpr uint32_t kIid = 0xac3504d7;
    virtual void SetKind(uint32_t kind) = 0; // 0
    virtual uint32_t Kind() = 0;             // 1
};

// nTSSG::cSharedChannelFunction: the shared half, a cSharedChannel with the kind. The RTTI's bases: cSharedChannel (on
// the virtual cISharedChannel), then virtual nTSSG::cISharedChannelFunction (on the virtual
// nGZSceneDBAnim::cISharedChannelFunction, on the virtual cISharedChannel).
//
// Layout (0xa8 bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xdb5258: 0 the deleting destructor 0x2bcf20, 1 Owner (folded), 2 SetFlag)
//   +0x04 vbptr (the image's 0xdb52f0 {-4, 0x88, 0x90, 0x9c})
//   +0x08..+0x83 cSharedChannel's fields      +0x84 the kind
//   +0x88 vtordisp, +0x8c the cISharedChannel face (the image's 0xdb5268, 29 slots)
//   +0x90 vtordisp, +0x94 the nGZSceneDBAnim::cISharedChannelFunction face (0xdb52e0, 1 slot), its vbptr +0x98
//   +0x9c vtordisp, +0xa0 the nTSSG face (0xdb52e8, 2 slots), its vbptr +0xa4
// The image's face bodies take `this` = the face's static place (object + 0x8c, + 0x94) behind vtordisp thunks that are
// not ours; the hooks reach our overrides through cSharedChannelFunctionAdapters.
class cSharedChannelFunction : public nGZSceneDBAnim::cSharedChannel, public virtual cISharedChannelFunction {
public:
    static constexpr uint32_t kVTable = 0xdb5258;
    static constexpr uint32_t kFaceVTable = 0xdb5268;
    static constexpr uint32_t kFace2VTable = 0xdb52e0;
    static constexpr uint32_t kKindVTable = 0xdb52e8;
    static constexpr uint32_t kVbTable = 0xdb52f0;
    static constexpr uint32_t kSize = 0xa8;
    static constexpr uint32_t kTypeId = 0xcc3504e1; // the stream's type id and the COM director's class id
    static constexpr int32_t kFaceOffset = 0x8c, kFunctionFaceOffset = 0x94, kKindFaceOffset = 0xa0;

    // 0x2bcdb0 (ret 4): cSharedChannel's constructor, then the kind 0.
    cSharedChannelFunction();
    // 0x2bceb0: nothing of its own; cSharedChannel's destructor.
    ~cSharedChannelFunction() override; // primary slot 0: the deleting destructor 0x2bcf20 (sized delete 0xa8)
    cSharedChannelFunction(const cSharedChannelFunction &) = delete;
    cSharedChannelFunction &operator=(const cSharedChannelFunction &) = delete;

    // 0x2bcfc0 (cdecl, EH; the COM director's factory for 0xcc3504e1): a new object; returns its cISharedChannel face,
    // or null when the allocation fails.
    static nGZSceneDBAnim::cISharedChannel *Create();

    // ---- cISharedChannel (this = object + 0x8c); the slots not named here are cSharedChannel's ----
    // 0, 0x2bd0c0: false with no ppv; iid 0xac1eb603 gives the cISharedChannelFunction face, 0xac3504d7 the nTSSG
    // face, each AddRef'd (slot 1); any other iid goes to cSharedChannel's.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    void Read(ifaces::cIGZPersistReader *reader) override;     // 3, 0x2bd150: ReadFunction's work
    ::cPersistTypeInfo GetTypeInfo() override;   // 4, 0x2bd210: "cSharedChannelFunction", count 1
    void Write(ifaces::cIGZPersistWriter *writer) override;    // 5, 0x2bd2f0: WriteFunction's work
    bool IsConstant() override;                                // 12, 0x2bcf90: primary slot 2 told false; false
    void Collapse() override;                                  // 13 (shared body): nothing
    uint32_t ForEachBetween(float from, float to, float step, uint32_t visitor) override; // 14 (shared body): nothing
    uint32_t ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c) override; // 17 (shared body: `xor al, al`): 0
    uint32_t Apply(float time, int32_t *ids, void *out) override;           // 18 (shared body: `xor al, al`): 0
    float Duration() override;                                 // 26 (shared body 0x2bcfb0): 2147483392
    uint32_t ReplacesBase() override;                                // 27 (shared body `mov al, 1`): true

    // ---- nGZSceneDBAnim::cISharedChannelFunction (this = object + 0x94) ----
    uint32_t FunctionId() override; // 0, 0x2bcb80: 0x2c35154f, the instance class's id

    // ---- nTSSG::cISharedChannelFunction (this = object + 0xa0); the image's bodies are shared ----
    void SetKind(uint32_t kind) override; // 0 (0x2b6b80, shared)
    uint32_t Kind() override;             // 1 (0x2b6340, shared, 4 bytes)

    // Read's and Write's bodies with the image's eax (the slots return nothing; the hooks' adapters pass it on).
    uint32_t ReadFunction(ifaces::cIGZPersistReader *reader);
    uint32_t WriteFunction(ifaces::cIGZPersistWriter *writer);

    uint32_t mKind; // +0x84 (streamed as a signed word)
};
static_assert(sizeof(cSharedChannelFunction) == cSharedChannelFunction::kSize &&
                  offsetof(cSharedChannelFunction, mKind) == 0x84,
              "nTSSG::cSharedChannelFunction layout");

// The RVA hooks' entry points (src/hook/tables/AnimChannels.cpp): `this` from the static place of the face the image's
// body takes (object + 0x8c for the cISharedChannel face, + 0x94 for the function face); the object-level ones take the
// object.
struct cSharedChannelFunctionAdapters {
    using Object = cSharedChannelFunction;
    static void __fastcall Destruct(Object *self, void *);                                              // 0x2bceb0
    static Object *__fastcall DeletingDestructor(Object *self, void *, uint32_t flags);                 // 0x2bcf20
    static bool __fastcall QueryInterface(void *face, void *, uint32_t riid, void **ppv);              // 0x2bd0c0
    static uint32_t __fastcall Read(void *face, void *, ifaces::cIGZPersistReader *reader);             // 0x2bd150
    static nGZSceneDBAnim::SharedChannelTypeName *__fastcall GetTypeName(void *face, void *,
                                                                         nGZSceneDBAnim::SharedChannelTypeName *out); // 0x2bd210
    static uint32_t __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);            // 0x2bd2f0
    static bool __fastcall IsConstant(void *face, void *);                                              // 0x2bcf90
    static uint32_t __fastcall FunctionId(void *function, void *);                                      // 0x2bcb80
};

// The constructor's hook (thiscall, the most-derived flag on the stack, ret 4), by a C name the linker resolves
// (/alternatename in nTSSGChannelFunction.cpp). A code address.
extern "C" const uint8_t AN_nTSSG_cSharedChannelFunction_Constructor;

} // namespace nTSSG

TS2_OWNED_STATIC(nTSSG::cChannelFunctionPool, ffc7d0); // pool
TS2_OWNED_STATIC(float, ffc4f4);                       // platform turn rate (rad/ms)
