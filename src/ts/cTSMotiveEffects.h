#pragma once
// cTSMotiveEffects: per-Sim autonomy motive-scoring curves (inherits cTSMotiveCurveArray<16> / cTSMotiveCurveSet at +0,
// game vtable 0xdd8314, 12 slots; and cITSMotiveEffects at +0x14, iid 0x9bf16bf3, game vtable 0xdd8348, 10 slots).
// Size 0x20 bytes.
//
// Standalone shape (docs/standalone-shape.md): real 2-face MI class with compiler-emitted vtables and adjustor thunks.
// Constructor (0x5b0490) and destructor (0x5b04f0) are hooked so every live instance carries our vtables and all
// non-folded own slots are in effect through callers. Inherits directly from our real cTSMotiveCurveSet (+0).
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ts/cTSMotiveCurveSet.h"

#include <cstddef>
#include <cstdint>

class cITSTreeTableEntry;

namespace ifaces {
class cITSMotives;
class cITSPerson;
} // namespace ifaces

// Minimal typed view of cITSPerson slot 17 (0x519d70, GetMotives): avoids renaming vf17_cITSPerson in
// generated ifaces/cITSPerson.h while standalone/lot_route_{person,plan}.h override vf17_cITSPerson by name.
class cITSPersonMotivesView : public padslots::PadAfter<cIGZUnknown, 14> {
public:
    virtual ifaces::cITSMotives *GetMotives() = 0; // slot 17 (+0x44, 0x519d70)
};

// cITSMotiveEffects (+0x14 face, iid 0x9bf16bf3, 10 slots, vtable 0xdd8348).
class cITSMotiveEffects : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9bf16bf3;

    virtual cITSMotiveCurveSet *AsCurveSet() = 0;                                                        // slot 3 (0x500cb0)
    virtual bool AttachPerson(ifaces::cITSPerson *person) = 0;                                           // slot 4 (0x5b0af0)
    virtual bool DetachPerson() = 0;                                                                     // slot 5 (0x5b0c50)
    virtual float GetAverageHappiness() = 0;                                                             // slot 6 (0x5b06d0)
    virtual float ScoreEntry(cITSTreeTableEntry *entry) = 0;                                             // slot 7 (0x5b07d0)
    virtual uint32_t SelectWorstMotiveMask(int32_t maxCount, const uint32_t *motiveEnabled,
                                           uint32_t excludedMask) = 0;                                   // slot 8 (0x5b08e0)
    virtual void ComputeMotiveDerivatives(ifaces::cITSMotives *out) = 0;                                 // slot 9 (0x5b0600)
};

class cTSMotiveEffects : public cTSMotiveCurveSet, public cITSMotiveEffects {
public:
    static constexpr uint32_t kPrimaryVTable = 0xdd8314;
    static constexpr uint32_t kEffectsVTable = 0xdd8348;
    static constexpr uint32_t kSize = 0x20;

    cTSMotiveEffects(); // 0x5b0490
    cTSMotiveEffects(const cTSMotiveEffects &) = delete;
    cTSMotiveEffects &operator=(const cTSMotiveEffects &) = delete;
    ~cTSMotiveEffects() override; // 0x5b04f0 (non-deleting), 0x5b0560 (slot 11 deleting)

    // cIGZUnknown (both faces; +0x14 adjustor thunks 0x5b0c31, 0x5b05f5, 0x5b0c45)
    bool QueryInterface(uint32_t iid, void **out) override; // 0x5b0c00
    uint32_t AddRef() override;                             // 0x5b05f0 -> folded 0x146a40
    uint32_t Release() override;                            // 0x5b0c40 -> 0x47eb20

    // cITSMotiveEffects (+0x14)
    cITSMotiveCurveSet *AsCurveSet() override;                                              // slot 3 (folded 0x500cb0)
    bool AttachPerson(ifaces::cITSPerson *person) override;                                 // slot 4 (0x5b0af0)
    bool DetachPerson() override;                                                           // slot 5 (0x5b0c50)
    float GetAverageHappiness() override;                                                   // slot 6 (0x5b06d0)
    float ScoreEntry(cITSTreeTableEntry *entry) override;                                   // slot 7 (0x5b07d0)
    uint32_t SelectWorstMotiveMask(int32_t maxCount, const uint32_t *motiveEnabled,
                                   uint32_t excludedMask) override;                         // slot 8 (0x5b08e0)
    void ComputeMotiveDerivatives(ifaces::cITSMotives *out) override;                       // slot 9 (0x5b0600)

    ifaces::cITSPerson *mPerson;   // +0x18 (counted)
    ifaces::cITSMotives *mMotives; // +0x1c (counted)
};

static_assert(sizeof(cTSMotiveEffects) == cTSMotiveEffects::kSize, "cTSMotiveEffects size");
static_assert(offsetof(cTSMotiveEffects, mRefCount) == 0x10, "cTSMotiveEffects::mRefCount");
static_assert(offsetof(cTSMotiveEffects, mPerson) == 0x18, "cTSMotiveEffects::mPerson");
static_assert(offsetof(cTSMotiveEffects, mMotives) == 0x1c, "cTSMotiveEffects::mMotives");

struct cTSMotiveEffectsAdapters {
    static cTSMotiveEffects *__fastcall Construct(void *memory, void *); // 0x5b0490
    static void __fastcall Destruct(cTSMotiveEffects *self, void *);     // 0x5b04f0
};
