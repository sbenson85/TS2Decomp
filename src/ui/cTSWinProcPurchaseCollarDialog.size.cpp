// The dialog in which collars are bought (src/ui/cTSWinProcPurchaseCollarDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcPurchaseCollarDialog.h"

#include "cas/cTSBinCatalog.h"
#include "cas/cTSSimFragment.h"
#include "cas/cTSSkinCatalog.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWinProc.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ts/cTSTradeableRewardsService.h"
#include "ui/ClothingDialogShared.h" // SkinCatalog, DialogOperand
#include "ui/PetDialogShared.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIWinHandler.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized
#include "ui/cTSWinSceneGraph.h"            // UIMakeMoneyString

#pragma comment(linker, "/alternatename:_cTSCollarFragmentFilter_Constructor=??0cTSCollarFragmentFilter@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSCollarFragmentFilter_vftable=??_7cTSCollarFragmentFilter@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcPurchaseCollarDialog_Constructor=??0cTSWinProcPurchaseCollarDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPurchaseCollarDialog_Destructor=??1cTSWinProcPurchaseCollarDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPurchaseCollarDialog_vftable=??_7cTSWinProcPurchaseCollarDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPurchaseCollarDialog_objectdialog_vftable=??_7cTSWinProcPurchaseCollarDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPurchaseCollarDialog_face_vftable=??_7cTSWinProcPurchaseCollarDialog@@6B@")

using namespace nTSCASCore;
using clothing::AsSkinKey;
using clothing::SkinCatalog;
using jewelry::cITSOCLShoppingCart;
using jewelry::cITSShoppingCart;

namespace {

constexpr int32_t kCollarFragments = 0x10; // the type of bin the collars are in

// Bits of a skin entry's species.
constexpr uint32_t kHumanBit = 1;
constexpr uint32_t kSpeciesBits[cTSWinProcPurchaseCollarDialog::kSpeciesCount] = {2, 4, 8};
constexpr uint32_t kHiddenFlag = 1; // of a skin entry's flags

cITSBinCatalog *BinCatalog()
{
    return CachedService<cITSBinCatalog, ts2_rva_10faf78, cTSBinCatalog::kServiceId, cTSBinCatalog::kIid>();
}

cRZAutoRefCount<cITSTradeableRewardsService> TradeableRewards()
{
    using Service = cTSTradeableRewardsService;
    return cRZAutoRefCount<cITSTradeableRewardsService>(
        CachedService<cITSTradeableRewardsService, ts2_rva_10faf90, Service::kServiceId, Service::kIid>());
}

// The mesh overlay with that key; null when there is none.
CollarRef FindCollar(cITSSkinCatalog *catalog, const cGZPersistResourceKey &key)
{
    CollarRef collar;
    if (!catalog->ApplyEntry(AsSkinKey(&key), cITSMeshOverlayEntry::kInterfaceId, collar.AsPPVoid())) return CollarRef();
    return collar;
}

cITSSimFragment *AsFragment(cIGZUnknown *fragment) { return static_cast<cITSSimFragment *>(fragment); }

void ShowInFormat(ifaces::cIGZWin *text, const cRZString &format, const cRZString *value)
{
    cRZString caption;
    caption.Sprintf(format.ToChar(), value->ToChar());
    text->SetCaption(&caption);
}

} // namespace

// ---- the collars there are ------------------------------------------------------------------------------------------

cTSCollarFragmentFilter::cTSCollarFragmentFilter() : mCatalog(SkinCatalog()) {}

bool cTSCollarFragmentFilter::Accept(cIGZUnknown *fragment)
{
    if (!cTSMeshOverlayFragmentFilter::Accept(fragment)) return false;
    const CollarRef collar = FindCollar(mCatalog, AsFragment(fragment)->GetObjectKey());
    if (!collar || collar->GetSkinEntryBase()->GetSpecies() == kHumanBit) return false;
    if ((collar->GetSkinEntryBase()->GetFlags() & kHiddenFlag) != 0 || collar->GetSubtype() != kCollarSubtype) return false;
    const cRZAutoRefCount<cITSTradeableRewardsService> rewards = TradeableRewards();
    return !rewards || !rewards->IsMappedKey(&AsFragment(fragment)->GetBinKey());
}

void cTSWinProcPurchaseCollarDialog::ReadCollars()
{
    cITSBinCatalog *const bins = BinCatalog();
    cITSSkinCatalog *const catalog = SkinCatalog();
    BinList fragments;
    cTSCollarFragmentFilter filter;
    bins->GetFragmentsOfType(&fragments, kCollarFragments, &filter);
    for (const BinRef &fragment : fragments) {
        const CollarRef collar = FindCollar(catalog, AsFragment(fragment.Get())->GetObjectKey());
        if (!collar) continue;
        const uint32_t species = collar->GetSkinEntryBase()->GetSpecies();
        for (uint32_t i = 0; i < kSpeciesCount; ++i)
            if ((species & kSpeciesBits[i]) != 0) mCollars[i].push_back(collar);
    }
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

cITSWinProcPurchaseCollarDialog *__cdecl cTSWinProcPurchaseCollarDialog::Create()
{
    return new cTSWinProcPurchaseCollarDialog;
}

cTSWinProcPurchaseCollarDialog::cTSWinProcPurchaseCollarDialog()
{
    GZCOM()->GetClassObject(cITSShoppingCart::kFamilyCartClass, cITSShoppingCart::kIid, mCart.AsPPVoid());
}

cTSWinProcPurchaseCollarDialog::~cTSWinProcPurchaseCollarDialog() noexcept = default;

bool cTSWinProcPurchaseCollarDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcPurchaseCollarDialog::kIid) return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPurchaseCollarDialog *>(this);
    AddRef();
    return true;
}

void cTSWinProcPurchaseCollarDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    cTSWinProcBaseObjectDialog::Bind(object, parameters);
    ReadLocals(object, parameters);
}

// The two prices take two locals each: what is below ten thousand, and the ten thousands. A family's dialog may leave out
// all but the first.
void cTSWinProcPurchaseCollarDialog::ReadLocals(cITSObjectHandle *stackFrame, const void *parameters)
{
    enum Local : int32_t { kForShop, kPrice, kSecondPrice, kStockNow, kLimit, kPriceTenThousands, kSecondPriceTenThousands };
    constexpr int32_t kTenThousand = 10000;
    constexpr int32_t kFewestLocals = 2;
    constexpr int32_t kFewestLocalsOfShop = 5;
    constexpr int kTooFewLocals = 0x7c;

    auto *const frame = As<ifaces::cTSTreeStackElem>(stackFrame);
    const int32_t count = frame->GetLocalCount();
    if (count < kFewestLocals) throw kTooFewLocals;
    const int32_t first = static_cast<const clothing::DialogOperand *>(parameters)->mFirstLocal;
    const auto local = [&](Local place, int32_t otherwise) -> int32_t {
        return first + place < count ? static_cast<int16_t>(frame->GetLocal(first + place)) : otherwise;
    };
    const bool forShop = local(kForShop, 0) != 0;
    if (forShop && count < kFewestLocalsOfShop) throw kTooFewLocals;

    GZCOM()->GetClassObject(forShop ? cITSShoppingCart::kShopCartClass : cITSShoppingCart::kFamilyCartClass,
                            cITSShoppingCart::kIid, mCart.AsPPVoid());
    mCart->SetUnitPrice(local(kPrice, 1) + local(kPriceTenThousands, 0) * kTenThousand);
    if (!forShop) return;

    const int32_t secondPrice = local(kSecondPrice, 1) + local(kSecondPriceTenThousands, 0) * kTenThousand;
    mStock = local(kStockNow, 0);
    mStockLimit = local(kLimit, 0);
    cRZAutoRefCount<cITSOCLShoppingCart> shopCart;
    if (mCart->QueryInterface(cITSOCLShoppingCart::kIid, shopCart.AsPPVoid())) {
        shopCart->SetProductionLevel(secondPrice);
        shopCart->SetStock(mStock);
    }
}

bool cTSWinProcPurchaseCollarDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != cTSWinProcGrid::kMsgSelectionChanged)
        return cTSWinProcBaseObjectDialog::DoWinProcMessage(window, message);
    OnCollarSelected();
    return true;
}

bool cTSWinProcPurchaseCollarDialog::OnCommandId(uint32_t id)
{
    const cTSUIWaitCursor wait;
    switch (id) {
    case kAddButton: AddSelected(); return true;
    case kRemoveButton: RemoveSelected(); return true;
    case kCollarsPageButton: ShowPage(kCollarsPage); return true;
    case kCartPageButton: ShowPage(kCartPage); return true;
    case kLargeDogsButton: ShowSpecies(kLargeDogs); return true;
    case kSmallDogsButton: ShowSpecies(kSmallDogs); return true;
    case kCatsButton: ShowSpecies(kCats); return true;
    default: return cTSWinProcBaseObjectDialog::OnCommandId(id);
    }
}

bool cTSWinProcPurchaseCollarDialog::OnCommandA()
{
    const int32_t bought = mCart->GetNewCount();
    mCart->CheckOut();
    As<cITSObject>(GetTarget())->SetArgument(kBoughtArgument, static_cast<int16_t>(bought));
    return cTSWinProcBaseObjectDialog::OnCommandA();
}

// ---- filling the window ----------------------------------------------------------------------------------------------

bool cTSWinProcPurchaseCollarDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseObjectDialog::OnGenMessage5(window, message)) return false;
    const cTSUIWaitCursor wait;
    SetUpCart();
    ReadCollars();
    mPicture.Attach(static_cast<ifaces::cIGZWin *>(mWindow.mObject), kPicture, kPictureMask);
    SetUpGrids();
    SetUpTexts();
    SetUpStockMeter();
    ReadCart();
    Refresh();
    return true;
}

void cTSWinProcPurchaseCollarDialog::SetUpCart()
{
    constexpr uint32_t kCollars = 1;
    cRZAutoRefCount<cITSPerson> buyer;
    // DEVIATION(ub-fix): the original asks a target that is null too (0x6fa21a).
    if (cTSObject *const target = GetTarget()) As<cIGZUnknown>(target)->QueryInterface(cITSPerson::kIid, buyer.AsPPVoid());
    mCart->SetPerson(As<ifaces::cITSPerson>(buyer.Get()));
    mCart->SetProductType(kCollars);
    cRZAutoRefCount<cITSOCLShoppingCart> shopCart;
    if (mCart->QueryInterface(cITSOCLShoppingCart::kIid, shopCart.AsPPVoid())) shopCart->LoadBatch();
}

cRZAutoRefCount<cTSWinProcCollarGrid> cTSWinProcPurchaseCollarDialog::NewGrid(uint32_t windowId)
{
    cRZAutoRefCount<cIGZWinGen> window;
    auto *const dialog = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    cRZAutoRefCount<cTSWinProcCollarGrid> grid;
    if (dialog->GetChildInterfaceRecursive(windowId, cIGZWinGen::kIID, window.AsPPVoid())) {
        grid = new cTSWinProcCollarGrid(As<ifaces::cIGZWinGen>(window.Get()));
        grid->mCart = mCart.Get();
    }
    return grid;
}

void cTSWinProcPurchaseCollarDialog::SetUpGrids()
{
    constexpr uint32_t kSelectMany = 3; // cTSWinProcGrid's modes: 0 selects nothing, 1 one item
    mCollarGrid = NewGrid(kCollarGridWindow);
    mCartGrid = NewGrid(kCartGridWindow);
    if (mCartGrid) mCartGrid->SetSelectionMode(kSelectMany);
}

void cTSWinProcPurchaseCollarDialog::SetUpTexts()
{
    auto *const dialog = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    if (dialog->GetChildInterfaceRecursive(kCountText, cIGZWin::kIid, mCountText.AsPPVoid()))
        mCountFormat = *static_cast<const cIGZString *>(mCountText->GetCaption());
    if (dialog->GetChildInterfaceRecursive(kTotalText, cIGZWin::kIid, mTotalText.AsPPVoid()))
        mTotalFormat = *static_cast<const cIGZString *>(mTotalText->GetCaption());
}

void cTSWinProcPurchaseCollarDialog::SetUpStockMeter()
{
    using jewelry::cIProgressBar;
    auto *const dialog = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    cRZAutoRefCount<cIGZWinGen> meterWindow;
    if (!dialog->GetChildInterfaceRecursive(kStockMeterWindow, cIGZWinGen::kIID, meterWindow.AsPPVoid())) return;
    if (!HasStockLimit()) {
        meterWindow->GetWindow()->Hide();
        return;
    }
    if (static_cast<uint8_t>(
            GZCOM()->GetClassObject(cIProgressBar::kClassId, cIProgressBar::kIid, mStockMeter.AsPPVoid()))) {
        mStockMeter->SetOrientation(0);
        mStockMeter->SetMin(0);
        mStockMeter->SetMax(mStockLimit);
        mStockMeter->SetValue(0);
        mStockMeter->SetPageSize(mStock);
        mStockMeter->SetPageStep(0);
        mStockMeter->SetHostWindow(dialog);
        meterWindow->SetWinProc(mStockMeter->AsWinProc());
        mStockMeter->SetProgress(mStock, 0, 0);
        mStockMeter->SetLineStep(0);
    }
    meterWindow->GetWindow()->SetVisible(true);
    mStockText = static_cast<cIGZWin *>(mWindow.mObject)->GetChildWindowFromIDRecursive(kStockText);
}

bool cTSWinProcPurchaseCollarDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mCollarGrid = nullptr;
    mCartGrid = nullptr;
    mCountText = nullptr;
    mTotalText = nullptr;
    mStockMeter = nullptr;
    mStockText = nullptr;
    mCart = nullptr;
    for (CollarVector &collars : mCollars) collars.clear();
    mInCart.clear();
    return cTSWinProcBaseObjectDialog::OnGenMessage6(window, message);
}

// ---- the cart --------------------------------------------------------------------------------------------------------

bool cTSWinProcPurchaseCollarDialog::CanAddSelected()
{
    if (mPage != kCollarsPage || !mCollarGrid || mCollarGrid->mSelectedIds.empty()) return false;
    cGZPersistResourceKey key{};
    mCollarGrid->GetSelectedKey(&key);
    return mCart->CanAdd(&key);
}

bool cTSWinProcPurchaseCollarDialog::CanRemoveSelected() const
{
    return mPage == kCartPage && mCartGrid && !mCartGrid->mSelectedIds.empty();
}

void cTSWinProcPurchaseCollarDialog::AddSelected()
{
    cGZPersistResourceKey key{};
    mCollarGrid->GetSelectedKey(&key);
    mCart->Add(&key);
    ReadCart();
    Refresh();
}

void cTSWinProcPurchaseCollarDialog::RemoveSelected()
{
    CollarVector selected;
    mCartGrid->GetSelectedCollars(&selected);
    for (const CollarRef &collar : selected) {
        const cGZPersistResourceKey key = collar->GetSkinEntryBase()->GetKey();
        mCart->Remove(&key);
    }
    ReadCart();
    Refresh();
}

void cTSWinProcPurchaseCollarDialog::ReadCart()
{
    mInCart.clear();
    ResourceKeyVector keys;
    mCart->CopyKeys(&keys);
    if (keys.empty()) return;
    cITSSkinCatalog *const catalog = SkinCatalog();
    for (const cGZPersistResourceKey &key : keys)
        if (const CollarRef collar = FindCollar(catalog, key)) mInCart.push_back(collar);
}

// ---- what the window shows -------------------------------------------------------------------------------------------

void cTSWinProcPurchaseCollarDialog::ShowSpecies(uint32_t species)
{
    if (species == mSpecies) {
        UpdateButtons();
        return;
    }
    mSpecies = species;
    if (mCollarGrid) mCollarGrid->SetCollars(&mCollars[species]);
    Refresh();
}

void cTSWinProcPurchaseCollarDialog::ShowPage(uint32_t page)
{
    if (page == mPage) {
        SwitchPageButtons();
        return;
    }
    mPage = page;
    Refresh();
}

void cTSWinProcPurchaseCollarDialog::OnCollarSelected()
{
    ShowSelected();
    UpdateButtons();
}

void cTSWinProcPurchaseCollarDialog::Refresh()
{
    pet_dialogs::ShowChild(this, kCollarsPageWindow, mPage == kCollarsPage);
    pet_dialogs::ShowChild(this, kCartPageWindow, mPage == kCartPage);
    mCollarGrid->SetCollars(&mCollars[mSpecies]);
    mCartGrid->SetCollars(&mInCart);
    SwitchPageButtons();
    UpdateButtons();
    ShowTexts();
    ShowStock();
    ShowSelected();
}

void cTSWinProcPurchaseCollarDialog::UpdateButtons()
{
    pet_dialogs::SetChildButtonOn(this, kLargeDogsButton, mSpecies == kLargeDogs);
    pet_dialogs::SetChildButtonOn(this, kSmallDogsButton, mSpecies == kSmallDogs);
    pet_dialogs::SetChildButtonOn(this, kCatsButton, mSpecies == kCats);
    SetChildEnabled(kAddButton, CanAddSelected());
    SetChildEnabled(kRemoveButton, CanRemoveSelected());
    SetChildEnabled(kCommandShown, mCart && mCart->CanCheckOut());
}

void cTSWinProcPurchaseCollarDialog::SwitchPageButtons()
{
    pet_dialogs::SetChildButtonOn(this, kCollarsPageButton, mPage == kCollarsPage);
    pet_dialogs::SetChildButtonOn(this, kCartPageButton, mPage == kCartPage);
}

void cTSWinProcPurchaseCollarDialog::ShowSelected()
{
    const cTSWinProcCollarGrid *const grid = mPage == kCollarsPage ? mCollarGrid.Get() : mCartGrid.Get();
    mPicture.SetItem(grid->GetSelectedCollar());
}

void cTSWinProcPurchaseCollarDialog::ShowTexts()
{
    if (mCountText)
        ShowInFormat(mCountText.Get(), mCountFormat, FormatIntegerLocalized(static_cast<int32_t>(mInCart.size())));
    if (mTotalText) ShowInFormat(mTotalText.Get(), mTotalFormat, UIMakeMoneyString(mCart->GetTotal()));
}

void cTSWinProcPurchaseCollarDialog::ShowStock()
{
    if (!mStockMeter) return;
    const int32_t left = mStock - mCart->GetNewCount();
    mStockMeter->SetProgress(left, 1, 0);
    if (mStockText) mStockText->SetCaption(FormatIntegerLocalized(left));
}

// ---- the game's addresses (src/hook/tables/cTSWinProcPetDialogs.cpp) -------------------------------------------------

using FilterAdapters = cTSCollarFragmentFilterAdapters;
using Adapters = cTSWinProcPurchaseCollarDialogAdapters;

bool __fastcall FilterAdapters::Accept(Self *self, void *, cIGZUnknown *fragment) { return self->Self::Accept(fragment); }
FilterAdapters::Self *__fastcall FilterAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}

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
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
bool __fastcall Adapters::OnCommandId(Self *self, void *, uint32_t id) { return self->Self::OnCommandId(id); }
bool __fastcall Adapters::OnCommandA(Self *self) { return self->Self::OnCommandA(); }
void __fastcall Adapters::Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::CanAddSelected(Self *self) { return self->CanAddSelected(); }
bool __fastcall Adapters::CanRemoveSelected(Self *self) { return self->CanRemoveSelected(); }
void __fastcall Adapters::ReadCollars(Self *self) { self->ReadCollars(); }
void __fastcall Adapters::SetUpCart(Self *self) { self->SetUpCart(); }
bool __fastcall Adapters::HasStockLimit(Self *self) { return self->HasStockLimit(); }
void __fastcall Adapters::AddSelected(Self *self) { self->AddSelected(); }
void __fastcall Adapters::ShowSpecies(Self *self, void *, uint32_t species) { self->ShowSpecies(species); }
void __fastcall Adapters::ShowPage(Self *self, void *, uint32_t page) { self->ShowPage(page); }
void __fastcall Adapters::RemoveSelected(Self *self) { self->RemoveSelected(); }
void __fastcall Adapters::OnCollarSelected(Self *self) { self->OnCollarSelected(); }
void __fastcall Adapters::UpdateButtons(Self *self) { self->UpdateButtons(); }
void __fastcall Adapters::ReadCart(Self *self) { self->ReadCart(); }
void __fastcall Adapters::Refresh(Self *self) { self->Refresh(); }
void __fastcall Adapters::ShowSelected(Self *self) { self->ShowSelected(); }
void __fastcall Adapters::ShowTexts(Self *self) { self->ShowTexts(); }
void __fastcall Adapters::ShowStock(Self *self) { self->ShowStock(); }
void __fastcall Adapters::SwitchPageButtons(Self *self) { self->SwitchPageButtons(); }
