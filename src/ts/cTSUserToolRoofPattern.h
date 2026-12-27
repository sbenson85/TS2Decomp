#pragma once
// The tool that gives the lot's roofs a pattern. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/UserTools.h"
#include "ts/cTSUserToolUndoableRoofPattern.h"

#include <cstddef>
#include <cstdint>

// cTSUserToolRoofPattern (vtable 0xdeabbc, 55 slots; 0x58 bytes). It does its work when it is chosen: there is nothing to
// point at, so Init lays the pattern, and while the tool is in hand the roofs are in view.
class cTSUserToolRoofPattern : public cTSUserToolBuyBuild {
public:
    static constexpr uint32_t kClassId = 0x6bd78eb3;
    static constexpr uint32_t kVTable = 0xdeabbc;

    cTSUserToolRoofPattern();                    // 0x6ab01e
    ~cTSUserToolRoofPattern() noexcept override; // 0x6ab058 (deleting 0x6ab094)

    static cIGZUnknown *__cdecl Create(); // 0x6ab0c0: the COM director's factory: new, uncounted

    // 4 (0x6ab0f8): `a1` is a cIGZVariant with the pattern's catalogue id.
    bool Init(uint32_t a1) override;
    bool Shutdown() override;               // 5: 0x6ab1cb
    uint32_t UnidentifiedSlot15() override; // 15: 0x6ab0f2: the class id
    void OnDeactivateTool() override;       // 49: 0x6ab0b3

    cRZAutoRefCount<cTSUserToolUndoableRoofPattern> mRecord; // +0x50
    int32_t mSavedView;                                      // +0x54: the toolbar's when the tool was chosen
};
static_assert(offsetof(cTSUserToolRoofPattern, mRecord) == 0x50, "mRecord offset");
static_assert(offsetof(cTSUserToolRoofPattern, mSavedView) == 0x54, "mSavedView offset");
static_assert(sizeof(cTSUserToolRoofPattern) == 0x58, "cTSUserToolRoofPattern size");
