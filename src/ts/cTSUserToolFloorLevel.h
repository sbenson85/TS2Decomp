#pragma once
// cTSUserToolFloorLevel (vtable 0xde94ac, 63 slots; 0x94 bytes): the Build-mode tool that makes the floor between two tiles
// as high as the corner the drag starts from. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "ts/cTSUserToolFloorElevation.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

// The sound keys.
TS2_OWNED_STATIC(uint32_t, 10de624); // ui_build_terrain_level_mdown
TS2_OWNED_STATIC(uint32_t, 10de628); // ui_build_terrain_level_mup

class cTSUserToolFloorLevel : public cTSUserToolFloorElevation {
public:
    static constexpr uint32_t kClassId = 0xaae62c5b;
    static constexpr uint32_t kVTable = 0xde94ac;

    using Tile = nTSWorld::WorldCell;

    cTSUserToolFloorLevel();                    // 0x68e340
    ~cTSUserToolFloorLevel() noexcept override; // 0x68e394 (deleting 0x68e3f5)

    static cIGZUnknown *__cdecl Create(); // 0x68e530: the COM director's factory: new, uncounted

    bool Init(uint32_t a1) override;                         // 4: 0x68e58e
    uint32_t UnidentifiedSlot15() override;                  // 15: 0x68e565: the class id
    void OnDeactivateTool() override;                        // 49: 0x68e4d8
    void UnidentifiedSlot55(GroundCursorPos *pos) override;  // 55: 0x68e8dc: the mouse moved, no button
    void UnidentifiedSlot56(GroundCursorPos *pos) override;  // 56: 0x68e714: the button goes down
    void UnidentifiedSlot57(void *pos) override;             // 57: 0x68e94d: it goes up: the floor changes
    void UnidentifiedSlot58(GroundCursorPos *pos) override;  // 58: 0x68e7d9: the mouse moved with it down
    void UnidentifiedSlot60() override;                      // 60: 0x68e8ae: the mouse left the lot

    // 0x68e6c5 (ret 8): all four corners of the tile may get the height. The report gets what is wrong with each.
    bool CanLevelTile(const Tile &tile, ObjectPlacement::SnapState *report);
    // 0x68e417 (ret 8) and 0x68edaa (ret 4): what it costs to move the corners that may be, and one of them.
    int32_t CostOf(const Tile &from, const Tile &to);
    int32_t CostOfCorner(const nTSWorld::WorldTile &corner);
    // 0x68e615 (ret 8): levels the floor between the tiles, as far as it may be.
    void LevelTiles(const Tile &from, const Tile &to);
    // 0x68ebc0 (ret 8): every tile between them shows whether it can be levelled. 0x68ea1d (ret 8) gives them back their floor.
    void PreviewTiles(const Tile &from, const Tile &to);
    void RestoreTiles(const Tile &from, const Tile &to);
    // 0x68ecd4 (ret 4): the post stands on the corner of the first tile away from the position, the cursor on the far corner of
    // the position's tile. The post's height is the one the floor gets.
    void PlaceEffects(const GroundCursorPos *pos);
    // 0x68eb0a and 0x68e56b
    void ShowEffects();
    void HideEffects();

    cITSVisualEffect *mPostEffect; // +0x70 (counted)
    Tile mStart;                   // +0x74: where the button went down
    Tile mCurrent;                 // +0x80: the last tile under the mouse
    float mElevation;              // +0x8c: what the floor gets (set by PlaceEffects, not by the constructor)
    int32_t mPricePerLevel;        // +0x90

private:
    bool IsInWorld(const Tile &tile) const;
};
static_assert(offsetof(cTSUserToolFloorLevel, mPostEffect) == 0x70, "mPostEffect offset");
static_assert(offsetof(cTSUserToolFloorLevel, mStart) == 0x74, "mStart offset");
static_assert(offsetof(cTSUserToolFloorLevel, mCurrent) == 0x80, "mCurrent offset");
static_assert(offsetof(cTSUserToolFloorLevel, mElevation) == 0x8c, "mElevation offset");
static_assert(offsetof(cTSUserToolFloorLevel, mPricePerLevel) == 0x90, "mPricePerLevel offset");
static_assert(sizeof(cTSUserToolFloorLevel) == 0x94, "cTSUserToolFloorLevel size");
