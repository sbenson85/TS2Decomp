#pragma once
// The lighting script's parser (lanes 261110v, 261110y; scenegraph LG3g, LG7f): cTSLightingParserState, the cBaseParser the
// lighting commands (gz/LightingCommands.h) run on, and nTSSG::cLightingParserState, the lighting manager's (its +0x2c, made
// by cLightingManager::Init). RVAs are 1.18.0.187.
//
// Real classes since lane 261202a, shaped as cConfigParserState (src/sg/cConfigParserState.h): cBaseParser parts whose two
// virtual faces the compiler puts after the most derived class's members, each after its vtordisp word; the layouts and
// tables are the original's.
//   cTSLightingParserState alone: the cBaseParser part 0..0x1ac (its vbptr at +8, the vbtable 0xe842f8 {-8, 0x400, 0x408}),
//     the members 0x1ac..0x404, the cIGZUnknown face's vtordisp at +0x404 and vtable at +0x408 (0xe8421c), the cIBaseParser
//     face's vtordisp at +0x40c, vtable at +0x410 (0xe8422c) and vbptr at +0x414 (0xe84304 {-4, -0xc}); 0x418 bytes.
//   nTSSG::cLightingParserState: that part's 0..0x404, its own members 0x404..0x428, then the faces at +0x42c / +0x434
//     (vtordisps at +0x428 / +0x430, the vbptr at +0x438; the vbtable 0xdb6058 {-8, 0x424, 0x42c}); 0x43c bytes.
// The primary vtables (0xe84200, 0xdb5f60) are cBaseParser's five slots and FindState. The faces' slots in the game are the
// compiler's vtordisp thunks: `sub ecx, [ecx-4]; sub ecx, 0x258; jmp body` (0x27c in the derived class) into cBaseParser's
// bodies, `sub ecx, [ecx-4]; jmp body` into the class's own overrides, and in the derived class `sub ecx, [ecx-4]; sub ecx,
// 0x24; jmp body` into cTSLightingParserState's (its QueryInterface and ResetBlocks). The thunks are not hook points: the
// constructor and destructor of cTSLightingParserState are hooked (src/hook/tables/cLightingManager.cpp,
// src/hook/tables/cLightingParserState.cpp) and the derived class's constructor is inline in cLightingManager::Init (ours),
// so every live parser carries our tables; the image's bodies are trapped.
//
// The commands (gz/LightingCommands.h, sg/LightAttributeCommands.h, and timeOfDay below) are real classes on gzcmd's bases that
// Initialise builds with `new`; the manager still holds the parser as bytes (cLightingManager::mParserState).
#include "gz/LightingCommands.h" // LightingState
#include "gz/cBaseParser.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "sg/cLightingManager.h" // cLightSettingsBlock

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nTSSG {
class cILightSettings;
}

// The compiler's constructor and destructor of cTSLightingParserState under C names (the hooks of 0xb3ce70 and 0xb3d3e0;
// a member pointer of a class with virtual bases carries no plain address).
extern "C" const uint8_t AN_cTSLightingParserState_Constructor, AN_cTSLightingParserState_Destructor;

// One `timeOfDay name time [value]` entry of the lighting script (0x20 bytes): the two numbers, then the name.
struct LightingTimeOfDay {
    float mTime;       // +0
    float mValue;      // +4 0 when the command has no third word
    std::string mName; // +8
};
static_assert(sizeof(LightingTimeOfDay) == 0x20 && offsetof(LightingTimeOfDay, mName) == 8, "LightingTimeOfDay layout");

// A room settings block as the parser's vector holds it (0x50 bytes): the block's defaults (0xb3d240), its copy (0xb3d190)
// and its destructor (0x2cbbb0).
struct LightingSettingsEntry {
    nTSSG::cLightSettingsBlock mBlock;
    LightingSettingsEntry() = default;
    // 0xb3d190: the twelve config words, then the text copied (its characters, a count of 0).
    LightingSettingsEntry(const LightingSettingsEntry &other)
        : mBlock(other.mBlock)
    {
    }
    LightingSettingsEntry &operator=(const LightingSettingsEntry &) = delete;
    // 0xb3d190 on raw memory (__thiscall, ret 4, returns this): the copy constructor; the hook's entry point.
    LightingSettingsEntry *CopyConstruct(const LightingSettingsEntry &other);
};
static_assert(sizeof(LightingSettingsEntry) == 0x50, "LightingSettingsEntry layout");

class cTSLightingParserState : public nGZCommandParser::cBaseParser {
public:
    static constexpr uint32_t kSize = 0x418;
    static constexpr uint32_t kVTable = 0xe84200;            // primary (6 slots; 0 the deleting destructor 0xb3d860)
    static constexpr uint32_t kUnknownVTable = 0xe8421c;     // the cIGZUnknown face (3 slots)
    static constexpr uint32_t kParserVTable = 0xe8422c;      // the cIBaseParser face (51 slots)
    static constexpr uint32_t kVbTable = 0xe842f8;           // {-8, 0x400, 0x408} for the whole object
    static constexpr uint32_t kParserFaceVbTable = 0xe84304; // cIBaseParser's own {-4, -0xc}
    // The interface id QueryInterface answers with the object itself.
    static constexpr uint32_t kIID = 0xab7cc174;

    // 0xb3ce70 (ret 4: the most-derived flag): cBaseParser's constructor, then the members (the states, the current state,
    // the room settings, an empty text, the times). (The original also stores the virtual bases' own vtables when most
    // derived, which the stores after cBaseParser's constructor overwrite before anything reads them; ours does not.)
    cTSLightingParserState();
    // 0xb3d3e0 (0xb3d860 the deleting form, primary slot 0, 0x418 bytes): the members in reverse, then cBaseParser's.
    ~cTSLightingParserState() override;

    // 0xb3eda0, primary slot 5 (ret 0xc): the first state named `name` (same length, same bytes): copied to *out (its
    // assignment, 0xb3d510), its index to *index; true. False (nothing written) when there is none.
    virtual bool FindState(const char *name, LightingState *out, uint32_t *index);

    // ---- cIGZUnknown (+0x408 when whole). ----
    // 0, 0xb3f640: kIID gives the object itself (counted); other ids cBaseParser's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // ---- cIBaseParser (+0x410 when whole). ----
    bool Initialise(uint8_t caseSensitive) override; // 0, 0xb3eea0: the parser's (result ignored), versions 4..10, the
                                                     // lightingState and timeOfDay commands registered; true
    bool Shutdown() override;                        // 1, 0xb3f720: the parser's
    // 9, 0xb3d8a0: the parser's, then the states, room settings and times emptied; one room settings block of the
    // defaults appended.
    void Reset() override;
    void ResetBlocks() override; // 10, 0xb3f140: the parser's

    std::vector<LightingState> mStates;               // +0x1ac the named states (FindState)
    LightingState mCurrent;                           // +0x1b8 the state the open lightingState block fills
    std::vector<LightingSettingsEntry> mRoomSettings; // +0x3cc (Reset leaves one block of the defaults)
    // UNKNOWN: +0x3d8: constructed by 0xb3ce70 and destroyed by 0xb3d3e0; no reader known.
    cRZString mUnidentified3d8;                                   // +0x3d8 empty (only built and destroyed here)
    std::vector<LightingTimeOfDay> mTimesOfDay;       // +0x3f8 the timeOfDay commands' entries
};
static_assert(offsetof(cTSLightingParserState, mStates) == 0x1ac && offsetof(cTSLightingParserState, mCurrent) == 0x1b8 &&
                  offsetof(cTSLightingParserState, mRoomSettings) == 0x3cc && offsetof(cTSLightingParserState, mUnidentified3d8) == 0x3d8 &&
                  offsetof(cTSLightingParserState, mTimesOfDay) == 0x3f8 &&
                  sizeof(cTSLightingParserState) == cTSLightingParserState::kSize,
              "cTSLightingParserState layout");

namespace nTSSG {

// `timeOfDay name time [value]` (vtable 0xe849c8, cBlockCommandT, 0x44 bytes; registered by cTSLightingParserState's
// Initialise): appends {time, value (0 without a third word), name} to the parser's times (the parser face's slot 31
// evaluates the numbers). Slots other than 4..6 are cBlockCommand's.
class cTimeOfDayCommand : public gzcmd::cBlockCommandT {
public:
    static constexpr uint32_t kVTable = 0xe849c8;
    cTSLightingParserState *State() const { return static_cast<cTSLightingParserState *>(mState); }
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0xb3ea80
    const char *GetName() override;                             // slot 5, 0xb3f080: "timeOfDay"
    const char *GetHelp(uint32_t index) override;               // slot 6, 0xb3da50: one text, whatever the index
    // Slot 3 (0x2c3c40) and the deleting destructor, slot 12 (0x2c2160), are gzcmd::cBlockCommandT's; slot 7 (0x144910) is
    // cBlockCommand's (0x147480).
};

// The lighting manager's parser (0x43c bytes). Its constructor is inline in cLightingManager::Init (no RVA of its own).
class cLightingParserState : public cTSLightingParserState {
public:
    static constexpr uint32_t kSize = 0x43c;
    static constexpr uint32_t kVTable = 0xdb5f60;        // primary (6 slots; 0 the deleting destructor 0x2cbc70)
    static constexpr uint32_t kUnknownVTable = 0xdb5f7c; // the cIGZUnknown face
    static constexpr uint32_t kParserVTable = 0xdb5f8c;  // the cIBaseParser face
    static constexpr uint32_t kVbTable = 0xdb6058;       // {-8, 0x424, 0x42c}
    static constexpr uint32_t kParserFaceVbTable = 0xdb6064;

    // As Init has it inline: the base's constructor, no light settings, an empty text.
    cLightingParserState();
    // 0x2cbc70 (primary slot 0, the deleting form): the text, the light settings released, the base's destructor.
    ~cLightingParserState() noexcept override; // noexcept as the base's (cRZAutoRefCount's is noexcept(false))

    // ---- cIBaseParser (+0x434). ----
    // 0, 0x2da270: the base's (false: false); a new cLightSettings held (counted), its Init; the lightAttribOverride and
    // lightAttributes commands registered; true.
    bool Initialise(uint8_t caseSensitive) override;
    bool Shutdown() override; // 1, 0x2e30e0: the light settings' Shutdown and the reference dropped; the parser's
    // 8, 0x2e02e0: the parser's, then RunAppLightingOption on the parser face.
    void RestartViaReset() override;

    // 0xb41a80 (__cdecl, the parser face): when the app option 0x2bcfce83 (GetAppOptionText) has text, runs it through
    // the parser's RunExpandedText (slot 19) under the name "USER_DATA". Not inlined into RestartViaReset: tests stand in for it there.
    __declspec(noinline) static void __cdecl RunAppLightingOption(nGZCommandParser::cIBaseParser *parser);
    void Reset() override; // 9, 0x2d2810: the base's, then the light settings' Clear

    cRZAutoRefCount<cILightSettings> mSettings; // +0x404 (cLightingManager slot 25 reads it)
    cRZString mText;                            // +0x408
};
static_assert(offsetof(cLightingParserState, mSettings) == 0x404 && offsetof(cLightingParserState, mText) == 0x408 &&
                  sizeof(cLightingParserState) == cLightingParserState::kSize,
              "nTSSG::cLightingParserState layout");

} // namespace nTSSG
