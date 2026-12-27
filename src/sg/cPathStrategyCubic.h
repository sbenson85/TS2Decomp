#pragma once
#include "game/owned.h"
#include "sg/cPathStrategy.h"

#include <vector>

// nGZSceneDBAnim::cPathStrategyCubic (lane 261119f, row AN-4c; real C++ inheritance since lane 261123a): the strategy
// of a uniform cubic B-spline through the waypoints, a singleton (the global 0x10f5d08). Each waypoint's item is a
// cPathDataCubic (made through the COM director in Prepare) holding the segment's polynomial, one record (c0, c1, c2,
// c3) per axis: c0 + c1 t + c2 t^2 + c3 t^3. Class id 0xbc27c513.
namespace nGZSceneDBAnim {

class cIPath;
class cIPathDataCubic;
class cIWayPoint;

// cIPathStrategyCubic (iid 0x7c27c50d): no slots of its own, a bare vbptr on the virtual cIPathStrategy.
class cIPathStrategyCubic : public virtual cIPathStrategy {};


// 0x30 bytes (from the compiler, checked below): the RTTI's bases cPathStrategy, then virtual cIPathStrategyCubic.
//   +0x00 primary vtable (the image's 0xe646ac: the base's three slots, 0 the deleting destructor 0x9f3be0)
//   +0x04 vbptr (the image's 0xe646f0): word 1 the cIGZUnknown (+0x1c), word 2 the face (+0x24), word 3 the kind
//         interface (+0x2c)
//   +0x08 reference count (the base's)
//   +0x0c the waypoints Prepare makes (empty between calls)
//   +0x18 vtordisp, +0x1c cIGZUnknown (the image's 0xe646bc; QueryInterface behind its thunk 0x9f437d)
//   +0x20 vtordisp, +0x24 the face (the image's 0xe646cc: 0 Prepare behind 0x9f43ea, 1-4 the base's bodies behind
//         thunks that subtract 0xc more, 5 behind 0x9f3fdb, 6 behind 0x9f3e43, 7 behind 0x9f3ce1, 8 behind 0x9f417d),
//         its vbptr +0x28
//   +0x2c the kind interface (its vbptr)
// The image's own bodies take `this` = the face (object + 0x24) or the cIGZUnknown (object + 0x1c).
class cPathStrategyCubic : public cPathStrategy, public virtual cIPathStrategyCubic {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kClassId = 0xbc27c513, kIid = 0x7c27c50d;
    static constexpr int32_t kUnknownOffset = 0x1c, kFaceOffset = 0x24; // the virtual bases' static places

    // 0x9f3aa0 (ret 4: the most-derived flag): the vector empty.
    cPathStrategyCubic();
    // 0x9f3b60: the vector cleared, the global cleared, the vector's block freed, then the base's. Deleting 0x9f3be0
    // (sized delete, 0x30 bytes).
    ~cPathStrategyCubic() override;

    static cIGZUnknown *__cdecl Create();             // 0x9f3c30: the singleton's cIGZUnknown, no AddRef
    static uint32_t __cdecl ClassId();                // 0x9f3c50
    static cPathStrategyCubic *__cdecl GetInstance(); // 0x9f3c60

    // 0x9f4390 (after the thunk 0x9f437d): the kind's iid the kind interface, AddRef'd; else the base's (the image
    // hands the base's body the vbptr + 0xc, as the base's layout has it: the same object, the answer the same).
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // 0x9f4400 (after the thunk 0x9f43ea): the spline's segments made, each waypoint given its segment's data (the
    // arc-length table) and the waypoints' times (sg/cPathStrategyCubicPrepare.cpp).
    void Prepare(void *path) override;
    // Slots 5-8 ask the item's cIGZUnknown for its cIPathDataCubic (iid 0xbc38d2c6), false when there is no item or it
    // does not answer, and read the axes' records (its slot 1) in order 0, 1, 2: the first from the local buffer, the
    // later ones through the returned pointer, each axis stored before the next record is asked for.
    bool ItemPosition(void *item, float along, float *out) override;         // 0x9f3ff0: c0 + c1 t + c2 t^2 + c3 t^3
    bool ItemDirection(void *item, float along, float *out) override;        // 0x9f3e50: c1 + 2 c2 t + 3 c3 t^2
    bool ItemSecondDerivative(void *item, float along, float *out) override; // 0x9f3cf0: 2 c2 + 6 c3 t
    // 0x9f4190: the signed planar curvature from axes 0 and 1, (y'' x' - y' x'') / (x'^2 + y'^2)^1.5 in doubles, its
    // sign dropped when negative, capped at FLT_MAX; 0 for a zero speed.
    bool ItemCurvature(void *item, float along, float *out) override;

    std::vector<paths::InterfaceRef> mWayPoints; // +0x0c
};
static_assert(offsetof(cPathStrategyCubic, mWayPoints) == 0xc && sizeof(cPathStrategyCubic) == cPathStrategyCubic::kSize,
              "cPathStrategyCubic layout");

// The RVA hooks' entry points (src/hook/tables/AnimPaths.cpp): `this` from the static place the image's body takes.
struct cPathStrategyCubicAdapters {
    static void __fastcall Destruct(cPathStrategyCubic *self, void *);                                        // 0x9f3b60
    static cPathStrategyCubic *__fastcall DeletingDestructor(cPathStrategyCubic *self, void *, uint32_t flags); // 0x9f3be0
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);                   // 0x9f4390
    static void __fastcall Prepare(void *face, void *, void *path);                                            // 0x9f4400
    static bool __fastcall Position(void *face, void *, void *item, float along, float *out);                 // 0x9f3ff0
    static bool __fastcall Direction(void *face, void *, void *item, float along, float *out);                // 0x9f3e50
    static bool __fastcall SecondDerivative(void *face, void *, void *item, float along, float *out);         // 0x9f3cf0
    static bool __fastcall Curvature(void *face, void *, void *item, float along, float *out);                // 0x9f4190
};

extern "C" const uint8_t AN_cPathStrategyCubic_Constructor; // 0x9f3aa0 (/alternatename in cPathStrategyCubic.cpp)

// Prepare's frame and its steps, in the original's order (lane 261119i, row AN-4f; sg/cPathStrategyCubicPrepare.cpp).
// The path is the cIPath face handed in; its waypoints (slot 8) and positions (slot 9) are asked again at each use.
// Prepare's own waypoints are the spline's control points: three at the first waypoint's position, one per waypoint,
// three at the last one's. Segment s (four control points from s) gets a cPathDataCubic (made through the director's
// framework) holding its polynomial and its arc-length table, given to path waypoint max(s - 3, 0); waypoint times are
// the summed distances between consecutive waypoints' positions, rescaled at the end to the summed arc lengths.
class cPathStrategyCubicPrepare {
public:
    // A counted interface reference as Prepare's two locals use it: Out() empties it (releasing what it held) for the
    // framework's out parameter; Assign(p) (a raw pointer a slot returned) does nothing for the same pointer, else
    // AddRefs p, stores it and releases the old one; the destructor releases.
    template <class T> class Ref {
    public:
        Ref() = default;
        Ref(const Ref &) = delete;
        Ref &operator=(const Ref &) = delete;
        ~Ref() { Release(); }
        T *Get() const { return static_cast<T *>(mPointer); }
        void **Out();
        void Assign(T *pointer);

    private:
        void Release();
        void *mPointer = nullptr;
    };

    cPathStrategyCubicPrepare(cPathStrategyCubic &strategy, cIPath *path);
    void Run();

private:
    using Position = float[3];

    bool HasWork();                                      // null path, prepared (24) or no waypoints (16): nothing
    void ClearWayPoints();                               // the member vector emptied (each element released)
    void MakeWayPoint(const float *position);            // a cWayPoint from the framework at `position`, pushed
    void MakeEndWayPoints(const float *position);        // three of them
    void MakeInnerWayPoint(int32_t index);               // one at path waypoint `index`'s position
    void RemoveItems();                                  // every path waypoint's items removed
    void Segment(int32_t s);                             // segment s's data made, sampled and attached
    void Coefficients(cIWayPoint *const *points, cIPathDataCubic *data);  // the three axes' records
    float ChordLength(cIWayPoint *const *points);                         // the control polygon's three lengths, summed
    float SampleArc(cIWayPoint *const *points, cIPathDataCubic *data, int32_t steps); // the arc-length table; the arc length
    void AttachSegment(int32_t s, cIPathDataCubic *data, float arc);                  // its waypoint's item and time
    void Retime();                                       // the end times, the inner times rescaled
    // The last waypoint's index, the original's dec (wrapping: a count of INT32_MIN gives INT32_MAX).
    int32_t Last() const { return int32_t(uint32_t(mCount) - 1u); }

    cPathStrategyCubic &mStrategy; // its slot 5 (ItemPosition) samples the arc
    cIPath *mPath;
    std::vector<paths::InterfaceRef> &mWayPoints;
    Ref<cIWayPoint> mWayPoint;  // the original's one waypoint local, reused by every step
    int32_t mCount = 0; // the path's waypoints (the second count)
    float mArcTotal = 0.0f;   // A: the summed arc lengths (each segment's data starts there)
    float mChordTotal = 0.0f; // C: the summed waypoint distances
    Position mFirst{};  // B30: the first, then the last, waypoint's position
    Position mPrevious{}; // the previous attached waypoint's position
    Position mLast{};   // the last accepted sample
    Position mScratch{}; // B1c: path positions and the attached waypoint's position
};

} // namespace nGZSceneDBAnim

TS2_OWNED_STATIC(nGZSceneDBAnim::cPathStrategyCubic *, 10f5d08);
