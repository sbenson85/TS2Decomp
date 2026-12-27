#pragma once
#include "ts/cCheatCommand.h"

// `autoPatch -on|-off` (0xc bytes, vtable 0xda5068, 12 slots): whether the game asks the web site for patches; kept in
// the settings. Added to the cheat console by cTSWebService::Init. RVAs are 1.18.0.187.
class cCheckForPatchCheat : public cCheatCommand {
public:
    static constexpr uint32_t kVTable = 0xda5068; // the game's

    cCheckForPatchCheat() = default;
    ~cCheckForPatchCheat() override = default; // slot 9: 0x1d0a33 (cCheatCommand's)

    static void __cdecl Register(); // 0x1d0b7c

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x1d0a61
    const char *GetName() override;                             // slot 5: 0x1d0b2d
    const char *GetDescription() override;                      // slot 10: 0x1d0a5b
};
static_assert(sizeof(cCheckForPatchCheat) == 0xc);

struct cCheckForPatchCheatAdapters {
    static void __fastcall Execute(cCheckForPatchCheat *self, void *, nGZCommandParser::cIArguments *args);
    static const char *__fastcall GetName(cCheckForPatchCheat *self);
    static const char *__fastcall GetDescription(cCheckForPatchCheat *self);
};
