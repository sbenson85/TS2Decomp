// cTSWinProcSetPriceDialog (src/ui/cTSWinProcSetPriceDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcSetPriceDialog.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/BconTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "simantics/BconTable.h"
#include "simantics/PrimGenericSimCallMath.h"
#include "simantics/cTSBehavior.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinSceneGraph.h"

#include <algorithm>
#include <cstdlib>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSetPriceDialog_vftable=??_7cTSWinProcSetPriceDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSetPriceDialog_face_vftable=??_7cTSWinProcSetPriceDialog@@6BcITSWinProcSetPriceDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcSetPriceDialog_Constructor=??0cTSWinProcSetPriceDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSetPriceDialog_Destructor=??1cTSWinProcSetPriceDialog@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

// The object's data table about its shop price, and the keys in it.
constexpr int32_t kShopTable = 1;
constexpr int32_t kKeyPrice = 1;
constexpr int32_t kKeyBasePrice = 2;

// The behaviour constants of the price levels: how many percent each is above or below the base price.
constexpr uint32_t kPriceLevelConstants = 0x158;

// The two arguments of the tree that opens the dialog: on the way in whether a price may be typed and whether it is
// stored; on the way out the price in two parts, or the level's constant.
constexpr uint32_t kArgumentAllowsCustom = 0;
constexpr uint32_t kArgumentStores = 1;
constexpr uint32_t kArgumentLevel = 0;
constexpr uint32_t kArgumentPriceHigh = 0;
constexpr uint32_t kArgumentPriceLow = 1;
constexpr int32_t kPriceSplit = 10000;

constexpr int32_t kPersonObject = 2; // cITSObject::ObjectKind

// The parameters of the dialog primitive (SimAntics opcode 0x24), as far as Bind reads them.
struct DialogParameters {
    uint8_t mNotRead0[0xb];
    uint8_t mFlags; // +0x0b: the picture's kind in bits 1 to 3

    uint32_t PictureKind() const { return (mFlags >> 1) & 7u; }
};

// The constants of the object's price levels; null without them.
class PriceLevels {
public:
    explicit PriceLevels(cITSObject *object)
    {
        const cRZAutoRefCount<cITSBehavior> behavior(object->GetObjectInfo()->GetBehavior());
        if (behavior) behavior->GetConstants(kPriceLevelConstants, kBconTableInterfaceId, mConstants.AsPPVoid());
    }
    explicit operator bool() const { return static_cast<bool>(mConstants); }
    int16_t Get(uint32_t level) const { return As<ifaces::BconTable>(mConstants.Get())->GetValue(level - 1); }

private:
    cRZAutoRefCount<cIGZUnknown> mConstants;
};

void ShowPriceIn(cIGZWinTextEdit *edit, int32_t price)
{
    cRZString text;
    text.Sprintf("%d", price);
    edit->SetText(&text, false);
}

int32_t TypedPrice(cIGZWinTextEdit *edit)
{
    cRZString text;
    edit->GetText(text);
    return std::atoi(text.ToChar());
}

} // namespace

cTSWinProcSetPriceDialog::cTSWinProcSetPriceDialog() {}

cTSWinProcSetPriceDialog::~cTSWinProcSetPriceDialog() noexcept {}

cITSWinProcSetPriceDialog *__cdecl cTSWinProcSetPriceDialog::Create()
{
    return new (std::nothrow) cTSWinProcSetPriceDialog;
}

bool cTSWinProcSetPriceDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID || riid == cITSWinProcSetPriceDialog::kIID) {
        *ppv = static_cast<cITSWinProcSetPriceDialog *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// ---- Messages -------------------------------------------------------------------------------------------------------

bool cTSWinProcSetPriceDialog::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id == kMessageTextChanged && reinterpret_cast<cIGZWinTextEdit *>(message->param1) == mPriceEdit.Get()) {
        cRZString text;
        mPriceEdit->GetText(text);
        if (IsAllDigits(text)) {
            SetPrice(std::atoi(text.ToChar()));
        } else {
            AdjustPrice(0); // puts the last good price back
        }
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcSetPriceDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    ChoosePage();
    if (mPage) {
        mPage->GetChildInterfaceRecursive(kPriceText, cIGZWinText::kIID, mPriceText.AsPPVoid());
        mPage->GetChildInterfaceRecursive(kPriceEdit, cIGZWinTextEdit::kIID, mPriceEdit.AsPPVoid());
        if (mPriceText) mPriceText->SetCaption(UIMakeMoneyString(mPrice));
        if (mPriceEdit) ShowPriceIn(mPriceEdit.Get(), mPrice);
        if (mObject) ShowPicture();
    }
    UpdateControls();
    return true;
}

// A fresh portrait for a Sim, the object as it stands in the scene, or its catalog picture.
void cTSWinProcSetPriceDialog::ShowPicture()
{
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!mPage->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    auto *const frame = static_cast<Window *>(picture->GetWindow());
    const auto width = static_cast<uint32_t>(frame->GetWidth());
    const auto height = static_cast<uint32_t>(frame->GetHeight());

    ScopedRef services{};
    services.AcquireUIServiceManagerRef();
    auto *const thumbnails =
        As<cITSUIThumbnailService>(static_cast<cITSUIServiceManager *>(services.mObject)->GetService3());
    cRZAutoRefCount<cIGZLegacyImage> image;
    if (mObject->ObjectKind() == kPersonObject) {
        const auto sim = static_cast<uint32_t>(mObject->GetObjectInfo()->GetGUID());
        thumbnails->GetRealtimeSimThumbnail(sim, width, height, cIGZBuffer::kIid, image.AsPPVoid(), true, nullptr);
    } else if (mPictureKind == kScenePicture) {
        thumbnails->GetScaledSceneThumbnail(mObject.Get(), width, height, cIGZBuffer::kIid, image.AsPPVoid());
    } else {
        thumbnails->RenderScaledObjectThumbnail(mObject.Get(), width, height, cIGZBuffer::kIid, image.AsPPVoid(), true,
                                                0);
    }
    if (image) {
        picture->SetImage(image.Get());
        frame->Invalidate();
    }
    services.ReleaseObject();
}

bool cTSWinProcSetPriceDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

bool cTSWinProcSetPriceDialog::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 != kCommandButtonClick) return false;
    return OnButtonClick(window, message);
}

bool cTSWinProcSetPriceDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    const uint32_t button = message->param2;
    switch (button) {
    case kCustomToggleButton:
        mSelection = mSelection == kCustomPrice ? mLastLevel : kCustomPrice;
        UpdateControls();
        return true;
    case kRaiseButton:
        AdjustPrice(1);
        return true;
    case kLowerButton:
        AdjustPrice(-1);
        return true;
    case kCancelButton:
        CancelPrice();
        mState = kCommandB;
        ServiceCallWithHeld(mWindow.Get(), 0);
        return true;
    case kAcceptButton:
        ApplyPrice();
        mState = kCommandA;
        ServiceCallWithHeld(mWindow.Get(), 1);
        return true;
    default:
        break;
    }
    if (button < kLevelButtons || button > kLevelButtons + kLevelCount) return false;
    SelectLevel(button - kLevelButtons);
    return true;
}

// ---- The price ------------------------------------------------------------------------------------------------------

int32_t cTSWinProcSetPriceDialog::GetLevelPrice(uint32_t level) const
{
    return gscmath::RoundViaMagic(static_cast<float>(mBasePrice) * mMultipliers[level - 1]);
}

void cTSWinProcSetPriceDialog::LoadPrice()
{
    if (!mObject) return;
    mAllowsCustomPrice = mTarget->GetArgument(kArgumentAllowsCustom) == 1;
    mStoresPrice = mTarget->GetArgument(kArgumentStores) == 1;

    const cRZAutoRefCount<cITSDataTables> tables(mObject->GetDataTables());
    if (!tables) return;
    DataTableValue value;
    if (tables->GetValue(kShopTable, DataTableValue(kKeyPrice), &value)) {
        mPriceKind = value.GetKind();
        SetPrice(value.AsInt());
    }
    if (tables->GetValue(kShopTable, DataTableValue(kKeyBasePrice), &value)) mBasePrice = value.AsInt();

    if (const PriceLevels levels{mObject.Get()}) {
        for (uint32_t level = 1; level <= kLevelCount; ++level) {
            mMultipliers[level - 1] = static_cast<float>(levels.Get(level)) * 0.01f + 1.0f;
        }
    }

    mSelection = kCustomPrice;
    for (uint32_t level = 1; level <= kLevelCount; ++level) {
        if (GetLevelPrice(level) == mPrice) {
            mSelection = level;
            mLastLevel = level;
            break;
        }
    }
    if (!mAllowsCustomPrice && mSelection == kCustomPrice) {
        mSelection = kMiddleLevel;
        SetPrice(GetLevelPrice(kMiddleLevel));
        mLastLevel = mSelection;
    }
}

void cTSWinProcSetPriceDialog::ApplyPrice()
{
    if (!mObject) return;
    const cRZAutoRefCount<cITSDataTables> tables(mObject->GetDataTables());
    if (!tables) return;
    if (!mStoresPrice) {
        if (const PriceLevels levels{mObject.Get()}) {
            mTarget->SetArgument(kArgumentLevel, static_cast<uint16_t>(levels.Get(mSelection)));
        }
        return;
    }

    if (mSelection == kCustomPrice) mPrice = TypedPrice(mPriceEdit.Get());
    DataTableValue price;
    switch (mPriceKind) {
    case DataTableValue::kFloat: price.SetFloat(static_cast<float>(mPrice)); break;
    case DataTableValue::kInt: price.SetInt(mPrice); break;
    case DataTableValue::kUint: price.SetUint(static_cast<uint32_t>(mPrice)); break;
    default: break;
    }
    tables->SetValue(kShopTable, DataTableValue(kKeyPrice), price);
    mTarget->SetArgument(kArgumentPriceHigh, static_cast<uint16_t>(mPrice / kPriceSplit));
    mTarget->SetArgument(kArgumentPriceLow, static_cast<uint16_t>(mPrice % kPriceSplit));
}

void cTSWinProcSetPriceDialog::SetPrice(int32_t price)
{
    mPrice = price;
    UpdateAcceptButton();
}

void cTSWinProcSetPriceDialog::SetLevelPrice(uint32_t level)
{
    SetPrice(GetLevelPrice(level));
    if (mPriceText) mPriceText->SetCaption(UIMakeMoneyString(mPrice));
}

void cTSWinProcSetPriceDialog::AdjustPrice(int32_t delta)
{
    SetPrice(std::max(mPrice + delta, 0));
    ShowPriceIn(mPriceEdit.Get(), mPrice);
}

bool __cdecl cTSWinProcSetPriceDialog::IsAllDigits(const cRZString &text)
{
    const char *const begin = text.ToChar();
    return std::all_of(begin, begin + text.Strlen(), [](char c) { return c >= '0' && c <= '9'; });
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcSetPriceDialog::LoadWindow()
{
    if (mWindow) return true;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(kScriptInstance, nullptr, nullptr, controls.AsOut(), true)) return false;
    if (!controls) return true;
    controls->SetOwnsWindows(false);
    auto *const window = As<Window>(controls->GetWindowAt(0));
    if (window == nullptr) return true;
    if (auto *const parent = static_cast<Window *>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) return true;
    return host->SetWinProc(static_cast<cRZWinProc4 *>(this)); // the window comes back through OnGenMessage5
}

void cTSWinProcSetPriceDialog::ChoosePage() { SelectPage(mAllowsCustomPrice ? kPageWithCustomPrice : kPageLevelsOnly); }

void cTSWinProcSetPriceDialog::SelectPage(uint32_t pageId)
{
    mPage = static_cast<Window *>(mWindow->GetChildWindowFromID(pageId));
    if (!mPage) mPage = mWindow;
    for (const uint32_t page : {kPageWithCustomPrice, kPageUnused, kPageLevelsOnly}) {
        SetChildFlagNotify(mWindow.Get(), page, page == pageId, 0);
    }
}

bool cTSWinProcSetPriceDialog::SelectLevel(uint32_t level)
{
    if (level < 1 || level > kCustomPrice) return false;
    if (level != kCustomPrice) {
        mLastLevel = level;
        SetLevelPrice(level);
    }
    mSelection = level;
    UpdateControls();
    return true;
}

void cTSWinProcSetPriceDialog::UpdateControls()
{
    const bool custom = mSelection == kCustomPrice;
    SetChildFlagNotify(mPage.Get(), kPriceText, !custom, 0);
    SetChildFlagNotify(mPage.Get(), kLevelControls, !custom, 0);
    SetChildFlagNotify(mPage.Get(), kCustomControls, custom, 0);
    SetChildFlagNotify(mPage.Get(), kCustomLabel, custom, 0);
    if (mAllowsCustomPrice) SetButton(kCustomToggleButton, custom);
    for (uint32_t level = 1; level <= kLevelCount; ++level) {
        SetChildFlagNotify(mPage.Get(), kLevelLabels + level, level == mSelection, 0);
        SetChildFlagNotify(mPage.Get(), kLevelMarkers + level, level == mSelection, 0);
        SetButton(kLevelButtons + level, !custom && level <= mSelection); // lit up to the selected one
    }
}

void cTSWinProcSetPriceDialog::SetButton(uint32_t buttonId, bool on)
{
    constexpr uint32_t kFourImages = 3; // cIGZWinBtn::GetType
    if (!mPage || !mWindow) return;
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!mPage->GetChildInterfaceRecursive(buttonId, cIGZWinBtn::kIID, button.AsPPVoid()) &&
        !mWindow->GetChildInterfaceRecursive(buttonId, cIGZWinBtn::kIID, button.AsPPVoid())) {
        return;
    }
    if (button->GetType() != kFourImages) button->SetType(kFourImages);
    if (on) {
        button->SetOn();
    } else {
        button->SetOff();
    }
}

void cTSWinProcSetPriceDialog::UpdateAcceptButton()
{
    if (mWindow) SetWindowEnabled(mWindow.Get(), kAcceptButton, !mAllowsCustomPrice || mPrice > 0);
}

// ---- cITSObjectDialog -----------------------------------------------------------------------------------------------

void cTSWinProcSetPriceDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

cTSObject *cTSWinProcSetPriceDialog::GetTarget() { return static_cast<cTSObject *>(mTarget.Get()); }

void cTSWinProcSetPriceDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const objects = globals != nullptr ? globals->GetObjectTable() : nullptr;
    if (!mTarget || object == nullptr || objects == nullptr) return;
    mPictureKind = static_cast<const DialogParameters *>(parameters)->PictureKind();
    mObject = static_cast<cITSObject *>(objects->FindObject(object->GetObjectId()));
    LoadPrice();
}

bool cTSWinProcSetPriceDialog::Show()
{
    if (!mBusy && !mWindow) LoadWindow();
    ServiceQueryHolder winMgrHolder{};
    if (!mBusy && mWindow) winMgrHolder.QueryWithIdsA();
    auto *const winMgr = static_cast<ifaces::cIGZWinMgr *>(winMgrHolder.mObject);
    if (winMgr == nullptr) {
        mBusy = false;
        return false;
    }
    mBusy = true;
    mState = kOpen;
    vacation_ui::CenterInMainWindow(winMgr, mWindow.Get());
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar != nullptr) toolbar->PushPause();
    mWindow->SetVisible(1);
    winMgr->DoModal(mWindow.Get());
    mWindow->Teardown();
    if (toolbar != nullptr) toolbar->PopPause();
    mBusy = false;
    winMgrHolder.ReleaseObject();
    return true;
}

cRZString &cTSWinProcSetPriceDialog::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- Hook adapters --------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSetPriceDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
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
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall Adapters::LoadPrice(Self *self) { self->Self::LoadPrice(); }
void __fastcall Adapters::ChoosePage(Self *self) { self->Self::ChoosePage(); }
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
void __fastcall Adapters::ApplyPrice(Self *self) { self->Self::ApplyPrice(); }
void __fastcall Adapters::UpdateControls(Self *self) { self->Self::UpdateControls(); }
bool __fastcall Adapters::LoadWindow(Self *self) { return self->Self::LoadWindow(); }
void __fastcall Adapters::SetTarget(Face *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters)
{
    static_cast<Self *>(face)->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(Face *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::MarkClosed(Face *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(Face *face) { return &static_cast<Self *>(face)->Self::GetName(); }
void __fastcall Adapters::SelectPage(Self *self, void *, uint32_t pageId) { self->Self::SelectPage(pageId); }
bool __fastcall Adapters::SelectLevel(Self *self, void *, uint32_t level) { return self->Self::SelectLevel(level); }
void __fastcall Adapters::SetPrice(Self *self, void *, int32_t price) { self->Self::SetPrice(price); }
void __fastcall Adapters::SetLevelPrice(Self *self, void *, uint32_t level) { self->Self::SetLevelPrice(level); }
void __fastcall Adapters::AdjustPrice(Self *self, void *, int32_t delta) { self->Self::AdjustPrice(delta); }
void __fastcall Adapters::SetButton(Self *self, void *, uint32_t buttonId, bool on)
{
    self->Self::SetButton(buttonId, on);
}
void __fastcall Adapters::UpdateAcceptButton(Self *self) { self->Self::UpdateAcceptButton(); }
