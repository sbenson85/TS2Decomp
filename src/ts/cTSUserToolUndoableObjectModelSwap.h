#pragma once
// The undo record of an object that was given another of its models. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolUndoable.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cTSObject;
}

// cTSUserToolUndoableObjectModelSwap (vtables 0xdec53c +0, 26 slots, and 0xdec5a8 +4; 0x60 bytes): objects and the model each
// had before (its graphic's index).
class cTSUserToolUndoableObjectModelSwap : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0xcc7bf92a;
    static constexpr uint32_t kVTable = 0xdec53c;
    static constexpr uint32_t kMessageVTable = 0xdec5a8;

    struct Swap {
        cRZAutoRefCount<ifaces::cTSObject> mObject; // +0x00
        int32_t mModel;                             // +0x04: the one it does not show now
    };

    cTSUserToolUndoableObjectModelSwap();           // 0x6bf9df
    ~cTSUserToolUndoableObjectModelSwap() override; // 0x6bfa7d (deleting 0x6bfb0d)

    static cIGZUnknown *__cdecl Create(); // 0x6bfbd6: the COM director's factory: new, uncounted

    uint32_t UndoSelf() override;           // 21: 0x6bfc4a
    uint32_t RedoSelf() override;           // 22: 0x6bfc4a, the same function: each turns the swaps round
    uint32_t CommitSelf() override;         // 23: 0x6bfc52: turns them round and forgets them
    bool DoMessage(void *message) override; // +4 face, 3: 0x6bfb2c (an object that was deleted is forgotten)

    // 25 (0x6bfcf1, ret 0x10), for the tools: has the object show the new model, for the cost. False without an object or
    // for a negative model.
    virtual bool SwapModel(ifaces::cTSObject *object, int16_t oldModel, int16_t newModel, int32_t cost);

    // ---- the steps of those (the last two do not use their this in the original) ----

    // 0x6bfcaa: each object shows its other model.
    void ReverseAll();
    // 0x6bfc18 (ret 4): the model the object shows.
    static int16_t __stdcall GetModel(ifaces::cTSObject *object);
    // 0x6bfc66 (ret 8)
    static void __stdcall SetModel(ifaces::cTSObject *object, int16_t model);

    std::vector<Swap> mSwaps; // +0x54
};
static_assert(sizeof(cTSUserToolUndoableObjectModelSwap::Swap) == 8, "Swap size");
static_assert(offsetof(cTSUserToolUndoableObjectModelSwap, mSwaps) == 0x54, "mSwaps offset");
static_assert(sizeof(cTSUserToolUndoableObjectModelSwap) == 0x60, "cTSUserToolUndoableObjectModelSwap size");
