#pragma once
#include "gz/cIGZUnknown.h"
#include "sg/AnimPathsCommon.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cLocoSet (lane 261119e, row AN-4e; real C++ inheritance since lane 261123c): the cycles of a
// locomotion set, kept sorted by kind (face slot 38 of each cycle, unsigned) then time (slot 44), each with a float
// handed in with it; the largest time of the kind-100 cycles and of the kind 6 and 7 cycles whose slot 45 is zero. RVAs
// are 1.18.0.187. Objects come from operator new (0xa0d1a0, 0x3c bytes) and go back through the sized delete.
namespace nGZSceneDBAnim {

// An element of the cycle vector: a counted cycle face (its cIGZUnknown through its own vbptr at +4) and a float. The
// copies match the image's: the pointer copied (AddRef'd when set) before the float is read; the assignment does nothing
// to the pointer for itself or the same pointer, else AddRefs the new one, stores it and releases the old one, then
// copies the float either way. No move operations (the vector's moves copy, as the original's do).
class cLocoSetEntry {
public:
    // Add's local: AddRef'd without a null check.
    cLocoSetEntry(void *cycle, uint32_t value);
    cLocoSetEntry(const cLocoSetEntry &other);
    cLocoSetEntry &operator=(const cLocoSetEntry &other);
    ~cLocoSetEntry();

    void *mCycle;
    uint32_t mValue; // a float, copied as bits
};
static_assert(sizeof(cLocoSetEntry) == 8, "an entry is two words");

// The vector at +0x10 as the image's insert (0xa0cb60, __thiscall, ret 0xc) sees it.
class cLocoSetEntries {
public:
    using Vector = std::vector<cLocoSetEntry>;
    // 0xa0cb60: a copy of *value inserted before `where`; *out = the inserted element. Returns out.
    cLocoSetEntry **Insert(cLocoSetEntry **out, cLocoSetEntry *where, const cLocoSetEntry *value);

    Vector &Items() { return *reinterpret_cast<Vector *>(this); }
};

// cILocoSet (iid 0xcb05b683): the set's interface, on the virtual cIGZUnknown (its vbptr after its vtable). The image's
// own tables: 0xe65ac4 (this one) and 0xe65b10 (its cIGZUnknown). A "kind" is a cycle's slot 38, a "time" its slot 44.
// Float results come back on the x87 stack; a double result is st0 as the original leaves it (not rounded to a float).
class cILocoSet : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcb05b683;

    virtual void SetId(int32_t id) = 0;               // 0
    virtual void Add(void *cycle, float value) = 0;       // 1 (a cycle face)
    virtual void Erase(int32_t index) = 0;                // 2
    virtual void Clear() = 0;                             // 3
    virtual int32_t GetId() = 0;                        // 4
    virtual void *At(int32_t index) = 0;                  // 5 (a cycle face)
    virtual float ValueAt(int32_t index) = 0;             // 6
    virtual int32_t FindNext(int32_t kind, int32_t after) = 0;      // 7
    virtual int32_t FindPrevious(int32_t kind, int32_t before) = 0; // 8
    virtual int32_t FindPose(int32_t kind, float heading, float phase, float *snapped, uint8_t *flipped,
                             int32_t after) = 0;                              // 9
    virtual double Bracket(int32_t kind, float time, int32_t *first, int32_t *second) = 0; // 10: st0 as left
    virtual bool FirstTwo(int32_t kind, int32_t *first, int32_t *second) = 0;             // 11
    virtual float WeightedTime(const float *weights) = 0;                                 // 12
    virtual int32_t IndexOf(const void *cycle) = 0;                                       // 13
    virtual int32_t Count() = 0;                                                          // 14
    virtual float Longest100() = 0;                                                       // 15
    virtual double LongestStill() = 0;                                                    // 16: st0 as left
    virtual uint8_t AnyMoving() = 0;                                                      // 17
};

// cLocoSet (0x3c bytes, from the compiler, checked below): the RTTI's base virtual cILocoSet.
//   +0x00 primary vtable (the image's 0xe65b20: 0 the deleting destructor 0xa0ced0)
//   +0x04 vbptr (the image's 0xe65b80 {-4, 0x28, 0x30}: the cIGZUnknown and the face)
//   +0x08 reference count; +0x0c the id, -1 at construction (face slots 0 and 4, the image's shared bodies)
//   +0x10 std::vector<cLocoSetEntry> the cycles (insert 0xa0cb60 ours; the image's reallocate 0xa0c890, copy
//         0xa0cad0, assignment 0xa0ce80, range destroy 0xa0c820 and _Tidy 0xa0cdd0 reached only from the image's
//         insert and the class's own bodies, all ours: our STL's instead)
//   +0x1c float: the largest kind-100 time (face slot 15 reads it, 0.00175 while it is 0)
//   +0x20 float: the largest kind 6 or 7 time whose slot 45 is 0 (slot 16; 0.65 x slot 15 while it is 0)
//   +0x24 byte: changed since slot 17 last looked (1 at construction); +0x25 byte: slot 17's answer
//   +0x28 vtordisp, +0x2c cIGZUnknown (the image's 0xe65b28: QueryInterface 0xa0da60, AddRef 0xa0d0b0, Release 0xa0dac0)
//   +0x30 vtordisp, +0x34 the cILocoSet face (the image's 0xe65b38, 18 slots), its vbptr +0x38 (0xe65b8c)
// The image's face bodies take `this` = object + 0x34 (every face and cIGZUnknown slot a vtordisp thunk `sub ecx,
// [ecx - 4]; jmp body`, the image's, not hooked; twelve bodies sit in one db function with their thunk,
// db/missed-functions.jsonl), the cIGZUnknown's object + 0x2c; the hooks reach our overrides through cLocoSetAdapters.
// The image's bodies call the face's own slots 5, 7, 14 and 15 through the vbtable (re-read each call): ours are
// virtual calls, the same path.
class cLocoSet : public virtual cILocoSet {
public:
    static constexpr uint32_t kSize = 0x3c;
    static constexpr uint32_t kClassId = 0xcb05b68b;
    static constexpr int32_t kUnknownOffset = 0x2c; // the cIGZUnknown's static place
    static constexpr int32_t kFaceOffset = 0x34;    // the cILocoSet face's

    using Vector = cLocoSetEntries::Vector;

    // 0xa0cd00 (ret 4, the most-derived flag): no cycles, the id -1, the times 0, changed, not moving.
    cLocoSet();
    // 0xa0ce30: the entries released (Clear, called directly), the vector freed. A throw from a cycle's Release leaves it
    // (the image's destructors are not noexcept).
    virtual ~cLocoSet() noexcept(false); // primary slot 0: the deleting destructor 0xa0ced0 (sized delete 0x3c)
    cLocoSet(const cLocoSet &) = delete;
    cLocoSet &operator=(const cLocoSet &) = delete;

    // 0xa0d1a0 (__cdecl): a new set; its cIGZUnknown. The original's null checks are dead (its operator new throws).
    static cIGZUnknown *__cdecl Create();
    // 0xa0d1d0 (__cdecl): the class id.
    static uint32_t __cdecl ClassId();

    // ---- cIGZUnknown (this = object + 0x2c) ----
    // 0xa0da60: false with no ppv; iid 1 gives the cIGZUnknown, 0xcb05b683 the face, each AddRef'd; any other false.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;  // 1, 0xa0d0b0: the count, incremented
    uint32_t Release() override; // 2, 0xa0dac0: the count decremented; at 0 the object deleted, 0 returned

    // ---- cILocoSet (this = object + 0x34) ----
    void SetId(int32_t id) override;                // 0 (the image's shared 0x2f472c)
    void Add(void *cycle, float value) override;        // 1, 0xa0cf00
    void Erase(int32_t index) override;                 // 2, 0xa0db20
    void Clear() override;                              // 3, 0xa0daf0
    int32_t GetId() override;                         // 4 (the image's shared 0x2b6357)
    void *At(int32_t index) override;                   // 5, 0xa0d2b0
    float ValueAt(int32_t index) override;              // 6, 0xa0d710
    int32_t FindNext(int32_t kind, int32_t after) override;      // 7, 0xa0d970
    int32_t FindPrevious(int32_t kind, int32_t before) override; // 8, 0xa0da00
    // 9, 0xa0d730: the first cycle of `kind` after `after` whose slot 40 is within 0.01 of the fraction of `phase` and
    // whose slot 45 is within 0.01 of the heading snapped to a quarter turn (*flipped 0), or, mirrored, ... (*flipped 1);
    // *snapped the snapped heading. -1 when none.
    int32_t FindPose(int32_t kind, float heading, float phase, float *snapped, uint8_t *flipped,
                     int32_t after) override;
    // 10, 0xa0d2d0: the two cycles of `kind` around `time` (*first, *second; -1 for none); a time (st0).
    double Bracket(int32_t kind, float time, int32_t *first, int32_t *second) override;
    bool FirstTwo(int32_t kind, int32_t *first, int32_t *second) override; // 11, 0xa0d0c0 (of kind + 200)
    float WeightedTime(const float *weights) override;                     // 12, 0xa0d470 (kinds 100..119)
    int32_t IndexOf(const void *cycle) override;                           // 13, 0xa0d270
    int32_t Count() override;                                              // 14, 0xa0d9e0
    float Longest100() override;                                           // 15, 0xa0d130
    double LongestStill() override;                                        // 16, 0xa0d160 (st0)
    uint8_t AnyMoving() override; // 17, 0xa0d1e0 (the byte +0x25 as it is)

    cLocoSetEntries &Entries() { return *reinterpret_cast<cLocoSetEntries *>(&mItems); }

    uint32_t mRefCount;   // +0x08
    int32_t mId;      // +0x0c
    Vector mItems;        // +0x10
    float mLongest100;    // +0x1c
    float mLongestStill;  // +0x20
    uint8_t mChanged;     // +0x24
    uint8_t mMoving;      // +0x25 (+0x26 and +0x27 not written)
};
static_assert(sizeof(cLocoSetEntries::Vector) == 12, "the vector is three words");
static_assert(offsetof(cLocoSet, mRefCount) == 8 && offsetof(cLocoSet, mId) == 0xc &&
                  offsetof(cLocoSet, mItems) == 0x10 && offsetof(cLocoSet, mLongest100) == 0x1c &&
                  offsetof(cLocoSet, mLongestStill) == 0x20 && offsetof(cLocoSet, mChanged) == 0x24 &&
                  offsetof(cLocoSet, mMoving) == 0x25 && sizeof(cLocoSet) == cLocoSet::kSize,
              "cLocoSet layout");

// The RVA hooks' entry points (src/hook/tables/AnimPaths.cpp): each the class's member, called qualified, `this` from
// the static place the image's body takes (the cIGZUnknown's, the face's); the destructors take the object.
struct cLocoSetAdapters {
    static void __fastcall Destruct(cLocoSet *self, void *);                                      // 0xa0ce30
    static cLocoSet *__fastcall DeletingDestructor(cLocoSet *self, void *, uint32_t flags);       // 0xa0ced0
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);     // 0xa0da60
    static uint32_t __fastcall AddRef(void *unknown, void *);                                    // 0xa0d0b0
    static uint32_t __fastcall Release(void *unknown, void *);                                   // 0xa0dac0
    static void __fastcall Add(void *face, void *, void *cycle, float value);                    // 0xa0cf00
    static void __fastcall Erase(void *face, void *, int32_t index);                             // 0xa0db20
    static void __fastcall Clear(void *face, void *);                                            // 0xa0daf0
    static void *__fastcall At(void *face, void *, int32_t index);                               // 0xa0d2b0
    static float __fastcall ValueAt(void *face, void *, int32_t index);                          // 0xa0d710
    static int32_t __fastcall FindNext(void *face, void *, int32_t kind, int32_t after);         // 0xa0d970
    static int32_t __fastcall FindPrevious(void *face, void *, int32_t kind, int32_t before);    // 0xa0da00
    static int32_t __fastcall FindPose(void *face, void *, int32_t kind, float heading, float phase, float *snapped,
                                       uint8_t *flipped, int32_t after);                         // 0xa0d730
    static double __fastcall Bracket(void *face, void *, int32_t kind, float time, int32_t *first,
                                     int32_t *second);                                           // 0xa0d2d0
    static bool __fastcall FirstTwo(void *face, void *, int32_t kind, int32_t *first, int32_t *second); // 0xa0d0c0
    static float __fastcall WeightedTime(void *face, void *, const float *weights);              // 0xa0d470
    static int32_t __fastcall IndexOf(void *face, void *, const void *cycle);                    // 0xa0d270
    static int32_t __fastcall Count(void *face, void *);                                         // 0xa0d9e0
    static float __fastcall Longest100(void *face, void *);                                      // 0xa0d130
    static double __fastcall LongestStill(void *face, void *);                                   // 0xa0d160
    static uint8_t __fastcall AnyMoving(void *face, void *);                                     // 0xa0d1e0
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), by a C name
// the linker resolves (/alternatename in cLocoSet.cpp). A code address.
extern "C" const uint8_t AN_cLocoSet_Constructor;

} // namespace nGZSceneDBAnim
