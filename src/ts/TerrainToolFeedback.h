#pragma once
// What the terrain tools tell the player: their sounds, and why nothing happens off the ground.
#include "game/owned.h"
#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/UserTools.h"
#include "world/SnapState.h"

#include <bit>
#include <cstdint>

// The sounds' keys, made from their names when the program starts (src/app/StaticInit.cpp).
TS2_OWNED_STATIC(uint32_t, 10de5e8); // "ui_build_terrain_lp"
TS2_OWNED_STATIC(uint32_t, 10de62c); // "ui_build_terrain_paint_lp"

namespace terraintools {

constexpr uint32_t kPlaySoundEvent = 1;
constexpr uint32_t kStopSoundEvent = 2;
constexpr uint32_t kSoundPlayer = 1; // both tools' looping sounds play on it

inline uint32_t SculptSound() { return ts2_rva_10de5e8; }
inline uint32_t PaintSound() { return ts2_rva_10de62c; }

inline void StartSound(uint32_t key)
{
    if (GetCachedSoundSystem()) GetCachedSoundSystem()->PostEvent(kPlaySoundEvent, key, kSoundPlayer, 0, 0);
}

inline void StopSound()
{
    if (GetCachedSoundSystem()) GetCachedSoundSystem()->PostEvent(kStopSoundEvent, kSoundPlayer, 0, 0, 0);
}

constexpr int32_t kErrorNotOnTerrain = 0x8c; // a floor or another level is in the way

// The cursor is on another level than the ground.
inline void ReportNotOnTerrain(cTSUserToolBuyBuild *tool, ObjectPlacement::SnapState *errors, const GroundCursorPos *pos)
{
    // The report finds the ground's height for a position whose third word is the level.
    const ObjectPlacement::Vec3 at{pos->x, pos->y, std::bit_cast<float>(pos->level)};
    errors->Add(ObjectPlacement::SnapErrorReport(kErrorNotOnTerrain, ObjectPlacement::kOnGround, at));
    UserToolBuyBuildHelpers::ShowSnapErrors(tool, errors, 1);
}

} // namespace terraintools
