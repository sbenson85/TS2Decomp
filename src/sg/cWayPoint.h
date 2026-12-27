#pragma once
#include "gz/cIGZUnknown.h"
#include "sg/AnimPathsCommon.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cWayPoint (lane 261119c, row AN-4a; real C++ inheritance since lane 261123k): one point of an
// animation path: its owner (the path), a position, a float time, two words the path keeps there, and a vector of
// counted path data (cIPathData faces) attached to it (each told of the waypoint on insertion, its slot 0, and of its
// removal, slot 0 with null). RVAs are 1.18.0.187. Objects come from the class's own pool (0x9f2da0, 0x48-byte
// elements). The RTTI's bases: virtual cIWayPoint (itself on the virtual cIGZUnknown).
namespace nGZSceneDBAnim {

class cIPathData;

// cIWayPoint (iid 0x3c1d30c7): a waypoint's interface, on the virtual cIGZUnknown (its vbptr after its vtable). The
// image's own tables: 0xe64488 (this one) and 0xe644cc (its cIGZUnknown).
class cIWayPoint : public virtual cIGZUnknown {
public:
    virtual void SetOwner(void *owner) = 0;                   // 0: the path (kept, not counted)
    virtual void SetPosition(const void *position) = 0;       // 1: three floats (copied as words)
    virtual void SetKind(uint32_t kind) = 0;                  // 2: a word the path keeps here
    virtual void SetTime(float time) = 0;                     // 3
    virtual void SetWord(uint32_t word) = 0;                  // 4: another word the path keeps here
    virtual void AddItem(cIPathData *item) = 0;               // 5
    virtual void RemoveItem(uint32_t index) = 0;              // 6
    virtual void *Owner() = 0;                                // 7
    virtual float *GetPosition(float *out) = 0;                   // 8: the position into out; returns out
    virtual uint32_t Kind() = 0;                              // 9
    virtual double Time() = 0;                                // 10: st0 (double) to preserve unrounded precision
    virtual uint32_t Word() = 0;                              // 11
    virtual cIPathData *ItemAt(int32_t index) = 0;            // 12 (the index not checked)
    virtual int32_t FindItem(const cIPathData *item) = 0;     // 13: its index, or -1
    virtual int32_t ItemBefore(float time, int32_t start) = 0; // 14
    virtual int32_t Count() = 0;                              // 15
};

// cWayPoint (0x48 bytes, from the compiler, checked below):
//   +0x00 primary vtable (the image's 0xe644dc: 0 the deleting destructor 0x9f2e40)
//   +0x04 vbptr (the image's 0xe64534 {-4, 0x34, 0x3c}: the cIGZUnknown and the face)
//   +0x08 reference count (the image's shared AddRef / Release, 0x9e14c4 / 0x9e169a)
//   +0x0c owner, +0x10 position (three floats), +0x1c kind, +0x20 time, +0x24 word (face slots 0, 2-4, 7, 9-11: bodies
//         the image shares, not hooked)
//   +0x28 std::vector<paths::InterfaceRef> the attached path data (their game instances library code: the destroy
//         range 0x245790, _Emplace_reallocate 0x245830, _Tidy 0x246de0; ours our STL's)
//   +0x34 vtordisp, +0x38 cIGZUnknown (the image's 0xe644e4; QueryInterface 0x9f3090)
//   +0x3c vtordisp, +0x40 the cIWayPoint face (the image's 0xe644f4), its vbptr +0x44 (0xe64540)
// Every face slot of the image is a vtordisp thunk `sub ecx, [ecx - 4]; jmp body`, so a body's `this` is the face's
// static place (object + 0x40); the cIGZUnknown's QueryInterface takes object + 0x38. The hooks reach our overrides
// through cWayPointAdapters. Three bodies sit in one db function with their thunk (db/missed-functions.jsonl).
class cWayPoint : public virtual cIWayPoint {
public:
    static constexpr uint32_t kSize = 0x48;
    static constexpr uint32_t kClassId = 0xdc1d30cb;
    static constexpr int32_t kUnknownOffset = 0x38; // the cIGZUnknown's static place
    static constexpr int32_t kFaceOffset = 0x40;    // the cIWayPoint face's

    using Items = std::vector<paths::InterfaceRef>;

    // 0x9f2c60 (ret 4, the most-derived flag): everything from +8 on zero, no items.
    cWayPoint();
    // 0x9f2d30: the items released and their storage freed.
    virtual ~cWayPoint(); // primary slot 0: the deleting destructor 0x9f2e40 (back to the pool)
    cWayPoint(const cWayPoint &) = delete;
    cWayPoint &operator=(const cWayPoint &) = delete;

    // 0x9f2f60 (__cdecl): a new waypoint from the pool; its cIGZUnknown.
    static cIGZUnknown *__cdecl Create();
    // 0x9f2fa0 (__cdecl): the class id.
    static uint32_t __cdecl ClassId();
    // 0x9f2da0 (__cdecl, the size not read): an element of the pool.
    static void *__cdecl PoolAlloc(uint32_t size);
    // 0x9f2e20 (__cdecl): an element back to the pool (null ignored).
    static void __cdecl PoolFree(void *element);
    static void *operator new(size_t size) { return PoolAlloc(uint32_t(size)); }
    static void operator delete(void *element) { PoolFree(element); }

    // ---- cIGZUnknown (this = object + 0x38) ----
    // 0x9f3090: false with no ppv; iid 1 gives the cIGZUnknown, 0x3c1d30c7 the face, each AddRef'd; any other false.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;  // 1 (0x9e14c4, shared): the count, incremented
    uint32_t Release() override; // 2 (0x9e169a, shared): the count decremented; at 0 the object deleted, 0 returned

    // ---- cIWayPoint (this = object + 0x40) ----
    void SetOwner(void *owner) override;                    // 0 (0x9f3220, shared)
    void SetPosition(const void *position) override;        // 1, 0x9f3200
    void SetKind(uint32_t kind) override;                   // 2 (0x326070, shared)
    void SetTime(float time) override;                      // 3 (inline in its thunk 0x9f31ca)
    void SetWord(uint32_t word) override;                   // 4 (0x2b6b80, shared)
    void AddItem(cIPathData *item) override;                // 5, 0x9f2e80
    void RemoveItem(uint32_t index) override;               // 6, 0x9f30f0
    void *Owner() override;                                 // 7 (0x9d9278, shared)
    float *GetPosition(float *out) override;                    // 8, 0x9f3070
    uint32_t Kind() override;                               // 9 (0x2bc27c, shared)
    double Time() override;                                 // 10 (0x9f2f46)
    uint32_t Word() override;                               // 11 (0x2b6337, shared)
    cIPathData *ItemAt(int32_t index) override;             // 12 (0x9e627b, shared)
    int32_t FindItem(const cIPathData *item) override;      // 13, 0x9f3030
    int32_t ItemBefore(float time, int32_t start) override; // 14, 0x9f2fc0
    int32_t Count() override;                               // 15 (0x9e641d, shared)

    uint32_t mRefCount;     // +0x08
    void *mOwner;           // +0x0c
    uint32_t mPosition[3];  // +0x10 three floats (copied as words)
    uint32_t mKind;         // +0x1c
    float mTime;            // +0x20
    uint32_t mWord;         // +0x24
    Items mItems;           // +0x28
};
static_assert(sizeof(cWayPoint::Items) == 0xc && offsetof(cWayPoint, mRefCount) == 8 &&
                  offsetof(cWayPoint, mOwner) == 0xc && offsetof(cWayPoint, mPosition) == 0x10 &&
                  offsetof(cWayPoint, mKind) == 0x1c && offsetof(cWayPoint, mTime) == 0x20 &&
                  offsetof(cWayPoint, mWord) == 0x24 && offsetof(cWayPoint, mItems) == 0x28 &&
                  sizeof(cWayPoint) == cWayPoint::kSize,
              "cWayPoint layout");

// The RVA hooks' entry points (src/hook/tables/AnimPaths.cpp): each the class's member, called qualified, `this` from
// the static place the image's body takes (the cIGZUnknown's, the face's); the destructors take the object.
struct cWayPointAdapters {
    static void __fastcall Destruct(cWayPoint *self, void *);                                 // 0x9f2d30
    static cWayPoint *__fastcall DeletingDestructor(cWayPoint *self, void *, uint32_t flags); // 0x9f2e40
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);  // 0x9f3090
    static void __fastcall SetPosition(void *face, void *, const void *position);             // 0x9f3200
    static void __fastcall AddItem(void *face, void *, cIPathData *item);                     // 0x9f2e80
    static void __fastcall RemoveItem(void *face, void *, uint32_t index);                    // 0x9f30f0
    static float *__fastcall GetPosition(void *face, void *, float *out);               // 0x9f3070
    static int32_t __fastcall FindItem(void *face, void *, const cIPathData *item);           // 0x9f3030
    static int32_t __fastcall ItemBefore(void *face, void *, float time, int32_t start);      // 0x9f2fc0
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), by a C name
// the linker resolves (/alternatename in cWayPoint.cpp). A code address.
extern "C" const uint8_t AN_cWayPoint_Constructor; // 0x9f2c60

} // namespace nGZSceneDBAnim
