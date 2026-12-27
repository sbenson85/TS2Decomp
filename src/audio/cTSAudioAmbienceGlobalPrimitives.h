#pragma once
// The ambience's global primitives: each gives one value over the whole game (the season, the weather, the mode...), 1 or 0
// for the yes/no ones. The audio director's factories make them by class id; the "PrimitiveClassIds" property set names the
// ids for the layers. RVAs are 1.18.0.187; bodies in cTSAudioAmbienceGlobalPrimitives.size.cpp.
//
// Standalone shape (docs/standalone-shape.md): only the factories make them and all are hooked, so every live primitive
// carries our vtable.
#include "audio/cITSAudioAmbiencePrimitive.h"
#include "audio/cTSAudioSoundManager.h" // AudioCurve
#include "gz/cRZAutoRefCount.h"
#include "rz/MiscHelpersA.h" // cTSAudioAmbienceGlobalPrimitiveBase

#include <cstdint>

// The part of the day gone by: 0 at midnight, 0.5 at noon. 0 without a simulator.
class cTSAudioAmbienceGlobalPrimitiveTimeOfDay : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabf0c, kClassId = 0xabbba732;

    cTSAudioAmbienceGlobalPrimitiveTimeOfDay() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235a01; the deleting destructor (slot 8): 0x235197
    float GetValue() override; // slot 7 (0x23644f)
};

// The state of the sky: 0 dawn, 0.25 day, 0.5 dusk, 0.75 night. 1 without a scene graph system.
class cTSAudioAmbienceGlobalPrimitiveLightOfDay : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabf34, kClassId = 0xed7962f9;

    cTSAudioAmbienceGlobalPrimitiveLightOfDay() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2358b7; the deleting destructor (slot 8): 0x2350e4
    float GetValue() override; // slot 7 (0x236217)
};

class cTSAudioAmbienceGlobalPrimitiveInNeighborhood : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabf5c, kClassId = 0xac49d4d4;

    cTSAudioAmbienceGlobalPrimitiveInNeighborhood() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x23526d; the deleting destructor (slot 8): 0x234d91
    float GetValue() override; // slot 7 (0x235e2a)
};

// On a lot, but not in Create-A-Sim.
class cTSAudioAmbienceGlobalPrimitiveInLot : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabf84, kClassId = 0xac49d4d8;

    cTSAudioAmbienceGlobalPrimitiveInLot() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235227; the deleting destructor (slot 8): 0x234d6c
    float GetValue() override; // slot 7 (0x235df1)
};

// In Create-A-Sim.
class cTSAudioAmbienceGlobalPrimitiveInCAS : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabfac, kClassId = 0xecf429a9;

    cTSAudioAmbienceGlobalPrimitiveInCAS() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2351e1; the deleting destructor (slot 8): 0x234d47
    float GetValue() override; // slot 7 (0x235dd0)
};

class cTSAudioAmbienceGlobalPrimitiveIsLiveMode : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabfd4, kClassId = 0x0c4ce618;

    cTSAudioAmbienceGlobalPrimitiveIsLiveMode() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235385; the deleting destructor (slot 8): 0x234e25
    float GetValue() override; // slot 7 (0x235ee4)
};

// The camera's zoom, from 0 to 1. 0 when the camera has no zoom.
class cTSAudioAmbienceGlobalPrimitiveZoom : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdabffc, kClassId = 0xac4da0f7;

    cTSAudioAmbienceGlobalPrimitiveZoom() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235a47; the deleting destructor (slot 8): 0x2351bc
    float GetValue() override; // slot 7 (0x2364a8)
};

// How much of what is around the player is outdoors, from 0 to 1: of the partitions nearer than a radius that depends on
// the zoom, the part without a room. 1 with no partition that near.
class cTSAudioAmbienceGlobalPrimitiveOutside : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac3e4, kClassId = 0x2c4f7ebe;

    cTSAudioAmbienceGlobalPrimitiveOutside() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {} // 0x234cb5
    ~cTSAudioAmbienceGlobalPrimitiveOutside() noexcept override {} // 0x234cf5 / deleting 0x23512e (slot 8)
    static cIGZUnknown *__cdecl Create();                          // 0x235943

    bool Init() override;      // slot 3 (0x235b4d): makes the zoom primitive and loads the radius curve
    float GetValue() override; // slot 7 (0x236299)

private:
    AudioCurve mRadiusCurve;                                 // +0x0c by zoom
    cRZAutoRefCount<cITSAudioAmbienceGlobalPrimitive> mZoom; // +0x1c
};
static_assert(sizeof(cTSAudioAmbienceGlobalPrimitiveOutside) == 0x20, "cTSAudioAmbienceGlobalPrimitiveOutside layout");

// The speed of the game.
class cTSAudioAmbienceGlobalPrimitiveIsSimSpeedPaused : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac024, kClassId = 0x0ccc8e71;

    cTSAudioAmbienceGlobalPrimitiveIsSimSpeedPaused() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2356cd; the deleting destructor (slot 8): 0x234fe1
    float GetValue() override; // slot 7 (0x2360ef)
};

class cTSAudioAmbienceGlobalPrimitiveIsSimSpeed1 : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac04c, kClassId = 0x0ccc8e75;

    cTSAudioAmbienceGlobalPrimitiveIsSimSpeed1() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2355fb; the deleting destructor (slot 8): 0x234f72
    float GetValue() override; // slot 7 (0x236068)
};

class cTSAudioAmbienceGlobalPrimitiveIsSimSpeed2 : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac074, kClassId = 0x0ccc8e79;

    cTSAudioAmbienceGlobalPrimitiveIsSimSpeed2() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235641; the deleting destructor (slot 8): 0x234f97
    float GetValue() override; // slot 7 (0x236095)
};

class cTSAudioAmbienceGlobalPrimitiveIsSimSpeed3 : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac09c, kClassId = 0x0ccc8e7d;

    cTSAudioAmbienceGlobalPrimitiveIsSimSpeed3() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235687; the deleting destructor (slot 8): 0x234fbc
    float GetValue() override; // slot 7 (0x2360c2)
};

// The weather: what falls, and how hard. All 0 without weather.
class cTSAudioAmbienceGlobalPrimitiveIsRainingLight : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac0c4, kClassId = 0x5214fed4;

    cTSAudioAmbienceGlobalPrimitiveIsRainingLight() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x23556f; the deleting destructor (slot 8): 0x234f28
    float GetValue() override; // slot 7 (0x235ffc)
};

class cTSAudioAmbienceGlobalPrimitiveIsRainingHeavy : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac0ec, kClassId = 0xf224ff79;

    cTSAudioAmbienceGlobalPrimitiveIsRainingHeavy() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235529; the deleting destructor (slot 8): 0x234f03
    float GetValue() override; // slot 7 (0x235fc6)
};

class cTSAudioAmbienceGlobalPrimitiveIsRainingTorrential : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac114, kClassId = 0x522501dc;

    cTSAudioAmbienceGlobalPrimitiveIsRainingTorrential() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2355b5; the deleting destructor (slot 8): 0x234f4d
    float GetValue() override; // slot 7 (0x236032)
};

class cTSAudioAmbienceGlobalPrimitiveIsHailingLight : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac13c, kClassId = 0x522502eb;

    cTSAudioAmbienceGlobalPrimitiveIsHailingLight() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x23533f; the deleting destructor (slot 8): 0x234e00
    float GetValue() override; // slot 7 (0x235eae)
};

class cTSAudioAmbienceGlobalPrimitiveIsHailingHeavy : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac164, kClassId = 0x72250302;

    cTSAudioAmbienceGlobalPrimitiveIsHailingHeavy() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2352f9; the deleting destructor (slot 8): 0x234ddb
    float GetValue() override; // slot 7 (0x235e78)
};

class cTSAudioAmbienceGlobalPrimitiveIsSnowingLight : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac18c, kClassId = 0xb2250331;

    cTSAudioAmbienceGlobalPrimitiveIsSnowingLight() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235759; the deleting destructor (slot 8): 0x23502b
    float GetValue() override; // slot 7 (0x236151)
};

class cTSAudioAmbienceGlobalPrimitiveIsSnowingHeavy : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac1b4, kClassId = 0xb2250347;

    cTSAudioAmbienceGlobalPrimitiveIsSnowingHeavy() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235713; the deleting destructor (slot 8): 0x235006
    float GetValue() override; // slot 7 (0x23611b)
};

class cTSAudioAmbienceGlobalPrimitiveNoPrecipitation : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac1dc, kClassId = 0xb225202d;

    cTSAudioAmbienceGlobalPrimitiveNoPrecipitation() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2358fd; the deleting destructor (slot 8): 0x235109
    float GetValue() override; // slot 7 (0x236265)
};

// The season. Both a season's primitive and its opposite are 0 without weather.
class cTSAudioAmbienceGlobalPrimitiveIsWinter : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac204, kClassId = 0x722522ed;

    cTSAudioAmbienceGlobalPrimitiveIsWinter() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235871; the deleting destructor (slot 8): 0x2350bf
    float GetValue() override; // slot 7 (0x2361f2)
};

class cTSAudioAmbienceGlobalPrimitiveIsSpring : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac22c, kClassId = 0x922522f5;

    cTSAudioAmbienceGlobalPrimitiveIsSpring() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x23579f; the deleting destructor (slot 8): 0x235050
    float GetValue() override; // slot 7 (0x236187)
};

class cTSAudioAmbienceGlobalPrimitiveIsSummer : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac254, kClassId = 0x92252300;

    cTSAudioAmbienceGlobalPrimitiveIsSummer() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2357e5; the deleting destructor (slot 8): 0x235075
    float GetValue() override; // slot 7 (0x2361ab)
};

class cTSAudioAmbienceGlobalPrimitiveIsFall : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac27c, kClassId = 0x92252309;

    cTSAudioAmbienceGlobalPrimitiveIsFall() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2352b3; the deleting destructor (slot 8): 0x234db6
    float GetValue() override; // slot 7 (0x235e53)
};

class cTSAudioAmbienceGlobalPrimitiveIsNotWinter : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac2a4, kClassId = 0xb282611b;

    cTSAudioAmbienceGlobalPrimitiveIsNotWinter() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2354e3; the deleting destructor (slot 8): 0x234ede
    float GetValue() override; // slot 7 (0x235fa1)
};

class cTSAudioAmbienceGlobalPrimitiveIsNotSpring : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac2cc, kClassId = 0xd2826136;

    cTSAudioAmbienceGlobalPrimitiveIsNotSpring() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235411; the deleting destructor (slot 8): 0x234e6f
    float GetValue() override; // slot 7 (0x235f36)
};

class cTSAudioAmbienceGlobalPrimitiveIsNotSummer : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac2f4, kClassId = 0xd282614a;

    cTSAudioAmbienceGlobalPrimitiveIsNotSummer() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235457; the deleting destructor (slot 8): 0x234e94
    float GetValue() override; // slot 7 (0x235f5a)
};

class cTSAudioAmbienceGlobalPrimitiveIsNotFall : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac31c, kClassId = 0xf2826160;

    cTSAudioAmbienceGlobalPrimitiveIsNotFall() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2353cb; the deleting destructor (slot 8): 0x234e4a
    float GetValue() override; // slot 7 (0x235f11)
};

// Both are 0 without weather.
class cTSAudioAmbienceGlobalPrimitivePondFrozen : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac344, kClassId = 0x32851917;

    cTSAudioAmbienceGlobalPrimitivePondFrozen() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x235975; the deleting destructor (slot 8): 0x23514d
    float GetValue() override; // slot 7 (0x2363ff)
};

class cTSAudioAmbienceGlobalPrimitivePondNotFrozen : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac36c, kClassId = 0xb2852f94;

    cTSAudioAmbienceGlobalPrimitivePondNotFrozen() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x2359bb; the deleting destructor (slot 8): 0x235172
    float GetValue() override; // slot 7 (0x236427)
};

// The neighbourhood's kind. Both are 0 without a neighbourhood.
class cTSAudioAmbienceGlobalPrimitiveIsTropicalNHD : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac394, kClassId = 0x33557056;

    cTSAudioAmbienceGlobalPrimitiveIsTropicalNHD() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x23582b; the deleting destructor (slot 8): 0x23509a
    float GetValue() override; // slot 7 (0x2361d0)
};

class cTSAudioAmbienceGlobalPrimitiveIsNotTropicalNHD : public cTSAudioAmbienceGlobalPrimitiveBase {
public:
    static constexpr uint32_t kVTable = 0xdac3bc, kClassId = 0x5355707b;

    cTSAudioAmbienceGlobalPrimitiveIsNotTropicalNHD() : cTSAudioAmbienceGlobalPrimitiveBase(kClassId) {}
    static cIGZUnknown *__cdecl Create(); // 0x23549d; the deleting destructor (slot 8): 0x234eb9
    float GetValue() override; // slot 7 (0x235f7f)
};
