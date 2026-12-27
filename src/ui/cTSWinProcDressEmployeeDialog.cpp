// The dialog that dresses an employee for work (src/ui/cTSWinProcDressEmployeeDialog.h).
#include "ui/cTSWinProcDressEmployeeDialog.h"

#include "cas/cTSBinCatalog.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSSimFragment.h"
#include "game/vtable.h"
#include "gz/GZCOM.h"
#include "gz/cGZWin.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZWin.h"
#include "gz/cRZCursor.h"
#include "ifaces/NbrOwnerInfo.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesD.h"
#include "rz/MiscHelpersA.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/TopCallersA.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSPerson.h"
#include "ui/ClothingDialogShared.h"
#include "ui/cITSUICASComponentBin.h"
#include "ui/ToolbarCheats.h"
#include "ui/VacationDialogParts.h"

#pragma comment(linker, "/alternatename:_cTSWinProcDressEmployeeDialog_Constructor=??0cTSWinProcDressEmployeeDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcDressEmployeeDialog_Destructor=??1cTSWinProcDressEmployeeDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcDressEmployeeDialog_vftable=??_7cTSWinProcDressEmployeeDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcDressEmployeeDialog_objectdialog_vftable=??_7cTSWinProcDressEmployeeDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcDressEmployeeDialog_face_vftable=??_7cTSWinProcDressEmployeeDialog@@6B@")

using namespace nTSCASCore;
using nTSUICAS::cITSUICASComponent;

namespace {

using ComponentRef = cRZAutoRefCount<cITSUICASComponent>;

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kDressTextTable = 0xd8;
constexpr uint16_t kDeleteOutfitTitle = 0x30;
constexpr uint16_t kDeleteOutfitQuestion = 0x31;

// The panels' own flags, set by CreatePanels (0x6ef152). The outfits' (cTSUICASComponentBin.h): 1 no badge of the pack,
// 2 the Sims drawn without the parts their outfits lack. The hair's are the clothing panel's
// (cTSUICASComponentClothing.h): 1 opens on everyday, 2 no category chosen at first, 4 closes to everyday.
constexpr uint32_t kPanelFlag1 = 1;
constexpr uint32_t kPanelFlag2 = 2;
constexpr uint32_t kPanelFlag4 = 4;
constexpr uint32_t kAllButFlag20Parts = ~0x20u; // the skins with that flag are not listed

constexpr uint32_t kOutfitTypeId = 0xac598eac;
constexpr uint32_t kPersonOutfit = 1; // the instance of what a Sim wears, in its own group
constexpr uint32_t kWorkOutfitResource = 0xb0858c5f;
constexpr uint32_t kBinTypeId = 0x6c4f359d;
constexpr uint32_t kWorkOutfitsBin = 0xb08ef162; // the instance of the lot's bin
constexpr uint32_t kBinFlags = 0x1d;             // UNKNOWN: what each of them is (EnsureBin, 0x6ef41f, sets them)
constexpr uint32_t kFragmentTypeId = 0x0c560f39;
constexpr uint32_t kSegmentIid = 0x656b8f0c; // cIGZPersistDBSegment

constexpr uint32_t kSavedAspects = kAspectHairTone | kAspectHair | kAspectClothes;
constexpr uint32_t kMadeForAspects = kAspectAges | kAspectGenders | kAspectSpecies;
constexpr uint32_t kFragmentsOfOutfits = 1; // FilterFragments' type

// Person data.
constexpr uint32_t kOutfitCategoryField = 8;
constexpr uint32_t kWorkOutfitField = 0x69; // its number

cITSBinCatalog *BinCatalog()
{
    return CachedService<cITSBinCatalog, ts2_rva_10faf78, cTSBinCatalog::kServiceId, cTSBinCatalog::kIid>();
}

cIGZPersistResourceManager *ResourceManager()
{
    return static_cast<cIGZPersistResourceManager *>(clothing::PersistSystem()->GetResourceManager());
}

cRZAutoRefCount<cITSSimOutfitData> NewOutfit()
{
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    GZCOM()->GetClassObject(kOutfitTypeId, cITSSimOutfitData::kInterfaceId, outfit.AsPPVoid());
    return outfit;
}

cRZAutoRefCount<cITSSimOutfitData> ReadOutfit(const cGZPersistResourceKey &key)
{
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    clothing::PersistSystem()->GetResource(&key.type, cITSSimOutfitData::kInterfaceId, outfit.AsPPVoid(), 0, 0);
    return outfit;
}

// The package a resource with that key belongs in.
cRZAutoRefCount<cIGZPersistDBSegment> SegmentFor(const cGZPersistResourceKey &key)
{
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    clothing::PersistSystem()->FindSegment(&key.type, kSegmentIid, segment.AsPPVoid());
    return segment;
}

int32_t PersonData(cITSPerson *person, uint32_t field)
{
    return static_cast<int16_t>(As<ifaces::cITSPerson>(person)->GetPersonData(field, 1));
}

} // namespace

cITSWinProcDressEmployeeDialog *__cdecl cTSWinProcDressEmployeeDialog::Create() { return new cTSWinProcDressEmployeeDialog; }

cTSWinProcDressEmployeeDialog::cTSWinProcDressEmployeeDialog() {}

cTSWinProcDressEmployeeDialog::~cTSWinProcDressEmployeeDialog() noexcept {}

bool cTSWinProcDressEmployeeDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcDressEmployeeDialog::kIid) return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcDressEmployeeDialog *>(this);
    AddRef();
    return true;
}

void cTSWinProcDressEmployeeDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    cTSWinProcBaseObjectDialog::Bind(object, parameters);
    if (!mObject) return;
    mOutfitKey = {kOutfitTypeId, nTSUICAS::CurrentLotGroup(), 0, kWorkOutfitResource};
    mPerson = nullptr;
    static_cast<cIGZUnknown *>(mObject)->QueryInterface(cITSPerson::kIid, mPerson.AsPPVoid());
    LoadOutfit();
    EnsureBin();
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcDressEmployeeDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseDialog::OnGenMessage5(window, message)) return false;
    Window()->SetFlag(cGZWin::kFlagTimerWindow, 1);
    mProperties.LoadFromChild(As<cIGZWin>(Window()), kPropertyHost);
    AttachSimView();
    FindClothesButton();
    CreateSimEditor();
    CreatePanels();
    OpenFirstPanel();
    UpdateControls();
    return true;
}

bool cTSWinProcDressEmployeeDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mEditor = nullptr;
    mClothesButton = nullptr;
    mPerson = nullptr;
    mOutfit = nullptr;
    mBin = nullptr;
    mSimView.Detach();
    mPanels.Clear();
    mOutfitNumbers.clear();
    mProperties.mProperties.clear();
    return cTSWinProcBaseDialog::OnGenMessage6(window, message);
}

bool cTSWinProcDressEmployeeDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kTick) return cRZWinProc4::DoWinProcMessage(window, message);
    mSimView.Update();
    for (int32_t i = 0; i < mPanels.GetCount(); ++i) mPanels.Get(i)->Update(1);
    if (mEditor) {
        if (const int32_t changes = mEditor->GetChanges()) {
            OnEdited(changes);
            mEditor->ClearChanged();
        }
    }
    return false;
}

bool cTSWinProcDressEmployeeDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == static_cast<int32_t>(kCommandPickWindow)) return OnButtonClick(window, message);
    if (message->param1 == static_cast<int32_t>(nTSUICAS::cTSUICASComponent::kPanelOpened)) {
        const auto panel = static_cast<uint32_t>(message->param2);
        if (panel == mPanels.GetWindowId(kOutfitsPanel)) {
            OpenPanel(kOutfitsPanel);
            return true;
        }
        if (panel == mPanels.GetWindowId(kHairPanel)) {
            OpenPanel(kHairPanel);
            return true;
        }
    }
    return cTSWinProcBaseDialog::OnCommand(window, message);
}

bool cTSWinProcDressEmployeeDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (static_cast<uint32_t>(message->param2)) {
    case kAcceptButton: return OnCommandA();
    case kCancelButton: return OnCommandB();
    case kSaveButton: return Save();
    case kDesignButton:
    case kClothesButton: return ShowClothes();
    case kOutfitsButton: return ShowOutfits();
    default: return false;
    }
}

bool cTSWinProcDressEmployeeDialog::AttachSimView()
{
    if (!mPerson || !Window() || !mSimView.Attach(Window())) return false;
    mSimView.SetOutfit(mOutfit.Get(), kCategoryTryOn, 0, false);
    return true;
}

bool cTSWinProcDressEmployeeDialog::FindClothesButton()
{
    mClothesButton = nullptr;
    if (!Window()->GetChildInterfaceRecursive(kClothesButton, cIGZWinBtn::kIID, mClothesButton.AsPPVoid())) return false;
    // Its commands come to the dialog's window.
    As<ifaces::cIGZWin>(mClothesButton->GetWindow())->SetUserData(reinterpret_cast<uint32_t>(Window()));
    return true;
}

bool cTSWinProcDressEmployeeDialog::CreateSimEditor()
{
    if (mEditor) return true;
    GZCOM()->GetClassObject(cITSUISimEditor::kClassId, cITSUISimEditor::kIid, mEditor.AsPPVoid());
    mEditor->HoldOutfit(mOutfit.Get());
    mEditor->SetValidParts(kSavedAspects);
    return true;
}

bool cTSWinProcDressEmployeeDialog::CreatePanels()
{
    ComponentRef outfits;
    if (!Window()->GetChildInterfaceRecursive(kOutfitsPanelWindow, cITSUICASComponent::kIid, outfits.AsPPVoid())) return false;
    outfits->SetFlags(kPanelFlag1, true);
    outfits->SetFlags(kPanelFlag2, true);
    cRZAutoRefCount<nTSUICAS::cITSUICASComponentBin> bin;
    outfits->QueryInterface(nTSUICAS::cITSUICASComponentBin::kIid, bin.AsPPVoid());
    bin->SetBin(mBin.Get());
    outfits->SetText(nTSUICAS::cTSUICASComponent::kDeleteTitleText,
                     vacation_ui::TableText(kDressTextTable, kDeleteOutfitTitle, kTextGroup).AsInterface());
    outfits->SetText(nTSUICAS::cTSUICASComponent::kDeleteQuestionText,
                     vacation_ui::TableText(kDressTextTable, kDeleteOutfitQuestion, kTextGroup).AsInterface());
    mPanels.Add(outfits.Get());

    ComponentRef clothes;
    if (!Window()->GetChildInterfaceRecursive(kClothesPanelWindow, cITSUICASComponent::kIid, clothes.AsPPVoid())) return false;
    clothes->SetListedPartFlags(kAllButFlag20Parts);
    mPanels.Add(clothes.Get());

    ComponentRef hair;
    if (!Window()->GetChildInterfaceRecursive(kHairPanelWindow, cITSUICASComponent::kIid, hair.AsPPVoid())) return false;
    hair->SetFlags(kPanelFlag1, false);
    hair->SetFlags(kPanelFlag4, false);
    hair->SetFlags(kPanelFlag2, true);
    hair->SetListedPartFlags(kAllButFlag20Parts);
    mPanels.Add(hair.Get());

    mPanels.Init(mEditor.Get());
    return true;
}

void cTSWinProcDressEmployeeDialog::OpenFirstPanel()
{
    if (mIsPanelChosen) return;
    bool hasOutfits = false;
    if (mBin && mOutfit) {
        CASItemVector items;
        hasOutfits = clothing::CASSystem()->FilterFragments(mBin.Get(), &items, mOutfit->GetAges(), mOutfit->GetGenders(),
                                                            mOutfit->GetSpecies(), nullptr, nullptr, kFragmentsOfOutfits);
    }
    OpenPanel(hasOutfits ? kOutfitsPanel : kClothesPanel);
    mIsPanelChosen = true;
}

void cTSWinProcDressEmployeeDialog::OpenPanel(int32_t panel)
{
    ServiceQueryHolder windows;
    windows.QueryWithIdsA();
    auto *const cursors =
        static_cast<cIGZCursorManager *>(static_cast<ifaces::cIGZWinMgr *>(windows.mObject)->GetCursorManager());
    windows.ReleaseObject();
    cursors->GetCursor(cRZCursorManager::kWait)->SetCursor(true);
    mPanels.Select(panel);
    UpdateControls();
    cursors->GetCursor(cRZCursorManager::kArrow)->SetCursor(true);
}

bool cTSWinProcDressEmployeeDialog::ShowClothes()
{
    OpenPanel(kClothesPanel);
    return true;
}

bool cTSWinProcDressEmployeeDialog::ShowOutfits()
{
    OpenPanel(kOutfitsPanel);
    return true;
}

void cTSWinProcDressEmployeeDialog::UpdateControls()
{
    const int32_t panel = mPanels.GetActiveIndex();
    const bool outfitsShown = panel == kOutfitsPanel;
    SetChildFlagNotify(Window(), kOutfitsControls, !outfitsShown, 1);
    SetChildFlagNotify(Window(), kDesignControls, outfitsShown, 1);
    SetChildFlagNotify(Window(), kClothesControls, panel == kClothesPanel, 1);
    SetChildFlagNotify(Window(), kHairControls, panel == kHairPanel, 1);
    SetChildFlagNotify(Window(), kSaveButton, !outfitsShown, 1);
    FindChildAndSetEnabled(Window(), kOutfitsButton, outfitsShown);
    FindChildAndSetEnabled(Window(), kDesignButton, !outfitsShown);
    SetWindowEnabled(Window(), kSaveButton, IsChanged());
    SetWindowEnabled(Window(), kAcceptButton, IsChanged() || !mOutfitNumbers.empty());
    mClothesButton->SetOnState(panel == kClothesPanel);
}

// ---- the outfit ------------------------------------------------------------------------------------------------------

bool cTSWinProcDressEmployeeDialog::LoadOutfit()
{
    if (!mOutfit) mOutfit = NewOutfit();
    if (!mPerson) return false;
    auto *const person = As<ifaces::cITSPerson>(mPerson.Get());
    auto *const selector = As<ifaces::cITSObjectSelector>(person->GetSimObject()->GetObjectInfo());
    if (!selector) return false;

    ResourceKeyVector lotOutfits;
    clothing::PersistSystem()->ListKeys(&lotOutfits, mOutfitKey.group, kOutfitTypeId);
    mOutfitNumbers.clear();
    for (const cGZPersistResourceKey &key : lotOutfits) {
        if (toolbarcheats::IsWorkOutfitKey(&key)) mOutfitNumbers.insert(key.instance);
    }

    auto *const file = static_cast<ifaces::NbrOwnerInfo *>(selector->GetSourceFileRef());
    const cGZPersistResourceKey ownKey{kOutfitTypeId, file->GetValue(), kPersonOutfit, 0};
    const uint32_t category = OutfitCategoryOfIndex(static_cast<uint32_t>(PersonData(mPerson.Get(), kOutfitCategoryField)));
    const auto own = ReadOutfit(ownKey);
    if (!own) return false;
    mOutfit->MergeFrom(own.Get());
    if (category == kCategoryTryOn) {
        // The Sim is at work: it wears one of the lot's outfits.
        cGZPersistResourceKey workKey = mOutfitKey;
        workKey.instance = static_cast<uint32_t>(PersonData(mPerson.Get(), kWorkOutfitField));
        if (const auto work = ReadOutfit(workKey))
            mOutfit->CopyCategoriesFrom(work.Get(), kCategoryTryOn, kPartHair | kClothes, false);
    } else {
        mOutfit->CopyCategory(category, kCategoryTryOn, true, 0);
    }
    mOutfit->SetWearOverrides(false);
    mChosenAspects = kMadeForAspects;
    return true;
}

void cTSWinProcDressEmployeeDialog::OnEdited(int32_t changes)
{
    if (mPanels.GetActiveIndex() == kOutfitsPanel && changes == kChangedEverything) {
        mPanels.Get(kOutfitsPanel)->NotifyPanels(static_cast<uint32_t>(kChangedEverything));
    } else {
        uint32_t category = mOutfit->GetActiveCategory();
        uint32_t parts = 0;
        if (changes == kChangedClothes) {
            category = kCategoryCasual1;
            parts = kPartHair;
            mChosenAspects |= kAspectHair;
        } else if (changes == kChangedCategory) {
            parts = kClothes;
            mChosenAspects |= kAspectClothes;
        }
        mOutfit->CopyCategory(category, kCategoryTryOn, true, parts);
        mSimView.SetOutfit(mOutfit.Get(), kCategoryTryOn, 0, false);
    }
    mChanged = true;
    UpdateControls();
}

bool cTSWinProcDressEmployeeDialog::OnCommandA()
{
    uint32_t number = 0;
    if (mPanels.GetActiveIndex() == kOutfitsPanel) {
        cGZPersistResourceKey selected{0, 0, 0, 0};
        if (mPanels.Get(kOutfitsPanel)->GetSelectedKey(&selected)) number = selected.instance;
    } else {
        SaveOutfit();
        number = mOutfitKey.instance;
    }
    if (number != 0) As<ifaces::cITSPerson>(mPerson.Get())->SetPersonData(kWorkOutfitField, number, 1);
    return cTSWinProcBaseObjectDialog::OnCommandA();
}

bool cTSWinProcDressEmployeeDialog::Save()
{
    if (SaveOutfit()) mPanels.Get(kOutfitsPanel)->SelectItem(&mOutfitKey);
    UpdateControls();
    return true;
}

bool cTSWinProcDressEmployeeDialog::SaveOutfit()
{
    if (!mChanged) return true;

    // Only what the panels change and whom it fits, and only as clothes for work.
    const auto saved = NewOutfit();
    saved->SetValidParts(0);
    mOutfit->SetValidParts(kSavedAspects | kMadeForAspects);
    saved->MergeFrom(mOutfit.Get());
    mOutfit->SetValidParts(0xffffffff);
    saved->CopyCategory(kCategoryCasual1, kCategoryTryOn, true, kPartHair);
    saved->SetActiveCategory(kCategoryTryOn);
    saved->ClearCategory(kAllCategories & ~kCategoryTryOn);
    const cGZPersistResourceKey &key = TakeFreeOutfitKey();
    saved->SetKey(key);
    const bool isSaved = clothing::PersistSystem()->SaveResource(saved.Get(), nullptr) != 0;
    ResourceManager()->ForgetResource(key);
    if (!isSaved) return false;

    mOutfitNumbers.insert(key.instance);
    if (!mIsBinFiled) FileBin();
    cRZAutoRefCount<cITSSimFragment> fragment;
    GZCOM()->GetClassObject(kFragmentTypeId, cITSSimFragment::kInterfaceId, fragment.AsPPVoid());
    cGZPersistResourceKey fragmentKey = key;
    fragmentKey.type = kFragmentTypeId;
    fragment->SetKey(fragmentKey);
    fragment->SetObjectKey(saved->GetKey());
    fragment->SetBinKey(mBin->GetKey());
    BinCatalog()->AddFragment(fragment.Get(), SegmentFor(fragmentKey).Get(), true);
    mChanged = false;
    return true;
}

const cGZPersistResourceKey &cTSWinProcDressEmployeeDialog::TakeFreeOutfitKey()
{
    uint32_t number = 1;
    for (const uint32_t used : mOutfitNumbers) {
        if (used > number) break;
        ++number;
    }
    mOutfitKey.instance = number;
    return mOutfitKey;
}

// ---- the bin of the lot's work outfits ---------------------------------------------------------------------------------

cGZPersistResourceKey cTSWinProcDressEmployeeDialog::BinKey() const
{
    return {kBinTypeId, mOutfitKey.group, kWorkOutfitsBin, mOutfitKey.resource};
}

void cTSWinProcDressEmployeeDialog::EnsureBin()
{
    if (mBin || FindBin()) return;
    GZCOM()->GetClassObject(kBinTypeId, cITSBinInfo::kInterfaceId, mBin.AsPPVoid());
    mBin->SetKey(BinKey());
    mBin->SetTypeMask(kBinGameSim);
    mBin->SetFlags(kBinFlags);
    FileBin();
}

bool cTSWinProcDressEmployeeDialog::FindBin()
{
    if (mBin) return true;
    const cGZPersistResourceKey key = BinKey();
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    mIsBinFiled = ResourceManager()->FindSegmentWithKey(key, segment.AsOut()) != 0;
    if (mIsBinFiled) {
        mIsBinFiled = static_cast<uint8_t>(clothing::PersistSystem()->GetResource(&key.type, cITSBinInfo::kInterfaceId,
                                                                                 mBin.AsPPVoid(), 0, 0)) != 0;
    }
    return mIsBinFiled;
}

void cTSWinProcDressEmployeeDialog::FileBin()
{
    if (mIsBinFiled) return;
    mIsBinFiled = BinCatalog()->AddBin(mBin.Get(), SegmentFor(BinKey()).Get());
}
