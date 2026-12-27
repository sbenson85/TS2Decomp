#pragma once
// cEMObjectQualityEffect: the audio event modifier that filters the sound by the quality of the object that makes it. Two
// curves turn the quality (0 to 1) into the frequencies of the filters. In the game the quality is a stand-in that
// alternates between 0 and 1. Vtables 0xdad63c, +4 0xdad65c.
#include "audio/cEventModifierBase.h"
#include "game/owned.h"
#include "misc/StartupObjects.h" // the curve

#include <cstddef>
#include <cstdint>

TS2_OWNED_STATIC(uint32_t, ff6cb0); // the alternating quality (1 at first)

class cEMObjectQualityEffect : public cEventModifierBase {
public:
    static constexpr uint32_t kQualityToggle = 0xff6cb0; // RVA of ts2_rva_ff6cb0, for tests

    cEMObjectQualityEffect();                    // 0x23f285
    ~cEMObjectQualityEffect() noexcept override; // 0x23f3f0; deleting 0x23f4b3

    bool Init() override;                                              // 0x240418
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override; // 0x2410fe

    startupobj::ZeroedVector20 mLowCurve{};  // 0x14
    startupobj::ZeroedVector20 mHighCurve{}; // 0x24
};
static_assert(offsetof(cEMObjectQualityEffect, mLowCurve) == 0x14 && offsetof(cEMObjectQualityEffect, mHighCurve) == 0x24 &&
                  sizeof(cEMObjectQualityEffect) == 0x34,
              "cEMObjectQualityEffect layout");
