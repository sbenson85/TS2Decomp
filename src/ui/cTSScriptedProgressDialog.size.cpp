// cTSScriptedProgressDialog (src/ui/cTSScriptedProgressDialog.h). Built /O1 as the game's.
#include "ui/cTSScriptedProgressDialog.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters2.h"
#include "ui/cTSMainToolbar.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSScriptedProgressDialog_vftable=??_7cTSScriptedProgressDialog@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSScriptedProgressDialog_face_vftable=??_7cTSScriptedProgressDialog@@6BcITSScriptedProgressDialog@@@")

cTSScriptedProgressDialog::cTSScriptedProgressDialog() = default;

cTSScriptedProgressDialog::~cTSScriptedProgressDialog()
{
    cGZWin::Teardown();
    if (mControlSet) {
        mControlSet->Release();
    }
}

bool cTSScriptedProgressDialog::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cITSScriptedProgressDialog::kIid) {
        *out = static_cast<cITSScriptedProgressDialog *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, out);
}

bool cTSScriptedProgressDialog::Load(uint32_t scriptResId)
{
    mScriptResId = scriptResId;
    if (mControlSet) {
        cIGZScriptableControlSet *old = mControlSet;
        mControlSet = nullptr;
        old->Release();
    }
    if (!LoadUIScript(mScriptResId, static_cast<cIGZUnknown *>(static_cast<cGZWin *>(this)), nullptr, &mControlSet,
                      true)) {
        mStatus = kStatusUnloaded;
        return false;
    }
    FitToChildren(false, true);
    Hide();
    mStatus = kStatusHidden;
    return true;
}

bool cTSScriptedProgressDialog::Show(bool pauseGame)
{
    if (GetStatus() == kStatusHidden) {
        if (pauseGame) {
            if (auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) {
                toolbar->PushPause();
                mPausedGame = true;
            }
        }
        if (ifaces::cIGZWin *mainWin = GetMainWindow()) {
            if (!GetParent()) {
                mainWin->InsertChild(As<ifaces::cIGZWin>(static_cast<cGZWin *>(this)));
            }
            PlaceRelativeTo(mainWin, kPlacementCenter, 0, 0);
        }
        SetVisible(1);
        mStatus = kStatusShown;
    }
    return GetStatus() == kStatusShown;
}

bool cTSScriptedProgressDialog::HideDialog()
{
    if (GetStatus() == kStatusShown) {
        Hide();
        if (GetParent()) {
            GetParent()->RemoveChild(As<ifaces::cIGZWin>(static_cast<cGZWin *>(this)));
        }
        if (mPausedGame) {
            if (auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) {
                toolbar->PopPause();
                mPausedGame = false;
            }
        }
        mStatus = kStatusHidden;
    }
    return GetStatus() == kStatusHidden;
}

bool cTSScriptedProgressDialog::SetChildProperty(uint32_t key, uint32_t value)
{
    return SetChildFlagNotify(As<ifaces::cIGZWin>(static_cast<cGZWin *>(this)), key, value, 0);
}

cTSScriptedProgressDialog *__fastcall cTSScriptedProgressDialogAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSScriptedProgressDialog();
}

void __fastcall cTSScriptedProgressDialogAdapters::Destruct(Self *self, void *)
{
    self->cTSScriptedProgressDialog::~cTSScriptedProgressDialog();
}

cTSScriptedProgressDialog *__fastcall cTSScriptedProgressDialogAdapters::DeletingDestruct(Self *self, void *,
                                                                                          uint32_t flags)
{
    self->cTSScriptedProgressDialog::~cTSScriptedProgressDialog();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall cTSScriptedProgressDialogAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSScriptedProgressDialog::QueryInterface(riid, out);
}

bool __fastcall cTSScriptedProgressDialogAdapters::Load(Self *self, void *, uint32_t scriptResId)
{
    [[msvc::forceinline_calls]] return self->cTSScriptedProgressDialog::Load(scriptResId);
}

bool __fastcall cTSScriptedProgressDialogAdapters::Show(Face *face, void *, bool pauseGame)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSScriptedProgressDialog::Show(pauseGame);
}

bool __fastcall cTSScriptedProgressDialogAdapters::HideDialog(Face *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSScriptedProgressDialog::HideDialog();
}

bool __fastcall cTSScriptedProgressDialogAdapters::SetChildProperty(Face *face, void *, uint32_t key, uint32_t value)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSScriptedProgressDialog::SetChildProperty(key, value);
}
