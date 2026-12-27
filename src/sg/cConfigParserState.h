#pragma once
// nTSSG::cConfigParserState (lane 261126n, scenegraph campaign wave 1): the parser state of the scene graph's command
// files, the 500-byte object cTSSGSystem::CreateManagers builds (src/sg/cTSSGSystemInit.cpp) and hands to its command
// file parser (the system's +0x108) as the parser's target. A command file reads
//   preloadAnim <animation resource name>       (any number of each)
//   preloadTexture <texture resource name>
//   preloadSkin <skin resource name>
//   precompositeUser <name>
// and each command appends its one word to a list here. Variables are looked up per lot first: FindVariable tries
// "Lot<lot>:<name>" before <name> (the lot is primary slot 5's to set). RVAs are 1.18.0.187.
//
// A real class since lane 261201s: a cBaseParser (its virtual bases cIGZUnknown and cIBaseParser) with four lists and a lot;
// the compiler's layout and tables are the original's:
//   +0x000 the cBaseParser part (0..0x1ac; its vbptr at +8, the vbtable 0xdbd168 {-8, 0x1dc, 0x1e4})
//   +0x1ac .. +0x1e0 the members (below)
//   +0x1e0 the cIGZUnknown face's vtordisp, +0x1e4 its vtable (0xdbd08c, 3 slots)
//   +0x1e8 the cIBaseParser face's vtordisp, +0x1ec its vtable (0xdbd09c, 51 slots), +0x1f0 its vbptr (0xdbd174 {-4, -0xc})
// The primary vtable is 0xdbd06c (7 slots: the deleting destructor, cBaseParser's four, SetLot, GetLot). The faces' slots
// are the compiler's vtordisp thunks: 11-byte `sub ecx, [ecx-4]; sub ecx, 0x34; jmp body` into cBaseParser's bodies (whose
// `this` is the face as it sits in a whole cBaseParser, 0x34 lower), and 8-byte `sub ecx, [ecx-4]; jmp body` into this
// class's overrides (QueryInterface, Initialise, Reset, FindVariable). The thunks are not hook points: the bodies, the
// constructor and destructors are hooked (src/hook/tables/cConfigParserState.cpp).
//
// The four commands Initialise registers (cCommandT<cConfigParserState>, an anonymous namespace of this class's
// translation unit, `.?AUcPreloadAnimCommand@?A0xf25d6900@@` and so on; here in nTSSG) are real classes on the command
// base; the game's own are never made, so their slots are trapped.
#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/cBaseParser.h"
#include "rz/cRZCmdLine.h" // cRZStringVector

#include <cstddef>
#include <cstdint>

// The compiler's constructor and destructor under C names (the hooks of 0x3a1ae0 and 0x3a1c00; sg/cConfigParserState.cpp).
extern "C" const uint8_t AN_cConfigParserState_Constructor, AN_cConfigParserState_Destructor;

namespace nTSSG {

class cConfigParserState : public nGZCommandParser::cBaseParser {
public:
    static constexpr uint32_t kSize = 0x1f4;
    static constexpr uint32_t kVTable = 0xdbd06c;        // primary (7 slots; slot 0 the deleting destructor)
    static constexpr uint32_t kUnknownVTable = 0xdbd08c; // the cIGZUnknown face
    static constexpr uint32_t kParserVTable = 0xdbd09c;  // the cIBaseParser face
    static constexpr uint32_t kVbTable = 0xdbd168;       // {-8, 0x1dc, 0x1e4}
    static constexpr uint32_t kFace2VbTable = 0xdbd174;  // {-4, -0xc}
    // The interface id QueryInterface answers with the object itself.
    static constexpr uint32_t kIID = 0x0b3d539a;

    // 0x3a1ae0 (ret 4, the most-derived flag): cBaseParser's constructor, the four lists empty and the lot 0. (The
    // original also stores the virtual bases' own vtables when most derived, which the stores after cBaseParser's
    // constructor overwrite before anything reads them; ours does not.)
    cConfigParserState();
    // 0x3a1c00 (0x3a1c80 the deleting form, primary slot 0, 0x1f4 bytes): the lists freed in reverse, then cBaseParser's.
    ~cConfigParserState() override;

    // ---- The primary vtable, after cBaseParser's five slots. ----
    virtual void SetLot(int32_t lot);  // 5, 0x3a2440: the lot whose variables FindVariable prefers
    virtual int32_t GetLot() const;    // 6, 0x3a1d90

    // ---- cIGZUnknown (+0x1e4). ----
    // 0x3a23c2 (the thunk; the body 0x3a23d0): kIID gives the object itself (AddRef through the cIGZUnknown face); other
    // ids cBaseParser's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // ---- cIBaseParser (+0x1ec). ----
    bool Initialise(uint8_t caseSensitive) override; // 0, 0x3a2110: the parser's (result ignored), versions 1..1, the commands
    void Reset() override;                           // 9, 0x3a1cc0: the parser's, then the four lists emptied (capacity kept)
    // 27, 0x3a24f0: the value of "Lot<lot>:<name>", else the parser's value of `name` (null when neither is defined).
    const char *FindVariable(const char *name) override;

    cRZStringVector mPreloadAnims{};      // +0x1ac preloadAnim's words
    cRZStringVector mPreloadTextures{};   // +0x1b8 preloadTexture's
    cRZStringVector mPreloadSkins{};      // +0x1c4 preloadSkin's
    cRZStringVector mPrecompositeUsers{}; // +0x1d0 precompositeUser's
    int32_t mLot = 0;                     // +0x1dc
};
static_assert(offsetof(cConfigParserState, mPreloadAnims) == 0x1ac && offsetof(cConfigParserState, mPreloadTextures) == 0x1b8 &&
                  offsetof(cConfigParserState, mPreloadSkins) == 0x1c4 &&
                  offsetof(cConfigParserState, mPrecompositeUsers) == 0x1d0 && offsetof(cConfigParserState, mLot) == 0x1dc &&
                  sizeof(cConfigParserState) == cConfigParserState::kSize,
              "cConfigParserState layout");

// ---- the commands (cCommandT, 16 bytes; the state at +0xc is the parser state above) ------------------------------------
// Each takes exactly one word (the arguments' slot 11 throws otherwise) and appends it to its list. Real classes on the
// parser's command base: Initialise builds them with `new`.

// `preloadAnim <name>`.
class cPreloadAnimCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    cConfigParserState *State() const { return static_cast<cConfigParserState *>(mState); }
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0x3a1e90
    const char *GetName() override;                             // slot 5, 0x3a22c0: "preloadAnim"
};

// `preloadTexture <name>`.
class cPreloadTextureCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    cConfigParserState *State() const { return static_cast<cConfigParserState *>(mState); }
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0x3a2030
    const char *GetName() override;                             // slot 5, 0x3a22e0: "preloadTexture"
};

// `preloadSkin <name>`.
class cPreloadSkinCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    cConfigParserState *State() const { return static_cast<cConfigParserState *>(mState); }
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0x3a1f60
    const char *GetName() override;                             // slot 5, 0x3a22d0: "preloadSkin"
};

// `precompositeUser <name>` (the game's class is cPreCompositeSkinsForUserCommand).
class cPreCompositeSkinsForUserCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    cConfigParserState *State() const { return static_cast<cConfigParserState *>(mState); }
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0x3a1dc0
    const char *GetName() override;                             // slot 5, 0x3a22b0: "precompositeUser"
};

} // namespace nTSSG
