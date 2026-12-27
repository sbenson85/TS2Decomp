// The list of what a pet has learned (src/ui/cTSUILearnedBehaviorsListCtrl.h). Built /O1 as the game's.
#include "ui/cTSUILearnedBehaviorsListCtrl.h"

#include "ifaces/cIGZWin.h"
#include "ui/NeighborCatalog.h"
#include "ui/ToolbarCheats.h" // GetPersonName

#pragma comment(linker, "/alternatename:_cTSUILearnedBehaviorsListCtrl_Constructor=??0cTSUILearnedBehaviorsListCtrl@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUILearnedBehaviorsListCtrl_Destructor=??1cTSUILearnedBehaviorsListCtrl@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUILearnedBehaviorsListCtrl_vftable=??_7cTSUILearnedBehaviorsListCtrl@@6B@")

namespace {

constexpr uint32_t kWindowIid = 0x22ba0121;  // cIGZWin
constexpr uint32_t kVisibleFlag = 0x1;       // cIGZWin::SetFlag's

} // namespace

cRZString FormatShownSimName(const cRZString &format, cTSUISimCtrl *control)
{
    cRZString name;
    if (cITSPerson *const person = PersonOf(control)) {
        toolbarcheats::GetPersonName(person, &name);
    } else if (cITSNeighbor *const neighbor = NeighborOf(control)) {
        GetNeighborName(neighbor, &name);
    }
    cRZString text;
    text.Sprintf(format.ToChar(), name.ToChar());
    return text;
}

cTSUILearnedBehaviorsListCtrl::cTSUILearnedBehaviorsListCtrl() {}

cTSUILearnedBehaviorsListCtrl::~cTSUILearnedBehaviorsListCtrl() {}

bool cTSUILearnedBehaviorsListCtrl::Attach(ifaces::cIGZWin *window, uint32_t id)
{
    if (window == nullptr) return false;
    if (window->GetChildInterfaceRecursive(id | kNothingText, kWindowIid, mNothingText.AsPPVoid())) {
        mNothingFormat.Copy(*static_cast<const cIGZString *>(mNothingText->GetCaption()));
    }
    cRZAutoRefCount<cITSWinListBox> list;
    if (window->GetChildInterfaceRecursive(id | kList, cITSWinListBox::kIid, list.AsPPVoid())) mList.Attach(list.Get());
    Refresh();
    return true;
}

void cTSUILearnedBehaviorsListCtrl::SetSim(cIGZUnknown *personOrNeighbor, bool refresh)
{
    mList.SetSim(personOrNeighbor, false);
    if (refresh) Refresh();
}

void cTSUILearnedBehaviorsListCtrl::SetPerson(cITSPerson *person, bool refresh)
{
    mList.SetSimAlias(person, false);
    if (refresh) Refresh();
}

void cTSUILearnedBehaviorsListCtrl::Refresh()
{
    mList.Refresh();
    const bool nothing = mList.IsListBoxEmpty();
    mList.SetShown(!nothing);
    if (!mNothingText) return;
    if (nothing) {
        cRZString text = FormatShownSimName(mNothingFormat, &mList);
        mNothingText->SetCaption(&text);
    }
    mNothingText->SetFlag(kVisibleFlag, nothing);
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSUILearnedBehaviorsListCtrlAdapters;

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::Attach(Self *self, void *, ifaces::cIGZWin *window, uint32_t id)
{
    return self->Attach(window, id);
}
void __fastcall Adapters::SetSim(Self *self, void *, cIGZUnknown *personOrNeighbor, bool refresh)
{
    self->SetSim(personOrNeighbor, refresh);
}
void __fastcall Adapters::Refresh(Self *self) { self->Refresh(); }
