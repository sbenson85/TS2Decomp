// cTSWinProcJewelryPurchaseDialog (src/ui/cTSWinProcJewelryPurchaseDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcJewelryPurchaseDialog.h"

#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinFilters.h"
#include "gz/GZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "ifaces/TokenLanguage.h"
#include "ifaces/TokenLanguageService.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSSimulator.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesD.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/TokenExpander.h" // GetSecondLanguageService
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ui/ClothingDialogShared.h" // SetUserDataOfTree
#include "ts/cTSFamilyManager.h"
#include "ts/cTSObject.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ui/GZWinHelpers.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinProcVanityDialogHelpers.h"
#include "ui/cTSWinSceneDBShape.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString
#include "ui/cTSWinSimView.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJewelryPurchaseDialog_vftable=??_7cTSWinProcJewelryPurchaseDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJewelryPurchaseDialog_face_vftable=??_7cTSWinProcJewelryPurchaseDialog@@6BcITSJewelryBuyer@jewelry@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJewelryPurchaseDialog_object_vftable=??_7cTSWinProcJewelryPurchaseDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcJewelryPurchaseDialog_Constructor=??0cTSWinProcJewelryPurchaseDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcJewelryPurchaseDialog_Destructor=??1cTSWinProcJewelryPurchaseDialog@@UAE@XZ")

using namespace nTSCASCore;
using vanity::AsSkinKey;
using vanity::BodyPartSystem;
using vanity::CASSystem;
using vanity::FindChild;
using vanity::FindPanel;
using Grid = jewelry::cITSWinProcJewelryGrid;
using Cart = jewelry::cITSShoppingCart;
using Keys = ResourceKeyVector;
using Person = ifaces::cITSPerson;
using Window = ifaces::cIGZWin;
using WindowRef = cRZAutoRefCount<Window>;

namespace {

constexpr uint32_t kAny = 0xffffffff;

// Windows of the script.
constexpr uint32_t kPropertiesWindow = 0x0cc73d96;
constexpr uint32_t kMannequinWindow = 0x2cc7315a;
constexpr uint32_t kStockText = 0x507f4b5e;
constexpr uint32_t kStockMeterWindow = 0x507f4b5f;
constexpr uint32_t kTabWindow = 0x10006601;
constexpr uint32_t kTotalText = 0xaccdf819;
constexpr uint32_t kCountText = 0xcccdf42d;

// The age and gender flags.
constexpr uint32_t kToddler = 0x01;
constexpr uint32_t kChild = 0x02;
constexpr uint32_t kTeen = 0x04;
constexpr uint32_t kAdult = 0x08;
constexpr uint32_t kElder = 0x10;
constexpr uint32_t kYoungAdult = 0x40;
constexpr uint32_t kAgesOfButtons[] = {kToddler, kChild, kTeen, kAdult, kElder, kYoungAdult};
constexpr uint32_t kFemale = 1;
constexpr uint32_t kMale = 2;

constexpr uint32_t kPersonIid = 0x5a69d3d5;
constexpr uint32_t kDataFamily = 0x3d; // person data

constexpr uint32_t kOutfitClass = 0xac598eac;
constexpr uint32_t kOutfitIid = 0xac598ea8;
constexpr uint32_t kBinInfoIid = 0x6c4f3599;
constexpr uint32_t kCopyEverything = 0xffffffff;
constexpr uint32_t kCategoryEveryday = 1;
constexpr uint32_t kFaceSkinWord = 9;           // what the mannequin's face is attached and undone under
constexpr uint32_t kSubtypeJewelry = 8;         // of mesh overlays
constexpr uint32_t kAnyCosmetic = 0xfffffffe;   // GetCosmetics' flags

// The skin tone the mannequin has, whoever buys.
constexpr char kMannequinSkinTone[] = "6eea47c7-8a35-4be7-9242-dcd082f53b55";

constexpr uint32_t kPersonModelClass = 0xfa1c39f7;
constexpr uint32_t kPersonModelIid = 0x1a34f3f4;

// The person's model component, as src/ts/cTSLoadLotController.cpp has it: cIGZUnknown is a virtual base, the class's own
// slots start at 0.
class cIPersonModelOutfit : public virtual cIGZUnknown {
public:
    // Slots 0..15 are not called here.
    virtual void UnidentifiedModel0() = 0;
    virtual void UnidentifiedModel1() = 0;
    virtual void UnidentifiedModel2() = 0;
    virtual void UnidentifiedModel3() = 0;
    virtual void UnidentifiedModel4() = 0;
    virtual void UnidentifiedModel5() = 0;
    virtual void UnidentifiedModel6() = 0;
    virtual void UnidentifiedModel7() = 0;
    virtual void UnidentifiedModel8() = 0;
    virtual void UnidentifiedModel9() = 0;
    virtual void UnidentifiedModel10() = 0;
    virtual void UnidentifiedModel11() = 0;
    virtual void UnidentifiedModel12() = 0;
    virtual void UnidentifiedModel13() = 0;
    virtual void UnidentifiedModel14() = 0;
    virtual void UnidentifiedModel15() = 0;
    virtual cITSSimOutfitData *GetOutfit() = 0; // slot 16
};

// What a family owns (cTSSimFragment, iid 0x0c560f33): the slot that names the thing.
class cISimFragmentKey : public padslots::PurePadAfter<cIGZUnknown, 18> {
public:
    static constexpr uint32_t kIid = 0x0c560f33;
    virtual const SkinKey *GetKey() = 0; // slot 21
};

// The outfit's slots that take a tone and a key list, typed (cITSSimOutfitData declares them with words).
class cISimOutfitTone : public padslots::PurePadAfter<cIGZUnknown, 52> {
public:
    virtual void SetSkinTone(const cGZPersistResourceKey &tone) = 0; // slot 55
};
class cISimOutfitKeys : public padslots::PurePadAfter<cIGZUnknown, 72> {
public:
    virtual void SetPartKeys(uint32_t parts, uint32_t category, const Keys *keys) = 0; // slot 75
};

// The parameters of the dialog primitive (SimAntics opcode 0x24), as far as Bind reads them.
struct DialogParameters {
    uint8_t mNotRead0[9];
    uint8_t mKind; // +0x09: which dialog
    uint8_t mNotReadA[5];
    uint8_t mFirstLocal; // +0x0f: where a shop's parameters start among the locals of the tree
};
constexpr uint8_t kBuyForShop = 0x2c;

const cGZPersistResourceKey *AsResourceKey(const SkinKey *key)
{
    return reinterpret_cast<const cGZPersistResourceKey *>(key);
}

cITSSkinCatalog *SkinCatalog()
{
    return CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
}

cITSFamilyManager *FamilyManager(cITSGlobals *globals)
{
    return reinterpret_cast<cITSFamilyManager *>(globals->GetFamilyManager());
}

// The family of the Sim that is the target; null without one, or outside a running lot.
cITSFamily *FamilyOf(cTSObject *target)
{
    cITSGlobals *const globals = TSGlobals();
    if (globals == nullptr || globals->GetFamilyManager() == nullptr || globals->GetSimulator() == nullptr) return nullptr;
    if (target == nullptr) return nullptr;
    cRZAutoRefCount<Person> person;
    if (!target->QueryInterface(kPersonIid, person.AsPPVoid())) return nullptr;
    return FamilyManager(globals)->GetFamily(static_cast<int16_t>(person->GetPersonData(kDataFamily, 1)));
}

// The number as the game's language writes it; false without a language.
bool FormatInteger(int32_t value, cRZString *text)
{
    auto *const service = As<ifaces::TokenLanguageService>(tokens::GetSecondLanguageService());
    ifaces::TokenLanguage *const language = service != nullptr ? service->GetLanguage(0) : nullptr;
    if (language == nullptr) return false;
    language->FormatInteger(value, value >> 31, text);
    return true;
}

// The text a label has from the script is the format of what it shows from then on.
void KeepFormat(cRZString &format, Window *label)
{
    if (format.IsEmpty()) format = *static_cast<const cIGZString *>(label->GetCaption());
}

void ShowFormatted(Window *label, const cRZString &format, const cRZString &value)
{
    cRZString caption;
    caption.Sprintf(format.ToChar(), value.ToChar());
    label->SetCaption(&caption);
}

const char *SkeletonName(uint32_t ages)
{
    switch (ages) {
    case kToddler: return "puskel";
    case kChild: return "cuskel";
    default: return "auskel";
    }
}

cITSSkinEntryBase *OverlayOf(const CASItem &item)
{
    return static_cast<cITSSkinEntryBase *>(item.refs[CASItem::kRefOverlay].Get());
}

// Whether a mesh overlay is a piece of jewelry.
bool IsJewelry(cITSSkinEntryBase *meshOverlay)
{
    cRZAutoRefCount<cITSMeshOverlayEntry> mesh;
    meshOverlay->QueryInterface(cITSMeshOverlayEntry::kInterfaceId, mesh.AsPPVoid());
    return mesh && mesh->GetSubtype() == kSubtypeJewelry;
}

bool HasKeys(const Keys *keys) { return keys != nullptr && !keys->empty(); }

void Wear(cITSSimOutfitData *outfit, uint32_t part, const cGZPersistResourceKey &key)
{
    outfit->ClearPartKeys(part, kCategoryTryOn);
    outfit->SetPartKey(part, kCategoryTryOn, key);
}

// The first skin the filter lets through, put on; false when there is none.
bool WearFirstMatch(cITSSimOutfitData *outfit, uint32_t part, cITSSkinFilter *filter)
{
    SkinPtrVector found;
    SkinCatalog()->FindType1Matching(&found, filter, false, -1);
    if (found.empty()) return false;
    outfit->SetPartKey(part, kCategoryTryOn, static_cast<cITSSkinEntry *>(found.front())->GetSkinEntryBase()->GetKey());
    return true;
}

} // namespace

// ---- The object -----------------------------------------------------------------------------------------------------

cTSWinProcJewelryPurchaseDialog::cTSWinProcJewelryPurchaseDialog() {}

cTSWinProcJewelryPurchaseDialog::~cTSWinProcJewelryPurchaseDialog() noexcept {}

jewelry::cITSJewelryBuyer *__cdecl cTSWinProcJewelryPurchaseDialog::Create()
{
    return new cTSWinProcJewelryPurchaseDialog;
}

bool cTSWinProcJewelryPurchaseDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == jewelry::cITSJewelryBuyer::kIid) {
        *ppv = static_cast<jewelry::cITSJewelryBuyer *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- Filling the window ---------------------------------------------------------------------------------------------

bool cTSWinProcJewelryPurchaseDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mProperties.LoadFromChild(As<::cIGZWin>(mWindow.Get()), kPropertiesWindow);
    SetUpMannequin();

    constexpr uint32_t kButtons[] = {
        kButtonAddToCart,    kButtonRemoveFromCart, kFirstAgeButton,     kFirstAgeButton + 1, kFirstAgeButton + 2,
        kFirstAgeButton + 3, kFirstAgeButton + 4,   kFirstAgeButton + 5, kButtonFemale,       kButtonMale,
        kFirstTab,           kFirstTab + 1,         kFirstTab + 2,       kFirstTab + 3,       kFirstTab + 4,
        kButtonEveryday,     kButtonFormal,         kButtonUnderwear,    kButtonSleepwear,    kButtonSwimwear,
        kButtonAthletic,     kButtonOuterwear,
    };
    for (const uint32_t id : kButtons) {
        if (Window *const button = FindChild(mWindow.Get(), id)) ::SetUserDataOfTree(button, mWindow.Get());
    }
    UpdateCategoryButtons();
    LoadBins();
    for (uint32_t i = 0; i < kAgeButtonCount; ++i)
        SetWindowEnabled(mWindow.Get(), kFirstAgeButton + i, HasJewelry(kAgesOfButtons[i], kAny));

    SetUpJewelryGrid();
    SetUpCartGrid();
    SetUpStockMeter();
    return true;
}

void cTSWinProcJewelryPurchaseDialog::SetUpMannequin()
{
    mWindow->GetChildInterfaceRecursive(kMannequinWindow, cITSWinSimView::kIID, mMannequin.AsPPVoid());
    if (!mMannequin || !mOutfit) return;
    mMannequin->AsShape()->LoadLighting("ClothingPurchaseDialog");
    mMannequin->AsShape()->InitAnimation(nullptr);
    mMannequin->AsShape()->SetRotationControl(true, false, mProperties.GetFloat("kUpAxisRotationSpeed"), 1.0f);
    const float fieldOfView = mProperties.GetFloat("kFOV");
    if (fieldOfView != 0.0f) mMannequin->SetCameraAngle(fieldOfView);
}

void cTSWinProcJewelryPurchaseDialog::SetUpJewelryGrid()
{
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!mWindow->GetChildInterface(kJewelryWindow, cIGZWinProcHost::kIID, host.AsPPVoid())) return;
    mJewelryGrid = new cTSWinProcJewelryGrid;
    mJewelryGrid->SetAllowDeselect(false);
    mJewelryGrid->SetShowAll(false);
    mJewelryGrid->SetMultiSelect(false);
    mJewelryGrid->SetSelectWorn(true);
    mJewelryGrid->SetDialog(this);
    FillJewelryGrid();
    host->SetWinProc(mJewelryGrid->AsWinProc());
}

void cTSWinProcJewelryPurchaseDialog::FillJewelryGrid()
{
    CASItemVector items;
    CASSystem()->GetCosmetics(mBin.Get(), &items, kAny, kAny, kAny, nullptr, nullptr, nullptr, GetGoodsKind(),
                              kAnyCosmetic);
    CASItemVector vacationItems;
    if (mVacationBin) {
        CASSystem()->GetCosmetics(mVacationBin.Get(), &vacationItems, kAny, kAny, kAny, nullptr, nullptr, nullptr,
                                  GetGoodsKind(), kAnyCosmetic);
    }
    items.insert(items.end(), vacationItems.begin(), vacationItems.end());
    for (const CASItem &item : items) {
        cITSSkinEntryBase *const overlay = OverlayOf(item);
        if (overlay == nullptr || overlay->GetSkinType() != cTSMeshOverlayEntry::kSkinTypeMeshOverlay) continue;
        if (!IsJewelry(overlay)) continue;
        const cGZPersistResourceKey key = overlay->GetKey();
        mJewelryGrid->AddItem(&key);
    }
}

void cTSWinProcJewelryPurchaseDialog::SetUpCartGrid()
{
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!mWindow->GetChildInterface(kCartWindow, cIGZWinProcHost::kIID, host.AsPPVoid())) return;
    mCartGrid = new cTSWinProcJewelryGrid;
    mCartGrid->SetAllowDeselect(true);
    mCartGrid->SetShowAll(true);
    mCartGrid->SetMultiSelect(true);
    mCartGrid->SetSelectWorn(false);
    mCartGrid->SetDialog(this);
    host->SetWinProc(mCartGrid->AsWinProc());
}

void cTSWinProcJewelryPurchaseDialog::SetUpStockMeter()
{
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!mWindow->GetChildInterfaceRecursive(kStockMeterWindow, cIGZWinProcHost::kIID, host.AsPPVoid())) return;
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(jewelry::cIProgressBar::kClassId, jewelry::cIProgressBar::kIid,
                                                     mStockMeter.AsPPVoid())) != 0) {
        mStockMeter->SetOrientation(0);
        mStockMeter->SetMin(0);
        mStockMeter->SetMax(mStockLimit);
        mStockMeter->SetValue(0);
        mStockMeter->SetPageSize(mStock);
        mStockMeter->SetPageStep(0);
        mStockMeter->SetHostWindow(mWindow.Get());
        host->SetWinProc(mStockMeter->AsWinProc());
        mStockMeter->SetProgress(mStock, 0, 0);
        mStockMeter->SetLineStep(0);
    }
    UpdateStockMeter();
}

// What the shop sells everywhere, and what only the vacation neighbourhood the lot is in has.
void cTSWinProcJewelryPurchaseDialog::LoadBins()
{
    const char *const name = mProperties.GetText("kJewelryBinFilePrimary");
    const char *vacationName = nullptr;
    switch (As<ifaces::cITSGameStateController>(GetGameStateController())->GetNeighborhoodInfo()->GetKind()) {
    case 5: vacationName = mProperties.GetText("kJewelryBinFileAsia"); break;
    case 6: vacationName = mProperties.GetText("kJewelryBinFileMountains"); break;
    case 7: vacationName = mProperties.GetText("kJewelryBinFileTropics"); break;
    default: break;
    }
    mBin = nullptr;
    if (name != nullptr) CASSystem()->FindBinByName(name, kBinInfoIid, mBin.AsPPVoid());
    mVacationBin = nullptr;
    if (vacationName != nullptr) CASSystem()->FindBinByName(vacationName, kBinInfoIid, mVacationBin.AsPPVoid());
}

bool cTSWinProcJewelryPurchaseDialog::HasJewelry(uint32_t ages, uint32_t genders)
{
    CASItemVector items;
    CASSystem()->GetCosmetics(mBin.Get(), &items, ages, genders, mSpecies, nullptr, nullptr, nullptr, GetGoodsKind(),
                              kAnyCosmetic);
    CASItemVector vacationItems;
    if (mVacationBin) {
        // ORIGINAL-BUG: what the vacation bin has counts for every age and gender.
        CASSystem()->GetCosmetics(mVacationBin.Get(), &vacationItems, kAny, kAny, kAny, nullptr, nullptr, nullptr,
                                  GetGoodsKind(), kAnyCosmetic);
    }
    items.insert(items.end(), vacationItems.begin(), vacationItems.end());
    for (const CASItem &item : items) {
        cITSSkinEntryBase *const overlay = OverlayOf(item);
        // ORIGINAL-BUG: the first mesh overlay decides, whatever follows it.
        if (overlay->GetSkinType() == cTSMeshOverlayEntry::kSkinTypeMeshOverlay) return IsJewelry(overlay);
    }
    return false;
}

bool cTSWinProcJewelryPurchaseDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mStockMeter = nullptr;
    mOutfit = nullptr;
    mMannequin = nullptr;
    mFamilyJewelry.clear();
    if (mCart) mCart->Clear();
    mProperties.mProperties.clear();
    mJewelryGrid = nullptr;
    mCartGrid = nullptr;
    return true;
}

// ---- The buttons ----------------------------------------------------------------------------------------------------

bool cTSWinProcJewelryPurchaseDialog::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcJewelryPurchaseDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    const uint32_t id = message->param2;
    switch (id) {
    case kButtonAccept: return AcceptCart();
    case kButtonCancel: return CancelCart();
    case kButtonAddToCart: return AddToCart(mJewelryGrid.Get());
    case kButtonRemoveFromCart: return RemoveFromCart();
    case kFirstAgeButton:
    case kFirstAgeButton + 1:
    case kFirstAgeButton + 2:
    case kFirstAgeButton + 3:
    case kFirstAgeButton + 4:
    case kFirstAgeButton + 5: mAges = kAgesOfButtons[id - kFirstAgeButton]; return ChangeMannequin();
    case kButtonFemale: mGenders = kFemale; return ChangeMannequin();
    case kButtonMale: mGenders = kMale; return ChangeMannequin();
    case kButtonJewelry:
    case kButtonCart:
        mGridButton = id;
        RefillGrid();
        UpdateControls();
        return ShowGrid(id == kButtonJewelry ? kJewelryWindow : kCartWindow);
    case kButtonEveryday:
    case kButtonFormal:
    case kButtonUnderwear:
    case kButtonSleepwear:
    case kButtonSwimwear:
    case kButtonAthletic:
    case kButtonOuterwear: SelectCategory(id); return true;
    default: break;
    }

    if ((id & kFirstTab) == 0) return false;
    const WindowRef panel(FindChild(mWindow.Get(), kJewelryWindow));
    if (!panel) return false;
    const WindowRef tab(FindChild(panel.Get(), id));
    if (!tab) return false;
    mTab = id;
    RefillGrid();
    UpdateControls();
    return true;
}

bool cTSWinProcJewelryPurchaseDialog::AddToCart(Grid *grid)
{
    if (grid == nullptr || !mCartGrid) return true;
    Keys selected;
    grid->GetSelected(&selected);
    for (const Key &key : selected) {
        if (mCart->Contains(&key) || mFamilyJewelry.count(*AsSkinKey(&key)) != 0) continue;
        if (mStockLimit > 0 && mCart->GetNewCount() >= mStock) continue;
        cRZAutoRefCount<cITSMeshOverlayEntry> mesh;
        if (!SkinCatalog()->ApplyEntry(AsSkinKey(&key), cITSMeshOverlayEntry::kInterfaceId, mesh.AsPPVoid())) continue;
        if (mesh->GetSkinEntryBase()->GetParts() != kPartAccessory) continue;
        mCartGrid->AddItem(&key);
        mCart->Add(&key);
    }
    grid->LayoutCells();
    UpdateStockMeter();
    UpdateControls();
    return true;
}

bool cTSWinProcJewelryPurchaseDialog::RemoveFromCart()
{
    if (!mCartGrid) return true;
    Keys keys;
    mCartGrid->GetSelected(&keys);
    for (const Key &key : keys) mCartGrid->RemoveItem(&key);
    mCart->Clear();
    mCartGrid->GetItems(&keys, kAny, kAny);
    for (const Key &key : keys) mCart->Add(&key);
    RefillGrid();
    UpdateStockMeter();
    UpdateControls();
    return true;
}

bool cTSWinProcJewelryPurchaseDialog::ChangeMannequin()
{
    if (mOutfit) {
        mOutfit->SetSpecies(mSpecies);
        mOutfit->SetAges(mAges);
        mOutfit->SetGenders(mGenders);
    }
    mClothesStale = true;
    // ORIGINAL-BUG: a category, not the button SelectCategory takes, so the mannequin is always back in everyday clothes.
    SelectCategory(mPreviousCategory);
    return true;
}

bool cTSWinProcJewelryPurchaseDialog::ShowGrid(uint32_t windowId)
{
    if (!mWindow) return false;
    const uint32_t other = windowId == kJewelryWindow ? kCartWindow : kJewelryWindow;
    if (mCartGrid) mCartGrid->Refill(true);
    if (mJewelryGrid) mJewelryGrid->Refill(false);
    SetChildFlagNotify(mWindow.Get(), windowId, 1, 1);
    SetChildFlagNotify(mWindow.Get(), other, 0, 1);
    return true;
}

void cTSWinProcJewelryPurchaseDialog::EnableAcceptButton(bool enable)
{
    if (mWindow) SetWindowEnabled(mWindow.Get(), kButtonAccept, enable);
}

uint32_t __stdcall cTSWinProcJewelryPurchaseDialog::CategoryOfButton(uint32_t button)
{
    switch (button) {
    case kButtonFormal: return 5;
    case kButtonUnderwear: return 6;
    case kButtonSleepwear: return 4;
    case kButtonSwimwear: return 3;
    case kButtonAthletic: return 9;
    case kButtonOuterwear: return 12;
    default: return 0; // everyday
    }
}

uint32_t __stdcall cTSWinProcJewelryPurchaseDialog::ButtonOfCategory(uint32_t category)
{
    switch (category) {
    case 3: return kButtonSwimwear;
    case 4: return kButtonSleepwear;
    case 5: return kButtonFormal;
    case 6: return kButtonUnderwear;
    case 9: return kButtonAthletic;
    case 12: return kButtonOuterwear;
    default: return kButtonEveryday;
    }
}

void cTSWinProcJewelryPurchaseDialog::SelectCategory(uint32_t button)
{
    mPreviousCategory = mCategory;
    mCategory = CategoryOfButton(button);
    WindowRef panel;
    if (FindPanel(mWindow.Get(), kJewelryWindow, panel)) {
        // Toddlers have no formal wear and swimwear, and neither they nor children have athletic wear.
        const bool toddler = mAges == kToddler;
        const bool child = mAges == kChild;
        SetChildFlagNotify(panel.Get(), kButtonFormal, !toddler, 0);
        SetChildFlagNotify(panel.Get(), kButtonSwimwear, !toddler, 0);
        SetChildFlagNotify(panel.Get(), kButtonAthletic, !toddler && !child, 0);
        if (toddler && button == kButtonFormal) mCategory = 0;
        // ORIGINAL-BUG: a child's swimwear becomes everyday wear too, though its button is there; athletic wear, whose
        // button is not, stays.
        if ((toddler || child) && button == kButtonSwimwear) mCategory = 0;
        for (uint32_t i = 0; i < kCategoryButtonCount; ++i)
            FindChildAndSetEnabled(panel.Get(), kButtonEveryday + i, button == kButtonEveryday + i);
    }
    mClothesStale = true;
    SelectBins();
    OnSelectionChanged();
}

void cTSWinProcJewelryPurchaseDialog::UpdateCategoryButtons()
{
    WindowRef panel;
    if (!FindPanel(mWindow.Get(), kJewelryWindow, panel)) return;
    for (uint32_t i = 0; i < kCategoryButtonCount; ++i)
        FindChildAndSetEnabled(panel.Get(), kButtonEveryday + i, mCategory == CategoryOfButton(kButtonEveryday + i));
}

// ---- The grids and the texts ----------------------------------------------------------------------------------------

void cTSWinProcJewelryPurchaseDialog::SelectBins()
{
    mBins.clear();
    switch (mTab) {
    case kFirstTab: mBins = {0x32, 0x33}; break;
    case kFirstTab + 1: mBins = {0x34}; break;
    case kFirstTab + 2: mBins = {0x35, 0x36}; break;
    case kFirstTab + 3: mBins = {0x3a, 0x3d, 0x3f, 0x3b, 0x3e, 0x3c, 0x40}; break;
    case kFirstTab + 4: mBins = {0x37, 0x38, 0x39}; break;
    default: return;
    }
    RefillJewelryGrid();
}

void cTSWinProcJewelryPurchaseDialog::RefillJewelryGrid()
{
    if (mJewelryGrid) {
        mJewelryGrid->SetThumbnailScript(mProperties.GetNumber("kJewelryThumbnail", true));
        mJewelryGrid->SetPageSize(mProperties.GetNumber("kJewelryNumCommonRows", false),
                                  mProperties.GetNumber("kJewelryNumCommonColumns", false));
        mJewelryGrid->Refill(false);
    }
    WindowRef tab;
    if (FindPanel(mWindow.Get(), kTabWindow, tab)) tab->SetVisible(1);
}

void cTSWinProcJewelryPurchaseDialog::RefillGrid()
{
    if (mGridButton == kButtonJewelry) {
        SelectBins();
    } else if (mGridButton == kButtonCart && mCartGrid) {
        mCartGrid->SetThumbnailScript(mProperties.GetNumber("kShoppingCartThumbnail", true));
        mCartGrid->SetPageSize(mProperties.GetNumber("kShoppingCartNumRows", false),
                               mProperties.GetNumber("kShoppingCartNumColumns", false));
        mCartGrid->Refill(true);
    }
}

void cTSWinProcJewelryPurchaseDialog::UpdateControls()
{
    if (!mWindow) return;
    GZWinEnableOnlyInRange(mWindow.Get(), kFirstTab, kTabCount, mTab);
    GZWinEnableOnlyInRange(mWindow.Get(), kButtonEveryday, kCategoryButtonCount, ButtonOfCategory(mCategory));
    AimCamera();
    EnableAcceptButton(GetCartTotal() < mFunds && mCart->CanCheckOut());
    ShowTotal();
    ShowCount();
    GZWinEnableOnlyInRange(mWindow.Get(), kButtonJewelry, 2, mGridButton);

    if (mJewelryGrid) {
        Keys selected;
        mJewelryGrid->GetSelected(&selected);
        bool canAdd = !selected.empty();
        for (const Key &key : selected) {
            canAdd = mCart->CanAdd(&key);
            if (!canAdd) break;
        }
        SetWindowEnabled(mWindow.Get(), kButtonAddToCart, canAdd);
    }
    if (mCartGrid) {
        Keys selected;
        mCartGrid->GetSelected(&selected);
        SetWindowEnabled(mWindow.Get(), kButtonRemoveFromCart, !selected.empty());
    }
}

// The age and gender buttons, and the camera where a mannequin of that age needs it.
void cTSWinProcJewelryPurchaseDialog::AimCamera()
{
    struct Aim {
        uint32_t button;
        const char *translation;
        const char *zoom;
    };
    Aim aim{kFirstAgeButton + 3, "kAdultCameraTranslationFactor", "kAdultCameraZoomFactor"};
    switch (mAges) {
    case kToddler: aim = {kFirstAgeButton, "kToddlerCameraTranslationFactor", "kToddlerCameraZoomFactor"}; break;
    case kChild: aim = {kFirstAgeButton + 1, "kChildCameraTranslationFactor", "kChildCameraZoomFactor"}; break;
    case kTeen: aim = {kFirstAgeButton + 2, "kTeenCameraTranslationFactor", "kTeenCameraZoomFactor"}; break;
    case kElder: aim = {kFirstAgeButton + 4, "kElderCameraTranslationFactor", "kElderCameraZoomFactor"}; break;
    case kYoungAdult:
        aim = {kFirstAgeButton + 5, "kYoungAdultCameraTranslationFactor", "kYoungAdultCameraZoomFactor"};
        break;
    default: break;
    }
    GZWinEnableOnlyInRange(mWindow.Get(), kFirstAgeButton, kAgeButtonCount, aim.button);
    GZWinEnableOnlyInRange(mWindow.Get(), kButtonFemale, 2, mGenders == kMale ? kButtonMale : kButtonFemale);
    const float translation = mProperties.GetFloat(aim.translation);
    const float zoom = mProperties.GetFloat(aim.zoom);
    if (translation != 0.0f && mMannequin) mMannequin->SetCameraTilt(translation, zoom, true);
}

void cTSWinProcJewelryPurchaseDialog::ShowTotal()
{
    Window *const label = FindChild(mWindow.Get(), kTotalText);
    if (label == nullptr) return;
    KeepFormat(mTotalFormat, label);
    const cRZString total = *UIMakeMoneyString(GetCartTotal());
    ShowFormatted(label, mTotalFormat, total);
}

void cTSWinProcJewelryPurchaseDialog::ShowCount()
{
    Window *const label = FindChild(mWindow.Get(), kCountText);
    if (label == nullptr) return;
    KeepFormat(mCountFormat, label);
    cRZString count;
    FormatInteger(mCart->GetCount(), &count);
    ShowFormatted(label, mCountFormat, count);
}

// Only a shop with a limit has a meter: how many more it can order.
void cTSWinProcJewelryPurchaseDialog::UpdateStockMeter()
{
    if (mTarget == nullptr || !mStockMeter) return;
    if (mStockLimit <= 0 || !mForShop) {
        mStockMeter->GetWindow()->Hide();
        return;
    }
    const WindowRef label(FindChild(mWindow.Get(), kStockText));
    const int32_t left = mStock - mCart->GetNewCount();
    cRZString text;
    if (label && FormatInteger(left, &text)) label->SetCaption(&text);
    mStockMeter->SetProgress(left, 1, 0);
    mStockMeter->GetWindow()->SetVisible(1);
}

int32_t cTSWinProcJewelryPurchaseDialog::GetCartTotal() { return mCart ? mCart->GetTotal() : 0; }

// ---- The mannequin --------------------------------------------------------------------------------------------------

void cTSWinProcJewelryPurchaseDialog::RefreshMannequin()
{
    if (!mOutfit || !mMannequin) return;
    if (mClothesStale) {
        mClothesStale = false;
        DressMannequin();
    }
    if (mJewelryGrid) {
        Keys pieces;
        mJewelryGrid->GetItems(&pieces, mAges, mGenders);
        static_cast<cISimOutfitKeys *>(static_cast<cIGZUnknown *>(mOutfit.Get()))
            ->SetPartKeys(kPartAccessory, 1u << mCategory, &pieces);
    }
    mMannequin->SetOutfit(mOutfit.Get(), kCategoryTryOn, 0, true);
    AttachFace();
}

void cTSWinProcJewelryPurchaseDialog::DressMannequin()
{
    mOutfit->SetKeptSkinsModel(nullptr);
    Key skinTone;
    hexparse::ParseGuidText(&skinTone, kMannequinSkinTone);
    mOutfit->SetSpecies(mSpecies);
    mOutfit->SetAges(mAges);
    mOutfit->SetGenders(mGenders);
    mOutfit->SetFitness(0);
    static_cast<cISimOutfitTone *>(static_cast<cIGZUnknown *>(mOutfit.Get()))->SetSkinTone(skinTone);
    mOutfit->SetHairTone(*mBuyerOutfit->GetHairTone());
    mOutfit->SelectDefaultSkeleton();
    mOutfit->ClearAllPartKeys();
    mOutfit->SelectSkinToneParts();
    mOutfit->SetWearOverrides(false);
    mOutfit->SetValidParts(kAny);

    const uint32_t category = 1u << mCategory;
    if (mBuyerOutfit->GetAges() == mAges && mBuyerOutfit->GetGenders() == mGenders) {
        WearBuyersClothes(category);
    } else {
        WearMatchingClothes(category, skinTone);
    }
    WearBuyersHair(category);
}

void cTSWinProcJewelryPurchaseDialog::WearBuyersClothes(uint32_t category)
{
    const bool hasBoth = mBuyerOutfit->HasPartKeys(kPartTop, category, false) &&
                         mBuyerOutfit->HasPartKeys(kPartBottom, category, false);
    if (!hasBoth && !mBuyerOutfit->HasPartKeys(kPartBody, category, false)) return;
    const Keys *const body = mBuyerOutfit->FindPartKeys(kPartBody, category);
    if (HasKeys(body)) {
        Wear(mOutfit.Get(), kPartBody, body->front());
        return;
    }
    const Keys *const top = mBuyerOutfit->FindPartKeys(kPartTop, category);
    if (HasKeys(top)) Wear(mOutfit.Get(), kPartTop, top->front());
    const Keys *const bottom = mBuyerOutfit->FindPartKeys(kPartBottom, category);
    if (HasKeys(bottom)) Wear(mOutfit.Get(), kPartBottom, bottom->front());
}

// Clothes of the mannequin's age and gender: the first that go with the Sim that buys, or else any.
void cTSWinProcJewelryPurchaseDialog::WearMatchingClothes(uint32_t category, const Key &skinTone)
{
    bool dressed;
    {
        const cRZAutoRefCount<cTSOutfitMatchSkinFilter> filter(new cTSOutfitMatchSkinFilter(
            As<ifaces::cITSSimOutfitData>(mOutfit.Get()), kPartBody, category));
        filter->SetHairTone(*mBuyerOutfit->GetHairTone());
        filter->SetSkinTone(*mBuyerOutfit->GetSkinTone());
        filter->mRequireFlag4 = true;
        dressed = WearFirstMatch(mOutfit.Get(), kPartBody, filter.Get());
        if (!dressed) {
            filter->SetParts(kPartTop);
            if (WearFirstMatch(mOutfit.Get(), kPartTop, filter.Get())) {
                filter->SetParts(kPartBottom);
                dressed = WearFirstMatch(mOutfit.Get(), kPartBottom, filter.Get());
            }
        }
    }
    if (!dressed) WearSomeClothes(category, skinTone);
}

void cTSWinProcJewelryPurchaseDialog::WearSomeClothes(uint32_t category, const Key &skinTone)
{
    constexpr uint32_t kUnwantedFlags = 9; // made for one Sim, and hidden (OutfitHelpers.h); given in 0x7014cf
    const cRZAutoRefCount<cTSSkinFilter> filter(new cTSSkinFilter(kPartBody));
    filter->SetAges(mAges);
    filter->SetGenders(mGenders);
    filter->SetHairTone(*mBuyerOutfit->GetHairTone());
    filter->SetSkinTone(skinTone);
    filter->SetCategory(category);
    filter->SetParts(kPartBody);
    filter->SetExcludedFlags(kUnwantedFlags);
    SkinKey picked{};
    if (SkinCatalog()->PickRandomType1(&picked, static_cast<cITSSkinFilter *>(filter.Get())))
        mOutfit->SetPartKey(kPartBody, kCategoryTryOn, *AsResourceKey(&picked));
}

// The hair the Sim that buys has with such clothes, or what stands in for it on the mannequin.
void cTSWinProcJewelryPurchaseDialog::WearBuyersHair(uint32_t category)
{
    const Keys *const hair = mBuyerOutfit->FindPartKeys(kPartHair, category);
    if (hair->empty()) return;
    cRZAutoRefCount<cITSSkinEntry> entry;
    if (!CASSystem()->LoadResource(AsSkinKey(&hair->back()), cITSSkinEntry::kInterfaceId, entry.AsPPVoid())) return;
    cITSSkinEntry *fitting = nullptr;
    for (const uint32_t wanted : {category, kCategoryEveryday}) {
        fitting = static_cast<cITSSkinEntry *>(
            CASSystem()->FindSkinPart(wanted, entry.Get(), mAges, mGenders, AsSkinKey(mOutfit->GetSkinTone()),
                                      AsSkinKey(mOutfit->GetHairTone()), 0));
        if (fitting != nullptr) break;
    }
    if (fitting != nullptr) mOutfit->SetPartKey(kPartHair, kCategoryTryOn, fitting->GetSkinEntryBase()->GetKey());
}

void cTSWinProcJewelryPurchaseDialog::AttachFace()
{
    if (!mMannequin) return;
    const cRZAutoRefCount<cITSWinSceneDBShape> shape(mMannequin->AsShape());
    if (!shape || !mOutfit) return;
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> root;
    if (!shape->QueryShapeInterface(nGZSceneGraph::cIShapeRefNode::kIid, root.AsPPVoid())) return;
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> skeleton;
    nGZSceneGraph::FindNodeOfKindByName(SkeletonName(mAges), root.Get(), 0xf, nGZSceneGraph::cICompositionTreeNode::kIid,
                                        skeleton.AsPPVoid());
    if (!skeleton) return;

    cITSCASBodyPartSystem *const bodyParts = BodyPartSystem();
    bodyParts->ApplyGuidText(mJewelryGrid->GetSelectedNames().c_str(), 1, 0);
    bodyParts->StoreBlockB8(mOutfit->GetSkinTone());
    bodyParts->StoreBlockC8(mOutfit->GetHairTone());
    bodyParts->ApplyAll(GetAgeCode(), GetGenderCode(), 1, 1, 0, 1);

    const cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> model(skeleton->GetParent());
    nGZSceneGraph::UndoSkinsWithWord(model.Get(), kFaceSkinWord);
    const cRZAutoRefCount<nGZSceneGraph::cIShape> face(
        static_cast<nGZSceneGraph::cIShape *>(bodyParts->GetPart(GetAgeCode(), GetGenderCode(), 0)));
    mOutfit->AttachSkin(model.Get(), skeleton.Get(), face.Get(), kFaceSkinWord, "face", true);

    ServiceRefVector linked{};
    bodyParts->CollectLinkedParts(GetAgeCode(), GetGenderCode(), 0, &linked, nullptr, nullptr);
    for (void **part = linked.mFirst; part != linked.mLast; ++part) {
        cRZAutoRefCount<nGZSceneGraph::cIShape> copy;
        static_cast<nGZSceneGraph::cIObjectGraphNode *>(*part)->Clone(1, nGZSceneGraph::cIShape::kIid, copy.AsPPVoid(),
                                                                     nullptr);
        mOutfit->AttachSkin(model.Get(), skeleton.Get(), copy.Get(), kFaceSkinWord, "face", false);
    }
    linked.ReleaseAndFree();
}

// ---- Buying ---------------------------------------------------------------------------------------------------------

bool cTSWinProcJewelryPurchaseDialog::AcceptCart()
{
    if (!mWindow) return false;
    if (mForShop) {
        BuyForShop();
    } else {
        BuyForFamily();
    }
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

void cTSWinProcJewelryPurchaseDialog::BuyForFamily()
{
    if (!mWindow || FamilyOf(mTarget) == nullptr) return;
    Keys keys;
    mCart->CopyKeys(&keys);
    // ORIGINAL-BUG: once for each piece, though the first time buys them all and leaves the cart empty.
    for (size_t i = 0; i < keys.size(); ++i) mCart->CheckOut();
}

void cTSWinProcJewelryPurchaseDialog::BuyForShop()
{
    if (mTarget == nullptr || !mForShop || !mCart) return;
    const int32_t bought = mCart->GetNewCount();
    mCart->CheckOut();
    mTarget->SetArgument(0, static_cast<uint32_t>(bought));
}

bool cTSWinProcJewelryPurchaseDialog::CancelCart()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

void cTSWinProcJewelryPurchaseDialog::LoadShopCart()
{
    if (!mForShop || !mCart) return;
    cRZAutoRefCount<jewelry::cITSOCLShoppingCart> shopCart;
    if (!mCart->QueryInterface(jewelry::cITSOCLShoppingCart::kIid, shopCart.AsPPVoid())) {
        mCart->Clear();
        return;
    }
    shopCart->LoadBatch();
    if (mCartGrid) {
        Keys keys;
        mCart->CopyKeys(&keys);
        for (const Key &key : keys) mCartGrid->AddItem(&key);
    }
    UpdateStockMeter();
}

// ---- cITSWinProcJewelryPurchaseDialog -------------------------------------------------------------------------------

int32_t cTSWinProcJewelryPurchaseDialog::GetUnitPrice() { return mCart->GetUnitPrice(); }

bool cTSWinProcJewelryPurchaseDialog::IsInCart(const Key *key) { return mCart->Contains(key); }

bool cTSWinProcJewelryPurchaseDialog::IsOwned(const Key *key)
{
    cITSFamily *const family = FamilyOf(mTarget);
    return family != nullptr && family->HasObjectInGroup1(reinterpret_cast<const FamilyKey *>(key)) != 0;
}

void cTSWinProcJewelryPurchaseDialog::OnSelectionChanged()
{
    if (!mJewelryGrid) return;
    UpdateControls();
    RefreshMannequin();
}

uint32_t cTSWinProcJewelryPurchaseDialog::GetAgeCode()
{
    switch (mAges) {
    case kToddler: return 0;
    case kChild: return 1;
    case kTeen: return 2;
    case kElder: return 4;
    case kYoungAdult: return 7;
    default: return 3;
    }
}

uint32_t cTSWinProcJewelryPurchaseDialog::GetGenderCode() { return mGenders == kFemale ? 1 : 0; }

jewelry::cITSJewelryBuyer::BinSet cTSWinProcJewelryPurchaseDialog::GetBins()
{
    return BinSet(mBins.begin(), mBins.end());
}

// ---- cITSObjectDialog -----------------------------------------------------------------------------------------------

void cTSWinProcJewelryPurchaseDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcJewelryPurchaseDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    mState = kIdle;
    mForShop = static_cast<const DialogParameters *>(parameters)->mKind == kBuyForShop;
    GZCOM()->GetClassObject(mForShop ? Cart::kShopCartClass : Cart::kFamilyCartClass, Cart::kIid, mCart.AsPPVoid());
    mCart->SetFlag(Cart::kIgnoreFunds, true);
    if (mTarget == nullptr || object == nullptr) return;
    cITSGlobals *const globals = TSGlobals();
    if (globals == nullptr) return;
    cITSFamilyManager *const families = FamilyManager(globals);

    if (mForShop) {
        ReadShopParameters(object, parameters);
    } else {
        mCart->UnidentifiedSlot6(mTarget->GetArgument(0));
        mCart->SetUnitPrice(mTarget->GetArgument(1));
        mStock = 0;
        mStockLimit = 0;
    }
    mCart->SetGoodsKind(GetGoodsKind());
    mUnidentified75 = false;
    GZCOM()->GetClassObject(kOutfitClass, kOutfitIid, mOutfit.AsPPVoid());
    mOutfit->SetPartValues(2, 0x80);

    if (families == nullptr) return;
    cRZAutoRefCount<Person> person;
    if (!mTarget->QueryInterface(kPersonIid, person.AsPPVoid())) return;
    ReadPerson(person.Get());
    cITSFamily *const family = families->GetFamily(static_cast<int16_t>(person->GetPersonData(kDataFamily, 1)));
    if (family == nullptr) return;
    ServiceRefVector owned{};
    family->CollectFilteredObjectsOfGroup1(&owned);
    for (void **it = owned.mFirst; it != owned.mLast; ++it) {
        cRZAutoRefCount<cISimFragmentKey> fragment;
        if (*it != nullptr && As<cIGZUnknown>(*it)->QueryInterface(cISimFragmentKey::kIid, fragment.AsPPVoid()))
            mFamilyJewelry.insert(*fragment->GetKey());
    }
    owned.ReleaseAndFree();
}

// A shop's numbers are in the locals of the tree that opened the dialog, as many as it has. The price and the production
// level take two each: what is below ten thousand, and the ten thousands.
void cTSWinProcJewelryPurchaseDialog::ReadShopParameters(cITSObjectHandle *stackFrame, const void *parameters)
{
    constexpr int32_t kTenThousand = 10000;
    auto *const frame = As<ifaces::cTSTreeStackElem>(stackFrame);
    const int32_t first = static_cast<const DialogParameters *>(parameters)->mFirstLocal;
    const auto has = [&](int32_t place) { return first + place < frame->GetLocalCount(); };
    const auto local = [&](int32_t place) -> int32_t { return static_cast<int16_t>(frame->GetLocal(first + place)); };

    int32_t value = 0;
    int32_t price = 1;
    int32_t level = 1;
    if (has(0)) value = local(0);
    if (has(1)) price = local(1) % kTenThousand;
    if (has(2)) level = local(2) % kTenThousand;
    if (has(3)) mStock = local(3);
    if (has(4)) mStockLimit = local(4);
    if (has(5)) price += local(5) * kTenThousand;
    if (has(6)) level += local(6) * kTenThousand;

    cRZAutoRefCount<jewelry::cITSOCLShoppingCart> shopCart;
    if (mCart->QueryInterface(jewelry::cITSOCLShoppingCart::kIid, shopCart.AsPPVoid())) {
        shopCart->SetProductionLevel(level);
        shopCart->SetStock(mStock);
    }
    mTarget->SetArgument(0, 0);
    mCart->UnidentifiedSlot6(value);
    mCart->SetUnitPrice(price);
}

void cTSWinProcJewelryPurchaseDialog::ReadPerson(Person *person)
{
    mCart->SetPerson(person);
    mSpecies = person->BodyKind();
    mAges = person->GetAgeFlag();
    mGenders = person->GetGenderFlag();
    cRZAutoRefCount<cIPersonModelOutfit> model;
    As<cTSObject>(person->GetSimObject())->QueryComponent(kPersonModelClass, kPersonModelIid, model.AsPPVoid());
    if (!model) return;
    GZCOM()->GetClassObject(kOutfitClass, kOutfitIid, mBuyerOutfit.AsPPVoid());
    mBuyerOutfit->CopyFrom(model->GetOutfit(), kCopyEverything);
    if (const Keys *const hair = mBuyerOutfit->FindPartKeys(kPartHair, kCategoryEveryday)) mBuyerHair = hair->back();
}

bool cTSWinProcJewelryPurchaseDialog::LoadWindow()
{
    bool loaded = false;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    const bool hasScript = !mWindow && LoadUIScript(kScriptInstance, nullptr, nullptr, controls.AsOut(), true);
    if (hasScript && controls) {
        controls->SetOwnsWindows(false);
        if (auto *const window = reinterpret_cast<Window *>(controls->GetWindowAt(0))) {
            if (window->GetParent() != nullptr) static_cast<Window *>(window->GetParent())->RemoveChild(window);
            cRZAutoRefCount<cIGZWinProcHost> host;
            // The window comes back through OnGenMessage5.
            if (window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid()))
                loaded = host->SetWinProc(static_cast<cRZWinProc4 *>(this));
        }
    }
    mTab = kFirstTab;
    return loaded;
}

bool cTSWinProcJewelryPurchaseDialog::Show()
{
    LoadWindow();
    auto *const winMgr = mWindow && !mBusy ? As<ifaces::cIGZWinMgr>(GetCachedWinMgr()) : nullptr;
    if (winMgr == nullptr) {
        mBusy = false;
        return false;
    }
    mBusy = true;
    mState = kOpen;
    if (auto *const mainWindow = static_cast<Window *>(winMgr->GetMainWindow())) {
        const int32_t top = (mainWindow->GetHeight() - mWindow->GetHeight()) / 2;
        const int32_t left = (mainWindow->GetWidth() - mWindow->GetWidth()) / 2;
        mWindow->MoveTo(left, top);
    }
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar != nullptr) toolbar->PushPause();
    mFunds = 0;
    if (cITSGlobals *const globals = TSGlobals()) {
        if (auto *const simulator = As<ifaces::cTSSimulator>(globals->GetSimulator()))
            mFunds = simulator->GetActiveFamilyFunds();
    }
    if (mForShop) LoadShopCart();
    OnSelectionChanged();
    RefillGrid();
    winMgr->DoModal(mWindow.Get());
    mWindow->Teardown();
    if (toolbar != nullptr) toolbar->PopPause();
    mBusy = false;
    return true;
}

void cTSWinProcJewelryPurchaseDialog::Accept()
{
    CancelCart();
    mState = kClosed;
}

cRZString &cTSWinProcJewelryPurchaseDialog::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcJewelryPurchaseDialogAdapters;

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
bool __fastcall Adapters::LoadWindow(Self *self) { return self->Self::LoadWindow(); }
bool __fastcall Adapters::AcceptCart(Self *self) { return self->Self::AcceptCart(); }
bool __fastcall Adapters::CancelCart(Self *self) { return self->Self::CancelCart(); }
bool __fastcall Adapters::AddToCart(Self *self, void *, Grid *grid) { return self->Self::AddToCart(grid); }
bool __fastcall Adapters::RemoveFromCart(Self *self) { return self->Self::RemoveFromCart(); }
bool __fastcall Adapters::ChangeMannequin(Self *self) { return self->Self::ChangeMannequin(); }
bool __fastcall Adapters::ShowGrid(Self *self, void *, uint32_t windowId) { return self->Self::ShowGrid(windowId); }
void __fastcall Adapters::RefreshMannequin(Self *self) { self->Self::RefreshMannequin(); }
void __fastcall Adapters::UpdateControls(Self *self) { self->Self::UpdateControls(); }
void __fastcall Adapters::RefillGrid(Self *self) { self->Self::RefillGrid(); }
int32_t __fastcall Adapters::GetUnitPrice(Face *face) { return static_cast<Self *>(face)->Self::GetUnitPrice(); }
bool __fastcall Adapters::IsInCart(Face *face, void *, const Key *key)
{
    return static_cast<Self *>(face)->Self::IsInCart(key);
}
bool __fastcall Adapters::IsOwned(Face *face, void *, const Key *key)
{
    return static_cast<Self *>(face)->Self::IsOwned(key);
}
void __fastcall Adapters::OnSelectionChanged(Face *face) { static_cast<Self *>(face)->Self::OnSelectionChanged(); }
uint32_t __fastcall Adapters::GetAgeCode(Face *face) { return static_cast<Self *>(face)->Self::GetAgeCode(); }
uint32_t __fastcall Adapters::GetGenderCode(Face *face) { return static_cast<Self *>(face)->Self::GetGenderCode(); }
Adapters::Face::BinSet *__fastcall Adapters::GetBins(Face *face, void *, Face::BinSet *out)
{
    return ::new (out) Face::BinSet(static_cast<Self *>(face)->Self::GetBins());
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
void __fastcall Adapters::AttachFace(Self *self) { self->AttachFace(); }
void __fastcall Adapters::SelectCategory(Self *self, void *, uint32_t button) { self->SelectCategory(button); }
void __fastcall Adapters::BuyForFamily(Self *self) { self->BuyForFamily(); }
void __fastcall Adapters::BuyForShop(Self *self) { self->BuyForShop(); }
void __fastcall Adapters::SelectBins(Self *self) { self->SelectBins(); }
void __fastcall Adapters::RefillJewelryGrid(Self *self) { self->RefillJewelryGrid(); }
void __fastcall Adapters::UpdateStockMeter(Self *self) { self->UpdateStockMeter(); }
bool __fastcall Adapters::HasJewelry(Self *self, void *, uint32_t ages, uint32_t genders)
{
    return self->HasJewelry(ages, genders);
}
void __fastcall Adapters::LoadShopCart(Self *self) { self->LoadShopCart(); }
int32_t __fastcall Adapters::GetCartTotal(Self *self) { return self->GetCartTotal(); }
void __fastcall Adapters::LoadBins(Self *self) { self->LoadBins(); }
void __fastcall Adapters::UpdateCategoryButtons(Self *self) { self->UpdateCategoryButtons(); }
