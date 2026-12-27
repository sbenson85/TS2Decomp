#pragma once
// cTSUserToolFlattenLot (vtable 0xdeada8, 55 slots; 0x54 bytes): the Build-mode button that makes the whole lot level with
// the street. It has done its work when Init returns. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "ts/UserTools.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

TS2_OWNED_STATIC(uint32_t, 10de650); // the sound key ui_flatten_lot

class cTSUserToolFlattenLot : public cTSUserToolBuyBuild {
public:
    static constexpr uint32_t kClassId = 0x5112d6a0;
    static constexpr uint32_t kVTable = 0xdeada8;

    using Tile = nTSWorld::WorldCell;

    cTSUserToolFlattenLot();                    // 0x6aba8d
    ~cTSUserToolFlattenLot() noexcept override; // 0x6abaa9 (deleting 0x6abab4)

    static cIGZUnknown *__cdecl Create(); // 0x6abcdf: the COM director's factory: new, uncounted

    bool Init(uint32_t a1) override;        // 4: 0x6abd17
    uint32_t UnidentifiedSlot15() override; // 15: 0x6abd11: the class id

    // 0x6abe22: the ground's corner may be brought to the height, or is there already. `current` becomes the one it has.
    static bool __cdecl CanFlatten(const nTSWorld::WorldTile &corner, float height, float *current);
    // 0x6abad3 (ret 8) and 0x6abe79 (ret 4): what it costs for the corners that may be moved, and for one of them.
    int32_t CostOf(const Tile &from, const Tile &to);
    int32_t CostOfCorner(const nTSWorld::WorldTile &corner);
    void Flatten(); // 0x6abb90

    int32_t mPricePerLevel; // +0x50
};
static_assert(offsetof(cTSUserToolFlattenLot, mPricePerLevel) == 0x50, "mPricePerLevel offset");
static_assert(sizeof(cTSUserToolFlattenLot) == 0x54, "cTSUserToolFlattenLot size");
