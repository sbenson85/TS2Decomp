// The bars that show a Sim's skills (src/ui/cTSUISkillsCtrl.h).
#include "ui/cTSUISkillsCtrl.h"

#include "game/vtable.h"
#include "gz/cGZWinProcMgr.h"
#include "gz/cIGZWinProc.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZWinGen.h"
#include "ifaces/cITSPerson.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "ts/cTSNeighbor.h"

#pragma comment(linker, "/alternatename:_cTSUISkillsCtrl_Constructor=??0cTSUISkillsCtrl@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUISkillsCtrl_Destructor=??1cTSUISkillsCtrl@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUISkillsCtrl_vftable=??_7cTSUISkillsCtrl@@6B@")

namespace {

uint32_t StyleOf(uint32_t flags)
{
    switch (flags & cTSUISkillsCtrl::kGrowsMask) {
    case cTSUISkillsCtrl::kGrowsFromRight: return cITSWinProcFillBar::kFromRight;
    case cTSUISkillsCtrl::kGrowsFromTop: return cITSWinProcFillBar::kFromTop;
    case cTSUISkillsCtrl::kGrowsFromBottom: return cITSWinProcFillBar::kFromBottom;
    default: return cITSWinProcFillBar::kFromLeft;
    }
}

void ShowValue(cITSWinProcStepFillBar &bar, int32_t value)
{
    bar.SetValue(value, false, false);
    bar.SetChanged(true);
}

} // namespace

cTSUISkillsCtrl::cTSUISkillsCtrl() {}

cTSUISkillsCtrl::~cTSUISkillsCtrl() {}

int32_t cTSUISkillsCtrl::Attach(ifaces::cIGZWin *window, uint32_t firstId, uint32_t flags)
{
    if (!window) return -1;
    const uint32_t orientation =
        (flags & kHorizontal) != 0 ? cITSWinProcFillBar::kHorizontal : cITSWinProcFillBar::kVertical;
    int32_t count = 0;
    for (uint32_t i = 0; i < kSkillCount; ++i) {
        cRZAutoRefCount<cIGZWinGen> child;
        if (!window->GetChildInterfaceRecursive(firstId + kFirstSkill + i, cGZWinProcMgr::kWinIid, child.AsPPVoid())) continue;
        cRZAutoRefCount<cITSWinProcStepFillBar> &bar = mBars[i];
        GZCOM()->GetClassObject(cITSWinProcStepFillBar::kClassId, cITSWinProcStepFillBar::kIid, bar.AsPPVoid());
        bar->SetOrientation(orientation);
        bar->SetStyle(StyleOf(flags));
        bar->SetMin(0);
        bar->SetMax(kMaxSkill);
        bar->SetStep(kSkillLevels);
        bar->SetEditable((flags & kEditable) != 0);
        bar->SetHostWindow(window);
        child->SetWinProc(bar->AsWinProc());
        ++count;
    }
    Clear();
    return count;
}

void cTSUISkillsCtrl::Clear()
{
    for (auto &bar : mBars) {
        if (bar) ShowValue(*bar.Get(), bar->GetMin());
    }
}

void cTSUISkillsCtrl::Detach()
{
    for (auto &bar : mBars) bar = nullptr;
}

void cTSUISkillsCtrl::ShowNeighbor(cITSNeighbor *neighbor)
{
    if (!neighbor) return Clear();
    for (uint32_t i = 0; i < kSkillCount; ++i) {
        if (mBars[i])
            ShowValue(*mBars[i].Get(), static_cast<int16_t>(neighbor->GetAttribute(static_cast<int32_t>(kFirstSkill + i))));
    }
}

void cTSUISkillsCtrl::ShowPerson(ifaces::cITSPerson *person)
{
    if (!person) return Clear();
    for (uint32_t i = 0; i < kSkillCount; ++i) {
        if (mBars[i]) ShowValue(*mBars[i].Get(), static_cast<int16_t>(person->GetPersonData(kFirstSkill + i, 1)));
    }
}

int32_t __fastcall cTSUISkillsCtrlAdapters::Attach(Self *self, void *, ifaces::cIGZWin *window, uint32_t firstId,
                                                  uint32_t flags)
{
    return self->Attach(window, firstId, flags);
}

void __fastcall cTSUISkillsCtrlAdapters::Clear(Self *self) { self->Clear(); }

void __fastcall cTSUISkillsCtrlAdapters::Detach(Self *self) { self->Detach(); }

void __fastcall cTSUISkillsCtrlAdapters::ShowNeighbor(Self *self, void *, cITSNeighbor *neighbor)
{
    self->ShowNeighbor(neighbor);
}

void __fastcall cTSUISkillsCtrlAdapters::ShowPerson(Self *self, void *, ifaces::cITSPerson *person)
{
    self->ShowPerson(person);
}
