#pragma once
#include "game/owned.h"
#include "ts/cCheatCommand.h"

#include <cstdint>

// Flag toggled by the FBA cheat (true when option 2 is selected; only referenced in cFBACheat::Execute 0x515090).
TS2_OWNED_STATIC(uint8_t, 1014414);

// `FBA` (0xc bytes, vtable 0xdcf828, 12 slots): switches Find Best Action between original (1) and experimental (2).
// Created only by cTSSimulator::Init (0x480d30 -> Create 0x518dd0).
class cFBACheat : public cCheatCommand {
public:
    static constexpr uint32_t kSize = 0xc;
    static constexpr uint32_t kVTable = 0xdcf828;

    cFBACheat() = default;
    ~cFBACheat() override = default; // slot 9: 0x3a0650 (shared_vf_3a0650, cross-family, never hooked)

    static cFBACheat *__cdecl Create(); // 0x518dd0
    static uint8_t &UseExperimental();  // ts2_rva_1014414

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x515090
    const char *GetName() override;                             // slot 5: 0x51c520
    const char *GetDescription() override;                      // slot 10: 0x514fb0
};

static_assert(sizeof(cFBACheat) == cFBACheat::kSize);
