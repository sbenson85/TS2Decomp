#pragma once
// The audio director's two cheat commands (comdir::AudioDirector registers them with the cheat system when the audio
// services start). Both keep cCheatCommand's fields and slots; only slots 4 (Execute), 5 (GetName) and 10
// (GetDescription) are theirs. RVAs are 1.18.0.187; docs/subsystems/audio.md.
#include "ts/cCheatCommand.h"

// `aev <event name> [object id]` (0xc bytes, vtable 0xda7e10): posts a play event, as an animation's sound key does, for
// an object: the one with the id, or the selected Sim. Without an object it is played where the listener is.
class cTSAudioEventCheat : public cCheatCommand {
public:
    static constexpr uint32_t kVTable = 0xda7e10; // the game's

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x20fb2d
    const char *GetName() override;                             // slot 5: 0x20fead
    const char *GetDescription() override;                      // slot 10: 0x20fb21
};
static_assert(sizeof(cTSAudioEventCheat) == 0xc);

// `eh <arguments>` (0xc bytes, vtable 0xda7ddc): hands its arguments to the audio event handler (cTSAudioEventHandler),
// which has the subcommands.
class cTSAudioEventHandlerCheat : public cCheatCommand {
public:
    static constexpr uint32_t kVTable = 0xda7ddc; // the game's

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x20fe27
    const char *GetName() override;                             // slot 5: 0x20feb3
    const char *GetDescription() override;                      // slot 10: 0x20fb27
};
static_assert(sizeof(cTSAudioEventHandlerCheat) == 0xc);
