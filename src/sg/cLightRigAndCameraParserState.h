#pragma once
// nTSSG::cLightRigAndCameraParserState (lane 261109d, scenegraph row LG7g): the light rig file's parser state, which the
// light rig manager makes in Init (0x2c2d30) and hands to its file parser (cLightRigManager.h), with the five commands it
// registers (an anonymous namespace of the manager's translation unit, `.?AUcLightRigCommand@?A0x5a038c03@@` and so on;
// here in nTSSG). A rig file reads
//   lightrig <name>
//     resource <resource name>
//     root <tag of the rig's node in that resource>
//     anim <key> <animation resource name>      (any number)
//     autoRig [<auto-rig name>]
//   end
// and the block's end makes or finds the manager's record for <name> and fills it (AddRig, 0x2c21a0). RVAs are 1.18.0.187.
//
// A real class since lane 261202a, shaped as cConfigParserState (src/sg/cConfigParserState.h): a cBaseParser whose two
// virtual faces the compiler puts after the members; its layout and tables are the original's.
//   +0x000 the cBaseParser part (0..0x1ac; its vbptr at +8, the vbtable 0xdb5974 {-8, 0x230, 0x238})
//   +0x1ac .. +0x234 the members (below)
//   +0x234 the cIGZUnknown face's vtordisp, +0x238 its vtable (0xdb5898, 3 slots)
//   +0x23c the cIBaseParser face's vtordisp, +0x240 its vtable (0xdb58a8, 51 slots), +0x244 its vbptr (0xdb5980 {-4, -0xc})
// The primary vtable is 0xdb5880 (cBaseParser's five slots; slot 0 the deleting destructor). The faces' slots are the
// compiler's vtordisp thunks: 14-byte `sub ecx, [ecx-4]; sub ecx, 0x88; jmp body` into cBaseParser's bodies (0x88 the
// distance between this class's faces and where cBaseParser alone has them), 8-byte `sub ecx, [ecx-4]; jmp body` into this
// class's overrides (Initialise, ResetBlocks). The thunks are not hook points: the constructor and destructor are hooked
// (src/hook/tables/cLightRigAndCameraParserState.cpp), so every state carries our tables; the manager's Init makes ours.
//
// The commands are real classes on gzcmd's command bases (gz/CommandBase.h), built with `new` by Initialise; no live
// command carries the image's tables, so the originals of their slots are trapped (db/status), not hooked.
#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/cBaseParser.h"
#include "sg/cLightRigManager.h" // AnimationMap

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace nGZCommandParser {
class cIArguments;
} // namespace nGZCommandParser

// The compiler's constructor and destructor, and AddRig, under C names (the hooks of 0x2c1800, 0x2c1cb0 and 0x2c21a0;
// sg/cLightRigAndCameraParserState.cpp).
extern "C" const uint8_t AN_cLightRigAndCameraParserState_Constructor, AN_cLightRigAndCameraParserState_Destructor,
    AN_cLightRigAndCameraParserState_AddRig;

namespace nTSSG {

class cLightRigManager;

class cLightRigAndCameraParserState : public nGZCommandParser::cBaseParser {
public:
    static constexpr uint32_t kSize = 0x248;
    static constexpr uint32_t kVTable = 0xdb5880;        // primary (slot 0 the deleting destructor)
    static constexpr uint32_t kUnknownVTable = 0xdb5898; // the cIGZUnknown face
    static constexpr uint32_t kParserVTable = 0xdb58a8;  // the cIBaseParser face
    static constexpr uint32_t kVbTable = 0xdb5974;       // {-8, 0x230, 0x238}
    static constexpr uint32_t kFace2VbTable = 0xdb5980;  // {-4, -0xc}

    // 0x2c1800 (ret 8: the manager and the most-derived flag): cBaseParser's constructor, the manager, the five strings
    // empty, the animations map (its head node allocated). (The original also stores the virtual bases' own vtables when
    // most derived, which the stores after cBaseParser's constructor overwrite before anything reads them; ours does not.)
    explicit cLightRigAndCameraParserState(cLightRigManager *manager);
    // 0x2c1cb0 (0x2c2130 the deleting form, primary slot 0, 0x248 bytes): the members in reverse, then cBaseParser's.
    ~cLightRigAndCameraParserState() override;

    // ---- cIBaseParser (+0x240). ----
    bool Initialise(uint8_t caseSensitive) override; // 0, 0x2c2b60: the parser's (result ignored), versions 1..1, the commands
    // 10, 0x2c3ba0: the parser's, then the rig being read emptied (name, resource, tag, animations, auto-rig flag and name).
    void ResetBlocks() override;

    // 0x2c21a0 (__thiscall, returns true): the manager's record for mRigName (made when new) given what the block read;
    // the record's loaded and root-missing flags cleared. Called only by cLightRigCommand's end (slot 9).
    bool AddRig();

    cLightRigManager *mManager;  // +0x1ac
    std::string mRigName;        // +0x1b0 the open block's rig (empty outside a block)
    std::string mResourceName;   // +0x1c8
    std::string mRootTag;        // +0x1e0
    std::string mText1f8;        // +0x1f8 only constructed and destroyed
    std::string mAutoRigName;    // +0x210
    bool mAutoRig;               // +0x228 (the constructor never writes it)
    AnimationMap mAnimations;    // +0x22c key -> animation resource name (case-insensitive)
};
static_assert(sizeof(AnimationMap) == 8 && sizeof(std::string) == 24,
              "the toolchain's containers do not have the game's layout");
static_assert(offsetof(cLightRigAndCameraParserState, mManager) == 0x1ac &&
                  offsetof(cLightRigAndCameraParserState, mRigName) == 0x1b0 &&
                  offsetof(cLightRigAndCameraParserState, mResourceName) == 0x1c8 &&
                  offsetof(cLightRigAndCameraParserState, mRootTag) == 0x1e0 &&
                  offsetof(cLightRigAndCameraParserState, mText1f8) == 0x1f8 &&
                  offsetof(cLightRigAndCameraParserState, mAutoRigName) == 0x210 &&
                  offsetof(cLightRigAndCameraParserState, mAutoRig) == 0x228 &&
                  offsetof(cLightRigAndCameraParserState, mAnimations) == 0x22c &&
                  sizeof(cLightRigAndCameraParserState) == cLightRigAndCameraParserState::kSize,
              "cLightRigAndCameraParserState layout");

// ---- the commands (the state at +0x40 / +0xc is the parser state above) -------------------------------------------------
// The texts: "Wrong number of arguments" (0xdb59cc) for a count other than the command's, "No lightrig name" (0xdb5a54) for
// a rig command outside a lightrig block.

// `lightrig <name>` (the game's vtable 0xdb598c, cBlockCommandT, 0x44 bytes): opens a rig block ("Lightrig name already
// set" inside one) and a namespace of its name; its end adds the rig ("Failed to add light rig" when it did not). Slot 3
// and the deleting destructor (slot 12) are gzcmd::cBlockCommandT's.
class cLightRigCommand : public gzcmd::cBlockCommandT { // 3 and 12: the base's 0x2c3c40 and 0x2c2160
public:
    static constexpr uint32_t kVTable = 0xdb598c;
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0x2c2830
    const char *GetName() override;                             // slot 5, 0x2c3030: "lightrig"
    void EndBlock() override;                                   // slot 9, 0x2c3b20
    cLightRigAndCameraParserState *State() const { return static_cast<cLightRigAndCameraParserState *>(mState); }
};

// The rig's plain commands (cCommandT, 16 bytes; slot 3 and the deleting destructor, slot 9, are gzcmd::cCommandT's).
class cLightRigPartCommand : public gzcmd::cCommandT {
public:
    cLightRigAndCameraParserState *State() const { return static_cast<cLightRigAndCameraParserState *>(mState); }
};

// `resource <name>` (the game's vtable 0xdb5a20): the rig's resource name.
class cLightRigResNameCommand : public cLightRigPartCommand { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    static constexpr uint32_t kVTable = 0xdb5a20;
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0x2c2990
    const char *GetName() override;                             // slot 5, 0x2c3040: "resource"
};

// `root <tag>` (the game's vtable 0xdb5a6c): the tag of the rig's node in the resource.
class cRootTagCommand : public cLightRigPartCommand { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    static constexpr uint32_t kVTable = 0xdb5a6c;
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0x2c2a30
    const char *GetName() override;                             // slot 5, 0x2c3050: "root"
};

// `anim <key> <name>` (the game's vtable 0xdb5ad4): an animation of the rig by key.
class cAnimNameCommand : public cLightRigPartCommand { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    static constexpr uint32_t kVTable = 0xdb5ad4;
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0x2c26b0
    const char *GetName() override;                             // slot 5, 0x2c3010: "anim"
};

// `autoRig [<name>]` (the game's vtable 0xdb5aa0): the rig is an auto rig (with a name when one is given). The rig name
// is checked first; there is no count check (the positional words are asked for 0..1).
class cAutoRigCommand : public cLightRigPartCommand { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    static constexpr uint32_t kVTable = 0xdb5aa0;
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0x2c27a0
    const char *GetName() override;                             // slot 5, 0x2c3020: "autoRig"
};

} // namespace nTSSG
