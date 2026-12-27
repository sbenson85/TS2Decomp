#pragma once
// The undo record of the lot's roof pattern. RVAs are 1.18.0.187.
#include "ts/cTSUserToolUndoable.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSUserToolUndoableRoofPattern (vtables 0xdec374 +0, 26 slots, and 0xdec3e0 +4; 0x64 bytes). All roofs of a lot have the
// same pattern, so a change is the pattern before and after.
class cTSUserToolUndoableRoofPattern : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x2c167847;
    static constexpr uint32_t kVTable = 0xdec374;
    static constexpr uint32_t kMessageVTable = 0xdec3e0;

    // What the record's changes are now.
    enum State : uint32_t {
        kNoChange = 0,
        kTakenBack = 1,
        kInEffect = 2,
    };
    struct Change {
        uint32_t mPattern;         // +0x00
        uint32_t mPreviousPattern; // +0x04
    };

    cTSUserToolUndoableRoofPattern();           // 0x6bed05
    ~cTSUserToolUndoableRoofPattern() override; // 0x6bed32 (deleting 0x6bed52)

    static cIGZUnknown *__cdecl Create(); // 0x6bed71: the COM director's factory: new, uncounted

    uint32_t UndoSelf() override;   // 21: 0x6beda9
    uint32_t RedoSelf() override;   // 22: 0x6beda9, the same function: each turns the changes round
    uint32_t CommitSelf() override; // 23: 0x6bedb1: takes them back and forgets them

    // 25 (0x6bf02f, ret 4), for the tools: false when the roofs have the pattern already or the catalogue has none to show.
    virtual bool SetPattern(uint32_t pattern);

    // ---- the steps of those (the last two do not use their this in the original) ----

    // 0x6bef68: gives the roofs the other pattern of each change.
    void ReverseAll();
    // 0x6bee50 (ret 4): gives the roof materials the textures of the catalogue's pattern; false without one.
    static bool __stdcall ShowPattern(uint32_t pattern);
    // 0x6bedcc (ret 0x10): replaces the named material by a copy with these textures. `bumpTexture` may be null: the copy
    // keeps the one it has.
    static void __stdcall ReplaceTextures(const char *material, const char *texture, const char *bumpTexture,
                                          bool bumpEnabled);

    State mState;                 // +0x54
    std::vector<Change> mChanges; // +0x58
};
static_assert(offsetof(cTSUserToolUndoableRoofPattern, mState) == 0x54, "mState offset");
static_assert(offsetof(cTSUserToolUndoableRoofPattern, mChanges) == 0x58, "mChanges offset");
static_assert(sizeof(cTSUserToolUndoableRoofPattern) == 0x64, "cTSUserToolUndoableRoofPattern size");
