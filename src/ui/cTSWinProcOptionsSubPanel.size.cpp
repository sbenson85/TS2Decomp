#include "ui/cTSWinProcOptionsSubPanel.h"

#include "gz/cGZLegacyControl.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters.h"

#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcOptionsSubPanel_Constructor=??0cTSWinProcOptionsSubPanel@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcOptionsSubPanel_Destructor=??1cTSWinProcOptionsSubPanel@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsSubPanel_vftable=??_7cTSWinProcOptionsSubPanel@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsSubPanel_face_vftable=??_7cTSWinProcOptionsSubPanel@@6BcITSWinProcOptionsSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionsSubPanel_msg_vftable=??_7cTSWinProcOptionsSubPanel@@6BcIGZMessageTarget2@@@")

cTSWinProcOptionsSubPanel::cTSWinProcOptionsSubPanel() = default;

cTSWinProcOptionsSubPanel::~cTSWinProcOptionsSubPanel() noexcept = default;

bool cTSWinProcOptionsSubPanel::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcOptionsSubPanel::kIID) {
        *ppv = static_cast<cITSWinProcOptionsSubPanel *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcOptionsSubPanel::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (mWindow.Get() == nullptr) return false;
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    RegisterOptionGroups();
    return true;
}

bool cTSWinProcOptionsSubPanel::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mOptionGroups.clear();
    return true;
}

void cTSWinProcOptionsSubPanel::Update()
{
    for (size_t i = 0; i < mOptionGroups.size(); ++i) {
        cITSWinProcOptionGroup *group = mOptionGroups[i].Get();
        if (group != nullptr) group->Update();
    }
}

void cTSWinProcOptionsSubPanel::SetShown(bool shown)
{
    if (mWindow.Get() != nullptr) {
        if (shown) {
            mWindow->SetVisible(1);
        } else {
            mWindow->Hide();
            return;
        }
    } else if (!shown) {
        return;
    }
    Update();
}

void cTSWinProcOptionsSubPanel::RegisterOptionGroups()
{
    if (mWindow.Get() == nullptr) return;
    cRZAutoRefCount<cIGZWinProcHost> childHost;
    uint32_t childId = kFirstOptionGroupChildId;
    while (mWindow->GetChildInterfaceRecursive(childId, cIGZWinProcHost::kIID, childHost.AsPPVoid())) {
        cRZAutoRefCount<cITSWinProcOptionGroup> optionGroup;
        if (GZCOM()->GetClassObject(kOptionGroupClassId, cITSWinProcOptionGroup::kIID, optionGroup.AsPPVoid())) {
            cRZAutoRefCount<cIGZWinProc> winProc;
            if (optionGroup->QueryInterface(cIGZWinProc::kIid, winProc.AsPPVoid())) {
                if (childHost->SetWinProc(winProc.Get())) {
                    mOptionGroups.push_back(optionGroup);
                }
            }
        }
        ++childId;
    }
}

using Adapters = cTSWinProcOptionsSubPanelAdapters;

cTSWinProcOptionsSubPanel *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcOptionsSubPanel::~cTSWinProcOptionsSubPanel();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcOptionsSubPanel));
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

void __fastcall Adapters::Update(cITSWinProcOptionsSubPanel *face)
{
    static_cast<Self *>(face)->Self::Update();
}

void __fastcall Adapters::SetShown(cITSWinProcOptionsSubPanel *face, void *, bool shown)
{
    static_cast<Self *>(face)->Self::SetShown(shown);
}

void __fastcall Adapters::RegisterOptionGroups(Self *self)
{
    self->RegisterOptionGroups();
}
