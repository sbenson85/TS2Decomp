#include "ui/cTSWinProcVacationCollection.h"

#include "game/vtable.h"
#include "gz/GZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/PadSlots.h"
#include "gz/cGZScriptableControlSet.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSPerson.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "ts/cTSGlobals.h"
#include "ts/cTSString.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"

#include <cstdlib>
#include <new>
#include <string>

#pragma comment(linker, "/alternatename:_cTSWinProcVacationCollection_Constructor=??0cTSWinProcVacationCollection@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcVacationCollection_Destructor=??1cTSWinProcVacationCollection@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcVacationCollection_vftable=??_7cTSWinProcVacationCollection@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcVacationCollection_face_vftable=??_7cTSWinProcVacationCollection@@6BcITSWinProcVacationCollection@@@")

namespace {

constexpr uint32_t kVacationStringGroup = 0x7fa7dc7c;
constexpr uint16_t kHeaderTable = 0x259;
constexpr uint16_t kRankTable = 0x25a;
constexpr char kRankThresholdDelims[] = ",";

class cIPersonMementoView : public padslots::PadAfter<cIGZUnknown, 165> {
public:
    virtual bool HasVacationMemento(uint32_t index) = 0; // slot 168 (+0x2a0)
};

class cIProgressBarBase : public cIGZUnknown {
public:
    virtual cIGZWinProc *GetWinProc() = 0;                          // slot 3 (+0x0c)
    virtual void SetOrientation(uint32_t orient) = 0;               // slot 4 (+0x10)
};

class cIProgressBarRange : public padslots::PadAfter<cIProgressBarBase, 1> {
public:
    virtual void SetMin(int32_t value) = 0;                         // slot 6 (+0x18)
    virtual void SetMax(int32_t value) = 0;                         // slot 7 (+0x1c)
    virtual void SetProgress(int32_t v, int32_t a, int32_t b) = 0;  // slot 8 (+0x20)
    virtual void SetPageSize(int32_t value) = 0;                    // slot 9 (+0x24)
    virtual void SetValue(int32_t value) = 0;                       // slot 10 (+0x28)
    virtual void SetLineStep(int32_t value) = 0;                    // slot 11 (+0x2c)
    virtual void SetPageStep(int32_t value) = 0;                    // slot 12 (+0x30)
};

class cIProgressBarView : public padslots::PadAfter<cIProgressBarRange, 1> {
public:
    virtual void SetHostWindow(ifaces::cIGZWin *win) = 0;           // slot 14 (+0x38)
};

bool TokenizeString(const cRZString &src, const char *delimiters, cRZStringVector *out)
{
    if (delimiters == nullptr || src.mString.empty()) return false;

    out->Clear();
    cRZString current;
    const std::string delimStr(delimiters);
    const size_t len = src.mString.size();
    for (size_t i = 0; i < len; ++i) {
        const char ch = src.mString[i];
        if (delimStr.find(ch, 0) == std::string::npos) {
            current.mString.push_back(ch);
        } else {
            out->PushBackAny(current);
            current.mString.clear();
        }
    }
    if (!current.IsEmpty()) {
        out->PushBackAny(current);
        current.mString.clear();
    }
    return true;
}

} // namespace

namespace TokenizeRZStringAdapters {

bool __fastcall TokenizeRZString(const cIGZString *self, void *, const char *delimiters, cRZStringVector *out)
{
    return TokenizeString(*static_cast<const cRZString *>(self), delimiters, out);
}

} // namespace TokenizeRZStringAdapters

cTSWinProcVacationCollection::cTSWinProcVacationCollection() = default;

cTSWinProcVacationCollection::~cTSWinProcVacationCollection() noexcept = default;

cITSWinProcVacationCollection *__cdecl cTSWinProcVacationCollection::Create()
{
    auto *obj = new cTSWinProcVacationCollection();
    return obj ? static_cast<cITSWinProcVacationCollection *>(obj) : nullptr;
}

bool cTSWinProcVacationCollection::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcVacationCollection::kIID) {
        *ppv = static_cast<cITSWinProcVacationCollection *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcVacationCollection::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == 5) {
        if (message->param1 == kKeyEscape) return Cancel();
    } else if (message->id == 0x11) {
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcVacationCollection::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (mWindow.Get() == nullptr) return false;

    cITSGlobals *globals = TSGlobals();
    ifaces::GscObjectTable *objTable = globals->GetObjectTable();
    mPerson = As<cIGZUnknown>(objTable->GetSelectedPerson());
    if (mPerson.Get() == nullptr) return false;

    mWindow->GetChildInterfaceRecursive(kControlCloseBtn, cIGZWinBtn::kIID, mCloseBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlPrevBtn, cIGZWinBtn::kIID, mPrevBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlNextBtn, cIGZWinBtn::kIID, mNextBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlTitleText, cIGZWinText::kIID, mTitleText.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlSubtitleText, cIGZWinText::kIID, mSubtitleText.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlDescText, cIGZWinText::kIID, mDescText.AsPPVoid());
    for (uint32_t i = 0; i < kStarCount; ++i) {
        mWindow->GetChildInterfaceRecursive(kControlStarBase + i, cIGZWinBitmap::kIID, mStarImages[i].AsPPVoid());
    }
    mWindow->GetChildInterfaceRecursive(kControlPage1, cIGZWin::kIid, mPage1.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlPage2, cIGZWin::kIid, mPage2.AsPPVoid());

    mPage1->SetFlag(1, 1);
    mPage2->SetFlag(1, 0);
    mPrevBtn->GetWindow()->SetFlag(2, 0);
    mNextBtn->GetWindow()->SetFlag(2, 1);

    mEarnedCount = 0;
    for (uint32_t i = 0; i < kMementoCount; ++i) {
        // Slot 168 (HasVacationMemento) is not yet recorded in db/methods/.
        auto *person = As<cIPersonMementoView>(mPerson.Get());
        const bool earned = person->HasVacationMemento(i);
        if (earned) ++mEarnedCount;

        const uint32_t unearnedId = i * 2 + 1;
        const uint32_t earnedId = i * 2 + 2;
        ifaces::cIGZWin *page =
            (mPage1->HasChildWithID(unearnedId) && mPage1->HasChildWithID(earnedId)) ? mPage1.Get() : mPage2.Get();

        cRZAutoRefCount<cIGZWinBtn> earnedBtn;
        cRZAutoRefCount<cIGZWinBtn> unearnedBtn;
        page->GetChildInterfaceRecursive(unearnedId, cIGZWinBtn::kIID, unearnedBtn.AsPPVoid());
        page->GetChildInterfaceRecursive(earnedId, cIGZWinBtn::kIID, earnedBtn.AsPPVoid());
        unearnedBtn->GetWindow()->SetFlag(1, earned ? 0u : 1u);
        earnedBtn->GetWindow()->SetFlag(1, earned ? 1u : 0u);
    }

    UpdateLabels();
    UpdateStars();

    cRZAutoRefCount<cIGZWinGen> meterHost;
    if (mWindow->GetChildInterfaceRecursive(kControlMeterHost, cIGZWinGen::kIID, meterHost.AsPPVoid())) {
        if (GZCOM()->GetClassObject(kMeterClassId, kMeterIid, mProgressBar.AsPPVoid())) {
            auto *bar = static_cast<cIProgressBarView *>(mProgressBar.Get());
            bar->SetOrientation(1);
            bar->SetMin(0);
            bar->SetMax(kMementoCount);
            bar->SetValue(0);
            bar->SetPageSize(kMementoCount);
            bar->SetPageStep(0);
            bar->SetHostWindow(mWindow.Get());
            meterHost->SetWinProc(bar->GetWinProc());
            bar->SetProgress(static_cast<int32_t>(mEarnedCount), 0, 0);
            bar->SetLineStep(0);
        }
    }

    return true;
}

bool cTSWinProcVacationCollection::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mCloseBtn = nullptr;
    mPrevBtn = nullptr;
    mNextBtn = nullptr;
    mPage1 = nullptr;
    mPage2 = nullptr;
    mEarnedCount = 0;
    mPerson = nullptr;
    return true;
}

bool cTSWinProcVacationCollection::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    const uint32_t id = message->param2;
    if (id == kControlPrevBtn) {
        mPage1->SetFlag(1, 1);
        mPage2->SetFlag(1, 0);
        mPrevBtn->GetWindow()->SetFlag(2, 0);
        mNextBtn->GetWindow()->SetFlag(2, 1);
        return true;
    }
    if (id == kControlNextBtn) {
        mPage1->SetFlag(1, 0);
        mPage2->SetFlag(1, 1);
        mPrevBtn->GetWindow()->SetFlag(2, 1);
        mNextBtn->GetWindow()->SetFlag(2, 0);
        return true;
    }
    if (id == kControlCloseBtn) {
        return Accept();
    }
    return false;
}

bool cTSWinProcVacationCollection::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return false;
}

bool cTSWinProcVacationCollection::Accept()
{
    if (mWindow.Get() == nullptr) return false;
    ServiceCallWithHeld(mWindow.Get(), 1);
    return true;
}

bool cTSWinProcVacationCollection::Cancel()
{
    if (mWindow.Get() == nullptr) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    return true;
}

bool cTSWinProcVacationCollection::LoadDialog()
{
    if (mWindow.Get() != nullptr) return true;
    cRZAutoRefCount<cIGZScriptableControlSet> loaded;
    const bool ok = LoadUIScript(mScriptInstance, nullptr, nullptr, loaded.AsOut(), true);
    if (ok && loaded.Get() != nullptr) {
        loaded->SetOwnsWindows(false);
        auto *win = reinterpret_cast<ifaces::cIGZWin *>(loaded->GetWindowAt(0));
        if (win != nullptr) {
            if (win->GetParent() != nullptr) {
                static_cast<ifaces::cIGZWin *>(win->GetParent())->RemoveChild(win);
            }
            cRZAutoRefCount<cIGZWinGen> gen;
            if (win->QueryInterface(cIGZWinGen::kIID, gen.AsPPVoid())) {
                gen->SetWinProc(static_cast<cIGZWinProc *>(this));
            }
        }
    }
    return mWindow.Get() != nullptr;
}

void cTSWinProcVacationCollection::UpdateLabels()
{
    cTSString subtitleFmt;
    subtitleFmt.Construct(kHeaderTable, 1, kVacationStringGroup, cTSString::kStringTableType);
    cTSString titleText;
    titleText.Construct(kHeaderTable, 2, kVacationStringGroup, cTSString::kStringTableType);

    cRZString subtitle;
    subtitle.Sprintf(subtitleFmt.mString.ToChar(), mEarnedCount, kMementoCount);

    cTSString thresholdList;
    thresholdList.Construct(kRankTable, 1, kVacationStringGroup, cTSString::kStringTableType);
    cRZStringVector tokens{nullptr, nullptr, nullptr};
    TokenizeString(thresholdList.mString, kRankThresholdDelims, &tokens);

    // ORIGINAL-BUG(0x70c068): if tokens is empty or mEarnedCount < tokens[0], the original leaves `tier` holding `this`.
    uint32_t tier = 0;
    const uint32_t count = static_cast<uint32_t>(tokens.Count());
    for (uint32_t i = 0; i < count; ++i) {
        char *endPtr = nullptr;
        const uint32_t threshold = static_cast<uint32_t>(std::strtol(tokens.mFirst[i].ToChar(), &endPtr, 0));
        if (mEarnedCount < threshold) break;
        tier = i;
    }

    cTSString rankDesc;
    rankDesc.Construct(kRankTable, static_cast<uint16_t>(tier + 2), kVacationStringGroup, cTSString::kStringTableType);

    mSubtitleText->SetCaption(subtitle.AsInterface());
    mTitleText->SetCaption(titleText.AsInterface());
    mDescText->SetCaption(rankDesc.AsInterface());

    rankDesc.Destruct();
    tokens.Tidy();
    thresholdList.Destruct();
    subtitle.Destruct();
    titleText.Destruct();
    subtitleFmt.Destruct();
}

void cTSWinProcVacationCollection::UpdateStars()
{
    const uint32_t count = mEarnedCount;
    // The 5 images (0x1501..0x1505) are mutually exclusive rank badges: 0..11, 12..22, 23..33, 34..44, and 45.
    static_cast<ifaces::cIGZWin *>(mStarImages[0]->GetWindow())->SetFlag(1, (count <= 11u) ? 1u : 0u);
    static_cast<ifaces::cIGZWin *>(mStarImages[1]->GetWindow())
        ->SetFlag(1, (static_cast<uint32_t>(count - 12u) <= 10u) ? 1u : 0u);
    static_cast<ifaces::cIGZWin *>(mStarImages[2]->GetWindow())
        ->SetFlag(1, (static_cast<uint32_t>(count - 23u) <= 10u) ? 1u : 0u);
    static_cast<ifaces::cIGZWin *>(mStarImages[3]->GetWindow())
        ->SetFlag(1, (static_cast<uint32_t>(count - 34u) <= 10u) ? 1u : 0u);
    static_cast<ifaces::cIGZWin *>(mStarImages[4]->GetWindow())->SetFlag(1, (count == kMementoCount) ? 1u : 0u);
}

bool cTSWinProcVacationCollection::ShowModal()
{
    if (!LoadDialog() || mWindow.Get() == nullptr || mShowing) return false;

    ServiceQueryHolder winMgrRef{};
    winMgrRef.QueryWithIdsA();
    auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(winMgrRef.mObject);
    if (winMgr == nullptr) {
        winMgrRef.ReleaseObject();
        return false;
    }

    mShowing = true;
    auto *mainWin = static_cast<ifaces::cIGZWin *>(winMgr->GetMainWindow());
    if (mainWin != nullptr) {
        const int32_t x = (mainWin->GetWidth() - mWindow->GetWidth()) / 2;
        const int32_t y = (mainWin->GetHeight() - mWindow->GetHeight()) / 2;
        mWindow->MoveTo(x, y);
    }

    auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar != nullptr) toolbar->PushPause();
    winMgr->DoModal(mWindow.Get());
    if (mWindow.Get() != nullptr) {
        mWindow->Teardown();
    }
    if (toolbar != nullptr) toolbar->PopPause();

    winMgrRef.ReleaseObject();
    return true;
}

using Adapters = cTSWinProcVacationCollectionAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

cTSWinProcVacationCollection *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcVacationCollection::~cTSWinProcVacationCollection();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcVacationCollection));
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

bool __fastcall Adapters::Accept(Self *self)
{
    return self->Self::Accept();
}

bool __fastcall Adapters::Cancel(Self *self)
{
    return self->Self::Cancel();
}

bool __fastcall Adapters::LoadDialog(Self *self)
{
    return self->Self::LoadDialog();
}

void __fastcall Adapters::UpdateLabels(Self *self)
{
    self->Self::UpdateLabels();
}

void __fastcall Adapters::UpdateStars(Self *self)
{
    self->Self::UpdateStars();
}

bool __fastcall Adapters::ShowModal(cITSWinProcVacationCollection *face)
{
    return static_cast<Self *>(face)->Self::ShowModal();
}
