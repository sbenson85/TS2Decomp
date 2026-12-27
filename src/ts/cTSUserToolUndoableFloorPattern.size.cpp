// Laying floor patterns with undo (src/ts/cTSUserToolUndoableFloorPattern.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableFloorPattern.h"

#include "rz/StaticGetters2.h"
#include "sg/SgSystemService.h"
#include "sg/cFloorManager.h"
#include "sg/cITSSGSystem.h"
#include "ts/PatternPrices.h"
#include "ui/cTSMainToolbar.h"

#include <cstring>
#include <utility>

using nTSWorld::WorldName;
using nTSWorld::WorldTile;

namespace {

constexpr float kQuarter = 0.25f; // of a tile
constexpr int32_t kQuarters = 4;

constexpr uint32_t kFloorsChanged = 4; // PostWorldChangedMessage's kind

bool SameName(WorldName a, WorldName b)
{
    if (!a.text || !b.text) return a.text == b.text;
    return _stricmp(a.text, b.text) == 0;
}

uint16_t ToolbarRotation()
{
    return static_cast<cITSMainToolbar *>(GetCachedSingletonB())->UnidentifiedB4();
}

nTSSG::cIFloorManager *FloorManager()
{
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    return static_cast<nTSSG::cIFloorManager *>(scene->GetFloorManager());
}

} // namespace

// 0x6b74b0
cTSUserToolUndoableFloorPattern::Change::Change(const WorldTile *quarter, const WorldName *before, const WorldName *after,
                                                uint16_t rotationBefore, uint16_t rotationAfter, bool onFloor)
    : mOnFloor(onFloor),
      mQuarter(*quarter),
      mBefore(*before),
      mAfter(*after),
      mRotationBefore(rotationBefore),
      mRotationAfter(rotationAfter),
      mUnidentified20(0) // DEVIATION(init): 0x6b74b0 leaves it as the memory was
{
}

// 0x6b74f8
cTSUserToolUndoableFloorPattern::cTSUserToolUndoableFloorPattern() : mIsPreview(false) {}

// 0x6b7525
cTSUserToolUndoableFloorPattern::~cTSUserToolUndoableFloorPattern() noexcept = default;

// 0x6b7bf4
cIGZUnknown *__cdecl cTSUserToolUndoableFloorPattern::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableFloorPattern);
}

// 0x6b7b5f
uint32_t cTSUserToolUndoableFloorPattern::DoSelf()
{
    if (mIsPreview) {
        mIsPreview = false;
        for (const Change &change : mChanges) {
            if (change.mOnFloor) ApplyFloor(&change.mQuarter, &change.mAfter, change.mRotationAfter);
            else ApplyCeiling(&change.mQuarter, &change.mAfter, change.mRotationAfter);
        }
    }
    if (!mChanges.empty()) PostWorldChangedMessage(kFloorsChanged);
    return 0;
}

// 0x6b7d40
uint32_t cTSUserToolUndoableFloorPattern::UndoSelf()
{
    ExchangePatterns();
    if (!mChanges.empty()) PostWorldChangedMessage(kFloorsChanged);
    return 0;
}

// 0x6b7d40
uint32_t cTSUserToolUndoableFloorPattern::RedoSelf()
{
    ExchangePatterns();
    if (!mChanges.empty()) PostWorldChangedMessage(kFloorsChanged);
    return 0;
}

// 0x6b7d6b
uint32_t cTSUserToolUndoableFloorPattern::CommitSelf()
{
    ExchangePatterns();
    mChanges.clear();
    return 0;
}

// 0x6b7bc9
void cTSUserToolUndoableFloorPattern::ReplaceBothSides(const WorldTile *tile, const WorldName *pattern)
{
    SetFloor(tile, pattern, kGiveBack, false);
    SetCeiling(tile, pattern, kGiveBack, false);
}

// 0x6b7d2c
void cTSUserToolUndoableFloorPattern::LayFloor(const WorldTile *tile, const WorldName *pattern)
{
    SetFloor(tile, pattern, kPay, false);
}

// 0x6b7707
void cTSUserToolUndoableFloorPattern::SetFloor(const WorldTile *tile, const WorldName *pattern, Dealing dealing, bool quiet)
{
    const int32_t price = dealing != kPay || quiet ? 0 : patternprices::FloorPrice(pattern, false);
    float cost = 0.0f;
    bool changed = false;
    for (int32_t quarter = 0; quarter < kQuarters; ++quarter) {
        const auto segment = static_cast<int8_t>(1 << quarter);
        if (!(tile->segments & segment)) continue;
        const WorldTile part{tile->x, tile->y, tile->level, segment};
        const WorldName before = mWorldDB->GetFloorPatternName(&part);
        const auto rotationBefore = static_cast<uint16_t>(mWorldDB->GetFloorRotation(&part));
        const uint16_t rotation = ToolbarRotation();
        if (SameName(before, *pattern) && rotationBefore == rotation) continue;
        ChangeFloor(&part, &before, pattern, rotationBefore, rotation, quiet);
        const int32_t resale = dealing != kPay ? patternprices::FloorPrice(&before, true) : 0;
        cost += static_cast<float>(price - resale) * kQuarter;
        changed = true;
    }
    if (changed) mValueToFloor += cost;
}

// 0x6b7564
void cTSUserToolUndoableFloorPattern::SetCeiling(const WorldTile *tile, const WorldName *pattern, Dealing dealing, bool quiet)
{
    if (tile->level <= 0) return;
    const int32_t price = dealing != kPay || quiet ? 0 : patternprices::CeilingPrice(pattern, false);
    float cost = 0.0f;
    bool changed = false;
    for (int32_t quarter = 0; quarter < kQuarters; ++quarter) {
        const auto segment = static_cast<int8_t>(1 << quarter);
        if (!(tile->segments & segment)) continue;
        const WorldTile part{tile->x, tile->y, tile->level, segment};
        const WorldName before = mWorldDB->GetFloorPatternNameB(&part);
        const auto rotationBefore = static_cast<uint16_t>(mWorldDB->GetFloorRotationB(&part));
        const uint16_t rotation = ToolbarRotation();
        if (SameName(before, *pattern) && rotationBefore == rotation) continue;
        ChangeCeiling(&part, &before, pattern, rotationBefore, rotation, quiet);
        const int32_t resale = dealing != kPay ? patternprices::CeilingPrice(&before, true) : 0;
        cost += static_cast<float>(price - resale) * kQuarter;
        changed = true;
    }
    if (changed) mValueToFloor += cost;
}

// 0x6b7b18
void cTSUserToolUndoableFloorPattern::ChangeFloor(const WorldTile *quarter, const WorldName *before, const WorldName *after,
                                                  uint16_t rotationBefore, uint16_t rotationAfter, bool quiet)
{
    ApplyFloor(quarter, after, rotationAfter);
    if (!quiet) mChanges.push_back(Change(quarter, before, after, rotationBefore, rotationAfter, true));
}

// 0x6b7ad1
void cTSUserToolUndoableFloorPattern::ChangeCeiling(const WorldTile *quarter, const WorldName *before,
                                                    const WorldName *after, uint16_t rotationBefore, uint16_t rotationAfter,
                                                    bool quiet)
{
    ApplyCeiling(quarter, after, rotationAfter);
    if (!quiet) mChanges.push_back(Change(quarter, before, after, rotationBefore, rotationAfter, false));
}

// 0x6b79b7
void cTSUserToolUndoableFloorPattern::ApplyFloor(const WorldTile *quarter, const WorldName *pattern, uint16_t rotation)
{
    if (mIsPreview) {
        FloorManager()->SetFloorPattern(&pattern->text, quarter, rotation);
        return;
    }
    mWorldDB->SetFloorRotation(&rotation, quarter);
    mWorldDB->SetFloorPattern(pattern, quarter);
    if (quarter->level <= 0) return; // the ground has no ceiling
    const WorldName none = mWorldDB->GetEmptyPatternName();
    if (SameName(*pattern, none) || !SameName(mWorldDB->GetFloorPatternNameB(quarter), none)) return;
    const WorldName plain = mWorldDB->GetUnderlayPatternName();
    SetCeiling(quarter, &plain, kPay, true);
}

// 0x6b78aa
void cTSUserToolUndoableFloorPattern::ApplyCeiling(const WorldTile *quarter, const WorldName *pattern, uint16_t rotation)
{
    if (mIsPreview) {
        FloorManager()->SetCeilingPattern(&pattern->text, quarter, rotation);
        return;
    }
    mWorldDB->SetFloorRotationB(&rotation, quarter);
    mWorldDB->SetFloorPatternB(pattern, quarter);
    const WorldName none = mWorldDB->GetEmptyPatternName();
    if (SameName(*pattern, none) || !SameName(mWorldDB->GetFloorPatternName(quarter), none)) return;
    const WorldName plain = mWorldDB->GetDefaultPatternName();
    SetFloor(quarter, &plain, kPay, true);
}

// 0x6b7e74
void cTSUserToolUndoableFloorPattern::ExchangePatterns()
{
    for (Change &change : mChanges) {
        if (change.mOnFloor) ExchangeFloor(change);
        else ExchangeCeiling(change);
    }
}

// 0x6b7e0f
void cTSUserToolUndoableFloorPattern::ExchangeFloor(Change &change)
{
    change.mAfter = std::exchange(change.mBefore, mWorldDB->GetFloorPatternName(&change.mQuarter));
    change.mRotationAfter =
        std::exchange(change.mRotationBefore, static_cast<uint16_t>(mWorldDB->GetFloorRotation(&change.mQuarter)));
    ApplyFloor(&change.mQuarter, &change.mAfter, change.mRotationAfter);
}

// 0x6b7daa
void cTSUserToolUndoableFloorPattern::ExchangeCeiling(Change &change)
{
    change.mAfter = std::exchange(change.mBefore, mWorldDB->GetFloorPatternNameB(&change.mQuarter));
    change.mRotationAfter =
        std::exchange(change.mRotationBefore, static_cast<uint16_t>(mWorldDB->GetFloorRotationB(&change.mQuarter)));
    ApplyCeiling(&change.mQuarter, &change.mAfter, change.mRotationAfter);
}
