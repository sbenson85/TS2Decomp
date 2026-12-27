#include "ui/cTSWinProcSimlessLotValueUI.h"

#include "app/AppInit.h"
#include "gz/LoadUIScript.h"
#include "gz/PadSlots.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "gz/cIGZWinText.h"
#include "misc/UtilitiesC.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cTSGlobals.h"
#include "ts/cTSLot.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/WorldService.h"

#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcSimlessLotValueUI_Constructor=??0cTSWinProcSimlessLotValueUI@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSimlessLotValueUI_Destructor=??1cTSWinProcSimlessLotValueUI@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimlessLotValueUI_vftable=??_7cTSWinProcSimlessLotValueUI@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimlessLotValueUI_face_vftable=??_7cTSWinProcSimlessLotValueUI@@6BcITSWinProcSimlessLotValueUI@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimlessLotValueUI_msg_vftable=??_7cTSWinProcSimlessLotValueUI@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kLotInfoStringGroup = 0x7f3a262a;
constexpr uint16_t kLotInfoTable = 0xd3;

// Child text control ids inside mWindow.
constexpr uint32_t kCtrlLotName = 0x1001;
constexpr uint32_t kCtrlLotValue = 0x1002;
constexpr uint32_t kCtrlLotSize = 0x1003;
constexpr uint32_t kCtrlNeighborhoodName = 0x1004;
constexpr uint32_t kCtrlLotType = 0x1005;
constexpr uint32_t kCtrlOwnerName = 0x1007;

// Minimal typed C++ interfaces for the language formatter and lot-info providers (caller-only views).
struct EmptyView {};

class cILangFormatter : public padslots::PadAfter<EmptyView, 18> {
public:
    virtual bool FormatInt64(int64_t value, cIGZString *out) = 0; // slot 18 (+0x48)
};

class cILangService : public padslots::PadAfter<EmptyView, 38> {
public:
    virtual cILangFormatter *GetFormatter(uint32_t index) = 0; // slot 38 (+0x98)
};

class cINbInfoView : public padslots::PadAfter<EmptyView, 4> {
public:
    virtual const cIGZString *GetName() = 0; // slot 4 (+0x10)
};

class cINbSubInfoBase : public padslots::PadAfter<EmptyView, 20> {
public:
    virtual const cIGZString *GetLotName() = 0; // slot 20 (+0x50)
};

class cINbSubInfoView : public padslots::PadAfter<cINbSubInfoBase, 11> {
public:
    virtual int32_t GetLotType() = 0;       // slot 32 (+0x80)
    virtual int16_t GetOwnerFamilyId() = 0; // slot 33 (+0x84)
};

class cIGameStateBase : public padslots::PadAfter<EmptyView, 6> {
public:
    virtual cINbInfoView *GetNeighborhoodInfo() = 0; // slot 6 (+0x18)
};

class cIGameStateView : public padslots::PadAfter<cIGameStateBase, 2> {
public:
    virtual cINbSubInfoView *GetNeighborhoodSubInfo() = 0; // slot 9 (+0x24)
};

class cILotValueView : public padslots::PadAfter<EmptyView, 11> {
public:
    virtual uint32_t PrepareValue() = 0; // slot 11 (+0x2c)
};

class cISimValueView : public padslots::PadAfter<EmptyView, 40> {
public:
    virtual int32_t GetLotValue(uint32_t flag) = 0; // slot 40 (+0xa0)
};

class cINeighborView : public padslots::PadAfter<EmptyView, 40> {
public:
    virtual void GetFamilyName(cIGZString *out) = 0; // slot 40 (+0xa0)
};

uint16_t LotTypeEntry(int32_t lotType)
{
    switch (lotType) {
    case 0: return 0x0b;
    case 1: return 0x0c;
    case 2: return 0x0d;
    case 3: return 0x0e;
    case 4: return 0x10;
    case 5: return 0x37;
    case 6: return 0x38;
    case 7: return 0x39;
    case 8: return 0x3b;
    case 9: return 0x3c;
    case 10: return 0x3a;
    default: return 0;
    }
}

} // namespace

cRZString *__cdecl FormatIntegerLocalized(int32_t value)
{
    static cRZString formatted;
    auto *langSvc = static_cast<cILangService *>(appinit::GetLanguageService());
    if (langSvc != nullptr) {
        cILangFormatter *formatter = langSvc->GetFormatter(0);
        if (formatter != nullptr && formatter->FormatInt64(static_cast<int64_t>(value), &formatted)) {
            return &formatted;
        }
    }
    formatted.Sprintf("%d", value);
    return &formatted;
}

cTSWinProcSimlessLotValueUI::cTSWinProcSimlessLotValueUI()
{
    mMessageIds.insert(kMsgNotifyA);
    mMessageIds.insert(kMsgNotifyB);
}

cTSWinProcSimlessLotValueUI::~cTSWinProcSimlessLotValueUI() noexcept = default;

cITSWinProcSimlessLotValueUI *__cdecl cTSWinProcSimlessLotValueUI::Create()
{
    auto *obj = new cTSWinProcSimlessLotValueUI();
    return obj ? static_cast<cITSWinProcSimlessLotValueUI *>(obj) : nullptr;
}

bool cTSWinProcSimlessLotValueUI::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == 1 || riid == cITSWinProcSimlessLotValueUI::kIID) {
        *ppv = static_cast<cITSWinProcSimlessLotValueUI *>(this);
        AddRef();
        return true;
    }
    if (riid == cIGZWinProc::kIid) {
        *ppv = static_cast<cIGZWinProc *>(this);
        AddRef();
        return true;
    }
    return false;
}

bool cTSWinProcSimlessLotValueUI::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mWindow = window;
    if (mWindow.Get() == nullptr) return false;

    mWindow->Hide();
    mPosX = 0;
    mPosY = kDefaultPosY;
    mWindow->GetChildInterfaceRecursive(kPopupChildId, cIGZWin::kIid, mPopupWin.AsPPVoid());
    UpdatePosition();
    return true;
}

bool cTSWinProcSimlessLotValueUI::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mWindow = nullptr;
    mPopupWin = nullptr;
    mInModal = false;
    return true;
}

bool cTSWinProcSimlessLotValueUI::OnGenMessage3(ifaces::cIGZWin *, int32_t)
{
    return true;
}

bool cTSWinProcSimlessLotValueUI::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return false;
}

bool cTSWinProcSimlessLotValueUI::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param2 == kCmdOpenPopup) {
        if (mWindow.Get() == nullptr || mPopupWin.Get() == nullptr) return true;
        if (!mInModal) {
            mInModal = true;
            PopulateLotInfo();
            mPopupWin->SetVisible(1);
            static_cast<ifaces::cIGZWinMgr *>(mWindow->GetWinMgr())->DoModal(mWindow.Get());
            mPopupWin->Hide();
            mInModal = false;
            return true;
        }
        CloseModal();
        return true;
    }
    if (message->param2 == kCmdClosePopup) {
        CloseModal();
        return true;
    }
    return false;
}

bool cTSWinProcSimlessLotValueUI::LoadUI()
{
    auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar == nullptr) return false;
    cIGZUnknown *const parent = toolbar->GetSceneGraphWindow();
    if (parent == nullptr) return false;
    return LoadUIScript(kScriptInstance, parent, static_cast<cIGZWinProc *>(this), nullptr, true);
}

void cTSWinProcSimlessLotValueUI::UpdatePosition()
{
    auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
    if (winMgr->GetMainWindow() != nullptr && mWindow.Get() != nullptr) {
        if (mPosX != mWindow->GetLeft() || mPosY != mWindow->GetTop()) {
            mWindow->MoveTo(mPosX, mPosY);
        }
    }
}

void cTSWinProcSimlessLotValueUI::Show()
{
    if (mWindow.Get() != nullptr) {
        UpdatePosition();
        mWindow->SetVisible(1);
        if (mPopupWin.Get() != nullptr) {
            mPopupWin->Hide();
            mInModal = false;
        }
    }
}

void cTSWinProcSimlessLotValueUI::Hide()
{
    if (mWindow.Get() != nullptr) {
        mWindow->Hide();
        if (mPopupWin.Get() != nullptr) {
            mPopupWin->Hide();
            mInModal = false;
        }
    }
}

void cTSWinProcSimlessLotValueUI::UpdateVisibility()
{
    if ((!mFlagA && !mFlagB) || !mEnabled) {
        Hide();
    } else {
        Show();
    }
}

void cTSWinProcSimlessLotValueUI::SetEnabled(bool enabled)
{
    if (mEnabled != enabled) {
        mEnabled = enabled;
        UpdateVisibility();
    }
}

void cTSWinProcSimlessLotValueUI::SetFlagA(bool value)
{
    if (mFlagA != value) {
        mFlagA = value;
        UpdateVisibility();
    }
}

void cTSWinProcSimlessLotValueUI::SetFlagB(bool value)
{
    if (mFlagB != value) {
        mFlagB = value;
        UpdateVisibility();
    }
}

void cTSWinProcSimlessLotValueUI::CloseModal()
{
    if (mWindow.Get() != nullptr && mInModal) {
        // SendInputEvent's second parameter is a generic 32-bit event word carrying the window pointer for type 0xf
        // (win manager ABI; cGZWinMgrBase::PostModalResult is a different vtable slot, 63 vs 7).
        static_cast<ifaces::cIGZWinMgr *>(mWindow->GetWinMgr())
            ->SendInputEvent(0xf, reinterpret_cast<uint32_t>(mWindow.Get()), 0);
    }
}

void cTSWinProcSimlessLotValueUI::PopulateLotInfo()
{
    if (mPopupWin.Get() == nullptr) return;

    cRZString lotName;
    int32_t lotValue = 0;
    int32_t lotWidth = 1;
    int32_t lotHeight = 1;
    cRZString neighborhoodName;
    cRZString lotTypeName;
    cRZString ownerName;

    cITSGlobals *globals = TSGlobals();
    if (globals != nullptr && globals->GetGameStateController() != nullptr &&
        globals->GetNeighborhoodManager() != nullptr) {
        auto *gsc = reinterpret_cast<cIGameStateView *>(globals->GetGameStateController());
        cINbInfoView *nbInfo = gsc->GetNeighborhoodInfo();
        cINbSubInfoView *nbSubInfo = gsc->GetNeighborhoodSubInfo();

        if (nbInfo != nullptr) {
            neighborhoodName.Copy(*nbInfo->GetName());
        }

        auto *sim = static_cast<cISimValueView *>(globals->GetSimulator());
        if (sim != nullptr) {
            auto *lot = static_cast<cILotValueView *>(globals->GetLot());
            if (lot != nullptr) {
                lot->PrepareValue();
            }
            lotValue = sim->GetLotValue(1);
        }

        if (nbSubInfo != nullptr) {
            lotName.Copy(*nbSubInfo->GetLotName());

            const uint16_t typeEntry = LotTypeEntry(nbSubInfo->GetLotType());
            if (typeEntry != 0) {
                cTSString typeRes;
                typeRes.Construct(kLotInfoTable, typeEntry, kLotInfoStringGroup, cTSString::kStringTableType);
                lotTypeName.mString = typeRes.mString.mString;
                typeRes.Destruct();
            }

            const int16_t ownerFamilyId = nbSubInfo->GetOwnerFamilyId();
            if (ownerFamilyId != 0) {
                auto *nbMgr = reinterpret_cast<cITSNeighborManager *>(globals->GetNeighborManager());
                if (nbMgr != nullptr) {
                    auto *neighbor = static_cast<cINeighborView *>(
                        nbMgr->GetNeighbor(static_cast<int32_t>(ownerFamilyId), true));
                    if (neighbor != nullptr) {
                        neighbor->GetFamilyName(&ownerName);
                    }
                }
            }
        }
    }

    nTSWorld::cIWorldDB *worldDB = worldsvc::GetWorldDB();
    if (worldDB != nullptr) {
        lotWidth = static_cast<int32_t>(worldDB->GetWidthF());
        lotHeight = static_cast<int32_t>(worldDB->GetHeightF());
    }

    if (mWindow.Get() == nullptr) return;

    cRZAutoRefCount<cIGZWinText> textCtrl;
    if (mWindow->GetChildInterfaceRecursive(kCtrlLotName, cIGZWinText::kIID, textCtrl.AsPPVoid())) {
        textCtrl->SetCaption(&lotName);
    }
    if (mWindow->GetChildInterfaceRecursive(kCtrlLotValue, cIGZWinText::kIID, textCtrl.AsPPVoid())) {
        cTSString fmtRes;
        fmtRes.Construct(kLotInfoTable, 4, kLotInfoStringGroup, cTSString::kStringTableType);
        cRZString fmt(fmtRes.mString);
        fmtRes.Destruct();
        cRZString money(*UIMakeMoneyString(lotValue));
        cRZString out;
        out.Sprintf(fmt.ToChar(), money.ToChar());
        textCtrl->SetCaption(&out);
    }
    if (mWindow->GetChildInterfaceRecursive(kCtrlLotSize, cIGZWinText::kIID, textCtrl.AsPPVoid())) {
        cTSString fmtRes;
        fmtRes.Construct(kLotInfoTable, 5, kLotInfoStringGroup, cTSString::kStringTableType);
        cRZString fmt(fmtRes.mString);
        fmtRes.Destruct();
        cRZString widthStr(*FormatIntegerLocalized(lotWidth));
        cRZString heightStr(*FormatIntegerLocalized(lotHeight));
        cRZString out;
        out.Sprintf(fmt.ToChar(), widthStr.ToChar(), heightStr.ToChar());
        textCtrl->SetCaption(&out);
    }
    if (mWindow->GetChildInterfaceRecursive(kCtrlNeighborhoodName, cIGZWinText::kIID, textCtrl.AsPPVoid())) {
        cTSString fmtRes;
        fmtRes.Construct(kLotInfoTable, 6, kLotInfoStringGroup, cTSString::kStringTableType);
        cRZString fmt(fmtRes.mString);
        fmtRes.Destruct();
        cRZString out;
        out.Sprintf(fmt.ToChar(), neighborhoodName.ToChar());
        textCtrl->SetCaption(&out);
    }
    if (mWindow->GetChildInterfaceRecursive(kCtrlLotType, cIGZWinText::kIID, textCtrl.AsPPVoid())) {
        cTSString fmtRes;
        fmtRes.Construct(kLotInfoTable, 7, kLotInfoStringGroup, cTSString::kStringTableType);
        cRZString fmt(fmtRes.mString);
        fmtRes.Destruct();
        cRZString out;
        out.Sprintf(fmt.ToChar(), lotTypeName.ToChar());
        textCtrl->SetCaption(&out);
    }
    if (mWindow->GetChildInterfaceRecursive(kCtrlOwnerName, cIGZWinText::kIID, textCtrl.AsPPVoid())) {
        if (ownerName.IsEmpty()) {
            textCtrl->GetWindow()->Hide();
        } else {
            cTSString fmtRes;
            fmtRes.Construct(kLotInfoTable, 9, kLotInfoStringGroup, cTSString::kStringTableType);
            cRZString fmt(fmtRes.mString);
            fmtRes.Destruct();
            cRZString out;
            out.Sprintf(fmt.ToChar(), ownerName.ToChar());
            textCtrl->SetCaption(&out);
            textCtrl->GetWindow()->SetVisible(1);
        }
    }
}

using Adapters = cTSWinProcSimlessLotValueUIAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

cTSWinProcSimlessLotValueUI *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcSimlessLotValueUI::~cTSWinProcSimlessLotValueUI();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcSimlessLotValueUI));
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

bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}

bool __fastcall Adapters::LoadUI(cITSWinProcSimlessLotValueUI *face)
{
    return static_cast<Self *>(face)->Self::LoadUI();
}

void __fastcall Adapters::UpdatePosition(cITSWinProcSimlessLotValueUI *face)
{
    static_cast<Self *>(face)->Self::UpdatePosition();
}

void __fastcall Adapters::Show(cITSWinProcSimlessLotValueUI *face)
{
    static_cast<Self *>(face)->Self::Show();
}

void __fastcall Adapters::Hide(cITSWinProcSimlessLotValueUI *face)
{
    static_cast<Self *>(face)->Self::Hide();
}

void __fastcall Adapters::SetEnabled(cITSWinProcSimlessLotValueUI *face, void *, bool enabled)
{
    static_cast<Self *>(face)->Self::SetEnabled(enabled);
}

void __fastcall Adapters::SetFlagA(cITSWinProcSimlessLotValueUI *face, void *, bool value)
{
    static_cast<Self *>(face)->Self::SetFlagA(value);
}

void __fastcall Adapters::SetFlagB(cITSWinProcSimlessLotValueUI *face, void *, bool value)
{
    static_cast<Self *>(face)->Self::SetFlagB(value);
}

void __fastcall Adapters::CloseModal(Self *self)
{
    self->Self::CloseModal();
}

void __fastcall Adapters::PopulateLotInfo(Self *self)
{
    self->Self::PopulateLotInfo();
}
