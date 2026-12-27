// The tool for railings on stairs (src/ts/cTSUserToolStairsRailing.h). Built for size, as the original is.
#include "ts/cTSUserToolStairsRailing.h"

#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "sg/cObject.h"
#include "ts/BuildToolParts.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSObjectGroup.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "ui/cTSWinSceneGraph.h"

namespace {

constexpr uint32_t kMouseLeft = 6;
constexpr uint32_t kCursorRailing = 0x3a;
constexpr int32_t kNoGroup = -1;

// ObjectKind's answers for stairs.
constexpr int32_t kStairs = 10;
constexpr int32_t kModularStairs = 11;
constexpr int32_t kModularStairsEnd = 12;

bool IsModular(int32_t kind) { return kind == kModularStairs || kind == kModularStairsEnd; }

} // namespace

// 0x6b2c5a
cTSUserToolStairsRailing::cTSUserToolStairsRailing() : mMode(kAddRailing), mOnRightSide(true), mPrice(0)
{
    SetButtonMask(1);
}

// 0x6b2ca7
cTSUserToolStairsRailing::~cTSUserToolStairsRailing() noexcept = default;

// 0x6b304f
cIGZUnknown *__cdecl cTSUserToolStairsRailing::Create() { return new cTSUserToolStairsRailing; }

// 0x6b3081
uint32_t cTSUserToolStairsRailing::UnidentifiedSlot15() { return kClassId; }

// 0x6b3087
bool cTSUserToolStairsRailing::Init(uint32_t a1)
{
    cTSUserToolBuyBuild::Init(a1);
    if (!mRecord) undorecords::Renew(mRecord, mUndoManager);
    buildtools::TakePrice(TSGlobals()->GetCatalog(), kClassId, &mPrice);
    mCursorBefore = mSceneGraphWin->GetCursorAtPriority(0);
    mSceneGraphWin->SetCursor(kCursorRailing);
    return true;
}

// 0x6b32f7
bool cTSUserToolStairsRailing::Shutdown()
{
    if (mRecord) {
        mRecord->Shutdown();
        mRecord = nullptr;
    }
    mStairs = nullptr;
    mSceneGraphWin->SetCursor(mCursorBefore);
    return true;
}

// 0x6b3330
void cTSUserToolStairsRailing::UnidentifiedSlot11(uint32_t command)
{
    switch (static_cast<int16_t>(command)) {
    case 1:
    case 3: mMode = kAddRailing; break;
    case 2:
    case 4: mMode = kRemoveRailing; break;
    }
    mRecord->Commit();
}

// 0x6b3112
void cTSUserToolStairsRailing::OnButtonEvent(uint32_t eventType, const int32_t *pos)
{
    if (eventType == kMouseLeft) return;
    toolindicators::HideCost(this);
    mStairs = nullptr;

    float point[3];
    nTSSG::cIObject *const model = PickObjectNear(pos[0], pos[1], point, nullptr);
    ifaces::cTSObject *const object = model ? model->GetOwner() : nullptr;
    if (!object) return;
    const int32_t kind = object->ObjectKind();
    if (kind != kStairs && !IsModular(kind)) return;
    mStairs = object;
    // The two kinds face opposite ways.
    mOnRightSide = kind == kStairs ? !IsRightOf(object, point) : IsRightOf(object, point);
}

// 0x6b31a4
void cTSUserToolStairsRailing::OnEventDown(const int32_t *) { Preview(); }

// 0x6b3262
void cTSUserToolStairsRailing::OnEventMove(const int32_t *)
{
    if (!mUnidentified4C) Preview();
}

// 0x6b31bb
void cTSUserToolStairsRailing::OnEventUp(const int32_t *pos)
{
    cTSUserToolBuyBuild::OnEventUp(pos);
    if (!mRecord || mRecord->mSwaps.empty()) return;
    if (UserToolBuyBuildHelpers::CanAfford(mRecord->GetTotalCost())) {
        PushUndoable(mRecord.Get());
        mRecord = nullptr;
        buildtools::PlaySoundKey(ts2_rva_10de620);
        undorecords::Renew(mRecord, mUndoManager);
    } else {
        ShowErrorTooltip(false);
        mRecord->Commit();
    }
}

// 0x6b3029
void cTSUserToolStairsRailing::OnDeactivateTool()
{
    if (mRecord) mRecord->Commit();
    mStairs = nullptr;
    toolindicators::HideCost(this);
}

// 0x6b2d15
void cTSUserToolStairsRailing::UnidentifiedSlot50()
{
    if (mRecord) mRecord->Commit();
}

// 0x6b3361
void cTSUserToolStairsRailing::Preview()
{
    mRecord->Commit();
    ChangeStairs();
    if (mStairs) toolindicators::ShowCost(this, mRecord->GetTotalCost());
}

// 0x6b2dc8
void cTSUserToolStairsRailing::ChangeStairs()
{
    if (!mStairs) return;
    const int32_t groupIndex = mStairs->GetGroupIndex();
    if (groupIndex == kNoGroup) {
        if (!placementrules::HasContents(mStairs.Get())) ChangePiece(mStairs.Get());
        return;
    }

    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    auto *const group = As<cITSObjectGroup>(objects->GetObjectGroup(groupIndex));
    if (!group) return;
    std::vector<ifaces::cTSObject *> pieces;
    const int32_t count = group->GetMemberCount();
    for (int32_t i = 0; i < count; ++i) {
        auto *const member = static_cast<ifaces::cTSObject *>(objects->FindObject(group->GetMemberId(i)));
        if (!member || !IsModular(member->ObjectKind())) continue;
        if (placementrules::HasContents(member)) return;
        pieces.push_back(member);
    }
    for (ifaces::cTSObject *const piece : pieces) ChangePiece(piece);
}

// 0x6b2d22
void cTSUserToolStairsRailing::ChangePiece(ifaces::cTSObject *stairs)
{
    const int16_t onThisSide = mOnRightSide ? kRightRailing : kLeftRailing;
    const int16_t onOtherSide = mOnRightSide ? kLeftRailing : kRightRailing;
    int16_t before = cTSUserToolUndoableObjectModelSwap::GetModel(stairs);
    if (before == 0) before = stairs->ObjectKind() == kStairs ? kBothRailings : kNoRailings;

    if (mMode == kAddRailing) {
        if (before == onThisSide || before == kBothRailings) return;
        mRecord->SwapModel(stairs, before, before == kNoRailings ? onThisSide : kBothRailings, mPrice);
    } else {
        if (before != onThisSide && before != kBothRailings) return;
        mRecord->SwapModel(stairs, before, before == kBothRailings ? onOtherSide : kNoRailings, -mPrice);
    }
}

// 0x6b3279
bool cTSUserToolStairsRailing::IsRightOf(ifaces::cTSObject *stairs, const float *position)
{
    const int32_t facing = stairs->GetFacingNotch();
    float middle[3];
    stairs->GetDefinitionKey(middle);
    switch (facing) {
    case 0: return middle[0] > position[0];
    case 2: return middle[1] > position[1];
    case 4: return middle[0] <= position[0];
    case 6: return middle[1] <= position[1];
    }
    return true;
}
