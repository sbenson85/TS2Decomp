#pragma once
#include "sg/cPathStrategy.h"

// nGZSceneDBAnim::cPathStrategyLinear (lane 261119d, row AN-4b; real C++ inheritance since lane 261123a): the strategy
// of straight segments between waypoints, a singleton (the global 0x10f5d04). Class id 0xfc1e349a.
namespace nGZSceneDBAnim {

// cIPathStrategyLinear (iid 0x3c1e3416): no slots of its own, a bare vbptr on the virtual cIPathStrategy.
class cIPathStrategyLinear : public virtual cIPathStrategy {};

// 0x24 bytes (from the compiler, checked below): the RTTI's bases virtual cIPathStrategyLinear, then cPathStrategy.
// The base's 0x20 (sg/cPathStrategy.h), then +0x20 the kind interface (its vbptr; vbtable word 3). The image's tables:
// vbtable 0xe64600, primary 0xe645bc, cIGZUnknown 0xe645cc (QueryInterface behind its thunk 0x9f3728), face 0xe645dc
// (0 Prepare behind 0x9f377c, 1-4 the base's, 5 behind 0x9f35df, 6 behind 0x9f3484, 7-8 the bodies shared with InPlace
// behind 0x9f340b and 0x9f36cf).
class cPathStrategyLinear : public virtual cIPathStrategyLinear, public cPathStrategy {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kClassId = 0xfc1e349a, kIid = 0x3c1e3416;

    cPathStrategyLinear();           // 0x9f3230 (ret 4: the most-derived flag)
    ~cPathStrategyLinear() override; // 0x9f32e0: the global cleared; deleting 0x9f3330 (sized delete, 0x24 bytes)

    static cIGZUnknown *__cdecl Create();              // 0x9f3360: the singleton's cIGZUnknown, no AddRef
    static uint32_t __cdecl ClassId();                 // 0x9f3380
    static cPathStrategyLinear *__cdecl GetInstance(); // 0x9f3390

    // 0x9f3730 (after the thunk 0x9f3728; this = object + 0x10): its iid the kind interface, AddRef'd; else the base's.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // 0x9f3790 (after the thunk 0x9f377c): the shared Prepare, each waypoint's time set to the length before it.
    void Prepare(void *path) override;
    // 0x9f35f0: the item's waypoint position, moved `along` of the way to the next waypoint (when there is one).
    bool ItemPosition(void *item, float along, float *out) override;
    // 0x9f3490: the unit step from the item's waypoint to the next (the last segment's for the last waypoint).
    bool ItemDirection(void *item, float along, float *out) override;
    bool ItemSecondDerivative(void *item, float along, float *out) override; // 0x9f3420 (shared with InPlace)
    bool ItemCurvature(void *item, float along, float *out) override;        // 0x9f36e0 (likewise)
};

// The RVA hooks' entry points (src/hook/tables/AnimPaths.cpp): `this` from the static place the image's body takes
// (the cIGZUnknown's, object + 0x10; the face's, object + 0x18).
struct cPathStrategyLinearAdapters {
    static void __fastcall Destruct(cPathStrategyLinear *self, void *);                                         // 0x9f32e0
    static cPathStrategyLinear *__fastcall DeletingDestructor(cPathStrategyLinear *self, void *, uint32_t flags); // 0x9f3330
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);                     // 0x9f3730
    static void __fastcall Prepare(void *face, void *, void *path);                                              // 0x9f3790
    static bool __fastcall Position(void *face, void *, void *item, float along, float *out);                   // 0x9f35f0
    static bool __fastcall Direction(void *face, void *, void *item, float along, float *out);                  // 0x9f3490
};

extern "C" const uint8_t AN_cPathStrategyLinear_Constructor; // 0x9f3230 (/alternatename in cPathStrategyLinear.cpp)

} // namespace nGZSceneDBAnim
