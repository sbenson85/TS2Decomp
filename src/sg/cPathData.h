#pragma once
#include "gz/cIGZUnknown.h"
#include "sg/AnimPathsCommon.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cPathData and its kinds cPathDataLinear and cPathDataCubic (lane 261119c, row AN-4a; real C++
// inheritance since lane 261123a): a curve kept as a list of (x, y) float pairs, read back by piecewise-linear
// interpolation either way (x at a y, y at an x). The cubic kind adds three 16-byte control records. RVAs are
// 1.18.0.187.
namespace nGZSceneDBAnim {

// cIPathData (iid 0x3c3878c7): the curve's interface, on the virtual cIGZUnknown (its vbptr after its vtable). The
// image's own tables: 0xe648e8 (this one) and 0xe64910 (its cIGZUnknown).
class cIPathData : public virtual cIGZUnknown {
public:
    virtual void SetWayPoint(void *wayPoint) = 0; // 0: the waypoint the curve belongs to (kept, not counted)
    virtual void SetStart(float start) = 0;       // 1: the time the curve starts at
    virtual void Clear() = 0;                     // 2: the pairs dropped
    virtual void Append(float x, float y) = 0;    // 3: a pair appended
    virtual void *WayPoint() = 0;                 // 4
    virtual float Start() = 0;                    // 5
    virtual float LastX() = 0;                    // 6: the last pair's x
    virtual float XAtY(float y) = 0;              // 7
    virtual float YAtX(float x) = 0;              // 8
};

// cIPathDataLinear (iid 0x1c38b79b): the linear kind's interface, no slots of its own (a bare vbptr). The image's own
// tables: 0xe64920 (its cIGZUnknown), 0xe64930 (its cIPathData).
class cIPathDataLinear : public virtual cIPathData {};

// cIPathDataCubic (iid 0xbc38d2c6): the cubic kind's interface, its three control records (16 bytes each: four
// words, the index not checked). The image's own tables: 0xe649bc (this one), 0xe649c8 (its cIGZUnknown), 0xe649d8
// (its cIPathData).
class cIPathDataCubic : public virtual cIPathData {
public:
    virtual void SetControl(int32_t index, const uint32_t *record) = 0; // 0
    virtual uint32_t *GetControl(uint32_t *out, int32_t index) = 0;     // 1: record `index` into out; returns out
};

// cPathData (0x34 bytes, from the compiler, checked below): the RTTI's base virtual cIPathData.
//   +0x00 primary vtable (the image's 0xe67e0c: 0 the deleting destructor)
//   +0x04 vbptr (the image's 0xe67e48 {-4, 0x20, 0x28}: the cIGZUnknown and the face)
//   +0x08 reference count (the image's shared AddRef / Release, 0x9f57f0 / 0x9f61b0)
//   +0x0c the waypoint, +0x10 the start (face slots 0, 1, 4, 5: bodies the image shares, not hooked)
//   +0x14 std::vector<Pair> the pairs (their game instances library code: _Emplace_reallocate 0x204370; ours our STL's)
//   +0x20 vtordisp, +0x24 cIGZUnknown (the image's 0xe67e14; QueryInterface 0xa28860)
//   +0x28 vtordisp, +0x2c the cIPathData face (the image's 0xe67e24), its vbptr +0x30 (0xe67e54)
// The kinds keep the first 0x20 bytes and move the virtual bases. The image's face bodies take `this` = the face's
// static place in cPathData (object + 0x2c; the cubic kind's face thunks subtract 0x30 more to get there), the
// cIGZUnknown's QueryInterface takes object + 0x24; the hooks reach our overrides through cPathDataAdapters.
class cPathData : public virtual cIPathData {
public:
    static constexpr uint32_t kSize = 0x34;
    static constexpr int32_t kUnknownOffset = 0x24; // the cIGZUnknown's static place
    static constexpr int32_t kFaceOffset = 0x2c;    // the cIPathData face's

    struct Pair {
        float x, y;
    };
    using Pairs = std::vector<Pair>;

    // 0xa28590 (ret 4, the most-derived flag): the count, waypoint and start zero, no pairs.
    cPathData();
    // 0xa28640: the pairs' storage freed.
    virtual ~cPathData(); // primary slot 0: the deleting destructor 0xa286d0 (sized delete, 0x34 bytes)
    cPathData(const cPathData &) = delete;
    cPathData &operator=(const cPathData &) = delete;

    // ---- cIGZUnknown (this = object + 0x24) ----
    // 0xa28860: false with no ppv; iid 1 gives the cIGZUnknown, 0x3c3878c7 the face, each AddRef'd; any other false.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;  // 1 (0x9f57f0, shared): the count, incremented
    uint32_t Release() override; // 2 (0x9f61b0, shared): the count decremented; at 0 the object deleted, 0 returned

    // ---- cIPathData (this = object + 0x2c) ----
    void SetWayPoint(void *wayPoint) override; // 0 (0xa018b0, shared)
    void SetStart(float start) override;       // 1 (0x9d8c50, shared)
    void Clear() override;                     // 2, 0xa288c0
    void Append(float x, float y) override;    // 3, 0xa28810
    void *WayPoint() override;                 // 4 (0x9d6290, shared)
    float Start() override;                    // 5 (0x9d6280, shared)
    float LastX() override;                    // 6, 0xa288d0
    float XAtY(float y) override;              // 7, 0xa286f0
    float YAtX(float x) override;              // 8, 0xa28780

    uint32_t mRefCount; // +0x08
    void *mWayPoint;    // +0x0c
    float mStart;       // +0x10
    Pairs mPairs;       // +0x14
};
static_assert(sizeof(cPathData::Pair) == 8 && sizeof(cPathData::Pairs) == 0xc && offsetof(cPathData, mRefCount) == 8 &&
                  offsetof(cPathData, mWayPoint) == 0xc && offsetof(cPathData, mStart) == 0x10 &&
                  offsetof(cPathData, mPairs) == 0x14 && sizeof(cPathData) == cPathData::kSize,
              "cPathData layout");

#pragma warning(disable : 4250) // the kinds inherit cPathData's overrides via dominance (the intent)

// cPathDataLinear (0x38 bytes): the RTTI's bases virtual cIPathDataLinear, then cPathData (at +0, its first 0x20
// bytes): the cIGZUnknown at +0x24, the cIPathData face at +0x2c (its vbptr +0x30), the cIPathDataLinear interface a
// bare vbptr at +0x34 (the primary vbtable 0xe64994, word 3). Primary vtable 0xe64958. Objects from operator new.
class cPathDataLinear : public virtual cIPathDataLinear, public cPathData {
public:
    static constexpr uint32_t kSize = 0x38;
    static constexpr uint32_t kClassId = 0x1c38b7a0;

    cPathDataLinear();                   // 0x9f6460 (ret 4): cPathData's constructor
    ~cPathDataLinear() override;         // 0x9f6510: nothing of its own; primary slot 0 0x9f6560 (sized, 0x38 bytes)
    static cIGZUnknown *__cdecl Create(); // 0x9f6590: a new object's cIGZUnknown
    static uint32_t __cdecl ClassId();   // 0x9f6600

    // 0x9f6620 (this = object + 0x24): iid 0x1c38b79b gives the cIPathDataLinear, AddRef'd; anything else as
    // cPathData answers it.
    bool QueryInterface(uint32_t riid, void **ppv) override;
};
static_assert(sizeof(cPathDataLinear) == cPathDataLinear::kSize, "cPathDataLinear layout");

// cPathDataCubic (0x70 bytes): the RTTI's bases virtual cIPathDataCubic, then cPathData (at +0): three 16-byte control
// records at +0x20 (not initialised), vtordisp +0x50, the cIGZUnknown +0x54, vtordisp +0x58, the cIPathData face +0x5c
// (its vbptr +0x60), vtordisp +0x64, the cIPathDataCubic face +0x68 (its vbptr +0x6c; the primary vbtable 0xe64a48,
// word 3). Primary vtable 0xe64a00. Objects from the class's own pool (0x9f67c0, 0x70-byte elements).
class cPathDataCubic : public virtual cIPathDataCubic, public cPathData {
public:
    static constexpr uint32_t kSize = 0x70;
    static constexpr uint32_t kClassId = 0x5c38d2d4;
    static constexpr int32_t kUnknownOffset = 0x54; // the cIGZUnknown's static place
    static constexpr int32_t kCubicFaceOffset = 0x68; // the cIPathDataCubic face's

    cPathDataCubic();                     // 0x9f6690 (ret 4): cPathData's constructor; the records as they were
    ~cPathDataCubic() override;           // 0x9f6760: nothing of its own; primary slot 0 0x9f6860 (back to the pool)
    static cIGZUnknown *__cdecl Create(); // 0x9f68d0: a new object's cIGZUnknown
    static uint32_t __cdecl ClassId();    // 0x9f6940
    static void *__cdecl PoolAlloc(uint32_t size); // 0x9f67c0
    static void __cdecl PoolFree(void *element);   // 0x9f6840
    static void *operator new(size_t size) { return PoolAlloc(uint32_t(size)); }
    static void operator delete(void *element) { PoolFree(element); }

    // 0x9f6970 (this = object + 0x54): iid 0xbc38d2c6 gives the cIPathDataCubic face, AddRef'd; anything else as
    // cPathData answers it.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // ---- cIPathDataCubic (this = object + 0x68) ----
    void SetControl(int32_t index, const uint32_t *record) override; // 0, 0x9f69e0
    uint32_t *GetControl(uint32_t *out, int32_t index) override;     // 1, 0x9f68b0

    uint32_t mControls[3][4]; // +0x20: per axis c0..c3 (not initialised)
};
static_assert(offsetof(cPathDataCubic, mControls) == 0x20 && sizeof(cPathDataCubic) == cPathDataCubic::kSize,
              "cPathDataCubic layout");

// The RVA hooks' entry points (src/hook/tables/AnimPaths.cpp): each the class's member, called qualified, `this` from
// the static place the image's body takes (the cIGZUnknown's, the cIPathData face's at cPathData's + 0x2c, the cubic
// face's); the destructors take the object.
struct cPathDataAdapters {
    static void __fastcall Destruct(cPathData *self, void *);                                       // 0xa28640
    static cPathData *__fastcall DeletingDestructor(cPathData *self, void *, uint32_t flags);        // 0xa286d0
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);         // 0xa28860
    static void __fastcall Clear(void *face, void *);                                               // 0xa288c0
    static void __fastcall Append(void *face, void *, float x, float y);                            // 0xa28810
    static float __fastcall LastX(void *face, void *);                                              // 0xa288d0
    static float __fastcall XAtY(void *face, void *, float y);                                      // 0xa286f0
    static float __fastcall YAtX(void *face, void *, float x);                                      // 0xa28780

    static void __fastcall LinearDestruct(cPathDataLinear *self, void *);                           // 0x9f6510
    static cPathDataLinear *__fastcall LinearDeletingDestructor(cPathDataLinear *self, void *, uint32_t flags); // 0x9f6560
    static bool __fastcall LinearQueryInterface(void *unknown, void *, uint32_t riid, void **ppv);   // 0x9f6620

    static void __fastcall CubicDestruct(cPathDataCubic *self, void *);                             // 0x9f6760
    static cPathDataCubic *__fastcall CubicDeletingDestructor(cPathDataCubic *self, void *, uint32_t flags); // 0x9f6860
    static bool __fastcall CubicQueryInterface(void *unknown, void *, uint32_t riid, void **ppv);    // 0x9f6970
    static void __fastcall SetControl(void *face, void *, int32_t index, const uint32_t *record);    // 0x9f69e0
    static uint32_t *__fastcall GetControl(void *face, void *, uint32_t *out, int32_t index);        // 0x9f68b0
};

// The constructors' hooks: our compiler's constructors (thiscall, the most-derived flag on the stack, ret 4), by C names
// the linker resolves (/alternatename in cPathData.cpp). Code addresses.
extern "C" const uint8_t AN_cPathData_Constructor;
extern "C" const uint8_t AN_cPathDataLinear_Constructor;
extern "C" const uint8_t AN_cPathDataCubic_Constructor;

} // namespace nGZSceneDBAnim
