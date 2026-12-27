// cTSWinProcFamilyTreeRelDialog (src/ui/cTSWinProcFamilyTreeRelDialog.h).
#include "ui/cTSWinProcFamilyTreeRelDialog.h"

#include "gz/cGZWin.h"
#include "rz/MiscHelpersA.h"
#include "ui/FamilyTreeParts.h"

#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcFamilyTreeRelDialog_Constructor=??0cTSWinProcFamilyTreeRelDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcFamilyTreeRelDialog_Destructor=??1cTSWinProcFamilyTreeRelDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyTreeRelDialog_vftable=??_7cTSWinProcFamilyTreeRelDialog@@6B@")

using namespace family_tree;

namespace {

constexpr uint32_t kHuman = 1; // cITSNeighbor::GetSpeciesMask

// A caption is a text with a place for a name.
void FillInName(ifaces::cIGZWin *window, const cRZString &name)
{
    const cRZString format(*As<cIGZString>(window->GetCaption()));
    cRZString caption;
    caption.Sprintf(format.ToChar(), name.ToChar());
    window->SetCaption(&caption);
}

} // namespace

cTSWinProcFamilyTreeRelDialog::cTSWinProcFamilyTreeRelDialog() : mRelation(kUnrelated) {}

cTSWinProcFamilyTreeRelDialog::~cTSWinProcFamilyTreeRelDialog() noexcept {}

// 0x5cff04
bool cTSWinProcFamilyTreeRelDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyDown && message->param1 == kKeyEscape) {
        ServiceCallWithHeld(mWindow, kNoRelation);
        return true;
    }
    if (message->id == WindowMessage::kFocusGained) return true;
    return cRZWinProc4::DoWinProcMessage(window, message);
}

// 0x5d2d04
bool cTSWinProcFamilyTreeRelDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    mWindow->Hide();
    mRelations.Init(mWindow, As<cGZWin>(mWindow), kUnrelated, kRelationCount, mRelation);

    const int32_t top = NameButtons();
    if (auto *const question = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromID(kQuestionText))) {
        FillInName(question, mFirstName);
    }

    const int32_t first = GetAgeBand(mFirstAge);
    const int32_t second = GetAgeBand(mSecondAge);
    // The buttons start under the first one, which every pair of Sims has.
    const int32_t start = StackButton(kUnrelated, top);
    int32_t next = start;
    if (first == second || (first < kAdult && second < kAdult)) next = StackButton(kSiblingOf, next);
    if (first == second) {
        if (first >= kAdult && mFirstSpecies == kHuman) next = StackButton(kSpouseOf, next);
    } else if (first == kAdult || second == kAdult) {
        next = StackButton(first > second ? kParentOf : kChildOf, next);
    }

    const int32_t growth = next - start;
    mWindow->SetSize(window->GetWidth(), window->GetHeight() + growth);
    MoveDown(kAcceptButton, growth);
    MoveDown(kCancelButton, growth);
    return true;
}

// Puts the second Sim's name on the buttons. The top of the first one there is, or -1.
int32_t cTSWinProcFamilyTreeRelDialog::NameButtons()
{
    int32_t top = -1;
    for (uint32_t i = 0; i < kRelationCount; ++i) {
        auto *const button = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromID(kUnrelated + i));
        if (!button) continue;
        FillInName(button, mSecondName);
        if (top == -1) top = button->GetTop();
    }
    return top;
}

// Shows a relationship's button at `top`. The top of the next one.
int32_t cTSWinProcFamilyTreeRelDialog::StackButton(uint32_t relation, int32_t top)
{
    auto *const button = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromID(relation));
    if (!button) return top;
    button->SetVisible(1);
    button->MoveTo(button->GetLeft(), top);
    return top + button->GetHeight();
}

void cTSWinProcFamilyTreeRelDialog::MoveDown(uint32_t control, int32_t distance)
{
    if (auto *const window = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromID(control))) {
        window->MoveTo(window->GetLeft(), window->GetTop() + distance);
    }
}

// 0x5d3346
bool cTSWinProcFamilyTreeRelDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

// 0x5d32ae
bool cTSWinProcFamilyTreeRelDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    const auto command = static_cast<uint32_t>(message->param1);
    if (command == kButtonClicked) return OnButtonClick(window, message);
    if (command != kButtonToggled) return false;
    const auto button = static_cast<uint32_t>(message->param2);
    if ((button & mRelations.GetBaseId()) != mRelations.GetBaseId()) return false;
    mRelations.Select(button, message->param3 != 0, false);
    return true;
}

// 0x5d3244
bool cTSWinProcFamilyTreeRelDialog::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    switch (message->param2) {
    case kAcceptButton:
        ServiceCallWithHeld(mWindow, mRelations.GetSelected());
        return true;
    case kCancelButton:
        ServiceCallWithHeld(mWindow, kNoRelation);
        return true;
    default:
        return false;
    }
}

// 0x5d1f97
void cTSWinProcFamilyTreeRelDialog::Init(const cRZString &firstName, int32_t firstAge, const cRZString &secondName,
                                         int32_t secondAge, uint32_t relation, uint32_t firstSpecies,
                                         uint32_t secondSpecies)
{
    mFirstName = static_cast<const cIGZString &>(firstName);
    mSecondName = static_cast<const cIGZString &>(secondName);
    mFirstAge = firstAge;
    mSecondAge = secondAge;
    mFirstSpecies = firstSpecies;
    mSecondSpecies = secondSpecies;
    mRelation = relation != kNoRelation ? relation : kUnrelated;
}

// ---- the hooks' adapters --------------------------------------------------------------------------------------------

using Adapters = cTSWinProcFamilyTreeRelDialogAdapters;

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
cTSWinProcFamilyTreeRelDialog *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcFamilyTreeRelDialog::~cTSWinProcFamilyTreeRelDialog(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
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
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
void __fastcall Adapters::Init(Self *self, void *, const cRZString *firstName, int32_t firstAge,
                               const cRZString *secondName, int32_t secondAge, uint32_t relation, uint32_t firstSpecies,
                               uint32_t secondSpecies)
{
    self->Self::Init(*firstName, firstAge, *secondName, secondAge, relation, firstSpecies, secondSpecies);
}
