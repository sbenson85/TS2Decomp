// cTSWinProcClothingDialog (src/ui/cTSWinProcClothingDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcClothingDialog.h"

#include "cas/cTSSkinBase.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimSystem.h"
#include "ui/GZWinHelpers.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinProcClothingThumbnail.h"
#include "ui/cTSWinSceneDBShape.h"
#include "ui/cTSWinSimView.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingDialog_vftable=??_7cTSWinProcClothingDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingDialog_grid_vftable=??_7cTSWinProcClothingDialog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingDialog_msgtarget_vftable=??_7cTSWinProcClothingDialog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingDialog_face_vftable=??_7cTSWinProcClothingDialog@@6BcITSWinProcClothingDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingDialog_objectdialog_vftable=??_7cTSWinProcClothingDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingDialog_Constructor=??0cTSWinProcClothingDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingDialog_Destructor=??1cTSWinProcClothingDialog@@UAE@XZ")

using namespace clothing;
using namespace nTSCASCore;
using Window = ifaces::cIGZWin;

namespace {

constexpr char kPlanDialog = '1';

constexpr uint32_t kCommandButtonClick = 0x287259f6;

// Windows of the script.
constexpr uint32_t kPropertiesWindow = 0xcc73d96;
constexpr uint32_t kSimViewWindow = 0x2cc7315a;
constexpr uint32_t kClosetTitle = 0xecc000aa; // which of the two shows says what the dialog is for
constexpr uint32_t kPlanTitle = 0xecc000ab;
constexpr uint32_t kThumbArea = 0x1006;

constexpr uint32_t kPartButtonCount = 3;

constexpr uint32_t kGridFlagsOff = cTSWinProcGrid::kFlagAllowHorizontalResizing |
                                   cTSWinProcGrid::kFlagAllowVerticalResizing | cTSWinProcGrid::kFlagResizeThumbArea;

constexpr uint32_t kOutfitChangedMessage = 0xe4; // with the GUID of the sim's object

constexpr int32_t kTryOnIndex = 6; // a category that is no outfit to change; everyday stands in

// The uniform a business hands its employees: a token of the lot's inventory whose properties are these.
constexpr uint32_t kUniformTokenGuid = 0x1085f757;
constexpr uint16_t kUniformTokenFlags = 9;
constexpr int16_t kUniformTokenKind = 2;
enum UniformProperty : int16_t {
    kUniformOwner = 0,
    kUniformFirstCost = 1, // of all pieces: ten thousands, then units
    kUniformSecondCost = 3,
    kUniformKind = 5,
    kUniformCategory = 9,
    kUniformCategoryIndex = 10,
    kUniformFirstPrice = 11, // of one piece
    kUniformSecondPrice = 12,
    kUniformKeys = 13, // the clothes, eight half words each
};
constexpr int32_t kPropertiesPerKey = 8;

uint32_t ButtonOfPart(uint32_t part)
{
    switch (part) {
    case kPartBottom: return cTSWinProcClothingDialog::kButtonBottoms;
    case kPartBody: return cTSWinProcClothingDialog::kButtonBodies;
    default: return cTSWinProcClothingDialog::kButtonTops;
    }
}

bool FirstPartKey(Outfit *outfit, uint32_t part, uint32_t category, Key &key)
{
    const KeyVector *keys = outfit->FindPartKeys(part, category);
    if (keys == nullptr || keys->empty()) return false;
    key = keys->front();
    return true;
}

bool ToneSuits(const Key &skinsTone, const Key &tone) { return IsZeroKey(skinsTone) || SameKey(skinsTone, tone); }

void SetCost(cITSInventoryToken *token, int16_t property, int32_t cost)
{
    token->SetProperty(property, static_cast<int16_t>(cost / kLocalPriceUnit));
    token->SetProperty(property + 1, static_cast<int16_t>(cost % kLocalPriceUnit));
}

// Keys fewer than the token already has leave the last of those where they are, as the original does.
void SetKeys(cITSInventoryToken *token, const KeyVector &keys)
{
    int16_t property = kUniformKeys;
    for (const Key &key : keys) {
        for (const uint32_t word : {key.type, key.group, key.instance, key.resource}) {
            token->SetProperty(property++, static_cast<int16_t>(word));
            token->SetProperty(property++, static_cast<int16_t>(word >> 16));
        }
    }
}

ifaces::cITSInventory *CurrentLotInventory()
{
    cITSGlobals *globals = TSGlobals();
    if (globals == nullptr || globals->GetGameStateController() == nullptr) return nullptr;
    auto *lot = static_cast<ifaces::cITSLotInfo *>(globals->GetGameStateController()->GetNeighborhoodSubInfo());
    return globals->GetNeighborhood()->GetLotInventory(lot->GetLotNumber());
}

} // namespace

cTSWinProcClothingDialog::cTSWinProcClothingDialog() {}

cTSWinProcClothingDialog::~cTSWinProcClothingDialog() noexcept {}

// 0x6cdba6
cIGZUnknown *__cdecl cTSWinProcClothingDialog::Create()
{
    return static_cast<cITSWinProcClothingDialog *>(new cTSWinProcClothingDialog);
}

bool cTSWinProcClothingDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcClothingDialog::kIid) {
        *ppv = static_cast<cITSWinProcClothingDialog *>(this);
    } else {
        return cTSWinProcGrid::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- Messages -------------------------------------------------------------------------------------------------------

bool cTSWinProcClothingDialog::OnGenMessage5(Window *window, WindowMessage *message)
{
    mDialogWindow = window;
    if (!mDialogWindow) return false;
    mProperties.LoadFromChild(reinterpret_cast<::cIGZWin *>(mDialogWindow.Get()), kPropertiesWindow);
    if (mIsPlan) {
        WindowRef title;
        if (mDialogWindow->GetChildInterfaceRecursive(kClosetTitle, ::cIGZWin::kIid, title.AsPPVoid())) title->Hide();
        if (mDialogWindow->GetChildInterfaceRecursive(kPlanTitle, ::cIGZWin::kIid, title.AsPPVoid())) {
            title->SetVisible(1);
        }
    }
    if (mDialogWindow->GetChildInterface(kSimViewWindow, cITSWinSimView::kIID, mSimView.AsPPVoid()) && mPerson) {
        ShowSim();
        if (mPart == kPartBottom) mPart = kPartTop;
        if (mPart == kPartTop || mPart == kPartBody) {
            GZWinEnableOnlyInRange(mDialogWindow.Get(), kButtonTops, kPartButtonCount, ButtonOfPart(mPart));
        }
        const bool hasSeparates = !mClothes[kTops].empty() && !mClothes[kBottoms].empty();
        SetWindowEnabled(mDialogWindow.Get(), kButtonTops, hasSeparates);
        SetWindowEnabled(mDialogWindow.Get(), kButtonBottoms, hasSeparates);
        SetWindowEnabled(mDialogWindow.Get(), kButtonBodies, !mClothes[kBodies].empty());
        mThumbnailScripts[kTops] = mProperties.GetNumber("kClothingBinTopsThumbnail", true);
        mThumbnailScripts[kBottoms] = mProperties.GetNumber("kClothingBinBottomsThumbnail", true);
        mThumbnailScripts[kBodies] = mProperties.GetNumber("kClothingBinBodyThumbnail", true);
    }
    cTSWinProcGrid::OnGenMessage5(window, message);
    SetFlags(kGridFlagsOff, false);
    return true;
}

void cTSWinProcClothingDialog::ShowSim()
{
    mOutfit->SetWearOverrides(false);
    mSimView->AsShape()->LoadLighting("ClothingDialog");
    mSimView->AsShape()->InitAnimation(nullptr);
    mSimView->AsShape()->SetRotationControl(true, false, mProperties.GetFloat("kUpAxisRotationSpeed"), 1.0f);
    const float fieldOfView = mProperties.GetFloat("kFOV");
    if (fieldOfView != 0.0f) mSimView->SetCameraAngle(fieldOfView);
    const float zoom = mProperties.GetFloat("kCameraTranslationFactor");
    if (zoom != 0.0f) mSimView->SetZoomFactor(zoom);
    mSimView->SetSim(mPerson.Get(), kCategoryTryOn, 0);
    TurnView(mSimView.Get(), mProperties);
}

bool cTSWinProcClothingDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mDialogWindow = nullptr;
    mSimView = nullptr;
    mPerson = nullptr;
    mProperties.mProperties.clear();
    return true;
}

bool cTSWinProcClothingDialog::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnGridCommand(window, message);
    if (message->param1 != cTSWinProcClothingThumbnail::kCommandThumbnailClick) {
        return cTSWinProcGrid::OnCommand(window, message);
    }
    if (message->param3 == 1) {
        mSelected[KindOfPart(mPart)] = message->param2;
        Dress(mPart);
    }
    SetPage(mCurrentPage); // the thumbnails again: only the selected one stays pressed
    return true;
}

bool cTSWinProcClothingDialog::OnGridCommand(Window *window, const WindowMessage *message)
{
    if (window == nullptr) return cTSWinProcGrid::OnGridCommand(window, message);
    uint32_t part;
    switch (message->param2) {
    case kButtonAccept: return AcceptChanges();
    case kButtonCancel: return CancelChanges();
    case kButtonTops: part = kPartTop; break;
    case kButtonBottoms: part = kPartBottom; break;
    case kButtonBodies: part = kPartBody; break;
    default: return cTSWinProcGrid::OnGridCommand(window, message);
    }
    GZWinEnableOnlyInRange(mDialogWindow.Get(), kButtonTops, kPartButtonCount, message->param2);
    if (mPart != part) {
        mPart = part;
        Dress(part);
        mCurrentPage = 0;
        UpdateLayout();
    }
    return true;
}

// ---- The grid -------------------------------------------------------------------------------------------------------

cTSWinProcClothingDialog::Kind cTSWinProcClothingDialog::KindOfPart(uint32_t part)
{
    switch (part) {
    case kPartBottom: return kBottoms;
    case kPartBody: return kBodies;
    default: return kTops;
    }
}

uint32_t cTSWinProcClothingDialog::GetItemCount()
{
    if (mPart != kPartTop && mPart != kPartBody && mPart != kPartBottom) return 0;
    return static_cast<uint32_t>(mClothes[KindOfPart(mPart)].size());
}

bool cTSWinProcClothingDialog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cITSWinProcClothingThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cITSWinProcClothingThumbnail::kIid, thumbnail.AsPPVoid())) return false;
    const Kind kind = KindOfPart(mPart);
    thumbnail->SetIndex(index);
    if (index < mClothes[kind].size()) thumbnail->SetKey(&mClothes[kind][index]);
    thumbnail->SetSelected(index == mSelected[kind]);
    return true;
}

bool cTSWinProcClothingDialog::CreateCell(Window *window, GridCell *cell)
{
    // ORIGINAL-BUG: bottoms are shown with the tops' script and whole-body outfits with the bottoms'; the script read for
    // whole-body outfits is never used (0x6cda49).
    const uint32_t script = mThumbnailScripts[mPart == kPartBody ? kBottoms : kTops];
    const cRZAutoRefCount<cITSWinProcClothingThumbnail> thumbnail(new cTSWinProcClothingThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    auto *parent = reinterpret_cast<::cIGZWin *>(window);
    if (script == 0 || !LoadUIScript(script, parent, procedure.Get(), nullptr, true)) return false;
    cell->mWindow = thumbnail->GetWindow();
    if (cell->mWindow) {
        mCellWidth = cell->mWindow->GetWidth();
        mCellHeight = cell->mWindow->GetHeight();
    }
    thumbnail->QueryInterface(1, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

void cTSWinProcClothingDialog::UpdateLayout()
{
    uint32_t rows = 1;
    uint32_t columns = 1;
    switch (mPart) {
    case kPartTop:
        rows = mProperties.GetNumber("kClothingBinNumTopRows", false);
        columns = mProperties.GetNumber("kClothingBinNumTopColumns", false);
        break;
    case kPartBody:
        rows = mProperties.GetNumber("kClothingBinNumBodyRows", false);
        columns = mProperties.GetNumber("kClothingBinNumBodyColumns", false);
        break;
    case kPartBottom:
        rows = mProperties.GetNumber("kClothingBinNumBottomRows", false);
        columns = mProperties.GetNumber("kClothingBinNumBottomColumns", false);
        break;
    default: break;
    }
    mThumbMarginX[0] = 0;
    mThumbMarginY[0] = 0;
    mRows[0] = rows;
    mMaxCells[0] = rows * columns;

    for (GridCell &cell : mCells) DestroyCell(&cell);
    mCells.clear();
    GridCell probe; // made for the size of its window
    if (CreateCell(mDialogWindow.Get(), &probe)) {
        if (probe.mWindow) {
            mCellWidth = probe.mWindow->GetWidth();
            mCellHeight = probe.mWindow->GetHeight();
        }
        DestroyCell(&probe);
    }
    MeasureLayoutMargins(mDialogWindow.Get(), kThumbArea, 0);
    cTSWinProcGrid::UpdateLayout();
}

// ---- The outfit -----------------------------------------------------------------------------------------------------

void cTSWinProcClothingDialog::TryOnSelected(Kind kind)
{
    static constexpr uint32_t kParts[kKindCount] = {kPartTop, kPartBottom, kPartBody};
    const uint32_t selected = mSelected[kind];
    if (selected < mClothes[kind].size()) mOutfit->AddPartKey(kParts[kind], kCategoryTryOn, mClothes[kind][selected]);
}

void cTSWinProcClothingDialog::Dress(uint32_t part)
{
    if (!mOutfit || !mPerson || !mSimView) return;
    for (const uint32_t cleared : {kPartTop, kPartBottom, kPartBody}) mOutfit->ClearPartKeys(cleared, kCategoryTryOn);
    if (part == kPartTop || part == kPartBottom) {
        TryOnSelected(kTops);
        TryOnSelected(kBottoms);
    } else if (part == kPartBody) {
        TryOnSelected(kBodies);
    }
    ShowTryOnParts(mSimView.Get(), mOutfit.Get(), part);
    TurnView(mSimView.Get(), mProperties);
}

bool cTSWinProcClothingDialog::HasChanges()
{
    return std::any_of(std::begin(kOutfitParts), std::end(kOutfitParts), [this](uint32_t part) {
        const KeyVector *worn = mOutfit->FindPartKeys(part, mCategory);
        const KeyVector *triedOn = mOutfit->FindPartKeys(part, kCategoryTryOn);
        if (worn == nullptr || triedOn == nullptr) return worn != triedOn;
        return std::any_of(worn->begin(), worn->end(), [triedOn](const Key &key) { return !Contains(*triedOn, key); });
    });
}

void cTSWinProcClothingDialog::WearTryOnClothes()
{
    for (const uint32_t part : kOutfitParts) {
        mOutfit->ClearPartKeys(part, mCategory);
        if (const KeyVector *keys = mOutfit->FindPartKeys(part, kCategoryTryOn)) {
            AddPartKeys(mOutfit.Get(), part, mCategory, *keys);
        }
    }
}

bool cTSWinProcClothingDialog::AcceptChanges()
{
    if (!mDialogWindow) return false;
    if (mOutfit) {
        if (mIsPlan) {
            StorePlan();
            mOutfit->SetWearOverrides(mOutfitFlag);
        } else {
            if (!HasChanges()) return CancelChanges();
            WearTryOnClothes();
            mOutfit->SetWearOverrides(mOutfitFlag);
            PersistSystem()->SaveResource(mOutfit.Get(), nullptr);
        }
    }
    const uint32_t simGuid = mPerson->GetSimObject()->GetObjectInfo()->GetGUID();
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kOutfitChangedMessage);
    message->SetData1(simGuid);
    As<ifaces::cIGZMessageServer>(GetCachedMessageServer())->MessageSend(message.Get());
    ServiceCallWithHeld(mDialogWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcClothingDialog::CancelChanges()
{
    if (!mDialogWindow) return false;
    if (mOutfit) mOutfit->SetWearOverrides(mOutfitFlag);
    ServiceCallWithHeld(mDialogWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

// ---- A business's uniform -------------------------------------------------------------------------------------------

// The owner's uniform for the same category and prices.
cITSInventoryToken *cTSWinProcClothingDialog::FindPlan(ifaces::cITSInventory *inventory, uint16_t owner)
{
    auto *tokens = reinterpret_cast<cITSInventory *>(inventory);
    const auto end = tokens->TokensEnd();
    for (auto token = tokens->TokensBegin(); token != end; ++token) {
        cITSInventoryToken *uniform = token->Get();
        if (uniform == nullptr || uniform->GetGuid() != kUniformTokenGuid) continue;
        const auto property = [uniform](int16_t index) { return static_cast<int16_t>(uniform->GetProperty(index)); };
        if (uniform->GetProperty(kUniformOwner) == owner && property(kUniformKind) == kUniformTokenKind &&
            static_cast<int16_t>(uniform->GetPropertyCount()) >= kUniformKeys &&
            property(kUniformCategoryIndex) == mCategoryIndex && property(kUniformFirstPrice) == mFirstPrice &&
            property(kUniformSecondPrice) == mSecondPrice) {
            return uniform;
        }
    }
    return nullptr;
}

// Returns how many more clothes the uniform has than before.
int32_t cTSWinProcClothingDialog::WritePlan(ifaces::cITSInventory *inventory, uint16_t owner, const KeyVector &keys)
{
    int32_t oldCount = 0;
    cRZAutoRefCount<cITSInventoryToken> uniform(FindPlan(inventory, owner));
    if (uniform) {
        oldCount = (static_cast<int16_t>(uniform->GetPropertyCount()) - kUniformKeys) / kPropertiesPerKey;
    } else {
        GZCOM()->GetClassObject(cTSInventoryToken::kClassId, cITSInventoryToken::kInterfaceId, uniform.AsPPVoid());
        uniform->SetGuid(kUniformTokenGuid);
        uniform->SetFlags(kUniformTokenFlags);
        uniform->AddProperty(static_cast<int16_t>(owner));
        reinterpret_cast<cITSInventory *>(inventory)->AddToken(uniform.Get());
    }
    const auto count = static_cast<int32_t>(keys.size());
    SetCost(uniform.Get(), kUniformFirstCost, mFirstPrice * count);
    SetCost(uniform.Get(), kUniformSecondCost, mSecondPrice * count);
    uniform->SetProperty(kUniformKind, kUniformTokenKind);
    uniform->SetProperty(kUniformCategory, static_cast<int16_t>(mCategory));
    uniform->SetProperty(kUniformCategoryIndex, static_cast<int16_t>(mCategoryIndex));
    uniform->SetProperty(kUniformFirstPrice, static_cast<int16_t>(mFirstPrice));
    uniform->SetProperty(kUniformSecondPrice, static_cast<int16_t>(mSecondPrice));
    SetKeys(uniform.Get(), keys);
    return count - oldCount;
}

void cTSWinProcClothingDialog::StorePlan()
{
    if (mTarget == nullptr || !mIsPlan) return;
    ifaces::cITSInventory *inventory = CurrentLotInventory();
    cRZAutoRefCount<cITSPerson> person;
    const uint16_t owner =
        mTarget->QueryInterface(cITSPerson::kIid, person.AsPPVoid()) ? person->GetSimRow() : uint16_t{0};
    KeyVector keys;
    for (const uint32_t part : kOutfitParts) AppendPartKeys(keys, mOutfit.Get(), part, kCategoryTryOn);
    const int32_t added = inventory != nullptr && owner != 0 ? WritePlan(inventory, owner, keys) : 0;
    mTarget->SetArgument(0, added);
}

// ---- cITSObjectDialog -----------------------------------------------------------------------------------------------

void cTSWinProcClothingDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcClothingDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    const auto &operand = *static_cast<const DialogOperand *>(parameters);
    mState = kIdle;
    mIsPlan = operand.mDialog == kPlanDialog;
    mCategoryIndex = 0;
    cITSGlobals *globals = mTarget != nullptr && object != nullptr ? TSGlobals() : nullptr;
    if (globals == nullptr) return;

    if (ifaces::GscObjectTable *objects = globals->GetObjectTable()) {
        mBoundObject = static_cast<cIGZUnknown *>(objects->FindObject(static_cast<int16_t>(object->GetObjectId())));
    }
    if (mBoundObject != nullptr) {
        mBoundObject->QueryInterface(cITSPerson::kIid, mPerson.AsPPVoid());
        mFirstPrice = 0;
        mSecondPrice = 0;
        if (mIsPlan) {
            ReadPlanParameters(As<ifaces::cTSTreeStackElem>(object), operand.mFirstLocal);
            mTarget->SetArgument(0, 0);
        } else {
            mCategoryIndex = mTarget->GetArgument(0);
        }
        if (mCategoryIndex == kTryOnIndex) mCategoryIndex = 0;
        mCategory = OutfitCategoryOfIndex(mCategoryIndex);
    }
    if (!mPerson) {
        mPerson = static_cast<cIUIBridgeSelection *>(globals->GetUIBridge())->GetSelectedPerson();
        mCategoryIndex = 0;
        mCategory = kCategoryCasual1;
    }
    if (mPerson && mPerson->GetSimObject()->GetObjectInfo() != nullptr) LoadOutfit();
    if (!mOutfit) return;

    Key worn[kKindCount]{};
    FindWornClothes(worn);
    if (mIsPlan) {
        OfferAllClothes(worn);
    } else {
        OfferOwnedClothes(worn);
    }
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody}) mOutfit->ClearPartKeys(part, kCategoryTryOn);
    if (mPart == kPartTop) {
        TryOnSelected(kTops);
        TryOnSelected(kBottoms);
    } else {
        TryOnSelected(kBodies);
    }
}

// The five locals of a plan: the category, then the low parts of the two prices, then the high parts.
void cTSWinProcClothingDialog::ReadPlanParameters(ifaces::cTSTreeStackElem *frame, uint32_t firstLocal)
{
    const auto hasLocal = [frame, firstLocal](uint32_t i) { return firstLocal + i < frame->GetLocalCount(); };
    const auto local = [frame, firstLocal](uint32_t i) { return static_cast<int16_t>(frame->GetLocal(firstLocal + i)); };
    if (hasLocal(0)) mCategoryIndex = local(0);
    if (hasLocal(1)) mFirstPrice = local(1) % kLocalPriceUnit;
    if (hasLocal(2)) mSecondPrice = local(2) % kLocalPriceUnit;
    if (hasLocal(3)) mFirstPrice += local(3) * kLocalPriceUnit;
    if (hasLocal(4)) mSecondPrice += local(4) * kLocalPriceUnit;
}

// The outfit of the person's object, wearing for the try-on what it wears for the category; for a plan, nothing.
bool cTSWinProcClothingDialog::LoadOutfit()
{
    const uint32_t group = mPerson->GetSimObject()->GetObjectInfo()->GetSourceFileRef()->GetGroup();
    const Key key{kOutfitTypeId, group, 1, 0};
    if (static_cast<uint8_t>(PersistSystem()->GetResource(&key.type, kOutfitIid, mOutfit.AsPPVoid(), 0, 0)) == 0) {
        return false;
    }
    mOutfitFlag = mOutfit->WearsOverrides();
    for (const uint32_t part : kOutfitParts) {
        mOutfit->ClearPartKeys(part, kCategoryTryOn);
        if (mIsPlan) continue;
        const KeyVector *worn = mOutfit->FindPartKeys(part, mCategory);
        if (worn != nullptr && mOutfit->ArePartsAvailable(worn)) AddPartKeys(mOutfit.Get(), part, kCategoryTryOn, *worn);
    }
    return true;
}

// What the sim wears for the category, and the part the dialog starts with.
void cTSWinProcClothingDialog::FindWornClothes(Key (&worn)[kKindCount])
{
    for (uint32_t &selected : mSelected) selected = 0;
    mPart = kPartBody;
    if (FirstPartKey(mOutfit.Get(), kPartTop, mCategory, worn[kTops])) mPart = kPartTop;
    FirstPartKey(mOutfit.Get(), kPartBottom, mCategory, worn[kBottoms]);
    if (FirstPartKey(mOutfit.Get(), kPartBody, mCategory, worn[kBodies])) mPart = kPartBody;
}

// A skin for the grid of its kind; the one the sim wears is the selected one.
void cTSWinProcClothingDialog::Offer(cITSSkinEntryBase *entry, const Key *worn)
{
    const uint32_t parts = entry->GetParts();
    Kind kind;
    if ((parts & kPartTop) != 0) {
        kind = kTops;
    } else if ((parts & kPartBottom) != 0) {
        kind = kBottoms;
    } else if ((parts & kPartBody) != 0) {
        kind = kBodies;
    } else {
        return;
    }
    const Key key = entry->GetKey();
    mClothes[kind].push_back(key);
    if (worn != nullptr && SameKey(key, worn[kind])) mSelected[kind] = static_cast<uint32_t>(mClothes[kind].size()) - 1;
}

// For a plan: every skin of the game that suits the sim but what it wears.
void cTSWinProcClothingDialog::OfferAllClothes(const Key (&worn)[kKindCount])
{
    mPart = kPartBody;
    CASItemVector items;
    CASSystem()->QueryFragments(nullptr, &items, mOutfit->GetAges(), mOutfit->GetGenders(),
                                AsSkinKey(mOutfit->GetSkinTone()), AsSkinKey(mOutfit->GetHairTone()),
                                mOutfit->GetSpecies(), 0xffffffff, mCategory, 0xfffffffe, 0);
    for (const CASItem &item : items) {
        auto *skin = static_cast<cITSSkinEntry *>(item.refs[CASItem::kRefBinSkin].Get());
        if (skin == nullptr) continue;
        cITSSkinEntryBase *entry = skin->GetSkinEntryBase();
        const Key key = entry->GetKey();
        const auto isKey = [&key](const Key &other) { return SameKey(key, other); };
        if (std::none_of(std::begin(worn), std::end(worn), isKey)) Offer(entry, nullptr);
    }
}

bool cTSWinProcClothingDialog::Suits(cITSSkinEntry *skin)
{
    cITSSkinEntryBase *entry = skin->GetSkinEntryBase();
    if ((entry->GetAge() & mOutfit->GetAges()) == 0 || (entry->GetGender() & mOutfit->GetGenders()) == 0 ||
        (entry->GetSpecies() & mOutfit->GetSpecies()) == 0) {
        return false;
    }
    const uint32_t categories = skin->GetCategory();
    if (mCategory != 0 && categories != 0 && (mCategory & categories) == 0) return false;
    return ToneSuits(*skin->GetSkinTone(), *mOutfit->GetSkinTone()) &&
           ToneSuits(*skin->GetHairTone(), *mOutfit->GetHairTone());
}

void cTSWinProcClothingDialog::OfferOwnedClothes(const Key (&worn)[kKindCount])
{
    cITSFamily *family = mPerson ? FamilyOf(mPerson.Get()) : nullptr;
    if (family == nullptr) return;
    for (const Key &key : OwnedClothes(family)) {
        SkinEntryRef skin;
        if (LoadSkin(key, skin) && Suits(skin.Get())) Offer(skin->GetSkinEntryBase(), worn);
    }
}

bool cTSWinProcClothingDialog::LoadWindows()
{
    return !mDialogWindow && LoadDialogWindow(kScriptInstance, static_cast<cRZWinProc4 *>(this));
}

bool cTSWinProcClothingDialog::Show()
{
    LoadWindows();
    bool shown = false;
    auto *winMgr =
        mDialogWindow && !mBusy ? static_cast<ifaces::cIGZWinMgr *>(GetCachedWinMgr()) : nullptr;
    if (winMgr != nullptr) {
        mBusy = true;
        mState = kOpen;
        vacation_ui::CenterInMainWindow(winMgr, mDialogWindow.Get());
        auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (toolbar != nullptr) toolbar->PushPause();
        UpdateLayout();
        winMgr->DoModal(mDialogWindow.Get());
        mDialogWindow->Teardown();
        if (toolbar != nullptr) toolbar->PopPause();
        shown = true;
    }
    mBusy = false;
    return shown;
}

void cTSWinProcClothingDialog::Accept()
{
    CancelChanges();
    mState = kClosed;
}

cRZString &cTSWinProcClothingDialog::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcClothingDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
uint32_t __fastcall Adapters::GetItemCount(Self *self) { return self->Self::GetItemCount(); }
bool __fastcall Adapters::PopulateCell(Self *self, void *, GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
bool __fastcall Adapters::CreateCell(Self *self, void *, Window *window, GridCell *cell)
{
    return self->Self::CreateCell(window, cell);
}
bool __fastcall Adapters::OnGridCommand(Self *self, void *, Window *window, const WindowMessage *message)
{
    return self->Self::OnGridCommand(window, message);
}
void __fastcall Adapters::UpdateLayout(cITSWinProcGrid *face) { static_cast<Self *>(face)->Self::UpdateLayout(); }
void __fastcall Adapters::Dress(Self *self, void *, uint32_t part) { self->Self::Dress(part); }
bool __fastcall Adapters::LoadWindows(Self *self) { return self->Self::LoadWindows(); }
bool __fastcall Adapters::AcceptChanges(Self *self) { return self->Self::AcceptChanges(); }
bool __fastcall Adapters::CancelChanges(Self *self) { return self->Self::CancelChanges(); }
void __fastcall Adapters::SetTarget(Face *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(Face *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Accept(Face *face) { static_cast<Self *>(face)->Self::Accept(); }
void __fastcall Adapters::MarkClosed(Face *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(Face *face) { return &static_cast<Self *>(face)->Self::GetName(); }
void __fastcall Adapters::StorePlan(Self *self) { self->StorePlan(); }
