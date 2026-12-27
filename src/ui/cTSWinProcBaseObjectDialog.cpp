// cTSWinProcBaseObjectDialog (src/ui/cTSWinProcBaseObjectDialog.h).
#include "ui/cTSWinProcBaseObjectDialog.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ui/cTSMainToolbar.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBaseObjectDialog_vftable=??_7cTSWinProcBaseObjectDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBaseObjectDialog_face_vftable=??_7cTSWinProcBaseObjectDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcBaseObjectDialog_Constructor=??0cTSWinProcBaseObjectDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBaseObjectDialog_Destructor=??1cTSWinProcBaseObjectDialog@@UAE@XZ")

namespace {
constexpr uint32_t kWinProcHostIid = 0x5386d516; // cIGZWinProcHost
}

cTSWinProcBaseObjectDialog::cTSWinProcBaseObjectDialog() = default;
cTSWinProcBaseObjectDialog::~cTSWinProcBaseObjectDialog() = default;

bool cTSWinProcBaseObjectDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcBaseObjectDialog::OnCommandA()
{
    cTSWinProcBaseDialog::OnCommandA();
    mState = kCommandA;
    return true;
}

bool cTSWinProcBaseObjectDialog::OnCommandB()
{
    cTSWinProcBaseDialog::OnCommandB();
    mState = kCommandB;
    return true;
}

bool cTSWinProcBaseObjectDialog::LoadWindows()
{
    if (mWindow.mObject != nullptr) return false;
    cIGZScriptableControlSet *controls = nullptr;
    bool loaded = LoadUIScript(GetScriptInstance(), nullptr, nullptr, &controls, true);
    bool result = false;
    cIGZUnknown *window = nullptr;
    if (loaded && controls != nullptr) {
        controls->SetOwnsWindows(false);
        window = controls->GetWindowAt(0);
    }
    if (window != nullptr) {
        // The script's window comes out of its parent and answers to this procedure.
        auto *win = reinterpret_cast<ifaces::cIGZWin *>(window);
        if (win->GetParent() != nullptr) static_cast<ifaces::cIGZWin *>(win->GetParent())->RemoveChild(win);
        void *found = nullptr;
        if (window->QueryInterface(kWinProcHostIid, &found)) result = static_cast<cIGZWinProcHost *>(found)->SetWinProc(static_cast<cIGZWinProc *>(this));
        if (found != nullptr) static_cast<cIGZWinProcHost *>(found)->Release();
    }
    if (controls != nullptr) controls->Release();
    return result;
}

void cTSWinProcBaseObjectDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcBaseObjectDialog::Bind(cITSObjectHandle *object, const void *)
{
    if (mTarget == nullptr) throw 10;
    mState = kIdle;
    if (object == nullptr) return;
    cITSGlobals *globals = TSGlobals();
    if (globals == nullptr) return;
    ifaces::GscObjectTable *table = globals->GetObjectTable();
    if (table == nullptr) return;
    mObject = table->FindObject(object->GetObjectId());
}

bool cTSWinProcBaseObjectDialog::Show()
{
    LoadWindows();
    if (mWindow.mObject == nullptr || mBusy) {
        mBusy = false;
        return false;
    }
    ServiceQueryHolder holder;
    holder.QueryWithIdsA();
    bool result = false;
    if (holder.mObject != nullptr) {
        auto *manager = static_cast<ifaces::cIGZWinMgr *>(holder.mObject);
        result = true;
        mBusy = true;
        mState = kOpen;
        auto *window = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
        if (manager->GetMainWindow() != nullptr) {
            // Centre the window in the main one.
            auto *mainForHeight = static_cast<ifaces::cIGZWin *>(manager->GetMainWindow());
            auto *mainForWidth = static_cast<ifaces::cIGZWin *>(manager->GetMainWindow());
            int32_t windowHeight = window->GetHeight();
            int32_t y = (mainForHeight->GetHeight() - windowHeight) / 2;
            int32_t windowWidth = window->GetWidth();
            int32_t x = (mainForWidth->GetWidth() - windowWidth) / 2;
            window->MoveTo(x, y);
        }
        auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (toolbar != nullptr) toolbar->PushPause();
        FillDialog();
        manager->DoModal(window);
        window->Teardown();
        if (toolbar != nullptr) toolbar->PopPause();
    }
    mBusy = false;
    holder.ReleaseObject();
    return result;
}

void cTSWinProcBaseObjectDialog::Accept()
{
    OnCommandB();
    mState = kClosed;
}

cRZString &cTSWinProcBaseObjectDialog::GetName()
{
    static cRZString name;
    return name;
}

using Adapters = cTSWinProcBaseObjectDialogAdapters;
bool __fastcall Adapters::OnCommandA(Self *self) { return self->Self::OnCommandA(); }
bool __fastcall Adapters::OnCommandB(Self *self) { return self->Self::OnCommandB(); }
bool __fastcall Adapters::LoadWindows(Self *self) { return self->Self::LoadWindows(); }
void __fastcall Adapters::SetTarget(cITSObjectDialog *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *unused)
{
    static_cast<Self *>(face)->Self::Bind(object, unused);
}
bool __fastcall Adapters::Show(cITSObjectDialog *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Accept(cITSObjectDialog *face) { static_cast<Self *>(face)->Self::Accept(); }
void __fastcall Adapters::MarkClosed(cITSObjectDialog *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(cITSObjectDialog *face) { return &static_cast<Self *>(face)->Self::GetName(); }
