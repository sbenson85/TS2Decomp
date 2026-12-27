// The dialog that orders a neighbourhood's seasons (src/ui/cTSWinProcSeasonSequenceUIDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcSeasonSequenceUIDialog.h"

#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"

#pragma comment(linker, "/alternatename:_cTSWinProcSeasonSequenceUIDialog_Constructor=??0cTSWinProcSeasonSequenceUIDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSeasonSequenceUIDialog_Destructor=??1cTSWinProcSeasonSequenceUIDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSeasonSequenceUIDialog_vftable=??_7cTSWinProcSeasonSequenceUIDialog@@6BcTSWinProcBaseUIDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSeasonSequenceUIDialog_face_vftable=??_7cTSWinProcSeasonSequenceUIDialog@@6BcITSWinProcSeasonSequenceUIDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSeasonSequenceUIDialog_menu_vftable=??_7cTSWinProcSeasonSequenceUIDialog@@6BcITSWinProcNeighborhoodMainMenu@@@")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kAccept = cTSWinProcBaseDialog::kCommandShown; // the accept button
constexpr uint32_t kCentered = 0x100;                             // cIGZWin::PlaceRelativeTo

constexpr uint32_t kButtonKindMask = 0xffff0000;
constexpr uint32_t kDigitBits = 4; // of a button's id: one digit for each place
constexpr uint32_t kFirstSeason = 0x1, kLastSeason = 0x8;

} // namespace

cTSWinProcSeasonSequenceUIDialog::cTSWinProcSeasonSequenceUIDialog() {}

cTSWinProcSeasonSequenceUIDialog::~cTSWinProcSeasonSequenceUIDialog() noexcept {}

bool cTSWinProcSeasonSequenceUIDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    switch (riid) {
    case cITSWinProcNeighborhoodMainMenu::kIID: *ppv = static_cast<cITSWinProcNeighborhoodMainMenu *>(this); break;
    case cITSWinProcSeasonSequenceUIDialog::kIID: *ppv = static_cast<cITSWinProcSeasonSequenceUIDialog *>(this); break;
    default: return cTSWinProcBaseUIDialog::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

bool cTSWinProcSeasonSequenceUIDialog::OnGenMessage5(Window *window, WindowMessage *message)
{
    if (!cTSWinProcBaseUIDialog::OnGenMessage5(window, message)) return false;
    const cRZAutoRefCount<Window> dialog(GetWindow());
    if (!dialog) return false;
    for (uint32_t place = 0; place < kPlaces; ++place) {
        const uint32_t bit = 1u << place, digit = place * kDigitBits;
        const cRZAutoRefCount<Window> buttons(As<Window>(dialog->GetChildWindowFromIDRecursive(kPlaceWindows + bit)));
        if (!buttons) return false;
        mPlaceButtons[place].AttachRange(buttons.Get(), kPlaceButtons + (kFirstSeason << digit),
                                         kPlaceButtons + (kLastSeason << digit), 0);
        const cRZAutoRefCount<Window> choice(As<Window>(dialog->GetChildWindowFromIDRecursive(kChoiceWindows + bit)));
        if (!choice) return false;
        mChoiceWindows[place] = choice;
    }
    return ShowStoredOrder();
}

bool cTSWinProcSeasonSequenceUIDialog::OnGenMessage6(Window *window, WindowMessage *message)
{
    for (uint32_t place = 0; place < kPlaces; ++place) {
        mPlaceButtons[place].Detach();
        mChoiceWindows[place] = nullptr;
    }
    return cTSWinProcBaseUIDialog::OnGenMessage6(window, message);
}

uint32_t cTSWinProcSeasonSequenceUIDialog::GetScriptInstance() { return kScriptInstance; }

bool cTSWinProcSeasonSequenceUIDialog::OnCommandId(uint32_t id)
{
    switch (id & kButtonKindMask) {
    case kPlaceButtons: return OnPlaceButton(id);
    case kChoiceButtons: return OnChoiceButton(id);
    default: return cTSWinProcBaseUIDialog::OnCommandId(id);
    }
}

bool cTSWinProcSeasonSequenceUIDialog::OnCommandA()
{
    const cRZAutoRefCount<cITSNeighborhoodInfo> neighborhood(CurrentNeighborhood());
    if (neighborhood) {
        for (uint32_t place = 0; place < kPlaces; ++place)
            neighborhood->SetSlotValue(mPlaceButtons[place].GetSeason(), place);
    }
    return cTSWinProcBaseUIDialog::OnCommandA();
}

bool cTSWinProcSeasonSequenceUIDialog::Init(cIGZScriptableControlSet **, uint32_t, uint32_t) { return LoadWindow(); }

void cTSWinProcSeasonSequenceUIDialog::Show(bool, bool)
{
    ShowStoredOrder();
    RunModal(kCentered);
}

Window *cTSWinProcSeasonSequenceUIDialog::GetWindow() { return static_cast<Window *>(mWindow.mObject); }

cITSNeighborhoodInfo *__cdecl cTSWinProcSeasonSequenceUIDialog::CurrentNeighborhood()
{
    const cRZAutoRefCount<cITSNeighborhood> neighborhood(TSGlobals()->GetNeighborhood());
    return neighborhood ? static_cast<cITSNeighborhoodInfo *>(neighborhood->GetOwner()) : nullptr;
}

bool cTSWinProcSeasonSequenceUIDialog::ShowStoredOrder()
{
    const cRZAutoRefCount<cITSNeighborhoodInfo> neighborhood(CurrentNeighborhood());
    if (!neighborhood) return false;
    bool isComplete = true;
    for (uint32_t place = 0; place < kPlaces; ++place) {
        if (!SetSeason(place, neighborhood->GetSlotValue(place))) isComplete = false;
        mChoiceWindows[place]->SetVisible(false);
        mPlaceButtons[place].SetOn(false);
    }
    SetChildEnabled(kAccept, true);
    return isComplete;
}

bool cTSWinProcSeasonSequenceUIDialog::SetSeason(uint32_t place, uint32_t season)
{
    return place < kPlaces && season < cTSUISeasonMultiButton::kSeasonCount && mPlaceButtons[place].SetSeason(season);
}

bool cTSWinProcSeasonSequenceUIDialog::ShowChoice(uint32_t place, bool shown)
{
    if (place >= kPlaces) return false;
    mChoiceWindows[place]->SetVisible(shown);
    return true;
}

bool cTSWinProcSeasonSequenceUIDialog::OnPlaceButton(uint32_t id)
{
    const uint32_t pressed = PlaceOfButton(id);
    if (pressed >= kPlaces) return false;
    bool isDone = true;
    for (uint32_t place = 0; place < kPlaces; ++place) {
        const bool isOpen = mPlaceButtons[pressed].IsOn();
        if (!ShowChoice(place, isOpen && place == pressed)) isDone = false;
        if (isOpen && place != pressed && !mPlaceButtons[place].SetOn(false)) isDone = false;
        SetChildEnabled(kAccept, !isOpen);
    }
    return isDone;
}

bool cTSWinProcSeasonSequenceUIDialog::OnChoiceButton(uint32_t id)
{
    const uint32_t place = PlaceOfButton(id);
    return ShowChoice(place, false) && mPlaceButtons[place].SetOn(false) &&
           mPlaceButtons[place].SetSeason(SeasonOfButton(id)) && SetChildEnabled(kAccept, true);
}

uint32_t cTSWinProcSeasonSequenceUIDialog::PlaceOfButton(uint32_t id)
{
    for (uint32_t place = 0; place < kPlaces; ++place) {
        if ((id & (0xfu << (place * kDigitBits))) != 0) return place;
    }
    return kPlaces;
}

uint32_t cTSWinProcSeasonSequenceUIDialog::SeasonOfButton(uint32_t id)
{
    for (uint32_t season = 0; season < cTSUISeasonMultiButton::kSeasonCount; ++season) {
        if ((id & (0x1111u << season)) != 0) return season;
    }
    return cTSUISeasonMultiButton::kNoSeason;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSeasonSequenceUIDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
bool __fastcall Adapters::OnCommandId(Self *self, void *, uint32_t id) { return self->Self::OnCommandId(id); }
bool __fastcall Adapters::OnCommandA(Self *self) { return self->Self::OnCommandA(); }
bool __fastcall Adapters::Init(Menu *face, void *, cIGZScriptableControlSet **controls, uint32_t kind, uint32_t category)
{
    return static_cast<Self *>(face)->Self::Init(controls, kind, category);
}
void __fastcall Adapters::Show(Menu *face, void *, bool modal, bool openLearn)
{
    static_cast<Self *>(face)->Self::Show(modal, openLearn);
}
