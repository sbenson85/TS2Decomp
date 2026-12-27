// cTSWinProcRadioGroup (src/ui/cTSWinProcRadioGroup.h). Built /O1 as the game's.
#include "ui/cTSWinProcRadioGroup.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIWinHandler.h" // kButtonClicked

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRadioGroup_vftable=??_7cTSWinProcRadioGroup@@6B@")

extern "C" const OwnedVTable ts2_cTSWinProcRadioGroup_vftable;
const void *cTSWinProcRadioGroup::OwnVTable() { return &ts2_cTSWinProcRadioGroup_vftable; }

namespace {

uint32_t IdOf(cIGZWinBtn *button) { return button->GetWindow()->GetID(); }

} // namespace

cTSWinProcRadioGroup::cTSWinProcRadioGroup() {}

cTSWinProcRadioGroup::~cTSWinProcRadioGroup() noexcept {}

int32_t cTSWinProcRadioGroup::Attach(cIGZUnknown *window, uint32_t firstId, uint32_t lastId, uint32_t selectedId)
{
    if (!window || !static_cast<cIGZWinGen *>(window)->SetWinProc(this)) return -1;
    for (uint32_t id = firstId; id <= lastId; ++id) {
        cRZAutoRefCount<cIGZWinBtn> button;
        if (mWindow->GetChildInterface(id, cIGZWinBtn::kIID, button.AsPPVoid())) mButtons.push_back(button);
    }
    if (!mButtons.empty() && (selectedId == 0 || !Select(selectedId))) Select(IdOf(mButtons.front().Get()));
    return static_cast<int32_t>(mButtons.size());
}

bool cTSWinProcRadioGroup::Select(uint32_t id)
{
    const int32_t index = IndexOf(id);
    if (index == -1) return false;
    for (size_t i = 0; i < mButtons.size(); ++i) mButtons[i]->SetOnState(i == static_cast<size_t>(index));
    return true;
}

uint32_t cTSWinProcRadioGroup::GetSelected() const
{
    for (const auto &button : mButtons) {
        if (button->IsOn()) return IdOf(button.Get());
    }
    return 0;
}

int32_t cTSWinProcRadioGroup::IndexOf(uint32_t id) const
{
    if (mButtons.empty()) return -1;
    const uint32_t firstId = IdOf(mButtons.front().Get());
    if (id < firstId) return -1;
    // Where the button is when the window has all of them.
    // DEVIATION(ub-fix): 0x7cec68 looks there without asking whether there are that many.
    const uint32_t expected = id - firstId;
    if (expected < mButtons.size() && IdOf(mButtons[expected].Get()) == id) return static_cast<int32_t>(expected);
    for (size_t i = 0; i < mButtons.size(); ++i) {
        const uint32_t buttonId = IdOf(mButtons[i].Get());
        if (buttonId == id) return static_cast<int32_t>(i);
        if (buttonId > id) break;
    }
    return -1;
}

bool cTSWinProcRadioGroup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    if (!window) return false;
    mWindow = As<cIGZWin>(window);
    return true;
}

bool cTSWinProcRadioGroup::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mButtons.clear();
    mWindow = nullptr;
    return true;
}

bool cTSWinProcRadioGroup::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window || message->param1 != cTSUIWinHandler::kButtonClicked) return false;
    OnButton(static_cast<uint32_t>(message->param2));
    return true;
}

void cTSWinProcRadioGroup::OnButton(uint32_t id)
{
    const int32_t index = IndexOf(id);
    if (index == -1) return;
    cIGZWinBtn *const clicked = mButtons[static_cast<size_t>(index)].Get();
    if (!clicked->IsOn()) { // the one that was on: it stays so
        clicked->SetOn();
        return;
    }
    for (const auto &button : mButtons) {
        if (button.Get() != clicked) button->SetOff();
    }
    PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), kChoiceChanged, id, 0, 0);
}
