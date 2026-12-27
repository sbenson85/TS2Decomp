// A pet's personality traits in a window (src/ui/cTSUITraitsCtrl.h). Built /O1 as the game's.
#include "ui/cTSUITraitsCtrl.h"

#include "gz/cGZWin.h"   // SetChildFlagNotify
#include "ifaces/cIGZWin.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSPerson.h"

#pragma comment(linker, "/alternatename:_cTSUITraitsCtrl_Constructor=??0cTSUITraitsCtrl@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUITraitsCtrl_Destructor=??1cTSUITraitsCtrl@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUITraitsCtrl_vftable=??_7cTSUITraitsCtrl@@6B@")

namespace {

constexpr uint32_t kWindowIid = 0x22ba0121; // cIGZWin

void ShowMark(ifaces::cIGZWin *trait, cTSUITraitsCtrl::Mark mark, bool shown)
{
    SetChildFlagNotify(trait, mark, shown, false);
}

} // namespace

cTSUITraitsCtrl::cTSUITraitsCtrl() {}

cTSUITraitsCtrl::~cTSUITraitsCtrl() {}

int32_t cTSUITraitsCtrl::Attach(ifaces::cIGZWin *window, uint32_t firstId)
{
    if (window == nullptr) return -1;
    int32_t found = 0;
    for (auto &trait : mTraits) {
        const auto id = firstId + static_cast<uint32_t>(&trait - mTraits);
        if (window->GetChildInterfaceRecursive(id, kWindowIid, trait.AsPPVoid())) ++found;
    }
    Clear();
    return found;
}

void cTSUITraitsCtrl::Clear()
{
    for (const auto &trait : mTraits) {
        if (!trait) continue;
        ShowMark(trait.Get(), kFirstWay, false);
        ShowMark(trait.Get(), kOtherWay, false);
        ShowMark(trait.Get(), kNeither, false);
    }
}

void cTSUITraitsCtrl::ShowNeighbor(cITSNeighbor *neighbor)
{
    if (neighbor == nullptr || !neighbor->IsPet()) {
        Clear();
        return;
    }
    uint32_t traits = neighbor->GetAttribute(kTraitsAttribute);
    for (const auto &trait : mTraits) {
        if (trait) {
            ShowMark(trait.Get(), kFirstWay, (traits & 1) != 0);
            ShowMark(trait.Get(), kOtherWay, (traits & 2) != 0);
            ShowMark(trait.Get(), kNeither, (traits & 3) == 0);
        }
        traits >>= 2;
    }
}

void cTSUITraitsCtrl::ShowPerson(cITSPerson *person)
{
    if (person == nullptr || !person->IsPet()) {
        Clear();
        return;
    }
    uint32_t traits = person->GetPersonData(kTraitsAttribute, 1);
    for (const auto &trait : mTraits) {
        if (trait) {
            ShowMark(trait.Get(), kFirstWay, (traits & 1) != 0);
            ShowMark(trait.Get(), kOtherWay, (traits & 2) != 0);
            ShowMark(trait.Get(), kNeither, (traits & 3) == 0);
        }
        traits >>= 2;
    }
}

void cTSUITraitsCtrl::Detach()
{
    for (auto &trait : mTraits) trait = nullptr;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSUITraitsCtrlAdapters;

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(Self));
    return self;
}
int32_t __fastcall Adapters::Attach(Self *self, void *, ifaces::cIGZWin *window, uint32_t firstId)
{
    return self->Attach(window, firstId);
}
void __fastcall Adapters::Clear(Self *self) { self->Clear(); }
void __fastcall Adapters::ShowNeighbor(Self *self, void *, cITSNeighbor *neighbor) { self->ShowNeighbor(neighbor); }
