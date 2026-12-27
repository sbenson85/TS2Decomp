// cTSUIMultiButton and cTSUISeasonMultiButton (src/ui/cTSUIMultiButton.h).
#include "ui/cTSUIMultiButton.h"

#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"

#pragma comment(linker, "/alternatename:_cTSUIMultiButton_Constructor=??0cTSUIMultiButton@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIMultiButton_Destructor=??1cTSUIMultiButton@@UAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUISeasonMultiButton_Constructor=??0cTSUISeasonMultiButton@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUIMultiButton_vftable=??_7cTSUIMultiButton@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUISeasonMultiButton_vftable=??_7cTSUISeasonMultiButton@@6B@")

namespace {

uint32_t IdOf(const cRZAutoRefCount<cIGZWinBtn> &button) { return button->GetWindow()->GetID(); }

} // namespace

cTSUIMultiButton::cTSUIMultiButton() {}

cTSUIMultiButton::~cTSUIMultiButton() noexcept {}

int32_t cTSUIMultiButton::Attach(ifaces::cIGZWin *window, uint32_t firstId, uint32_t lastId, uint32_t shownId)
{
    if (!window) return -1;
    for (uint32_t id = firstId; id <= lastId; ++id) {
        cRZAutoRefCount<cIGZWinBtn> button;
        if (window->GetChildInterface(id, cIGZWinBtn::kIID, button.AsPPVoid())) mButtons.push_back(button);
    }
    if (!mButtons.empty()) Show(shownId != 0 ? shownId : IdOf(mButtons.front()));
    return static_cast<int32_t>(mButtons.size());
}

bool cTSUIMultiButton::GetButtonId(uint32_t index, uint32_t *id)
{
    if (index >= mButtons.size()) return false;
    *id = IdOf(mButtons[index]);
    return true;
}

int8_t cTSUIMultiButton::IndexOfButton(uint32_t id)
{
    for (size_t i = 0; i < mButtons.size(); ++i) {
        if (IdOf(mButtons[i]) == id) return static_cast<int8_t>(i);
    }
    return -1;
}

bool cTSUIMultiButton::GetOnButtonId(uint32_t *id)
{
    for (const auto &button : mButtons) {
        if (!button->IsOn()) continue;
        *id = IdOf(button);
        return true;
    }
    return false;
}

bool cTSUIMultiButton::GetShownButtonId(uint32_t *id)
{
    for (const auto &button : mButtons) {
        if (!button->GetWindow()->IsVisible()) continue;
        *id = IdOf(button);
        return true;
    }
    return false;
}

bool cTSUIMultiButton::IsOn()
{
    uint32_t id;
    return GetOnButtonId(&id);
}

bool cTSUIMultiButton::SetOn(bool on)
{
    uint32_t shownId = 0;
    if (!GetShownButtonId(&shownId)) return false;
    for (const auto &button : mButtons) {
        if (IdOf(button) == shownId && on) button->SetOn();
        else button->SetOff();
    }
    return true;
}

bool cTSUIMultiButton::Show(uint32_t id)
{
    for (const auto &button : mButtons) button->GetWindow()->SetVisible(IdOf(button) == id);
    if (IsOn()) SetOn(true);
    return true;
}

cTSUISeasonMultiButton::cTSUISeasonMultiButton() {}

int32_t cTSUISeasonMultiButton::Attach(ifaces::cIGZWin *window)
{
    return cTSUIMultiButton::Attach(window, kFirstButton, kFirstButton + kSeasonCount - 1, 0);
}

int32_t cTSUISeasonMultiButton::AttachRange(ifaces::cIGZWin *window, uint32_t firstId, uint32_t lastId, uint32_t)
{
    return cTSUIMultiButton::Attach(window, firstId, lastId, 0);
}

uint32_t cTSUISeasonMultiButton::GetSeason()
{
    uint32_t id = 0;
    if (!GetShownButtonId(&id)) return kNoSeason;
    const int8_t season = IndexOfButton(id);
    return season >= 0 && season < static_cast<int8_t>(kSeasonCount) ? static_cast<uint32_t>(season) : kNoSeason;
}

bool cTSUISeasonMultiButton::SetSeason(uint32_t season)
{
    uint32_t id = 0;
    return season < kSeasonCount && GetButtonId(season, &id) && Show(id);
}

cTSUIMultiButton *__fastcall cTSUIMultiButtonAdapters::DeletingDestructor(cTSUIMultiButton *self, void *, uint32_t flags)
{
    self->cTSUIMultiButton::~cTSUIMultiButton();
    if (flags & 1) ::operator delete(self, sizeof(cTSUIMultiButton));
    return self;
}
