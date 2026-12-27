#include "ui/cTSWinProcOptionsPanelGameTips.h"

#include "app/AppInit.h"
#include "gz/cGZWin.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinGen.h"
#include "ifaces/cTSSimulator.h"
#include "misc/SmallVirtuals.h"
#include "misc/UtilitiesD.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cTSProductInfo.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"

#include <algorithm>
#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelGameTips_Constructor=??0cTSWinProcOptionsPanelGameTips@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcOptionsPanelGameTips_Destructor=??1cTSWinProcOptionsPanelGameTips@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelGameTips_vftable=??_7cTSWinProcOptionsPanelGameTips@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelGameTips_face_vftable=??_7cTSWinProcOptionsPanelGameTips@@6BcITSWinProcOptionsSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelGameTips_msg_vftable=??_7cTSWinProcOptionsPanelGameTips@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsPanelGameTips_gametips_vftable=??_7cTSWinProcOptionsPanelGameTips@@6B@")

namespace {

bool CompareTipOrder(const GameTipRef &a, const GameTipRef &b)
{
    return a->GetId() < b->GetId();
}

} // namespace

cTSWinProcOptionsPanelGameTips::cTSWinProcOptionsPanelGameTips() = default;

cTSWinProcOptionsPanelGameTips::~cTSWinProcOptionsPanelGameTips() noexcept = default;

cITSWinProcOptionsPanelGameTips *__cdecl cTSWinProcOptionsPanelGameTips::Create()
{
    auto *obj = new cTSWinProcOptionsPanelGameTips();
    return obj ? static_cast<cITSWinProcOptionsPanelGameTips *>(obj) : nullptr;
}

void __cdecl cTSWinProcOptionsPanelGameTips::ResetGameTips()
{
    cITSGlobals *globals = TSGlobals();
    auto *simulator = As<ifaces::cTSSimulator>(globals->GetSimulator());
    simulator->SetGlobal(kResetTreeEvent, 0);

    auto *objectTable = As<ifaces::GscObjectTable>(TSGlobals()->GetObjectTable());
    const uint32_t optionMask = appinit::GetOptionMask();
    cRZString eventName("NS_GameTipsReset");
    objectTable->BroadcastTreeEvent(eventName.AsInterface(), optionMask, optionMask >> 16, 0, 0);

    auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    cTSString body;
    body.Construct(kResetDialogTable, kResetDialogBodyEntry, kResetDialogGroup, kStringTableResourceType);
    cTSString title;
    title.Construct(kResetDialogTable, kResetDialogTitleEntry, kResetDialogGroup, kStringTableResourceType);
    toolbar->ShowDialog(body.AsInterface(), title.AsInterface(), 0, 0, 0);
    title.Destruct();
    body.Destruct();
}

bool cTSWinProcOptionsPanelGameTips::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcOptionsPanelGameTips::kIID) {
        *ppv = static_cast<cITSWinProcOptionsPanelGameTips *>(this);
        AddRef();
        return true;
    }
    return cTSWinProcOptionsSubPanel::QueryInterface(riid, ppv);
}

bool cTSWinProcOptionsPanelGameTips::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgTipSelectionChanged) {
        RefreshSelectedTip();
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcOptionsPanelGameTips::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcOptionsSubPanel::OnGenMessage5(window, message)) return false;

    const uint32_t maxProduct = cTSProductInfo::RunningProduct();
    const uint32_t optionMask = appinit::GetOptionMask();
    mSelectedCategory = kUnsetCategory;
    mAvailableCategoriesMask = 0;

    for (uint32_t cat = 0; cat <= maxProduct; ++cat) {
        cRZAutoRefCount<ifaces::cIGZWin> tabWin;
        if (GetWindow()->GetChildInterfaceRecursive(cat | kCategoryTabBaseId, kIidGZWin, tabWin.AsPPVoid())) {
            const uint32_t bit = 1u << (cat & 31u);
            mAvailableCategoriesMask |= bit;
            if (mSelectedCategory == kUnsetCategory && (optionMask & bit) != 0u) {
                mSelectedCategory = cat;
            }
        }
    }
    mAvailableCategoriesMask &= optionMask;

    GetWindow()->GetChildInterfaceRecursive(kChildTipImage, cIGZWinBitmap::kIID, mTipImage.AsPPVoid());
    GetWindow()->GetChildInterfaceRecursive(kChildTipTitle, kIidGZWin, mTipTitle.AsPPVoid());
    GetWindow()->GetChildInterfaceRecursive(kChildTipBody, cIGZWinTextEdit::kIID, mTipBody.AsPPVoid());

    cRZAutoRefCount<cIGZUnknown> gridWin;
    if (GetWindow()->GetChildInterfaceRecursive(kChildTipsGrid, kIidGZWinGen, gridWin.AsPPVoid())) {
        mTipsGrid = new cTSWinProcGameTipsGrid(As<ifaces::cIGZWinGen>(gridWin.Get()));
    }
    return true;
}

bool cTSWinProcOptionsPanelGameTips::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mTipsByCategory.clear();
    mTipService = nullptr;
    return cTSWinProcOptionsSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcOptionsPanelGameTips::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) {
        return HandleButtonClick(message->param2);
    }
    return false;
}

void cTSWinProcOptionsPanelGameTips::Update()
{
    if (!IsTipsLoaded()) {
        LoadTips();
    }
    ApplySelectedCategory();
}

bool cTSWinProcOptionsPanelGameTips::IsTipsLoaded() const
{
    return mTipService.Get() != nullptr;
}

bool cTSWinProcOptionsPanelGameTips::IsCategoryAvailable(uint32_t cat)
{
    return cat < 32u && (mAvailableCategoriesMask & (1u << (cat & 31u))) != 0u;
}

bool cTSWinProcOptionsPanelGameTips::HandleButtonClick(uint32_t id)
{
    if (id == kBtnResetGameTips) {
        ResetGameTips();
        return true;
    }
    const uint32_t cat = id & kCategoryTabMask;
    if (!IsCategoryAvailable(cat)) return false;
    SelectCategory(cat);
    return true;
}

void cTSWinProcOptionsPanelGameTips::SelectCategory(uint32_t cat)
{
    if (cat == mSelectedCategory) {
        UpdateCategoryButtons();
    } else {
        mSelectedCategory = cat;
        ApplySelectedCategory();
    }
}

void cTSWinProcOptionsPanelGameTips::LoadTips()
{
    if (mTipService.Get() != nullptr) return;
    mTipService = GetGameTipService();
    if (mTipService.Get() == nullptr) return;

    GameTipList tips;
    cGameTipFilter filter(mAvailableCategoriesMask);
    mTipService->GetTips(&tips, reinterpret_cast<cGameTipFilterIface *>(&filter), false);
    std::sort(tips.begin(), tips.end(), &CompareTipOrder);

    for (size_t i = 0; i < tips.size(); ++i) {
        const GameTipRef &tip = tips[i];
        const uint32_t category = tip->GetCategory();
        mTipsByCategory[category].push_back(tip);
    }
}

void cTSWinProcOptionsPanelGameTips::UpdateCategoryButtons()
{
    const uint32_t maxProduct = cTSProductInfo::RunningProduct();
    const uint32_t selectedId = mSelectedCategory | kCategoryTabBaseId;
    for (uint32_t cat = 0; cat <= maxProduct; ++cat) {
        if (IsCategoryAvailable(cat)) {
            const uint32_t tabId = cat | kCategoryTabBaseId;
            FindChildAndSetEnabled(GetWindow(), tabId, tabId == selectedId ? 1u : 0u);
        }
    }
}

void cTSWinProcOptionsPanelGameTips::ApplySelectedCategory()
{
    if (mTipsGrid.Get() != nullptr) {
        mTipsGrid->SetTips(&mTipsByCategory[mSelectedCategory], true);
    }
    RefreshSelectedTip();
    UpdateCategoryButtons();
}

void cTSWinProcOptionsPanelGameTips::RefreshSelectedTip()
{
    cITSGameTip *selected = mTipsGrid.Get() ? mTipsGrid->GetSelectedTip() : nullptr;

    cRZAutoRefCount<cIGZUnknown> image;
    cRZString title;
    cRZString body;

    if (selected != nullptr) {
        const uint32_t iconId = selected->GetValue();
        ui_image::LoadUIImageResource(iconId, kIidGZBuffer, image.AsPPVoid(), kTipsImageGroup);
        selected->GetString1(title.AsInterface());
        selected->GetString2(body.AsInterface());
    }

    if (mTipImage.Get() != nullptr) {
        // LoadUIImageResource(kIidGZBuffer) returns a cIGZBuffer*; SetImage takes the same opaque image interface pointer (0x654ca8).
        mTipImage->SetImage(reinterpret_cast<cIGZLegacyImage *>(image.Get()));
    }
    if (mTipTitle.Get() != nullptr) {
        mTipTitle->SetCaption(title.AsInterface());
    }
    if (mTipBody.Get() != nullptr) {
        mTipBody->SetText(body.AsInterface(), false);
        mTipBody->ScrollToTop();
    }
}

using Adapters = cTSWinProcOptionsPanelGameTipsAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}

cTSWinProcOptionsPanelGameTips *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcOptionsPanelGameTips::~cTSWinProcOptionsPanelGameTips();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcOptionsPanelGameTips));
    return self;
}

bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}

bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}

bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}

void __fastcall Adapters::Update(cITSWinProcOptionsSubPanel *face)
{
    static_cast<Self *>(face)->Self::Update();
}

bool __fastcall Adapters::IsTipsLoaded(const Self *self)
{
    return self->IsTipsLoaded();
}

bool __fastcall Adapters::IsCategoryAvailable(Self *self, void *, uint32_t cat)
{
    return self->IsCategoryAvailable(cat);
}

bool __fastcall Adapters::HandleButtonClick(Self *self, void *, uint32_t id)
{
    return self->HandleButtonClick(id);
}

void __fastcall Adapters::SelectCategory(Self *self, void *, uint32_t cat)
{
    self->SelectCategory(cat);
}

void __fastcall Adapters::LoadTips(Self *self)
{
    self->LoadTips();
}

void __fastcall Adapters::UpdateCategoryButtons(Self *self)
{
    self->UpdateCategoryButtons();
}

void __fastcall Adapters::ApplySelectedCategory(Self *self)
{
    self->ApplySelectedCategory();
}

void __fastcall Adapters::RefreshSelectedTip(Self *self)
{
    self->RefreshSelectedTip();
}
