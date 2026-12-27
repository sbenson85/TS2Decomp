// cTSWinProcSewClothingDialog (src/ui/cTSWinProcSewClothingDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcSewClothingDialog.h"

#include "cas/cTSBinInfo.h"
#include "cas/cTSSkinFilters.h"
#include "game/vtable.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZWin.h"           // SetChildFlagNotify
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/HexParse.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "sg/cIPerson.h"
#include "sg/cObject.h" // cIEdithObjectAggregate
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ui/GZWinHelpers.h"
#include "ui/MotiveSimKinds.h"
#include "ui/SewingDialogShared.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinSceneDBShape.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString
#include "ui/cTSWinSimView.h"

#include <algorithm>
#include <iterator>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSewClothingDialog_vftable=??_7cTSWinProcSewClothingDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSewClothingDialog_face_vftable=??_7cTSWinProcSewClothingDialog@@6BcITSWinProcSewClothingDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSewClothingDialog_objectdialog_vftable=??_7cTSWinProcSewClothingDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcSewClothingDialog_Constructor=??0cTSWinProcSewClothingDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSewClothingDialog_Destructor=??1cTSWinProcSewClothingDialog@@UAE@XZ")

using namespace clothing;
using namespace nTSCASCore;
using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kCommandButtonClick = 0x287259f6;

// Windows of the script.
constexpr uint32_t kPropertiesWindow = 0xcc73d96;
constexpr uint32_t kSimViewWindow = 0x2cc7315a;
constexpr uint32_t kTotalWindow = 0xaccdf819;

constexpr uint32_t kPartButtonCount = 3;
constexpr uint32_t kGenderButtonCount = 2;
constexpr uint32_t kTabCount = 2;

// The buttons told which window is the dialog's.
constexpr uint32_t kButtons[] = {
    cTSWinProcSewClothingDialog::kButtonTops,
    cTSWinProcSewClothingDialog::kButtonBottoms,
    cTSWinProcSewClothingDialog::kButtonBodies,
    0x200, // the ages
    0x201,
    0x202,
    0x203,
    0x204,
    0x205,
    0x400, // the genders
    0x401,
};

// The ages the buttons from kFirstAgeButton on stand for.
constexpr uint32_t kAges[] = {kAgeToddler, kAgeChild, kAgeTeen, kAgeAdult, kAgeElder, kAgeYoungAdult};
constexpr uint32_t kAgeButtonCount = 6;
constexpr uint32_t kAdultAgeButton = 0x203;
constexpr uint32_t kGenders[] = {1, 2};

constexpr uint32_t kDefaultClothesFlag = 4; // of a skin: may be worn by a sim nothing is chosen for
constexpr uint32_t kUnwantedHairFlags = 0xb;

// The collection of clothes that only the machine has.
constexpr Key kSewingBin = {0x6c4f359d, 0x4f184aa9, 0xf43b4e92, 0};
constexpr uint32_t kClothesBinType = 0x80;

uint32_t ButtonOfPart(uint32_t part)
{
    switch (part) {
    case kPartBottom: return cTSWinProcSewClothingDialog::kButtonBottoms;
    case kPartBody: return cTSWinProcSewClothingDialog::kButtonBodies;
    default: return cTSWinProcSewClothingDialog::kButtonTops;
    }
}

uint32_t ButtonOfAge(uint32_t age)
{
    const auto *const found = std::find(std::begin(kAges), std::end(kAges), age);
    if (found == std::end(kAges)) return kAdultAgeButton;
    return cTSWinProcSewClothingDialog::kFirstAgeButton + static_cast<uint32_t>(found - std::begin(kAges));
}

const char *ZoomPropertyOfAge(uint32_t age)
{
    switch (age) {
    case kAgeToddler: return "kToddlerCameraTranslationFactor";
    case kAgeChild: return "kChildCameraTranslationFactor";
    default: return "kAdultCameraTranslationFactor";
    }
}

// The outfit category the machine's script means by a number; the same ten higher.
uint32_t CategoryOfNumber(int32_t number)
{
    switch (number) {
    case 2:
    case 12: return kCategorySwimwear;
    case 3:
    case 13: return kCategoryAthletic;
    case 4:
    case 14: return kCategoryFormal;
    case 5:
    case 15: return kCategorySleepwear;
    case 6:
    case 16: return kCategoryUnderwear;
    default: return kCategoryCasual1;
    }
}

// The hair colour a sim tries the clothes on with: black, or grey for an elder.
Key HairToneOfAge(uint32_t age)
{
    Key hairTone;
    hexparse::ParseGuidText(&hairTone, age == kAgeElder ? "00000005-0000-0000-0000-000000000000"
                                                        : "00000001-0000-0000-0000-000000000000");
    return hairTone;
}

// A sim's body, held for a while. It is counted through its aggregate; cIPerson has two bases with a count.
class PersonModelRef {
public:
    PersonModelRef() = default;
    PersonModelRef(const PersonModelRef &) = delete;
    PersonModelRef &operator=(const PersonModelRef &) = delete;
    ~PersonModelRef()
    {
        if (mModel != nullptr) static_cast<cIEdithObjectAggregate *>(Get())->Release();
    }
    void **AsPPVoid() { return &mModel; }
    nTSSG::cIPerson *Get() const { return static_cast<nTSSG::cIPerson *>(mModel); }

private:
    void *mModel = nullptr;
};

// The skins of a collection of clothes (of all of them without one) into the grid.
void AddKeysOf(cITSWinProcSewClothingGrid *grid, const CASItemVector &items)
{
    for (const CASItem &item : items) {
        auto *skin = static_cast<cITSSkinEntry *>(item.refs[CASItem::kRefBinSkin].Get());
        if (skin == nullptr) continue;
        const Key key = skin->GetSkinEntryBase()->GetKey();
        grid->AddKey(&key);
    }
}

} // namespace

cITSWinProcSewClothingDialog *__cdecl CreateSewClothingDialog() { return new cTSWinProcSewClothingDialog; }

cTSWinProcSewClothingDialog::cTSWinProcSewClothingDialog() {}

cTSWinProcSewClothingDialog::~cTSWinProcSewClothingDialog() noexcept {}

bool cTSWinProcSewClothingDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcSewClothingDialog::kIid) {
        *ppv = static_cast<cITSWinProcSewClothingDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcSewClothingDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mProperties.LoadFromChild(reinterpret_cast<::cIGZWin *>(mWindow.Get()), kPropertiesWindow);
    if (mWindow->GetChildInterface(kSimViewWindow, cITSWinSimView::kIID, mSimView.AsPPVoid()) && mOutfit) SetUpSimView();

    for (const uint32_t id : kButtons) {
        if (Window *button = FindChild(mWindow.Get(), id)) SetUserDataOfTree(button, mWindow.Get());
    }
    for (const uint32_t age : kAges) {
        const bool offered = CASSystem()->HasFragments(age, -1, kClothes, GetCategory(), nullptr, nullptr, mSpecies);
        SetWindowEnabled(mWindow.Get(), ButtonOfAge(age), offered);
    }

    cRZAutoRefCount<cIGZWinProcHost> host;
    if (mWindow->GetChildInterface(kGridWindow, cIGZWinProcHost::kIID, host.AsPPVoid())) SetUpGrid(host.Get());
    return true;
}

void cTSWinProcSewClothingDialog::SetUpSimView()
{
    mSimView->AsShape()->LoadLighting("ClothingPurchaseDialog");
    mSimView->AsShape()->InitAnimation(nullptr);
    mSimView->AsShape()->SetRotationControl(true, false, mProperties.GetFloat("kUpAxisRotationSpeed"), 1.0f);
    const float fieldOfView = mProperties.GetFloat("kFOV");
    if (fieldOfView != 0.0f) mSimView->SetCameraAngle(fieldOfView);
}

// The machine's own collection first, then the clothes everyone can have.
void cTSWinProcSewClothingDialog::SetUpGrid(cIGZWinProcHost *host)
{
    mGrid = new cTSWinProcSewClothingGrid;
    mGrid->SetPart(mPart);
    mGrid->SetAllowDeselect(false);
    mGrid->SetShowAll(false);
    mGrid->SetMultiSelect(false);
    mGrid->SetSelectWorn(true);
    mGrid->SetOwner(this);

    cRZAutoRefCount<cITSBinInfo> bin;
    const bool hasBin = static_cast<uint8_t>(PersistSystem()->GetResource(&kSewingBin.type, cITSBinInfo::kInterfaceId,
                                                                          bin.AsPPVoid(), 0, 0)) != 0;
    if (hasBin && bin->GetTypeMask() == kClothesBinType) {
        CASItemVector items;
        CASSystem()->QueryFragments(bin.Get(), &items, 0xffffffff, -1, nullptr, nullptr, 0xffffffff, 0xffffffff,
                                    GetCategory(), 0xffffffff, 0);
        AddKeysOf(mGrid.Get(), items);
    }
    CASItemVector items;
    CASSystem()->QueryFragments(nullptr, &items, 0xffffffff, -1, nullptr, nullptr, mSpecies, 0xffffffff, GetCategory(),
                                0xfffffffe, 0);
    AddKeysOf(mGrid.Get(), items);
    host->SetWinProc(mGrid->GetWinProc());
}

bool cTSWinProcSewClothingDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mOutfit = nullptr;
    mSimView = nullptr;
    mGrid = nullptr;
    mOwned.clear();
    mProperties.mProperties.clear();
    return true;
}

bool cTSWinProcSewClothingDialog::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcSewClothingDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    const uint32_t id = message->param2;
    if (id - kFirstAgeButton < kAgeButtonCount) {
        mAges = kAges[id - kFirstAgeButton];
        return AgeOrGenderChanged();
    }
    if (id - kFirstGenderButton < kGenderButtonCount) {
        mGenders = kGenders[id - kFirstGenderButton];
        return AgeOrGenderChanged();
    }
    switch (id) {
    case kButtonAccept: return AcceptChanges();
    case kButtonCancel: return CancelChanges();
    case kButtonTops: mPart = kPartTop; break;
    case kButtonBottoms: mPart = kPartBottom; break;
    case kButtonBodies: mPart = kPartBody; break;
    case kTabClothes: mTab = id; break;
    default: return false;
    }
    LayoutGrid();
    UpdateControls();
    return id == kTabClothes ? ShowTab(kGridWindow) : true;
}

bool cTSWinProcSewClothingDialog::LoadWindows()
{
    return !mWindow && LoadDialogWindow(kScriptInstance, static_cast<cRZWinProc4 *>(this));
}

bool cTSWinProcSewClothingDialog::ShowTab(uint32_t host)
{
    if (!mWindow) return false;
    if (mGrid) mGrid->Refresh();
    SetChildFlagNotify(mWindow.Get(), host, 1, 1);
    return true;
}

void cTSWinProcSewClothingDialog::LayoutGrid()
{
    if (mTab != kTabClothes || !mGrid) return;
    const auto layOut = [this](const char *thumbnail, const char *rows, const char *columns) {
        mGrid->SetThumbnailScript(mProperties.GetNumber(thumbnail, true));
        mGrid->SetLayout(mProperties.GetNumber(rows, false), mProperties.GetNumber(columns, false));
    };
    if (mPart == kPartTop) {
        layOut("kClothingBinTopsThumbnail", "kClothingBinNumTopRows", "kClothingBinNumTopColumns");
    } else if (mPart == kPartBody) {
        layOut("kClothingBinBodyThumbnail", "kClothingBinNumBodyRows", "kClothingBinNumBodyColumns");
    } else if (mPart == kPartBottom) {
        layOut("kClothingBinBottomsThumbnail", "kClothingBinNumBottomRows", "kClothingBinNumBottomColumns");
    }
    mGrid->SetPart(mPart);
    mGrid->Refresh();
}

// ---- The controls ---------------------------------------------------------------------------------------------------

// Whether the grid has any of the parts for the age and gender shown.
bool cTSWinProcSewClothingDialog::GridHasKeys(uint32_t parts)
{
    KeyVector keys;
    mGrid->GetKeys(&keys, parts, mOutfit->GetAges(), mOutfit->GetGenders());
    return !keys.empty();
}

void cTSWinProcSewClothingDialog::EnableAccept(bool enabled)
{
    if (mWindow) SetWindowEnabled(mWindow.Get(), kButtonAccept, enabled);
}

void cTSWinProcSewClothingDialog::UpdateControls()
{
    if (!mWindow) return;
    constexpr int32_t kTotal = 0; // the shop's dialog has its cart's here
    UpdatePartButtons();
    UpdateSimButtons();
    EnableAccept(kTotal < mFunds);
    UpdateTotal(kTotal);
    GZWinEnableOnlyInRange(mWindow.Get(), kTabClothes, kTabCount, mTab);
}

void cTSWinProcSewClothingDialog::UpdatePartButtons()
{
    const bool isStocked = mGrid && mOutfit;
    const bool hasTops = !isStocked || GridHasKeys(kPartTop);
    const bool hasBottoms = !isStocked || GridHasKeys(kPartBottom);
    const bool hasBodies = !isStocked || GridHasKeys(kPartBody);
    SetWindowEnabled(mWindow.Get(), kButtonTops, hasTops);
    SetWindowEnabled(mWindow.Get(), kButtonBottoms, hasBottoms);
    SetWindowEnabled(mWindow.Get(), kButtonBodies, hasBodies);
    GZWinEnableOnlyInRange(mWindow.Get(), kButtonTops, kPartButtonCount, ButtonOfPart(mPart));
    const bool showButtons = mHasSeparates && hasTops && hasBottoms; // else there is nothing to choose between
    for (const uint32_t button : {kButtonTops, kButtonBottoms, kButtonBodies}) {
        SetChildFlagNotify(mWindow.Get(), button, showButtons, 1);
    }
}

void cTSWinProcSewClothingDialog::UpdateSimButtons()
{
    GZWinEnableOnlyInRange(mWindow.Get(), kFirstAgeButton, kAgeButtonCount, ButtonOfAge(mAges));
    GZWinEnableOnlyInRange(mWindow.Get(), kFirstGenderButton, kGenderButtonCount,
                           kFirstGenderButton + (mGenders == kGenders[1]));
    const float zoom = mProperties.GetFloat(ZoomPropertyOfAge(mAges));
    if (zoom != 0.0f) mSimView->SetZoomFactor(zoom);
}

// The total in the caption its window came with, which is kept the first time.
void cTSWinProcSewClothingDialog::UpdateTotal(int32_t total)
{
    Window *window = FindChild(mWindow.Get(), kTotalWindow);
    if (window == nullptr) return;
    if (mTotalFormat.IsEqual("", 0xffffffff, true)) {
        mTotalFormat = static_cast<cIGZString *>(window->GetCaption())->ToChar();
    }
    const cRZString money(*UIMakeMoneyString(total));
    cRZString caption;
    caption.Sprintf(mTotalFormat.ToChar(), money.ToChar());
    window->SetCaption(static_cast<cIGZString *>(&caption));
}

// ---- Trying on ------------------------------------------------------------------------------------------------------

cTSWinProcSewClothingDialog::KeyList &cTSWinProcSewClothingDialog::SelectedOfPart(uint32_t part)
{
    switch (part) {
    case kPartBottom: return mSelectedBottoms;
    case kPartBody: return mSelectedBodies;
    default: return mSelectedTops;
    }
}

void cTSWinProcSewClothingDialog::SelectionChanged(bool forgetOtherParts)
{
    if (forgetOtherParts) {
        mSelectedTops.clear();
        mSelectedBottoms.clear();
        mSelectedBodies.clear();
    }
    if (!mGrid) return;
    KeyVector selected;
    mGrid->GetSelected(&selected);
    SelectedOfPart(mPart).assign(selected.begin(), selected.end());
    Dress(mPart);
    UpdateControls();
}

Key cTSWinProcSewClothingDialog::PickDefaultKey(uint32_t part)
{
    Key picked{};
    if (!mGrid) return picked;
    KeyVector keys;
    mGrid->GetKeys(&keys, part, mOutfit->GetAges(), mOutfit->GetGenders());
    if (keys.empty()) return picked;
    const auto isDefault = [](const Key &key) {
        SkinEntryRef skin;
        return FindSkin(key, skin) && (skin->GetSkinEntryBase()->GetFlags() & kDefaultClothesFlag) != 0;
    };
    const auto found = std::find_if(keys.begin(), keys.end(), isDefault);
    picked = found != keys.end() ? *found : keys.front();
    mOutfit->AddPartKey(part, kCategoryTryOn, picked);
    return picked;
}

// What is selected of a part, else the default for it, which `select` then selects in the grid.
void cTSWinProcSewClothingDialog::TryOnPart(uint32_t part, bool select)
{
    const KeyList &selected = SelectedOfPart(part);
    for (const Key &key : selected) mOutfit->AddPartKey(part, kCategoryTryOn, key);
    if (!selected.empty() || !mGrid) return;
    const KeyVector picked(1, PickDefaultKey(part));
    if (select) mGrid->SelectKeys(&picked);
}

// The sim's hair as it is for the age and gender shown.
void cTSWinProcSewClothingDialog::TryOnHair()
{
    SkinEntryRef hair;
    if (!CASSystem()->LoadResource(AsSkinKey(&mHair), cITSSkinEntry::kInterfaceId, hair.AsPPVoid())) return;
    auto *fitting = static_cast<cITSSkinEntry *>(
        CASSystem()->FindSkinPart(kPartHair, hair.Get(), mOutfit->GetAges(), mOutfit->GetGenders(),
                                  AsSkinKey(mOutfit->GetSkinTone()), AsSkinKey(mOutfit->GetHairTone()), 0));
    if (fitting != nullptr) mOutfit->SetPartKey(kPartHair, kCategoryTryOn, fitting->GetSkinEntryBase()->GetKey());
}

void cTSWinProcSewClothingDialog::Dress(uint32_t part)
{
    if (!mOutfit || !mSimView) return;
    mOutfit->SetSpecies(mSpecies);
    mOutfit->SetAges(mAges);
    mOutfit->SetGenders(mGenders);
    mOutfit->SetFitness(0);
    SetSkinTone(mOutfit.Get(), DefaultSkinTone());
    mOutfit->SetHairTone(HairToneOfAge(mAges));
    mOutfit->SelectDefaultSkeleton();
    mOutfit->ClearAllPartKeys();
    mOutfit->SelectSkinToneParts();
    mOutfit->SetValidParts(0xffffffff);
    TryOnHair();

    if (part == kPartTop || part == kPartBottom) {
        TryOnPart(kPartTop, part == kPartTop);
        TryOnPart(kPartBottom, part == kPartBottom);
    } else if (part == kPartBody) {
        TryOnPart(kPartBody, true);
    }

    if (!mRebuildSim) {
        ShowTryOnParts(mSimView.Get(), mOutfit.Get(), part);
    } else {
        if (mOutfit->HasPartKeys(part, kCategoryTryOn, false)) {
            mSimView->SetOutfit(mOutfit.Get(), kCategoryTryOn, 0, true);
        } else {
            mSimView->AsShape()->SetShapeNodeSimple(nullptr, 0);
        }
        mRebuildSim = false;
    }
    TurnView(mSimView.Get(), mProperties);
}

bool cTSWinProcSewClothingDialog::AgeOrGenderChanged()
{
    if (mOutfit) {
        mOutfit->SetSpecies(mSpecies);
        mOutfit->SetAges(mAges);
        mOutfit->SetGenders(mGenders);
    }
    mRebuildSim = true;
    if (mGrid && mOutfit && (mPart == kPartTop || mPart == kPartBottom) && !GridHasKeys(mPart)) mPart = kPartBody;
    LayoutGrid();
    SelectionChanged(true);
    return true;
}

// ---- The choice -----------------------------------------------------------------------------------------------------

bool cTSWinProcSewClothingDialog::StoreChoice()
{
    if (!mGrid) return true;
    KeyVector selected;
    mGrid->GetSelected(&selected);
    for (const Key &key : selected) {
        SkinEntryRef skin;
        if (FindSkin(key, skin)) sewing::StoreSkinKey(mTarget, key);
    }
    mGrid->LayoutCells();
    UpdateControls();
    return true;
}

bool cTSWinProcSewClothingDialog::AcceptChanges()
{
    if (!mWindow) return false;
    StoreChoice();
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcSewClothingDialog::CancelChanges()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

// ---- cITSObjectDialog -----------------------------------------------------------------------------------------------

void cTSWinProcSewClothingDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcSewClothingDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    mState = kIdle;
    cITSGlobals *globals = mTarget != nullptr && object != nullptr ? TSGlobals() : nullptr;
    if (globals == nullptr) return;

    if (ifaces::GscObjectTable *objects = globals->GetObjectTable()) {
        mBoundObject = static_cast<cIGZUnknown *>(objects->FindObject(static_cast<int16_t>(object->GetObjectId())));
    }
    int32_t category;
    if (mIsPlan) {
        const auto &operand = *static_cast<const DialogOperand *>(parameters);
        category = ReadPlanParameters(As<ifaces::cTSTreeStackElem>(object), operand.mFirstLocal);
        mTarget->SetArgument(0, 0);
    } else {
        category = mTarget->GetArgument(0);
        if (category > 10) category -= 10;
        mPrice = mTarget->GetArgument(2);
        mStockLeft = 0;
        mStockMax = 0;
    }
    mHasSeparates = false;
    mPart = kPartBody;
    mCategory = CategoryOfNumber(category);

    sewing::CreateOutfit(mOutfit);
    mOutfit->SetPartValues(kPartFace, 0x80);
    cRZAutoRefCount<cITSPerson> person;
    if (globals->GetFamilyManager() != nullptr && mTarget->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) {
        BindSim(person.Get());
    }
}

// The locals of a plan: the category, the price below ten thousand, one not used, the room left and in all, the ten
// thousands of the price. Returns the category.
int32_t cTSWinProcSewClothingDialog::ReadPlanParameters(ifaces::cTSTreeStackElem *frame, uint32_t firstLocal)
{
    const auto hasLocal = [frame, firstLocal](uint32_t i) { return firstLocal + i < frame->GetLocalCount(); };
    const auto local = [frame, firstLocal](uint32_t i) { return static_cast<int16_t>(frame->GetLocal(firstLocal + i)); };
    if (hasLocal(1)) mPrice = local(1) % kLocalPriceUnit;
    if (hasLocal(3)) mStockLeft = local(3);
    if (hasLocal(4)) mStockMax = local(4);
    if (hasLocal(5)) mPrice += local(5) * kLocalPriceUnit;
    return hasLocal(0) ? local(0) : 0;
}

void cTSWinProcSewClothingDialog::BindSim(cITSPerson *person)
{
    mSpecies = person->BodyKind();
    mAges = person->GetAgeFlag();
    mGenders = person->GetGenderFlag();
    PersonModelRef model;
    person->GetSimObject()->QueryComponent(sewing::kPersonModelClass, nTSSG::cIPerson::kIid, model.AsPPVoid());
    if (model.Get() != nullptr) {
        sewing::CreateOutfit(mSimOutfit);
        mSimOutfit->CopyFrom(model.Get()->GetOutfit(), 0xffffffff);
        if (IsServo(person)) {
            FindServoHair();
        } else {
            const KeyVector *hair = mSimOutfit->FindPartKeys(kPartHair, kCategoryCasual1);
            if (hair != nullptr && !hair->empty()) mHair = hair->back();
        }
    }
    if (cITSFamily *family = FamilyOf(person)) sewing::AddOwnedClothes(mOwned, family);
}

// A Servo has no hair of its own to try the clothes on with.
bool cTSWinProcSewClothingDialog::FindServoHair()
{
    const cRZAutoRefCount<cTSSkinFilter> filter(new cTSSkinFilter(kPartHair));
    filter->SetSkinTone(DefaultSkinTone());
    filter->SetAges(mAges);
    filter->SetGenders(mGenders);
    filter->SetCategory(kCategoryCasual1);
    filter->SetHairTone(HairToneOfAge(mAges));
    filter->SetExcludedFlags(kUnwantedHairFlags);
    return SkinCatalog()->PickRandomType1(reinterpret_cast<SkinKey *>(&mHair), static_cast<cITSSkinFilter *>(filter.Get()));
}

bool cTSWinProcSewClothingDialog::Show()
{
    LoadWindows();
    bool shown = false;
    auto *winMgr = mWindow && !mBusy ? static_cast<ifaces::cIGZWinMgr *>(GetCachedWinMgr()) : nullptr;
    if (winMgr != nullptr) {
        mBusy = true;
        mState = kOpen;
        vacation_ui::CenterInMainWindow(winMgr, mWindow.Get());
        auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (toolbar != nullptr) toolbar->PushPause();
        mFunds = sewing::FamilyFunds();
        Dress(mPart);
        SelectionChanged(false);
        LayoutGrid();
        winMgr->DoModal(mWindow.Get());
        mWindow->Teardown();
        if (toolbar != nullptr) toolbar->PopPause();
        shown = true;
    }
    mBusy = false;
    return shown;
}

void cTSWinProcSewClothingDialog::Accept()
{
    CancelChanges();
    mState = kClosed;
}

cRZString &cTSWinProcSewClothingDialog::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSewClothingDialogAdapters;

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
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::LoadWindows(Self *self) { return self->Self::LoadWindows(); }
bool __fastcall Adapters::AcceptChanges(Self *self) { return self->Self::AcceptChanges(); }
bool __fastcall Adapters::CancelChanges(Self *self) { return self->Self::CancelChanges(); }
bool __fastcall Adapters::AgeOrGenderChanged(Self *self) { return self->Self::AgeOrGenderChanged(); }
bool __fastcall Adapters::ShowTab(Self *self, void *, uint32_t host) { return self->Self::ShowTab(host); }
Key *__fastcall Adapters::PickDefaultKey(Self *self, void *, Key *out, uint32_t part)
{
    *out = self->Self::PickDefaultKey(part);
    return out;
}
void __fastcall Adapters::Dress(Self *self, void *, uint32_t part) { self->Self::Dress(part); }
void __fastcall Adapters::UpdateControls(Self *self) { self->Self::UpdateControls(); }
void __fastcall Adapters::LayoutGrid(Self *self) { self->Self::LayoutGrid(); }
bool __fastcall Adapters::IsOwned(Face *face, void *, const Key *key)
{
    return static_cast<Self *>(face)->Self::IsOwned(key);
}
void __fastcall Adapters::SelectionChanged(Face *face, void *, bool forgetOtherParts)
{
    static_cast<Self *>(face)->Self::SelectionChanged(forgetOtherParts);
}
void __fastcall Adapters::SetTarget(ObjectFace *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(ObjectFace *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(ObjectFace *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Accept(ObjectFace *face) { static_cast<Self *>(face)->Self::Accept(); }
void __fastcall Adapters::MarkClosed(ObjectFace *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(ObjectFace *face) { return &static_cast<Self *>(face)->Self::GetName(); }
bool __fastcall Adapters::StoreChoice(Self *self) { return self->StoreChoice(); }
bool __fastcall Adapters::FindServoHair(Self *self) { return self->FindServoHair(); }
