// The roof angle tool (src/ts/cTSUserToolRoofAngle.h). Built for size, as the original is.
#include "ts/cTSUserToolRoofAngle.h"

#include "rz/cIGZVariant.h"
#include "rz/cRZString.h"
#include "ts/RoofPicking.h"
#include "ts/UndoRecords.h"
#include "ts/cTSString.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"
#include "world/cWorldRoof.h"

#include <cmath>
#include <cstdint>
#include <utility>

using nTSWorld::cIWorldDB;
using nTSWorld::cIWorldRoof;

namespace {

constexpr uint32_t kCursorArrow = 1;

constexpr int32_t kNoRoof = -1;
constexpr int32_t kOctagonalType = 9; // its pitch is its slope

constexpr uint32_t kAllWallsChanged = 2; // cIPartitionManager::RepostWalls

// The string table of the tool's refusals.
constexpr uint16_t kRefusalTable = 0xcd0;
constexpr uint32_t kRefusalGroup = 0x7f606c7a;
enum RefusalText : uint32_t {
    kSlopeIsFixed = 3,
    kTooFlat = 4,  // takes the degrees
    kTooSteep = 5, // takes the degrees
};

// The limits, in radians, and the degrees the tooltip gives for them.
constexpr double kSteepest = 1.0471975803375244; // 60 degrees
constexpr int32_t kSteepestDegrees = 59;
constexpr double kSteepestOfTypes3And4 = 0.9250245094299316; // 53 degrees
constexpr int32_t kSteepestDegreesOfTypes3And4 = 52;
constexpr double kFlattestOfTypes20And21 = 0.45378559827804565; // 26 degrees
constexpr int32_t kFlattestDegreesOfTypes20And21 = 27;

float SlopeOf(double angle) { return static_cast<float>(std::tan(angle)); }

cIWorldRoof *RoofsOf(cIWorldDB *world) { return static_cast<cIWorldRoof *>(world->GetRoofs()); }

} // namespace

// 0x6b532f
cTSUserToolRoofAngle::cTSUserToolRoofAngle() : mSlope(0.0f), mRoofId(kNoRoof), mUnidentifiedC0(-1) {}

// 0x6b537a
cTSUserToolRoofAngle::~cTSUserToolRoofAngle() noexcept = default;

// 0x6b53f8
cIGZUnknown *__cdecl cTSUserToolRoofAngle::Create() { return new cTSUserToolRoofAngle; }

// 0x6b5437
bool cTSUserToolRoofAngle::Init(uint32_t a1)
{
    cTSUserToolBuyBuild::Init(a1);
    if (!a1) return false;
    SetSlope(*reinterpret_cast<cIGZVariant *>(a1)->AsFloat32Ref());
    return true;
}

// 0x6b55bd
void cTSUserToolRoofAngle::SetSlope(float slope) { mSlope = slope; }

// 0x6b55ce
bool cTSUserToolRoofAngle::Shutdown()
{
    if (mRecord) mRecord->Shutdown();
    mRecord = nullptr;
    return true;
}

// 0x6b542d
uint32_t cTSUserToolRoofAngle::UnidentifiedSlot15() { return kClassId; }

// 0x6b53e8
void cTSUserToolRoofAngle::OnActivateTool() { SetCursor(kRoofAngleCursor); }

// 0x6b53f0
void cTSUserToolRoofAngle::OnDeactivateTool() { SetCursor(kCursorArrow); }

// 0x6b55ed
void cTSUserToolRoofAngle::UpdateTarget(int32_t x, int32_t y)
{
    FindTarget(x, y);
    ShowTargetName();
}

// 0x6b560b
bool cTSUserToolRoofAngle::PickOther(const int32_t *point, float distance, uint32_t *kind)
{
    return PickRoofAt(this, point, distance, &mRoofId, &mRoofPoint, kind);
}

// 0x6b546f
void cTSUserToolRoofAngle::OnEventUp(const int32_t *pos)
{
    cTSUserToolBuyBuild::OnEventUp(pos);
    UpdateTarget(pos[0], pos[1]);
    if (!mHasTarget) return;
    Unhighlight();
    if (mKind != kRoof || mRoofId <= 0) return;

    switch (RoofsOf(worldsvc::GetWorldDB())->GetRoof(mRoofId)->mType) {
    case 1:  // half gable
    case 10: // diagonal gable
    case 13: // diagonal half gable
    case 19: // diagonal hipped
        if (mSlope > SlopeOf(kSteepest)) ShowRefusal(kTooSteep, kSteepestDegrees);
        else ChangeRoof();
        break;
    case 3: // tall gable
    case 4: // gable
        if (mSlope > SlopeOf(kSteepestOfTypes3And4)) ShowRefusal(kTooSteep, kSteepestDegreesOfTypes3And4);
        else ChangeRoof();
        break;
    case 6:  // mansard
    case 8:  // dome
    case 15: // glass gable
        ShowRefusal(kSlopeIsFixed, 0);
        break;
    case 20: // a second diagonal gable
    case 21: // and half gable
        if (SlopeOf(kFlattestOfTypes20And21) > mSlope) ShowRefusal(kTooFlat, kFlattestDegreesOfTypes20And21);
        else ChangeRoof();
        break;
    default: ChangeRoof(); break;
    }
    mHasTarget = false;
    if (mRecord) mRecord->Shutdown();
}

// 0x6b5830
void cTSUserToolRoofAngle::ChangeRoof()
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    cIWorldRoof *const roofs = RoofsOf(world);
    const nTSWorld::tRoofObject *const roof = roofs->GetRoof(mRoofId);
    undorecords::Renew(mRecord, mUndoManager);
    if (mRecord) {
        mRecord->SetChange(mRoofId, mSlope, roof->mPitch);
        mUndoManager->PushAndDo(mRecord.Get());
    }
    roofs->SetRoofPitch(mRoofId, roof->mType == kOctagonalType ? mSlope : mSlope * 0.5f);
    world->GetPartitions()->RepostWalls(kAllWallsChanged);
}

// 0x6b5765
void cTSUserToolRoofAngle::ShowRefusal(uint32_t text, int32_t degrees)
{
    cTSString format;
    format.Construct(kRefusalTable, static_cast<uint16_t>(text), kRefusalGroup, cTSString::kStringTableType);
    cRZString message;
    message.Sprintf(format.mString.Data(), degrees); // kSlopeIsFixed has no place for them
    ShowTooltipAtLastMouse(&message, ts2_rva_10dd3d4);
}

// ---- the record ----

// 0x6c0c82
cTSUserToolUndoableRoofAngle::cTSUserToolUndoableRoofAngle()
    : mSlope(-1.0f), mRoofId(kNoRoof), mPreviousSlope(-1.0f), mUnidentified60(false)
{
}

// 0x6c0cb7
cTSUserToolUndoableRoofAngle::~cTSUserToolUndoableRoofAngle() noexcept = default;

// 0x6c0ce8
cIGZUnknown *__cdecl cTSUserToolUndoableRoofAngle::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableRoofAngle);
}

// 0x6c0d25
uint32_t cTSUserToolUndoableRoofAngle::UndoSelf()
{
    ExchangeSlopes();
    return 0;
}

// 0x6c0d25
uint32_t cTSUserToolUndoableRoofAngle::RedoSelf()
{
    ExchangeSlopes();
    return 0;
}

// 0x6c0d25
uint32_t cTSUserToolUndoableRoofAngle::CommitSelf()
{
    ExchangeSlopes();
    return 0;
}

// 0x6c0d74
void cTSUserToolUndoableRoofAngle::ExchangeSlopes()
{
    if (mRoofId <= 0 || !(mSlope > 0.0f) || !(mPreviousSlope > 0.0f)) return;
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const bool isOctagonal = RoofsOf(world)->GetRoof(mRoofId)->mType == kOctagonalType;
    RoofsOf(world)->SetRoofPitch(mRoofId, isOctagonal ? mPreviousSlope : mPreviousSlope * 0.5f);
    std::swap(mSlope, mPreviousSlope);
    world->GetPartitions()->RepostWalls(kAllWallsChanged);
}

// 0x6c0d2d
void cTSUserToolUndoableRoofAngle::SetChange(int32_t roofId, float slope, float pitch)
{
    mSlope = slope;
    mRoofId = roofId;
    const bool isOctagonal = RoofsOf(worldsvc::GetWorldDB())->GetRoof(roofId)->mType == kOctagonalType;
    mPreviousSlope = isOctagonal ? pitch : pitch + pitch;
}

void __fastcall cTSUserToolUndoableRoofAngleAdapters::SetChange(cTSUserToolUndoableRoofAngle *self, void *,
                                                                int32_t roofId, float slope, float pitch)
{
    self->SetChange(roofId, slope, pitch);
}
