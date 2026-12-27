#pragma once
// cTSMotives: per-Sim motive state (16 current + 16 previous/displayed float motives, mood calculation, and
// ref-counted owner cITSPerson). Interface cITSMotives (iid 0xfb71a710, class id 0xfb71a71a, 18 slots, game vtable
// 0xdc4a8c). Size 0x8c bytes.
//
// Standalone shape (docs/standalone-shape.md): real C++ class inheriting from cITSMotives with compiler-emitted vtable.
// Constructor (0x436450), destructor (0x436530), and factory (0x436720) are hooked so every live instance carries our
// vtable and all non-folded slots (plus InitMoodWeightCurveSets 0x436970) are in effect through callers.
#include "game/owned.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cITSPerson;
} // namespace ifaces

// 2D control point passed to cTSPiecewiseFunction::AddPoint (slot 5, 0x54ba70).
struct MotiveCurvePoint {
    float mX;
    float mY;
};
static_assert(sizeof(MotiveCurvePoint) == 8, "MotiveCurvePoint layout");

// Minimal typed view for cTSPiecewiseFunction slots 4 and 5 (cTSPiecewiseFunction itself is owned by a sibling lane).
class cITSMotivePiecewiseFunction : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    virtual void Reset(int32_t capacity) = 0;                     // slot 4 (0x54c280, ret 4)
    virtual void AddPoint(const MotiveCurvePoint *point) = 0;     // slot 5 (0x54ba70, ret 4)
};

// Static curve-set table (0x10da808..0x10da91f, 14 x 0x14 bytes; constructed in game by XC slot 218 in
// StaticInitHT.cpp; pure zero-initialised POD in standalone until sibling lane 261219n lands cTSMotiveCurveSet)
// and BCON mood-cap tables (0x10da92c, 0x10da938).
constexpr size_t kMotivesCurveSetCount = 14;
constexpr size_t kMotivesCurveSetSize = 0x14;
constexpr size_t kMotivesMoodCapCount = 5;

// Motives 2, 10, 11, 12 are unused slots out of the 16-motive table (shared by cTSMotives and cTSMotiveEffects).
inline bool IsStructurallyValidMotive(uint32_t motive)
{
    return motive < 16u && motive != 2u && motive != 10u && motive != 11u && motive != 12u;
}

TS2_OWNED_STATIC(uint8_t, 10da800);                                             // mood-weight curve sets initialised flag
TS2_OWNED_STATIC(uint8_t, 10da803);                                             // option-0x80 BCON mood-cap tables initialised flag
TS2_OWNED_STATIC(uint8_t, 10da808)[kMotivesCurveSetCount * kMotivesCurveSetSize]; // 14 age/species cTSMotiveCurveArray<16> sets
TS2_OWNED_STATIC(int16_t, 10da92c)[kMotivesMoodCapCount];                       // 5 mood cap values from object def 0xd216ee01 BCON 0x1017
TS2_OWNED_STATIC(int16_t, 10da938)[kMotivesMoodCapCount];                       // 5 mood cap thresholds from global BCON 0x17f

// cITSMotives (iid 0xfb71a710): 18 slots (vtable 0xdc4a8c).
class cITSMotives : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfb71a710;

    virtual void Reset() = 0;                                         // slot 3  (0x436900)
    virtual void Update() = 0;                                        // slot 4  (0x436d90)
    virtual int32_t GetMotiveCount() = 0;                             // slot 5  (folded 0x1561d0 -> 16)
    virtual bool IsMotiveValid(uint32_t motive) = 0;                  // slot 6  (0x436c20)
    virtual ifaces::cITSPerson *GetPerson() = 0;                      // slot 7  (folded 0x231570)
    virtual void SetPerson(ifaces::cITSPerson *person) = 0;           // slot 8  (folded 0x436cf0)
    virtual float GetMotive(uint32_t motive) = 0;                     // slot 9  (0x436830)
    virtual float GetOldMotive(uint32_t motive) = 0;                  // slot 10 (0x4368b0)
    virtual void SetMotive(uint32_t motive, float value) = 0;         // slot 11 (0x436d30)
    virtual void SetOldMotive(uint32_t motive, float value) = 0;      // slot 12 (0x436d60)
    virtual void ComputeMood() = 0;                                   // slot 13 (0x4373b0)
    virtual void UpdateDisplayedMood() = 0;                           // slot 14 (0x437380)
    virtual float *GetMotivePtr(int32_t motive) = 0;                  // slot 15 (0x436890)
    virtual float *GetOldMotivePtr(int32_t motive) = 0;               // slot 16 (0x4368e0)
    virtual ~cITSMotives() = default;                                 // slot 17 (0x4366a0)
};

class cTSMotives : public cITSMotives {
public:
    static constexpr uint32_t kClassId = 0xfb71a71a;
    static constexpr uint32_t kVTable = 0xdc4a8c;
    static constexpr uint32_t kSize = 0x8c;
    static constexpr uint32_t kMotiveCount = 16;

    static cTSMotives *__cdecl Create(); // 0x436720
    static void __cdecl InitMoodWeightCurveSets(); // 0x436970

    static uint8_t &CurveSetsInitialized() { return ts2_rva_10da800; }
    static uint8_t &MoodCapsInitialized() { return ts2_rva_10da803; }
    static uint8_t *MoodWeightCurveSetAt(size_t index) { return ts2_rva_10da808 + index * kMotivesCurveSetSize; }
    static int16_t (&MoodCapValues())[kMotivesMoodCapCount] { return ts2_rva_10da92c; }
    static int16_t (&MoodCapThresholds())[kMotivesMoodCapCount] { return ts2_rva_10da938; }

    cTSMotives(); // 0x436450
    cTSMotives(const cTSMotives &) = delete;
    cTSMotives &operator=(const cTSMotives &) = delete;
    ~cTSMotives() override; // 0x436530 (non-deleting), 0x4366a0 (slot 17 deleting)

    bool QueryInterface(uint32_t iid, void **out) override; // slot 0 (0x436ca0)
    uint32_t AddRef() override;                             // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                            // slot 2 (0x436cd0)

    void Reset() override;                                    // slot 3  (0x436900)
    void Update() override;                                   // slot 4  (0x436d90)
    int32_t GetMotiveCount() override;                        // slot 5  (folded 0x1561d0)
    bool IsMotiveValid(uint32_t motive) override;             // slot 6  (0x436c20)
    ifaces::cITSPerson *GetPerson() override;                 // slot 7  (folded 0x231570)
    void SetPerson(ifaces::cITSPerson *person) override;      // slot 8  (folded 0x436cf0)
    float GetMotive(uint32_t motive) override;                // slot 9  (0x436830)
    float GetOldMotive(uint32_t motive) override;             // slot 10 (0x4368b0)
    void SetMotive(uint32_t motive, float value) override;    // slot 11 (0x436d30)
    void SetOldMotive(uint32_t motive, float value) override; // slot 12 (0x436d60)
    void ComputeMood() override;                              // slot 13 (0x4373b0)
    void UpdateDisplayedMood() override;                      // slot 14 (0x437380)
    float *GetMotivePtr(int32_t motive) override;             // slot 15 (0x436890)
    float *GetOldMotivePtr(int32_t motive) override;          // slot 16 (0x4368e0)

    uint32_t mRefCount;               // +0x04
    float mMotives[kMotiveCount];     // +0x08
    float mOldMotives[kMotiveCount];  // +0x48
    ifaces::cITSPerson *mPerson;      // +0x88 (counted)
};

static_assert(sizeof(cTSMotives) == cTSMotives::kSize, "cTSMotives size");
static_assert(offsetof(cTSMotives, mRefCount) == 0x04, "cTSMotives::mRefCount");
static_assert(offsetof(cTSMotives, mMotives) == 0x08, "cTSMotives::mMotives");
static_assert(offsetof(cTSMotives, mOldMotives) == 0x48, "cTSMotives::mOldMotives");
static_assert(offsetof(cTSMotives, mPerson) == 0x88, "cTSMotives::mPerson");

// 0x54ae80 (__cdecl): the name of a sim age (the index of a mood-weight curve set; 14 is the young adult, which has no
// set of its own), for the curve dump's file names. "Invalid sim age" for any other number.
const char *__cdecl GetSimAgeName(int32_t age);

struct cTSMotivesAdapters {
    static cTSMotives *__fastcall Construct(void *memory, void *); // 0x436450
    static void __fastcall Destruct(cTSMotives *self, void *);     // 0x436530
};
