#pragma once
// The commands of the effects script that work on the parser itself (ts/cTSEffectsParser.h): the numbers of the textures,
// models, sounds and brushes that descriptions name, the messages that start an effect, the blocks `effectGroup`,
// `resource`, `timeline` and `effect`, and what an effect is made of besides the described kinds (gz/EffectCommands.h,
// gz/ParticleCommands.h): another effect, a sound, a brush, and the groups `select`, `particleSequence` and `states`.
// RVAs are 1.18.0.187.
//
// Real classes on gzcmd's command bases, with the game's names. In the game they are in anonymous namespaces
// (`.?AUcTextureIDCommand@?A0x48cce148@@`; the sound's and the brush's have one each); here they are in the global one.
// cTSEffectsParser::Initialise makes them all through the functions below, so none of their objects carries the game's tables.
#include "gz/EffectCommands.h"
#include "ts/cTSEffectsCollection.h"

#include <cstddef>
#include <cstdint>

// The 14 commands outside the described blocks, registered in the original's order (the first part of 0xbcf820).
void RegisterEffectsParserCommands(nGZCommandParser::cIBaseParser *parser);
// The group commands of an effect that are in files of their own in the game (cdecl).
void __cdecl RegisterSoundGroupCommand(nGZCommandParser::cIBlockCommand *block); // 0xbf2650: soundEffect
void __cdecl RegisterBrushGroupCommand(nGZCommandParser::cIBlockCommand *block); // 0xbf8a50: brushEffect

// EffectEntry::mFlags, from the switches of `effect`.
namespace EffectFlags {
enum : uint32_t {
    kViewRelative = 0x1,
    kCameraFacing = 0x2, // -cameraFacing sets kViewRelative and kIgnoreOrientation too
    kCameraAttached = 0x4,
    kNoAutoStop = 0x8,
    kHardStop = 0x10,
    kRigid = 0x20,
    kIgnoreParams = 0x40, // -ignoreParams, -noPropagate
    kApplyCursor = 0x80,
    kIgnoreScale = 0x100,
    kIgnoreOrientation = 0x200,
    kOrientZPole = 0x400,
    kGameTime = 0x800,
    kRealTime = 0x1000,
    kDetach = 0x2000,
    kNotify = 0x4000,          // mParams[1] and [2]: the message
    kClampScreenSize = 0x8000, // the distance range
    kNoSmoothClamp = 0x10000,
};
} // namespace EffectFlags

// ==== the lookups and messages ==============================================================================================

// A command on the parser: its class, the game's vtable and the game's slot 4.
#define PARSER_COMMAND(cls, vtable)                                                                                    \
    class cls : public cTSEffectsGroupCommand {                                                                        \
    public:                                                                                                            \
        static constexpr uint32_t kVTable = vtable;                                                                    \
        using cTSEffectsGroupCommand::cTSEffectsGroupCommand;                                                          \
        void Execute(nGZCommandParser::cIArguments *args) override;                                                    \
    }
// The other slots are the bases': SetContext (folded 0x24c810), the destructor (folded 0xbcd710).

PARSER_COMMAND(cTextureIDCommand, 0xe8dcc8);             // 0xbcf630: textureID name number
PARSER_COMMAND(cModelIDCommand, 0xe8dcf4);               // 0xbcef80: modelID name number
PARSER_COMMAND(cSoundIDCommand, 0xe8dd20);               // 0xbcf080: soundID name hexNumber
PARSER_COMMAND(cBrushIDCommand, 0xe8dd4c);               // 0xbcddc0: brushID name number
PARSER_COMMAND(cEffectIDCommand, 0xe8dd78);              // 0xbce010: effectID first second effect
PARSER_COMMAND(cEffectGroupIDInstanceCommand, 0xe8dda4); // 0xbcdf00: instance number effect (in an effectGroup)
PARSER_COMMAND(cMessageTriggerCommand, 0xe8e1d4);        // 0xbcee90: messageTrigger message effect
PARSER_COMMAND(cEffectRemapCommand, 0xe8e200);           // 0xbce130: setPriority effect priority [newName]
PARSER_COMMAND(cLoadResourceCommand, 0xe8dee4);          // 0xbced80: loadResource instance
// 0xbcf180: testEffect effect [(x, y, z)] -sourceScale -scale -trans -speed -target -hard
PARSER_COMMAND(cTestEffectCommand, 0xe8e194);

// ==== the blocks ============================================================================================================

// cTSEffectsBlockCommandT<cTSEffectsParser>: a block on the parser itself, which is also what its commands work on.
class cTSEffectsParserBlockCommand : public gzcmd::cBlockCommandT {
public:
    explicit cTSEffectsParserBlockCommand(const char *commandName) : mCommandName(commandName) {}

    const char *GetName() override { return mCommandName; } // 5: folded 0x1674d0
    bool ChecksSwitches() override { return true; }         // 7: folded 0x144910
    // Where a block has none of its own, 3 is the base's SetContext (folded 0x2c3c40) and 12 the destructor (folded 0xb43b50;
    // the timeline's, a larger object, folded 0xb3d840).

    const char *mCommandName; // +0x44

protected:
    cTSEffectsParser *Parser() const;
};
static_assert(offsetof(cTSEffectsParserBlockCommand, mCommandName) == 0x44 && sizeof(cTSEffectsParserBlockCommand) == 0x48);

// `effectGroup number` (vtable 0xe8ddd0): the effects that the `instance` commands inside give for its messages.
class cEffectGroupIDCommand : public cTSEffectsParserBlockCommand {
public:
    static constexpr uint32_t kVTable = 0xe8ddd0;
    cEffectGroupIDCommand() : cTSEffectsParserBlockCommand("effectGroup") {}
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xbd0570
    void Execute(nGZCommandParser::cIArguments *args) override;                    // 4, 0xbcdec0
};

// `resource instance [group] name` (vtable 0xe8de08): what the block describes goes to a new effects resource, saved at its end.
class cEffectsResourceCommand : public cTSEffectsParserBlockCommand {
public:
    static constexpr uint32_t kVTable = 0xe8de08;
    cEffectsResourceCommand() : cTSEffectsParserBlockCommand("resource") {}
    void Execute(nGZCommandParser::cIArguments *args) override; // 4, 0xbce380
    void EndBlock() override;                                   // 9, 0xbd0080
    // 12, 0xbcd780: the destructor, which releases the collection

    fx::CountedRef<cITSEffectsCollection> mOuterDescriptions; // +0x48 the parser's collection outside the block
};
static_assert(sizeof(cEffectsResourceCommand) == 0x4c);

// `timeline kind` (vtable 0xe8df34): the effects inside run in real time or in game time.
class cTimelineCommand : public cTSEffectsParserBlockCommand {
public:
    static constexpr uint32_t kVTable = 0xe8df34;
    cTimelineCommand() : cTSEffectsParserBlockCommand("timeline") {}
    void Execute(nGZCommandParser::cIArguments *args) override; // 4, 0xbcf730
    void EndBlock() override;                                   // 9, 0xbd0530

    // The parser's flags outside the block (Execute sets them).
    uint8_t mOuterRealTime; // +0x48
    uint8_t mOuterGameTime; // +0x49
};
static_assert(sizeof(cTimelineCommand) == 0x4c);

// `effect name -priority ...` (vtable 0xe8e05c)
class cGroupEffectCommand : public cTSEffectsParserBlockCommand {
public:
    static constexpr uint32_t kVTable = 0xe8e05c;
    cGroupEffectCommand() : cTSEffectsParserBlockCommand("effect") {}
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xbd0630
    void Execute(nGZCommandParser::cIArguments *args) override;                    // 4, 0xbce550
    void EndBlock() override;                                                      // 9, 0xbd01d0

private:
    void TakeFlags(nGZCommandParser::cIArguments *args);
};

// ==== inside an effect ======================================================================================================

PARSER_COMMAND(cGroupGroupCommand, 0xe8df6c); // 0xbceb50: visualEffect effect
PARSER_COMMAND(cGroupSoundCommand, 0xe90188); // 0xbf21a0: soundEffect -name -locationUpdateRate -length -volume -virtualize
// 0xbf8650: brushEffect -name -rate -apply -length -zoom -strength -width -level
PARSER_COMMAND(cGroupBrushCommand, 0xe90cf0);

#undef PARSER_COMMAND

// `select` (vtable 0xe8dfb4): one of the components inside is played, chosen by their weights (-prob).
class cGroupSelectCommand : public cTSEffectsParserBlockCommand {
public:
    static constexpr uint32_t kVTable = 0xe8dfb4;
    cGroupSelectCommand() : cTSEffectsParserBlockCommand("select") {}
    void Execute(nGZCommandParser::cIArguments *args) override; // 4, 0xbcece0
    void EndBlock() override;                                   // 9, 0xbd0400: the weights not given shared out
};

// `particleSequence` (vtable 0xe8dfec): each component inside follows the one before it.
class cGroupParticleSequenceCommand : public cTSEffectsParserBlockCommand {
public:
    static constexpr uint32_t kVTable = 0xe8dfec;
    cGroupParticleSequenceCommand() : cTSEffectsParserBlockCommand("particleSequence") {}
    void Execute(nGZCommandParser::cIArguments *args) override; // 4, 0xbcecb0
    void EndBlock() override;                                   // 9, 0xbd03f0
};

// `states` (vtable 0xe8e024)
class cGroupStatesCommand : public cTSEffectsParserBlockCommand {
public:
    static constexpr uint32_t kVTable = 0xe8e024;
    cGroupStatesCommand() : cTSEffectsParserBlockCommand("states") {}
    void Execute(nGZCommandParser::cIArguments *args) override; // 4, 0xbced50
    void EndBlock() override;                                   // 9, 0xbd0520
};
