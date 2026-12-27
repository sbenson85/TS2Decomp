#pragma once
// The undo record of the design tool: an object given other colours or materials. RVAs are 1.18.0.187.
#include "cas/cTSModelMaterialEntry.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolUndoable.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cTSObject;
}

// cTSUserToolUndoableObjectDesign (vtables 0xdebbe4 +0, 28 slots, and 0xdebc58 +4; 0x70 bytes): an object with the material
// overrides it had, and those it was given.
class cTSUserToolUndoableObjectDesign : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x8d0fa620;
    static constexpr uint32_t kVTable = 0xdebbe4;
    static constexpr uint32_t kMessageVTable = 0xdebc58;

    using Designs = std::vector<cRZAutoRefCount<cITSModelMaterialEntry>>;

    cTSUserToolUndoableObjectDesign();           // 0x6b6fd2
    ~cTSUserToolUndoableObjectDesign() noexcept override; // 0x6b701b (deleting 0x6b707c)

    static cIGZUnknown *__cdecl Create(); // 0x6b7116: the COM director's factory: new, uncounted

    void Shutdown() override;     // 4: 0x6b72f2
    uint32_t UndoSelf() override; // 21: 0x6b7317: 1 when a design could not be given back, else 0
    uint32_t RedoSelf() override; // 22: 0x6b71c2: likewise for the new ones

    // ---- for the tool ----

    // 25 (0x6b721b, ret 4): starts anew with the object and the designs it has. False for null.
    virtual bool SetObject(ifaces::cTSObject *object);
    // 26 (0x6b709b, ret 4): gives the object the design. False without one of them, or when the object does not take it.
    virtual bool ApplyDesign(cITSModelMaterialEntry *design);
    // 27 (0x6b7153): one of the designs given to the object is none of those it had.
    virtual bool HasNewDesign();

private:
    uint32_t ApplyAll(const Designs &designs);

public:
    cRZAutoRefCount<ifaces::cTSObject> mObject; // +0x54
    Designs mDesignsBefore;                     // +0x58
    Designs mDesignsAfter;                      // +0x64: in the order they were given
};
static_assert(offsetof(cTSUserToolUndoableObjectDesign, mObject) == 0x54, "mObject offset");
static_assert(offsetof(cTSUserToolUndoableObjectDesign, mDesignsBefore) == 0x58, "mDesignsBefore offset");
static_assert(offsetof(cTSUserToolUndoableObjectDesign, mDesignsAfter) == 0x64, "mDesignsAfter offset");
static_assert(sizeof(cTSUserToolUndoableObjectDesign) == 0x70, "cTSUserToolUndoableObjectDesign size");
