#pragma once
// The body part system's two cheats, registered by cTSCASBodyPartSystem::Init: nTSCASCore::cBlendLimitCheat and
// nTSCASCore::cPurgeFaceSystemMemoryCheat (0x10 bytes each). Both reach the system through its service.
#include "ts/TSCheatCommon.h"

namespace nTSCASCore {

// `faceBlendLimits` [-on | -off]: whether slot 63 keeps a face's regions within the offset limits.
class cBlendLimitCheat : public cStatelessCheat {
public:
    static constexpr uint32_t kVTable = 0xeba440;

    // slots 3 (0x369510: the state as given) and 9 (0x247a60) are cStatelessCheat's
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0xceaba0
    const char *GetName() override;                             // slot 5: 0xcf43b0
    const char *GetHelp(uint32_t index) override;               // slot 6: 0xceab80
};
static_assert(sizeof(cBlendLimitCheat) == 0x10, "cBlendLimitCheat size");

// `purgeFaceSystemMemory`: everything the system read or built is dropped, to be read again.
class cPurgeFaceSystemMemoryCheat : public cStatelessCheat {
public:
    static constexpr uint32_t kVTable = 0xeba3b4;

    // slots 3 (0x369510: the state as given) and 9 (0x247a60) are cStatelessCheat's
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0xceac00
    const char *GetName() override;                             // slot 5: 0xcf43c0
    const char *GetHelp(uint32_t index) override;               // slot 6: 0xceab90
};
static_assert(sizeof(cPurgeFaceSystemMemoryCheat) == 0x10, "cPurgeFaceSystemMemoryCheat size");

} // namespace nTSCASCore
