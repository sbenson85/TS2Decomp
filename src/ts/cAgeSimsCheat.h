#pragma once
#include "ts/cCheatCommand.h"

#include <cstdint>

// `AgeSimsCheat <on|off>` (0xc bytes, vtable 0xdcf8e0, 12 slots): toggles the `bAgeSimsCheat` setting on the
// settings property-set service. Created only by cTSSimulator::Init (0x480d30 -> Create 0x517b60).
class cAgeSimsCheat : public cCheatCommand {
public:
    static constexpr uint32_t kSize = 0xc;
    static constexpr uint32_t kVTable = 0xdcf8e0;

    cAgeSimsCheat() = default;
    ~cAgeSimsCheat() override = default; // slot 9: 0x3a0650 (shared_vf_3a0650, cross-family, never hooked)

    static cAgeSimsCheat *__cdecl Create(); // 0x517b60

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x514fc0
    const char *GetName() override;                             // slot 5: 0x51c510
    const char *GetDescription() override;                      // slot 10: 0x514fa0
};

static_assert(sizeof(cAgeSimsCheat) == cAgeSimsCheat::kSize);
