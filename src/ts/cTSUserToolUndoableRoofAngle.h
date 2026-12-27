#pragma once
// The undo record of the roof angle tool. RVAs are 1.18.0.187.
#include "ts/cTSUserToolUndoable.h"

#include <cstddef>
#include <cstdint>

// cTSUserToolUndoableRoofAngle (vtables 0xdec70c +0 and 0xdec774 +4; 0x64 bytes): one roof given another slope. A slope is the rise over the run; the roof layer's
// pitch is that of the whole width, half as much for all types but 9.
class cTSUserToolUndoableRoofAngle : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x15da22a5;
    static constexpr uint32_t kVTable = 0xdec70c;
    static constexpr uint32_t kMessageVTable = 0xdec774;

    cTSUserToolUndoableRoofAngle();                    // 0x6c0c82
    ~cTSUserToolUndoableRoofAngle() noexcept override; // 0x6c0cb7 (deleting 0x6c0cc9)

    static cIGZUnknown *__cdecl Create(); // 0x6c0ce8: the COM director's factory: new, uncounted

    // 21, 22 and 23 are one function, 0x6c0d25: each gives the roof its other slope.
    uint32_t UndoSelf() override;
    uint32_t RedoSelf() override;
    uint32_t CommitSelf() override;

    // 0x6c0d2d (ret 0xc): what the tool is about to do to the roof, which still has the pitch `pitch`.
    void SetChange(int32_t roofId, float slope, float pitch);

    // 0x6c0d74: the roof gets the slope it had, which changes places with the one it has. Nothing without a change.
    void ExchangeSlopes();

    float mSlope;         // +0x54: no slope is negative; -1 before SetChange, as mPreviousSlope
    int32_t mRoofId;      // +0x58
    float mPreviousSlope; // +0x5c
    bool mUnidentified60; // +0x60 // UNKNOWN: the constructor clears it and no member of the class reads it
};
static_assert(offsetof(cTSUserToolUndoableRoofAngle, mSlope) == 0x54, "mSlope offset");
static_assert(offsetof(cTSUserToolUndoableRoofAngle, mRoofId) == 0x58, "mRoofId offset");
static_assert(offsetof(cTSUserToolUndoableRoofAngle, mPreviousSlope) == 0x5c, "mPreviousSlope offset");
static_assert(offsetof(cTSUserToolUndoableRoofAngle, mUnidentified60) == 0x60, "mUnidentified60 offset");
static_assert(sizeof(cTSUserToolUndoableRoofAngle) == 0x64, "cTSUserToolUndoableRoofAngle size");

struct cTSUserToolUndoableRoofAngleAdapters {
    static void __fastcall SetChange(cTSUserToolUndoableRoofAngle *self, void *, int32_t roofId, float slope,
                                     float pitch);
};
