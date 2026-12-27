// Showing and hiding floors with undo (src/ts/cTSUserToolUndoableFloorVisibility.h). Built for size, as the original
// is.
#include "ts/cTSUserToolUndoableFloorVisibility.h"

using nTSWorld::WorldTile;

namespace {

constexpr int32_t kQuarters = 4;

} // namespace

// 0x6bd2d6
cTSUserToolUndoableFloorVisibility::cTSUserToolUndoableFloorVisibility() = default;

// 0x6bd300
cTSUserToolUndoableFloorVisibility::~cTSUserToolUndoableFloorVisibility() = default;

// 0x6bd3f1
cIGZUnknown *__cdecl cTSUserToolUndoableFloorVisibility::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableFloorVisibility);
}

// 0x6bd423
uint32_t __cdecl cTSUserToolUndoableFloorVisibility::ClassId() { return kClassId; }

// 0x6bd429
uint32_t cTSUserToolUndoableFloorVisibility::UndoSelf()
{
    ReverseAll();
    return 0;
}

uint32_t cTSUserToolUndoableFloorVisibility::RedoSelf()
{
    ReverseAll();
    return 0;
}

// 0x6bd431
uint32_t cTSUserToolUndoableFloorVisibility::CommitSelf()
{
    ReverseAll();
    mChanges.clear();
    return 0;
}

// 0x6bd33f (the list grows by the library's 0x6bd1b8, 0x6bd1e3, 0x6bd28c and 0x6bd2b1)
void cTSUserToolUndoableFloorVisibility::SetVisibility(const WorldTile *tile, bool visible)
{
    for (int32_t i = 0; i < kQuarters; ++i) {
        const auto segment = static_cast<int8_t>(1 << i);
        if (!(tile->segments & segment)) continue;
        const Change change{{tile->x, tile->y, tile->level, segment}, visible};
        if (mWorldDB->GetFloorVisibility(&change.mQuarter, nullptr) == visible) continue;
        mWorldDB->SetFloorVisibility(visible, &change.mQuarter);
        mChanges.push_back(change);
    }
}

// 0x6bd448
void cTSUserToolUndoableFloorVisibility::ReverseAll()
{
    for (Change &change : mChanges) Reverse(&change);
}

// 0x6bd47b
void cTSUserToolUndoableFloorVisibility::Reverse(Change *change)
{
    change->mVisible = !change->mVisible;
    mWorldDB->SetFloorVisibility(change->mVisible, &change->mQuarter);
}
