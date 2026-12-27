// cTSUIDaysOfWeekCtrl (src/ui/cTSUIDaysOfWeekCtrl.h). Built /O1 as the game's.
#include "ui/cTSUIDaysOfWeekCtrl.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZString.h"
#include "ui/UINameText.h"

#include <algorithm>
#include <iterator>

#pragma comment(linker, "/alternatename:_cTSUIDaysOfWeekCtrl_Constructor=??0cTSUIDaysOfWeekCtrl@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIDaysOfWeekCtrl_Destructor=??1cTSUIDaysOfWeekCtrl@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUIDaysOfWeekCtrl_vftable=??_7cTSUIDaysOfWeekCtrl@@6B@")

namespace {

bool WeekStartsOnSunday()
{
    constexpr uint32_t kUSEnglish = 1, kUKEnglish = 2, kThai = 0x13;
    constexpr uint32_t kSundayFirst[] = {kUSEnglish, kUKEnglish, kThai};
    cIGZLanguageManager *const languages = appinit::LanguageManager();
    if (!languages) return false;
    return std::find(std::begin(kSundayFirst), std::end(kSundayFirst), languages->GetLanguage()) != std::end(kSundayFirst);
}

} // namespace

cTSUIDaysOfWeekCtrl::cTSUIDaysOfWeekCtrl() {}

cTSUIDaysOfWeekCtrl::~cTSUIDaysOfWeekCtrl() {}

int32_t cTSUIDaysOfWeekCtrl::Attach(cIGZWin *window, uint32_t buttonsId, uint32_t markId)
{
    if (!window) return -1;
    mTodayMark = As<cIGZWin>(window->GetChildWindowFromID(markId));
    mStartsOnSunday = WeekStartsOnSunday();
    mWidth = 0;
    int32_t count = 0;
    for (int32_t place = 0; place < kDaysInWeek; ++place) {
        cRZAutoRefCount<cIGZWinBtn> &button = mButtons[place];
        if (!window->GetChildInterface(buttonsId + 1 + place, cIGZWinBtn::kIID, button.AsPPVoid())) continue;
        ++count;
        // The day to name, 1 for Monday.
        const int32_t day = !mStartsOnSunday ? place + 1 : place == 0 ? kDaysInWeek : place;
        cRZString text;
        ui_text::GetWeekdayLetter(static_cast<uint8_t>(day), &text);
        button->SetCaption(&text);
        ui_text::GetWeekdayName(static_cast<uint8_t>(day), &text);
        button->SetTooltip(&text);
        button->SizeToFit();
        button->GetWindow()->MoveTo(mWidth, 0);
        mWidth += button->GetWindow()->GetWidth();
    }
    if (mWidth != 0) window->SetWidth(mWidth);
    return count;
}

void cTSUIDaysOfWeekCtrl::SetDays(uint32_t workDays, int16_t today)
{
    constexpr int32_t kSunday = kDaysInWeek - 1;
    for (int32_t place = 0; place < kDaysInWeek; ++place) {
        const int32_t day = !mStartsOnSunday ? place : place == 0 ? kSunday : place - 1;
        if (mButtons[place]) mButtons[place]->GetWindow()->SetFlag(cGZWin::kFlagEnabled, (workDays >> day) & 1);
    }

    if (!mTodayMark) return;
    // ORIGINAL-BUG: for a week that starts on Sunday the button that is tested is not the one the mark goes over.
    if (today < 0 || today > kSunday || !mButtons[today]) {
        mTodayMark->Hide();
        return;
    }
    mTodayMark->SetVisible(1);
    const int32_t place = !mStartsOnSunday ? today : today == kSunday ? 0 : today + 1;
    cIGZWin *const button = mButtons[place]->GetWindow();
    const int32_t left = button->GetLeft() + (button->GetWidth() - mTodayMark->GetWidth()) / 2;
    mTodayMark->MoveTo(left, mTodayMark->GetTop());
}
