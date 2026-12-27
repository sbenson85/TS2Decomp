// The dialog of the design tool (src/ui/cTSWinProcObjectDesignDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcObjectDesignDialog.h"

#include "cas/cTSMaterialCatalog.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinProc.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersA.h"
#include "rz/ServiceGetters.h"
#include "rz/TopCallersA.h"
#include "rz/cRZString.h"
#include "sg/DesignMode.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#include <vector>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcObjectDesignDialog_vftable=??_7cTSWinProcObjectDesignDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcObjectDesignDialog_face_vftable=??_7cTSWinProcObjectDesignDialog@@6BcITSWinProcObjectDesignDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcObjectDesignDialog_Constructor=??0cTSWinProcObjectDesignDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcObjectDesignDialog_Destructor=??1cTSWinProcObjectDesignDialog@@UAE@XZ")

using Window = ifaces::cIGZWin;
using WindowManager = ifaces::cIGZWinMgr;

namespace {

// The commands the window gets.
constexpr int32_t kCommandMouseEnter = 0x1000; // from the router; param2 the child
constexpr int32_t kCommandMouseExit = 0x2000;
constexpr int32_t kCommandButtonHeld = 0x287259f8; // param3: pressed or let go

constexpr uint32_t kCursorHandle = 0x19; // over the handle the window is dragged by, and while it is dragged
constexpr uint32_t kCursorDragging = 0x1a;
constexpr uint32_t kCursorNone = 0; // the handle has none of its own

constexpr uint32_t kDialogTexts = 0x7fa7dc7c; // the group of the dialogs' string tables
constexpr uint16_t kDesignTexts = 0x93;
constexpr uint16_t kPriceFormat = 0x15; // with a place for the price

WindowManager *GetWindowManager() { return static_cast<WindowManager *>(GetCachedServiceObjectD()); }

Window *Child(Window *window, uint32_t id) { return static_cast<Window *>(window->GetChildWindowFromID(id)); }

void ShowOrHide(Window *window, bool shows)
{
    if (window == nullptr) return;
    if (shows) window->SetVisible(1);
    else window->Hide();
}

cITSModelMaterialEntry *ShownSelection(cITSWinProcMaterialCatalog *catalog)
{
    return catalog && catalog->GetWindow() && catalog->GetWindow()->IsVisible() ? catalog->GetSelectedMaterial() : nullptr;
}

} // namespace

cTSWinProcObjectDesignDialog::cTSWinProcObjectDesignDialog() {}

cTSWinProcObjectDesignDialog::~cTSWinProcObjectDesignDialog() noexcept {}

bool cTSWinProcObjectDesignDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcObjectDesignDialog::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcObjectDesignDialog *>(this);
    AddRef();
    return true;
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcObjectDesignDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->SetFlag(cGZWin::kFlagTimerWindow, 1);
    CreateCatalog(kFirstCatalog, mFirstCatalog);
    CreateCatalog(kSecondCatalog, mSecondCatalog);

    const cRZAutoRefCount<cTSUIKeyboardAndMouseRouter> router(new cTSUIKeyboardAndMouseRouter);
    router->mTarget = As<cIGZMessageTarget>(mWindow.Get());
    cRZAutoRefCount<cIGZWinBtn> handle;
    if (mWindow->GetChildInterface(kDragHandle, cIGZWinBtn::kIID, handle.AsPPVoid()))
        router->Attach(As<Window>(handle->GetWindow()));
    return true;
}

void cTSWinProcObjectDesignDialog::CreateCatalog(uint32_t child, cRZAutoRefCount<cITSWinProcMaterialCatalog> &catalog)
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterface(child, cIGZWinGen::kIID, host.AsPPVoid())) return;
    catalog = new cTSWinProcMaterialCatalog;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (catalog->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) host->SetWinProc(procedure.Get());
}

bool cTSWinProcObjectDesignDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mObject = nullptr;
    return true;
}

// A custom material the player removes from the game can't be put back on the object.
bool cTSWinProcObjectDesignDialog::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id != cTSWinProcMaterialCatalog::kMsgMaterialRemoved) return cRZWinProc4::DoWinProcMessage(window, message);
    auto *const object = static_cast<cIGZUnknown *>(message->object);
    cRZAutoRefCount<cITSModelMaterialEntry> removed;
    if (object && object->QueryInterface(cITSModelMaterialEntry::kIid, removed.AsPPVoid())) {
        const auto isRemoved = [&removed](const auto &material) { return removed->MatchesMaterial(material.Get()); };
        if (std::erase_if(mOriginalMaterials, isRemoved) != 0) mAllOriginalsLeft = false;
    }
    return true;
}

// ---- Commands -------------------------------------------------------------------------------------------------------

bool cTSWinProcObjectDesignDialog::OnCommand(Window *window, WindowMessage *message)
{
    const bool isHandle = message->param2 == kDragHandle;
    switch (message->param1) {
    case nhood_preview::kCommandButtonClick:
        return OnButtonClick(window, message);
    case kCommandButtonHeld:
        if (isHandle) {
            mDragging = message->param3 != 0;
            if (mDragging) StartDrag();
            SetHandleCursor(mDragging ? kCursorDragging : kCursorHandle);
        }
        return true;
    case kCommandMouseEnter:
        if (isHandle) SetHandleCursor(kCursorHandle);
        return true;
    case kCommandMouseExit:
        if (isHandle) SetHandleCursor(kCursorNone);
        return true;
    case cTSWinProcMaterialCatalog::kCommandSelectionChanged:
        SetWindowEnabled(window, kOkButton, 1);
        ApplyPickedMaterials();
        return true;
    default:
        return false;
    }
}

void cTSWinProcObjectDesignDialog::SetHandleCursor(uint32_t cursor)
{
    WindowManager *const manager = GetWindowManager();
    auto *const cursors = manager ? static_cast<cIGZCursorManager *>(manager->GetCursorManager()) : nullptr;
    if (cursors == nullptr || !mWindow) return;
    Window *const handle = Child(mWindow.Get(), kDragHandle);
    if (handle) handle->SetCursor(cursor != kCursorNone ? cursors->GetCursor(cursor) : nullptr, true);
}

void cTSWinProcObjectDesignDialog::StartDrag()
{
    WindowManager *const manager = GetWindowManager();
    if (manager == nullptr || !mWindow) return;
    int32_t x = 0, y = 0;
    manager->GetCursorPos(&x, &y);
    mDragX = x - mWindow->GetLeft();
    mDragY = y - mWindow->GetTop();
}

bool cTSWinProcObjectDesignDialog::OnTick(Window *)
{
    WindowManager *const manager = GetWindowManager();
    if (!mWindow || !mWindow->IsVisible() || !mDragging || manager == nullptr) return true;
    int32_t x = 0, y = 0;
    manager->GetCursorPos(&x, &y);
    x -= mDragX;
    y -= mDragY;
    if (x == mWindow->GetLeft() && y == mWindow->GetTop()) return true;
    mWindow->MoveTo(x, y);

    // Back inside the main window.
    auto *const main = static_cast<Window *>(manager->GetMainWindow());
    if (main == nullptr) return true;
    if (mWindow->GetLeft() < 0) {
        mWindow->MoveTo(main->GetLeft(), mWindow->GetTop());
    } else if (mWindow->GetRight() > main->GetRight()) {
        mWindow->MoveTo(main->GetRight() - mWindow->GetWidth(), mWindow->GetTop());
    }
    if (mWindow->GetTop() < 0) {
        mWindow->MoveTo(mWindow->GetLeft(), main->GetTop());
    } else if (mWindow->GetBottom() > main->GetBottom()) {
        mWindow->MoveTo(mWindow->GetLeft(), main->GetBottom() - mWindow->GetHeight());
    }
    return true;
}

bool cTSWinProcObjectDesignDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    switch (message->param2) {
    case kOkButton:
        ApplyPickedMaterials();
        ServiceCallWithHeld(mWindow.Get(), mAllOriginalsLeft);
        return true;
    case kCancelButton:
        RestoreMaterials();
        ServiceCallWithHeld(mWindow.Get(), 0);
        return true;
    default:
        return false;
    }
}

// ---- The object's materials -----------------------------------------------------------------------------------------

cITSModelMaterialEntry *cTSWinProcObjectDesignDialog::GetFirstMaterial() { return ShownSelection(mFirstCatalog.Get()); }

cITSModelMaterialEntry *cTSWinProcObjectDesignDialog::GetSecondMaterial() { return ShownSelection(mSecondCatalog.Get()); }

void cTSWinProcObjectDesignDialog::ApplyPickedMaterials()
{
    if (!mObject) return;
    mObject->ApplyMaterialOverride(GetFirstMaterial());
    mObject->ApplyMaterialOverride(GetSecondMaterial());
    mObject->SetPhaseState(1);
}

void cTSWinProcObjectDesignDialog::RestoreMaterials()
{
    if (!mObject) return;
    for (const auto &material : mOriginalMaterials) mObject->ApplyMaterialOverride(material.Get());
    mObject->SetPhaseState(1);
}

// ---- Showing it -----------------------------------------------------------------------------------------------------

bool cTSWinProcObjectDesignDialog::Create(cIGZScriptableControlSet **controls)
{
    return controls && nhood_preview::LoadDialogWindow(kScriptInstance, this, controls);
}

bool cTSWinProcObjectDesignDialog::Show(cITSObject *object, int32_t price, int32_t x, int32_t y)
{
    const bool accepted = mWindow && object && !mShowing && FillWindow(object, price) && RunModal(x, y);
    // ORIGINAL-BUG: also after a second call while the dialog is up, so a third would run it again. (0x7b9677)
    mShowing = false;
    return accepted;
}

// False when the object has nothing to design.
bool cTSWinProcObjectDesignDialog::FillWindow(cITSObject *object, int32_t price)
{
    SetWindowEnabled(mWindow.Get(), kOkButton, 0);
    mAllOriginalsLeft = true;
    mObject = object;
    cITSObjectSelector *const tile = object->GetObjectInfo();
    cITSObjectSelector *const kind = tile ? tile->GetMaster() : nullptr;
    if (kind == nullptr) return false;
    ShowTexts(kind, price);
    if (!ShowCatalogs(object)) return false;
    ShowPage();
    ReadMaterials();
    return true;
}

void cTSWinProcObjectDesignDialog::ShowTexts(cITSObjectSelector *kind, int32_t price)
{
    cRZAutoRefCount<cIGZWinText> text;
    if (mWindow->GetChildInterface(kObjectName, cIGZWinText::kIID, text.AsPPVoid())) {
        cRZString name;
        kind->CopyCatalogName(&name);
        text->SetCaption(&name);
    }
    if (mWindow->GetChildInterfaceRecursive(kPriceText, cIGZWinText::kIID, text.AsPPVoid())) {
        const vacation_ui::TableText format(kDesignTexts, kPriceFormat, kDialogTexts);
        cRZString caption;
        caption.Sprintf(format.ToChar(), UIMakeMoneyString(price)->ToChar());
        text->SetCaption(&caption);
    }
}

// Each catalog shows the materials of a part; an object whose first part has none shows its second one's in the first.
bool cTSWinProcObjectDesignDialog::ShowCatalogs(cITSObject *object)
{
    if (!mFirstCatalog || !mSecondCatalog) return false;
    mFirstCatalog->Hide();
    mSecondCatalog->Hide();
    if (CachedServiceGetter<ts2_rva_10faf7c, cTSMaterialCatalog::kServiceId, cTSMaterialCatalog::kIid>() == nullptr) return false;

    cRZString firstPart, firstModel, secondPart, secondModel;
    DesignMode::GetPortalDesignModeNames(object, &firstPart, &firstModel, &secondPart, &secondModel);
    if (mFirstCatalog->SetObject(object, &firstModel, &firstPart)) {
        mFirstCatalog->Show();
        if (mSecondCatalog->SetObject(object, &secondModel, &secondPart)) mSecondCatalog->Show();
        return true;
    }
    if (!mFirstCatalog->SetObject(object, &secondModel, &secondPart)) return false;
    mFirstCatalog->Show();
    return true;
}

// Shows the page for as many parts as there are and gives the window its size.
void cTSWinProcObjectDesignDialog::ShowPage()
{
    Window *const onePart = Child(mWindow.Get(), kOnePartPage);
    Window *const twoParts = Child(mWindow.Get(), kTwoPartsPage);
    const bool hasTwo = mFirstCatalog->IsVisible() && mSecondCatalog->IsVisible();
    ShowOrHide(onePart, !hasTwo);
    ShowOrHide(twoParts, hasTwo);
    Window *const shown = hasTwo ? twoParts : onePart;
    if (shown == nullptr) return;
    if (Window *const buttons = Child(mWindow.Get(), kButtonBar))
        buttons->MoveTo(buttons->GetLeft(), shown->GetHeight() - buttons->GetHeight());
    mWindow->SetSize(shown->GetWidth(), shown->GetHeight());
}

// Keeps the object's materials, to put them back, and selects them in the catalogs.
void cTSWinProcObjectDesignDialog::ReadMaterials()
{
    mOriginalMaterials.clear();
    for (uint32_t i = 0; i < mObject->GetMaterialOverrideCount(); ++i) {
        cITSModelMaterialEntry *const material = mObject->GetMaterialOverrideAt(i);
        if (material == nullptr) continue;
        for (cITSWinProcMaterialCatalog *const catalog : {mFirstCatalog.Get(), mSecondCatalog.Get()}) {
            if (catalog->IsVisible() && !catalog->GetSelectedMaterial() && catalog->SelectMaterial(material))
                SetWindowEnabled(mWindow.Get(), kOkButton, 1);
        }
        mOriginalMaterials.emplace_back(material);
    }
}

bool cTSWinProcObjectDesignDialog::RunModal(int32_t x, int32_t y)
{
    auto *const manager = static_cast<WindowManager *>(GetCachedWinMgr());
    if (manager == nullptr) return false;
    if (auto *const main = static_cast<Window *>(manager->GetMainWindow())) {
        main->ScreenToWindow(&x, &y);
        manager->ScaleDown(&x, &y);
        // To the left of the point and above it, when there is room.
        if (x > mWindow->GetWidth()) x -= mWindow->GetWidth();
        if (y > mWindow->GetHeight()) y -= mWindow->GetHeight();
        mWindow->MoveTo(x, y);
    }
    mShowing = true;
    return manager->DoModal(mWindow.Get()) != 0;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcObjectDesignDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

cTSWinProcObjectDesignDialog *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcObjectDesignDialog::~cTSWinProcObjectDesignDialog();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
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

bool __fastcall Adapters::Create(Face *face, void *, cIGZScriptableControlSet **controls)
{
    return static_cast<Self *>(face)->Self::Create(controls);
}

bool __fastcall Adapters::Show(Face *face, void *, cITSObject *object, int32_t price, int32_t x, int32_t y)
{
    return static_cast<Self *>(face)->Self::Show(object, price, x, y);
}

cITSModelMaterialEntry *__fastcall Adapters::GetFirstMaterial(Face *face)
{
    return static_cast<Self *>(face)->Self::GetFirstMaterial();
}

cITSModelMaterialEntry *__fastcall Adapters::GetSecondMaterial(Face *face)
{
    return static_cast<Self *>(face)->Self::GetSecondMaterial();
}
