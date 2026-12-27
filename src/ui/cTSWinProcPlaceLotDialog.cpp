#include "ui/cTSWinProcPlaceLotDialog.h"

#include "gz/GZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZStringConvert.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "ts/cTSGlobals.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSString.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUIServiceManager.h"

#include <cstring>
#include <new>
#include <string>

#pragma comment(linker, "/alternatename:_cTSWinProcPlaceLotDialog_Constructor=??0cTSWinProcPlaceLotDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPlaceLotDialog_Destructor=??1cTSWinProcPlaceLotDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPlaceLotDialog_vftable=??_7cTSWinProcPlaceLotDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPlaceLotDialog_face_vftable=??_7cTSWinProcPlaceLotDialog@@6BcITSWinProcPlaceLotDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPlaceLotDialog_filter_vftable=??_7cTSWinProcPlaceLotDialog@@6BcIGZWinMessageFilter@@@")

namespace {

constexpr char kForbiddenLotNameChars[9][2] = {"\\", "/", ":", ";", "*", "?", "<", ">", "|"};

constexpr uint32_t kInvalidNameGroup = 0x7fa7dc7c;
constexpr uint16_t kInvalidNameTable = 0x99;
constexpr uint16_t kInvalidNameBody1 = 9;
constexpr uint16_t kInvalidNameBody2 = 10;
constexpr uint16_t kInvalidNameTitle = 11;

constexpr uint32_t kLotStringGroup = 0x7f3a262a;
constexpr uint16_t kDuplicateNameTable = 0x82;
constexpr uint16_t kDuplicateNameBody = 8;
constexpr uint16_t kDuplicateNameTitle = 9;
constexpr uint16_t kDefaultNameTable = 0x83;
constexpr uint16_t kDefaultNameEntry = 0x1d;

constexpr uint32_t kEditFlagDisableNewlines = 0x20000;
constexpr uint32_t kEditFlagSelectOnFocus = 0x400;
constexpr uint32_t kMaxLotNameLength = 0x20;

// Service 4 returned by cITSUIServiceManager::GetService4() (slot 6, +0x18).
class cIUICommandTargetStack : public cIGZUnknown {
public:
    virtual void Slot3() = 0;                               // slot 3
    virtual void PushTarget(cITSUICommandTarget *t) = 0;    // slot 4 (+0x10)
    virtual void PopTarget(cITSUICommandTarget *t) = 0;     // slot 5 (+0x14)
};

} // namespace

bool __cdecl IsValidLotName(const cIGZString *name)
{
    const uint32_t len = name->Strlen();
    bool foundInvalid = false;
    for (size_t i = 0; i < 9 && !foundInvalid; ++i) {
        const uint32_t pos = static_cast<uint32_t>(name->Find(kForbiddenLotNameChars[i], 0, true));
        foundInvalid = (pos < len);
    }
    return !foundInvalid;
}

bool __cdecl IsValidNonEmptyName(const cIGZString *name)
{
    return !name->IsEqual("", 0xffffffff, true) && IsValidLotName(name);
}

cTSWinProcPlaceLotDialog::cTSWinProcPlaceLotDialog() = default;

cTSWinProcPlaceLotDialog::~cTSWinProcPlaceLotDialog() noexcept = default;

bool cTSWinProcPlaceLotDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcPlaceLotDialog::kIID) {
        *ppv = static_cast<cITSWinProcPlaceLotDialog *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcPlaceLotDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == 5) {
        if (message->param1 == kKeyEscape) {
            WindowMessage cmd{3, kCommandButtonClick, kControlCancelBtn, 1};
            return OnCommand(window, &cmd);
        }
        if (message->param1 == kKeyReturn) {
            WindowMessage cmd{3, kCommandButtonClick, kControlOkBtn, 1};
            return OnCommand(window, &cmd);
        }
        return true;
    }
    if (message->id == 0x11) {
        if (mNameEdit.Get() != nullptr) {
            auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
            winMgr->SetFocus(static_cast<ifaces::cIGZWin *>(mNameEdit->GetWindow()));
        }
        return cRZWinProc4::DoWinProcMessage(window, message);
    }
    if (message->id == kMsgEditKeyDown) {
        if (message->param2 == kKeyReturn) {
            if (mNameEdit.Get() != nullptr) {
                cRZString text;
                mNameEdit->GetText(text);
                if (!text.IsEmpty()) {
                    WindowMessage cmd{3, kCommandButtonClick, kControlOkBtn, 1};
                    return OnCommand(window, &cmd);
                }
            }
        } else if (message->param2 == kKeyEscape) {
            ServiceCallWithHeld(window, 0);
        }
        return true;
    }
    if (message->id == kMsgEditTextChanged) {
        if (mNameEdit.Get() != nullptr && mOkBtn.Get() != nullptr) {
            cRZString text;
            mNameEdit->GetText(text);
            rzini::TrimBoth(text);
            std::u16string widened;
            rzstring::CopyWidened(&text, &widened);
            mOkBtn->GetWindow()->SetFlag(2, widened.empty() ? 0u : 1u);
        }
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcPlaceLotDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    mWindow->GetChildInterfaceRecursive(kControlResBtn, cIGZWinBtn::kIID, mResBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlCommBtn, cIGZWinBtn::kIID, mCommBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlOkBtn, cIGZWinBtn::kIID, mOkBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlNameEdit, cIGZWinTextEdit::kIID, mNameEdit.AsPPVoid());
    if (mNameEdit.Get() != nullptr) {
        mNameEdit->SetMaxText(kMaxLotNameLength);
        mNameEdit->SetFlagBits(kEditFlagDisableNewlines);
        mNameEdit->SetFlagBits(kEditFlagSelectOnFocus);
        static_cast<ifaces::cIGZWin *>(mNameEdit->GetWindow())
            ->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    }

    cRZAutoRefCount<cITSUICommandTargetWindow> cmdWin;
    if (GZCOM()->GetClassObject(cTSUICommandTargetWindow::kClassId, cITSUICommandTargetWindow::kIID,
                                cmdWin.AsPPVoid())) {
        if (cmdWin->SetWindow(reinterpret_cast<cIGZWin *>(mWindow), false)) {
            mCommandTarget = cmdWin->AsCommandTarget();
            if (mCommandTarget.Get() != nullptr) {
                mCommandTarget->SetName(cRZString("Place Lot Dialog"));
                // DEVIATION(prose): 0x7b0fb6 our wording
                mCommandTarget->SetDescription(
                    cRZString("Dialog for placing a new lot: asks its name, with Ok and Cancel."));
                mCommandTarget->CreateCommand(cTSUICommandTargetWindow::kCmdClickWindow, kControlOkBtn, nullptr,
                                              cRZString("Ok"), cRZString("Presses Ok"));
                mCommandTarget->CreateCommand(cTSUICommandTargetWindow::kCmdClickWindow, kControlCancelBtn, nullptr,
                                              cRZString("Cancel"), cRZString("Presses Cancel"));
                mCommandTarget->CreateCommand(cTSUICommandTargetWindow::kCmdClickWindow, kControlResBtn, nullptr,
                                              cRZString("Choose Residential"),
                                              cRZString("Picks residential"));
                mCommandTarget->CreateCommand(cTSUICommandTargetWindow::kCmdClickWindow, kControlCommBtn, nullptr,
                                              cRZString("Choose Community"),
                                              cRZString("Picks community"));
                mCommandTarget->CreateCommand(cTSUICommandTargetWindow::kCmdSetText, kControlNameEdit, nullptr,
                                              cRZString("String"), cRZString("Types the lot's name"));
            }
        }
    }
    return true;
}

bool cTSWinProcPlaceLotDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    if (mCommandTarget.Get() != nullptr) {
        ScopedRef uiSvcRef{};
        uiSvcRef.AcquireUIServiceManagerRef();
        auto *uiSvcMgr = static_cast<cITSUIServiceManager *>(uiSvcRef.mObject);
        if (uiSvcMgr != nullptr) {
            auto *targetStack = static_cast<cIUICommandTargetStack *>(uiSvcMgr->GetService4());
            if (targetStack != nullptr) targetStack->PopTarget(mCommandTarget.Get());
        }
        mCommandTarget = nullptr;
        uiSvcRef.ReleaseObject();
    }
    if (mNameEdit.Get() != nullptr) {
        static_cast<ifaces::cIGZWin *>(mNameEdit->GetWindow())
            ->RemoveMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    }
    return true;
}

bool cTSWinProcPlaceLotDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return false;
}

bool cTSWinProcPlaceLotDialog::OnKeyDown(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param3 == kKeyReturn) {
        if (mOkBtn->GetWindow()->IsFlagSet(2)) {
            WindowMessage cmd{3, kCommandButtonClick, kControlOkBtn, 1};
            return OnButtonClick(window, &cmd);
        }
    } else if (message->param3 == kKeyEscape) {
        ServiceCallWithHeld(window, 0);
        return true;
    }
    return false;
}

bool cTSWinProcPlaceLotDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    const uint32_t id = message->param2;
    if (id == kControlResBtn) {
        if (mResBtn.Get() != nullptr) mResBtn->SetOnState(1);
        if (mCommBtn.Get() != nullptr) mCommBtn->SetOnState(0);
        return true;
    }
    if (id == kControlCommBtn) {
        if (mResBtn.Get() != nullptr) mResBtn->SetOnState(0);
        if (mCommBtn.Get() != nullptr) mCommBtn->SetOnState(1);
        return true;
    }
    if (id == kControlOkBtn) {
        if (mNameEdit.Get() != nullptr) {
            cRZString name;
            mNameEdit->GetText(name);
            if (name.IsEmpty()) {
                ServiceCallWithHeld(window, 0);
            } else {
                auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
                if (!IsValidLotName(&name) && toolbar != nullptr) {
                    cTSString body1;
                    body1.Construct(kInvalidNameTable, kInvalidNameBody1, kInvalidNameGroup,
                                    cTSString::kStringTableType);
                    cTSString body2;
                    body2.Construct(kInvalidNameTable, kInvalidNameBody2, kInvalidNameGroup,
                                    cTSString::kStringTableType);
                    cTSString title;
                    title.Construct(kInvalidNameTable, kInvalidNameTitle, kInvalidNameGroup,
                                    cTSString::kStringTableType);
                    cRZString body(body1.mString.mString + "\n" + body2.mString.mString);
                    toolbar->ShowDialog(body.AsInterface(), title.AsInterface(), 0, 0, 0);
                    if (mOkBtn.Get() != nullptr) mOkBtn->GetWindow()->SetFlag(2, 0);
                    body.Destruct();
                    title.Destruct();
                    body2.Destruct();
                    body1.Destruct();
                } else {
                    cITSGlobals *globals = TSGlobals();
                    cITSNeighborhood *neighborhood = globals->GetNeighborhood();
                    if (neighborhood != nullptr && neighborhood->FindLotByName(&name) != 0) {
                        toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
                        if (toolbar != nullptr) {
                            cTSString bodyRes;
                            bodyRes.Construct(kDuplicateNameTable, kDuplicateNameBody, kLotStringGroup,
                                              cTSString::kStringTableType);
                            cRZString body(bodyRes.mString);
                            bodyRes.Destruct();
                            cTSString titleRes;
                            titleRes.Construct(kDuplicateNameTable, kDuplicateNameTitle, kLotStringGroup,
                                               cTSString::kStringTableType);
                            cRZString title(titleRes.mString);
                            titleRes.Destruct();
                            toolbar->ShowDialog(body.AsInterface(), title.AsInterface(), 0, 0, 0);
                            title.Destruct();
                            body.Destruct();
                        }
                        if (mOkBtn.Get() != nullptr) mOkBtn->GetWindow()->SetFlag(2, 0);
                    } else {
                        ServiceCallWithHeld(window, 1);
                    }
                }
            }
        }
        return true;
    }
    if (id == kControlCancelBtn) {
        ServiceCallWithHeld(window, 0);
        return true;
    }
    return false;
}

bool cTSWinProcPlaceLotDialog::LoadDialog(cIGZScriptableControlSet **outSet)
{
    if (outSet == nullptr) return false;
    if (!LoadUIScript(kScriptInstance, nullptr, nullptr, outSet, true)) return false;
    if (*outSet == nullptr) return false;
    auto *win = reinterpret_cast<ifaces::cIGZWin *>((*outSet)->GetWindowAt(0));
    if (win == nullptr) return false;
    if (win->GetParent() != nullptr) {
        static_cast<ifaces::cIGZWin *>(win->GetParent())->RemoveChild(win);
    }
    cRZAutoRefCount<cIGZWinGen> gen;
    if (!win->QueryInterface(cIGZWinGen::kIID, gen.AsPPVoid())) return false;
    return gen->SetWinProc(static_cast<cIGZWinProc *>(this));
}

bool cTSWinProcPlaceLotDialog::ShowModal()
{
    if (mWindow == nullptr || mShowing) {
        mShowing = false;
        return false;
    }

    ServiceQueryHolder winMgrRef{};
    winMgrRef.QueryWithIdsA();
    auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(winMgrRef.mObject);
    if (winMgr == nullptr) {
        winMgrRef.ReleaseObject();
        mShowing = false;
        return false;
    }

    mShowing = true;
    if (mResBtn.Get() != nullptr) mResBtn->SetOnState(1);
    if (mCommBtn.Get() != nullptr) mCommBtn->SetOnState(0);
    if (mNameEdit.Get() != nullptr) {
        cTSString defaultName;
        defaultName.Construct(kDefaultNameTable, kDefaultNameEntry, kLotStringGroup, cTSString::kStringTableType);
        mNameEdit->SetText(defaultName.AsInterface(), false);
        defaultName.Destruct();
        mNameEdit->ScrollToTop();
        mNameEdit->SetSelection(0, 0xffffffffu);
        mNameEdit->SetInsertIndex(0xffffffffu);
    }
    if (mOkBtn.Get() != nullptr) mOkBtn->GetWindow()->SetFlag(2, 0);

    auto *mainWin = static_cast<ifaces::cIGZWin *>(winMgr->GetMainWindow());
    if (mainWin != nullptr) {
        const int32_t x = (mainWin->GetWidth() - mWindow->GetWidth()) / 2;
        const int32_t y = (mainWin->GetHeight() - mWindow->GetHeight()) / 2;
        mWindow->MoveTo(x, y);
    }

    cIUICommandTargetStack *targetStack = nullptr;
    ScopedRef uiSvcRef{};
    uiSvcRef.AcquireUIServiceManagerRef();
    auto *uiSvcMgr = static_cast<cITSUIServiceManager *>(uiSvcRef.mObject);
    if (uiSvcMgr != nullptr && mCommandTarget.Get() != nullptr) {
        targetStack = static_cast<cIUICommandTargetStack *>(uiSvcMgr->GetService4());
        if (targetStack != nullptr) targetStack->PushTarget(mCommandTarget.Get());
    }
    const bool result = winMgr->DoModal(mWindow);
    if (targetStack != nullptr) targetStack->PopTarget(mCommandTarget.Get());
    mShowing = false;

    uiSvcRef.ReleaseObject();
    winMgrRef.ReleaseObject();
    return result;
}

void cTSWinProcPlaceLotDialog::GetLotName(cIGZString *outName)
{
    if (mNameEdit.Get() != nullptr) mNameEdit->GetText(*outName);
}

bool cTSWinProcPlaceLotDialog::IsCommunityLot()
{
    if (mResBtn.Get() != nullptr && mResBtn->IsChecked()) return false;
    if (mCommBtn.Get() == nullptr) return false;
    return mCommBtn->IsChecked();
}

bool cTSWinProcPlaceLotDialog::FilterMessage(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->id != 5 && message->id != 7) return false;
    if (message->param1 == kKeyShift || message->param1 == kKeyControl || message->param1 == kKeyMenu) {
        return true;
    }

    bool focused = false;
    if (mNameEdit.Get() != nullptr) {
        ServiceQueryHolder winMgrRef{};
        winMgrRef.QueryWithIdsA();
        auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(winMgrRef.mObject);
        focused = (winMgr->GetFocus() == static_cast<ifaces::cIGZWin *>(mNameEdit->GetWindow()));
        winMgrRef.ReleaseObject();
    }

    if (focused) {
        cRZString currentText;
        mNameEdit->GetText(currentText);
        cTSString defaultName;
        defaultName.Construct(kDefaultNameTable, kDefaultNameEntry, kLotStringGroup, cTSString::kStringTableType);
        if (std::strcmp(currentText.ToChar(), defaultName.mString.ToChar()) == 0) {
            cRZString empty;
            static_cast<ifaces::cIGZWin *>(mNameEdit->GetWindow())->SetCaption(&empty);
        }
    }
    return false;
}

using Adapters = cTSWinProcPlaceLotDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}

cTSWinProcPlaceLotDialog *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcPlaceLotDialog::~cTSWinProcPlaceLotDialog();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcPlaceLotDialog));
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

bool __fastcall Adapters::OnKeyDown(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnKeyDown(window, message);
}

bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}

bool __fastcall Adapters::LoadDialog(cITSWinProcPlaceLotDialog *face, void *, cIGZScriptableControlSet **outSet)
{
    return static_cast<Self *>(face)->Self::LoadDialog(outSet);
}

bool __fastcall Adapters::ShowModal(cITSWinProcPlaceLotDialog *face)
{
    return static_cast<Self *>(face)->Self::ShowModal();
}

void __fastcall Adapters::GetLotName(cITSWinProcPlaceLotDialog *face, void *, cIGZString *outName)
{
    static_cast<Self *>(face)->Self::GetLotName(outName);
}

bool __fastcall Adapters::IsCommunityLot(cITSWinProcPlaceLotDialog *face)
{
    return static_cast<Self *>(face)->Self::IsCommunityLot();
}

bool __fastcall Adapters::FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message)
{
    return static_cast<Self *>(face)->Self::FilterMessage(window, message);
}
