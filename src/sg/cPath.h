#pragma once
#include "gz/cIGZUnknown.h"
#include "sg/cWayPoint.h" // cIWayPoint: the path's points
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cPath (lane 261119c, row AN-4a; real C++ since lane 261210f): an animation path: a list of waypoints
// (cIWayPoint faces, made through the COM director, clsid 0xdc1d30cb) and a strategy (a cIPathStrategy face, counted)
// that evaluates it. Its face answers positions along the path, by the strategy or by projecting onto the segment
// between two waypoints. RVAs are 1.18.0.187. Objects come from Create (operator new, 0x34 bytes).
namespace nGZSceneDBAnim {

class cIPathStrategy; // sg/cPathStrategy.h

// cIPath (iid 0xfc1d06a9): a path's interface, on the virtual cIGZUnknown (its vbptr after its vtable). The image's own
// tables: 0xe647dc (this one, 25 slots) and 0xe64844 (its cIGZUnknown). Positions are three floats, passed and copied
// as words. Slots 10, 11 and 20-22 answer in st0 (22 as a double, the value the image leaves there).
class cIPath : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfc1d06a9;

    virtual void AddWayPoint(const uint32_t *position, uint32_t kind, uint32_t word) = 0;                  // 0
    virtual void InsertWayPoint(const uint32_t *position, int32_t index, uint32_t kind, uint32_t word) = 0; // 1
    virtual void RemoveWayPoint(int32_t index) = 0;                                                       // 2
    virtual void RemoveAll() = 0;                                                                         // 3
    virtual void SetPosition(int32_t index, const uint32_t *position) = 0;                                // 4
    virtual void SetStrategy(cIPathStrategy *strategy) = 0;                                               // 5: counted
    virtual void Prepare() = 0;                                // 6: the strategy told of the path, once per change
    virtual cIWayPoint *WayPointAtConst(int32_t index) = 0;    // 7 (uncounted, the index not checked)
    virtual cIWayPoint *WayPointAt(int32_t index) = 0;         // 8 (the same body as 7)
    virtual float *PositionOfWayPoint(float *out, int32_t index) = 0;                  // 9: returns out
    virtual float StartTime(int32_t index) = 0;                                       // 10: the waypoint's first item's start
    virtual double TimeAt(int32_t index) = 0;                                         // 11: st0 (double) to preserve unrounded precision
    virtual int32_t FindOutside(const float *position, float radius, bool backwards) = 0; // 12: -1 when none
    virtual int32_t FindWayPoint(const cIWayPoint *wayPoint) = 0;                     // 13: -1 when absent
    virtual int32_t WayPointBefore(float time, int32_t start) = 0;                    // 14
    virtual int32_t FindPosition(const float *position, int32_t start) = 0;          // 15: -1 when none
    virtual int32_t WayPointCount() = 0;                                              // 16
    virtual float *PositionAt(float *out, float time, bool skipKind1) = 0;            // 17: returns out
    virtual float *StrategyPosition(float *out, float time) = 0;                      // 18: returns out
    virtual float *StrategyDirection(float *out, float time) = 0;                     // 19: returns out
    virtual float StrategyHeading(float time) = 0;                                    // 20
    virtual float TurnAt(float time) = 0;                                             // 21: the strategy's curvature
    virtual double Length() = 0;                                                      // 22: the last waypoint's start time
    virtual cIPathStrategy *GetStrategy() = 0;                                        // 23 (uncounted)
    virtual bool IsPrepared() = 0;                                                    // 24
};

// cPath (0x34 bytes, from the compiler, checked below):
//   +0x00 primary vtable (the image's 0xe64854: 0 the deleting destructor 0x9f57c0)
//   +0x04 vbptr (the image's 0xe648d0 {-4, 0x20, 0x28}: the cIGZUnknown and the face)
//   +0x08 reference count (the image's shared AddRef / Release, 0x9f57f0 / 0x9f61b0)
//   +0x0c the waypoints (their game vector's instances library code: _Emplace_reallocate 0x245830, insert 0x9d16d0,
//         _Tidy 0x246de0; ours our STL's)
//   +0x18 the strategy, +0x1c prepared (the strategy told of the path since the last change)
//   +0x20 vtordisp, +0x24 cIGZUnknown (the image's 0xe6485c; QueryInterface 0x9f6150 behind its thunk 0x9f6140)
//   +0x28 vtordisp, +0x2c the face (the image's 0xe6486c), its vbptr +0x30 (the image's 0xe648dc)
// Every face slot of the image is a vtordisp thunk `sub ecx, [ecx - 4]; jmp body`; eleven bodies sit in one db function
// with their thunk (db/missed-functions.jsonl). Bodies the image shares with other classes' tables: 7 and 8 0x9d3e10,
// 16 0x9d3fc0, 23 0x242060, 24 0x9d6880.
class cPath : public virtual cIPath {
public:
    static constexpr uint32_t kSize = 0x34;
    static constexpr uint32_t kClassId = 0x1c1d06ad;

    // 0x9f5630 (ret 4, the most-derived flag): count 0, no waypoints, no strategy, not prepared.
    cPath();
    // 0x9f5700: every waypoint removed, the strategy released. Primary slot 0 is the deleting destructor 0x9f57c0
    // (sized delete).
    virtual ~cPath();
    cPath(const cPath &) = delete;
    cPath &operator=(const cPath &) = delete;

    // 0x9f59a0 (__cdecl; registered with the COM director as class 0x1c1d06ad): a new path's cIGZUnknown.
    static cIGZUnknown *__cdecl Create();
    // 0x9f5a20 (__cdecl): the class id.
    static uint32_t __cdecl ClassId();

    // ---- cIGZUnknown (this = object + 0x24) ----
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x9f6150
    uint32_t AddRef() override;                              // 1 (0x9f57f0, shared)
    uint32_t Release() override;                             // 2 (0x9f61b0, shared)

    // ---- cIPath (this = object + 0x2c) ----
    void AddWayPoint(const uint32_t *position, uint32_t kind, uint32_t word) override;                  // 0, 0x9f5800
    void InsertWayPoint(const uint32_t *position, int32_t index, uint32_t kind, uint32_t word) override; // 1, 0x9f5cc0
    void RemoveWayPoint(int32_t index) override;                                                       // 2, 0x9f6230
    void RemoveAll() override;                                                                         // 3, 0x9f61e0
    void SetPosition(int32_t index, const uint32_t *position) override;                                // 4, 0x9f6370
    void SetStrategy(cIPathStrategy *strategy) override;                                               // 5, 0x9f6320
    void Prepare() override;                                                                           // 6, 0x9f63a0
    cIWayPoint *WayPointAtConst(int32_t index) override;                                               // 7 (shared)
    cIWayPoint *WayPointAt(int32_t index) override;                                                    // 8 (shared)
    float *PositionOfWayPoint(float *out, int32_t index) override;                                     // 9, 0x9f6440
    float StartTime(int32_t index) override;                                                           // 10, 0x9f6410
    double TimeAt(int32_t index) override;                                                             // 11, 0x9f63f0
    int32_t FindOutside(const float *position, float radius, bool backwards) override;                 // 12, 0x9f5a70
    int32_t FindWayPoint(const cIWayPoint *wayPoint) override;                                         // 13, 0x9f5c80
    int32_t WayPointBefore(float time, int32_t start) override;                                        // 14, 0x9f5c20
    int32_t FindPosition(const float *position, int32_t start) override;                               // 15, 0x9f5ba0
    int32_t WayPointCount() override;                                                                  // 16 (shared)
    float *PositionAt(float *out, float time, bool skipKind1) override;                                // 17, 0x9f5e00
    float *StrategyPosition(float *out, float time) override;                                          // 18, 0x9f5dc0
    float *StrategyDirection(float *out, float time) override;                                         // 19, 0x9f5960
    float StrategyHeading(float time) override;                                                        // 20, 0x9f5a30
    float TurnAt(float time) override;                                                                 // 21, 0x9f5920
    double Length() override;                                                                          // 22, 0x9f6100
    cIPathStrategy *GetStrategy() override;                                                            // 23 (shared)
    bool IsPrepared() override;                                                                        // 24 (shared)

    uint32_t mRefCount = 0;                                // +0x08
    std::vector<fx::CountedRef<cIWayPoint>> mWayPoints;    // +0x0c
    fx::CountedRef<cIPathStrategy> mStrategy;              // +0x18
    bool mPrepared = false;                                // +0x1c

private:
    // A new waypoint from the director's framework, stored by `store`, then told its path, position, kind and word.
    template <class Store> void MakeWayPoint(const uint32_t *position, uint32_t kind, uint32_t word, Store &&store);
};
static_assert(offsetof(cPath, mRefCount) == 0x08 && offsetof(cPath, mWayPoints) == 0x0c &&
                  offsetof(cPath, mStrategy) == 0x18 && offsetof(cPath, mPrepared) == 0x1c &&
                  sizeof(cPath) == cPath::kSize,
              "cPath layout");

extern "C" const uint8_t AN_cPath_Constructor; // 0x9f5630, the constructor's hook entry
extern "C" const uint8_t AN_cPath_Destructor;  // 0x9f5700

} // namespace nGZSceneDBAnim
