#pragma once
#include "sg/cPathStrategy.h"

// nGZSceneDBAnim::cPathStrategyInPlace (lane 261119d, row AN-4b; real C++ inheritance since lane 261123a): the strategy
// that stays at the first waypoint, facing the first segment; a singleton (the global 0x10f5d0c). Class id 0x1d110377.
namespace nGZSceneDBAnim {

// cIPathStrategyInPlace (iid 0x3d110371): no slots of its own, a bare vbptr on the virtual cIPathStrategy.
class cIPathStrategyInPlace : public virtual cIPathStrategy {};

// 0x24 bytes (from the compiler, checked below), laid out as cPathStrategyLinear: the RTTI's bases virtual
// cIPathStrategyInPlace, then cPathStrategy; +0x20 the kind interface (its vbptr; vbtable word 3). The image's tables:
// vbtable 0xe647b0, primary 0xe6476c, cIGZUnknown 0xe6477c (QueryInterface behind 0x9f52bb), face 0xe6478c (0 Prepare
// behind 0x9f531c, 1-4 the base's, 5 behind 0x9f5257, 6 behind 0x9f511b, 7-8 the bodies shared with Linear).
class cPathStrategyInPlace : public virtual cIPathStrategyInPlace, public cPathStrategy {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kClassId = 0x1d110377, kIid = 0x3d110371;

    cPathStrategyInPlace();           // 0x9f4f60 (ret 4: the most-derived flag)
    ~cPathStrategyInPlace() override; // 0x9f5010: the global cleared; deleting 0x9f5060 (sized delete, 0x24 bytes)

    static cIGZUnknown *__cdecl Create();               // 0x9f5080: the singleton's cIGZUnknown, no AddRef
    static uint32_t __cdecl ClassId();                  // 0x9f50a0
    static cPathStrategyInPlace *__cdecl GetInstance(); // 0x9f50b0

    // 0x9f52d0 (after the thunk 0x9f52bb; this = object + 0x10): its iid the kind interface, AddRef'd; else the base's.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    void Prepare(void *path) override;                                // 0x9f5330 (after 0x9f531c): the shared Prepare, no times
    bool ItemPosition(void *item, float along, float *out) override;  // 0x9f5260 (after 0x9f5257): the path's first position
    bool ItemDirection(void *item, float along, float *out) override; // 0x9f5130: the unit step of the first segment
    bool ItemSecondDerivative(void *item, float along, float *out) override; // 0x9f3420 (shared with Linear)
    bool ItemCurvature(void *item, float along, float *out) override;        // 0x9f36e0 (likewise)
};
static_assert(sizeof(cPathStrategyInPlace) == cPathStrategyInPlace::kSize, "cPathStrategyInPlace layout");

// The RVA hooks' entry points (src/hook/tables/AnimPaths.cpp): `this` from the static place the image's body takes
// (the cIGZUnknown's, object + 0x10; the face's, object + 0x18).
struct cPathStrategyInPlaceAdapters {
    static void __fastcall Destruct(cPathStrategyInPlace *self, void *);                                          // 0x9f5010
    static cPathStrategyInPlace *__fastcall DeletingDestructor(cPathStrategyInPlace *self, void *, uint32_t flags); // 0x9f5060
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);                       // 0x9f52d0
    static void __fastcall Prepare(void *face, void *, void *path);                                                // 0x9f5330
    static bool __fastcall Position(void *face, void *, void *item, float along, float *out);                     // 0x9f5260
    static bool __fastcall Direction(void *face, void *, void *item, float along, float *out);                    // 0x9f5130
};

extern "C" const uint8_t AN_cPathStrategyInPlace_Constructor; // 0x9f4f60 (/alternatename in cPathStrategyInPlace.cpp)

} // namespace nGZSceneDBAnim
