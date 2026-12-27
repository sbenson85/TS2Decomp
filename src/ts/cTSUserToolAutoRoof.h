#pragma once
// The tool that puts roofs over the whole house at once, or takes all of them away. RVAs are 1.18.0.187.
#include "ts/UserTools.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSUserToolAutoRoof (vtable 0xdeacac, 56 slots; 0x54 bytes). It does its work when it is made: there is nothing to click.
class cTSUserToolAutoRoof : public cTSUserToolBuyBuild {
public:
    static constexpr uint32_t kClassId = 0x8d3de5db;
    static constexpr uint32_t kVTable = 0xdeacac;

    cTSUserToolAutoRoof();                    // 0x6ab20c
    ~cTSUserToolAutoRoof() noexcept override; // 0x6ab22b (deleting 0x6ab236)

    static cIGZUnknown *__cdecl Create(); // 0x6ab701: the COM director's factory: new, uncounted

    // 4 (0x6ab739): `a1` is a cIGZVariant: twice the roofgeometry::AutoRoofKind, 0 to remove the roofs, and 1 more to leave
    // those that are there; kNoAction to do nothing.
    bool Init(uint32_t a1) override;
    bool Shutdown() override;               // 5: 0x6aba62
    uint32_t UnidentifiedSlot15() override; // 15: 0x6ab733: the class id
    virtual void ShowTooExpensive();        // 55: 0x6aba0d: a tooltip in the middle of the window

    // 0x6ab255 (ret 8): roofs over every storey in place of those there. None of them, when the family cannot pay.
    void PlaceRoofs(int32_t kind, bool keepsOldRoofs);
    void RemoveAllRoofs(); // 0x6ab7b3

    static constexpr uint32_t kNoAction = 0xdeadbeef;

    int32_t mPreviousView = kRoofView; // +0x50: the toolbar's, for when the tool goes

private:
    static constexpr int32_t kRoofView = 3; // the toolbar's view with the roofs on

    static std::vector<int32_t> RemovableRoofs(); // every roof but those of the apartment buildings' own types
};
static_assert(offsetof(cTSUserToolAutoRoof, mPreviousView) == 0x50, "mPreviousView offset");
static_assert(sizeof(cTSUserToolAutoRoof) == 0x54, "cTSUserToolAutoRoof size");
