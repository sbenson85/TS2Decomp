#pragma once
#include "gz/cIGZUnknown.h"
#include "sg/AnimPathsCommon.h"
#include "sg/cPathData.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cPathStrategy (lane 261119d, row AN-4b; real C++ inheritance since lane 261123a): the base of the
// path strategies, which evaluate a cPath (a cIPath face): a position, a direction, a heading and a signed curvature at
// a time, from the item (a cIPathData) each waypoint holds and the kind's own slots 5-8. The kinds (cPathStrategyLinear,
// cPathStrategyInPlace, cPathStrategyCubic) are singletons. RVAs are 1.18.0.187.
namespace nGZSceneDBAnim {

// cIPathStrategy (iid 0xbc1e2fea): the strategies' interface, on the virtual cIGZUnknown (its vbptr after its vtable;
// the image's own tables 0xe6454c and 0xe64574). Positions and vectors are three floats.
class cIPathStrategy : public virtual cIGZUnknown {
public:
    virtual void Prepare(void *path) = 0;                                // 0: the path's items and times made
    virtual float *Position(float *out, void *path, float time) = 0;     // 1
    virtual float *Direction(float *out, void *path, float time) = 0;    // 2: a unit vector
    virtual float Heading(void *path, float time) = 0;                   // 3: atan2 of the direction (x87 return)
    virtual float Curvature(void *path, float time) = 0;                 // 4: signed (x87 return)
    // 5-8 the kind's, on an item (a cIPathData face) and `along` it: whether answered.
    virtual bool ItemPosition(void *item, float along, float *out) = 0;         // 5
    virtual bool ItemDirection(void *item, float along, float *out) = 0;        // 6
    virtual bool ItemSecondDerivative(void *item, float along, float *out) = 0; // 7: a vector
    virtual bool ItemCurvature(void *item, float along, float *out) = 0;        // 8: a float (the curvature's size)
};

// cPathStrategy (0x20 bytes, from the compiler, checked below; abstract, never most-derived): the RTTI's base virtual
// cIPathStrategy.
//   +0x00 primary vtable (the image's 0xe67dc0: 0 the deleting destructor 0xa27f60, 1 StartDirection 0xa27f80, 2
//         EndDirection 0xa28300)
//   +0x04 vbptr: word 1 the cIGZUnknown (+0x10), word 2 the face (+0x18), relative to +4
//   +0x08 reference count (the image's shared AddRef / Release, 0x9f57f0 / 0x9f61b0)
//   +0x0c vtordisp, +0x10 cIGZUnknown (the image's 0xe67dd0; QueryInterface 0xa28530 behind its thunk 0xa28519)
//   +0x14 vtordisp, +0x18 the face (the image's 0xe67de0: 1-4 the bodies below behind its vtordisp thunks), its vbptr
//         +0x1c (most-derived construction only)
// The image's face bodies take `this` = the face's static place in cPathStrategy (object + 0x18; the cubic kind's face
// thunks subtract 0xc more to get there) and reach the object's slots again through the vbtable at +4 (word 2) and the
// primary at +0; the cIGZUnknown's QueryInterface takes object + 0x10. The hooks reach our members through
// cPathStrategyAdapters.
class cPathStrategy : public virtual cIPathStrategy {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr int32_t kUnknownOffset = 0x10; // the cIGZUnknown's static place
    static constexpr int32_t kFaceOffset = 0x18;    // the cIPathStrategy face's

    // 0xa27ed0 (ret 4; the flag is not read, the class is abstract): the count zero.
    cPathStrategy();
    // 0xa27f20: nothing of its own.
    virtual ~cPathStrategy(); // primary slot 0: the deleting destructor 0xa27f60 (sized delete, 0x20 bytes)
    cPathStrategy(const cPathStrategy &) = delete;
    cPathStrategy &operator=(const cPathStrategy &) = delete;

    // 0xa27f80, primary slot 1: the first non-zero step from waypoint 0 (the path's slot 9 positions, the count its
    // slot 16, compared unsigned); zero when there is none.
    virtual float *StartDirection(float *out, void *path);
    // 0xa28300, primary slot 2: the first non-zero step back from the last waypoint (the index signed).
    virtual float *EndDirection(float *out, void *path);

    // ---- cIGZUnknown (this = object + 0x10) ----
    // 0xa28530: iid 1 the cIGZUnknown, 0xbc1e2fea the face, each AddRef'd (through the cIGZUnknown); any other, or no
    // out pointer: false, the out pointer not written.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;  // 1 (0x9f57f0, shared): the count, incremented
    uint32_t Release() override; // 2 (0x9f61b0, shared): the count decremented; at 0 the object deleted, 0 returned

    // ---- cIPathStrategy (this = object + 0x18) ----
    // The item a time falls in: the path's slot 14 (WayPointBefore(t, 0)) gives the waypoint (its slot 7), the
    // waypoint's slot 14 (ItemBefore(t, 0)) the item (its slot 12); the item's slot 5 its start (x87, stored to a float)
    // and its slot 8 the fraction at t less that start (likewise).
    float *Position(float *out, void *path, float time) override;  // 1, 0xa28420
    float *Direction(float *out, void *path, float time) override; // 2, 0xa281d0
    float Heading(void *path, float time) override;                // 3, 0xa283b0
    float Curvature(void *path, float time) override;              // 4, 0xa28040

protected:
    // The slots 7 and 8 the Linear and InPlace kinds share (one body each in the image, 0x9f3420 and 0x9f36e0, behind
    // the vtordisp thunks 0x9f340b and 0x9f36cf; the two kinds' face vtables their only references): the item's chain
    // (below) and a path of two waypoints or more: the zero vector, the curvature size 0.
    static bool ZeroSecondDerivative(void *item, float along, float *out);
    static bool ZeroCurvature(void *item, float along, float *out);
    friend struct cPathStrategyAdapters;

public:
    uint32_t mRefCount; // +0x08
};
static_assert(offsetof(cPathStrategy, mRefCount) == 8 && sizeof(cPathStrategy) == cPathStrategy::kSize,
              "cPathStrategy layout");

#pragma warning(disable : 4250) // the kinds inherit cPathStrategy's overrides via dominance (the intent)

// The RVA hooks' entry points (src/hook/tables/AnimPaths.cpp): each the class's member, called qualified, `this` from
// the static place the image's body takes (the cIGZUnknown's, object + 0x10; the face's, object + 0x18); the
// destructors and primary slots take the object.
struct cPathStrategyAdapters {
    static void __fastcall Destruct(cPathStrategy *self, void *);                                          // 0xa27f20
    static cPathStrategy *__fastcall DeletingDestructor(cPathStrategy *self, void *, uint32_t flags);       // 0xa27f60
    static float *__fastcall StartDirection(cPathStrategy *self, void *, float *out, void *path);          // 0xa27f80
    static float *__fastcall EndDirection(cPathStrategy *self, void *, float *out, void *path);            // 0xa28300
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);                // 0xa28530
    static float *__fastcall Position(void *face, void *, float *out, void *path, float time);             // 0xa28420
    static float *__fastcall Direction(void *face, void *, float *out, void *path, float time);            // 0xa281d0
    static float __fastcall Heading(void *face, void *, void *path, float time);                           // 0xa283b0
    static float __fastcall Curvature(void *face, void *, void *path, float time);                         // 0xa28040
    static bool __fastcall ZeroSecondDerivative(void *face, void *, void *item, float along, float *out);  // 0x9f3420
    static bool __fastcall ZeroCurvature(void *face, void *, void *item, float along, float *out);         // 0x9f36e0
};

// The constructor's hook: our compiler's constructor (thiscall, the flag on the stack, ret 4), by a C name the linker
// resolves (/alternatename in cPathStrategy.cpp). A code address.
extern "C" const uint8_t AN_cPathStrategy_Constructor;

namespace pathstrategy {

// The chain the kinds' slots 5-8 start with: a non-null item, its waypoint (its slot 4) and the waypoint's path (slot 4
// asked again, then the waypoint's slot 7); null for the path when any of them is null.
struct Chain {
    void *wayPoint;
    void *path;
};
Chain ItemChain(void *item);
int32_t PathCount(void *path);                                // the cIPath's slot 16
float *PathPosition(void *path, float *out, int32_t index);  // the cIPath's slot 9
// The unit vector of b - a (its length's square (x*x + y*y) + z*z, its root by sqrtsd); false for a zero length.
bool UnitStep(const float *a, const float *b, float *out);

// The kinds' interface data (a cIPathDataLinear or Cubic, made through the COM director): a bare vbptr at +0 of the
// interface pointer, its word 1 the cIGZUnknown (Release slot 2), its word 2 the cIPathData face. The local the
// kinds' Prepare keeps: released (if set) when replaced through Out and at the end, not cleared then.
class DataRef {
public:
    DataRef() = default;
    DataRef(const DataRef &) = delete;
    DataRef &operator=(const DataRef &) = delete;
    ~DataRef()
    {
        if (mPointer) Release(mPointer);
    }
    cIPathDataLinear *Get() const { return mPointer; }
    void **Out()
    {
        if (cIPathDataLinear *const old = mPointer) {
            mPointer = nullptr;
            Release(old);
        }
        return reinterpret_cast<void **>(&mPointer); // QueryInterface / GetClassObject out-parameter
    }
    // The cIPathData face of `data` (word 2 of its vbtable), null for null.
    static cIPathData *Face(cIPathDataLinear *data) { return data; }

private:
    static void Release(cIPathDataLinear *data) { data->Release(); }
    cIPathDataLinear *mPointer = nullptr;
};

// The kinds' slot 0, Prepare(path) (0x24-byte kinds; `setTimes` Linear's): for an unprepared path, each waypoint gets
// a data item (its first one if that answers the data iid, else its items removed and a new one from the director)
// told its start (the length so far), cleared and given the points (0, 0) and (segment length, 1).
void PrepareKind(void *path, bool setTimes);

} // namespace pathstrategy

} // namespace nGZSceneDBAnim
