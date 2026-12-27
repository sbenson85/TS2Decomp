#pragma once
// The object tool for what comes out of an inventory: the object is there already, so nothing is bought and nothing may be
// sold. RVAs are 1.18.0.187; docs/subsystems/ui-game/main-toolbar-and-tools.md.
#include "ts/cTSUserToolObject.h"

#include <cstdint>

// cTSUserToolInventoryObject (vtable 0xde8580, 96 slots; 0x144 bytes, the object tool's).
class cTSUserToolInventoryObject : public cTSUserToolObject {
public:
    static constexpr uint32_t kVTable = 0xde8580;
    static constexpr uint32_t kClassId = 0x4f5e3d96;

    ~cTSUserToolInventoryObject() noexcept override = default; // the object tool's 0x679bd1 (deleting: 0x679cfa)

    static cIGZUnknown *__cdecl Create(); // 0x67b938: the COM director's factory: new, uncounted

    // 4: 0x67beaf: `object` is a cIGZVariant with the id of an object, which the tool takes in hand, or null.
    bool Init(uint32_t object) override;
    // 10: 0x67c261: a command puts what is in hand back where it came from.
    uint32_t UnidentifiedSlot10(uint32_t message, uint32_t handled) override;
    uint32_t UnidentifiedSlot15() override; // 15: 0x67b9b1: the class id

    // What the object tool asks before it takes money or starts another object. All folded bodies.
    bool IsUndoCostSuppressed() override { return false; }      // 51: 0x147480
    bool PlacesMore() override { return false; }                // 82: 0x147480
    bool IsPlacedInSeries(uint32_t) override { return false; }  // 83: 0x18a7a0
    bool IsPlacingNew() override { return false; }              // 84: 0x147480
    bool IsRewardMode() override { return false; }              // 85: 0x147480

    // 90: 0x67ef36: the undo record is one of a move, about the object.
    void OnObjectCreated(cTSUserToolUndoableObject *undoable) override;
};
static_assert(sizeof(cTSUserToolInventoryObject) == 0x144, "cTSUserToolInventoryObject size");
