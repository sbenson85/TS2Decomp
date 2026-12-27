// cTSWinProcSeasonProgressionCtrl (src/ui/cTSWinProcSeasonProgressionCtrl.h).
#include "ui/cTSWinProcSeasonProgressionCtrl.h"

#include "gz/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSString.h"
#include "ts/cTSWeatherInfo.h"
#include "ui/cIGZWinBitmap.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcSeasonProgressionCtrl_Constructor=??0cTSWinProcSeasonProgressionCtrl@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSeasonProgressionCtrl_Destructor=??1cTSWinProcSeasonProgressionCtrl@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSeasonProgressionCtrl_vftable=??_7cTSWinProcSeasonProgressionCtrl@@6B@")

namespace {

using Ctrl = cTSWinProcSeasonProgressionCtrl;

// The entries of the text table a season's tooltip comes from.
constexpr uint16_t kTextTable = 0x1f4;
constexpr uint32_t kTextGroup = 0x7fa7dc7c;
struct SeasonTexts {
    uint16_t mDaysLeft; // a format, for the number of days
    uint16_t mLastDay;
    uint16_t mEndless;
};
constexpr SeasonTexts kSeasonTexts[cTSUISeasonMultiButton::kSeasonCount] = {
    {0x11, 0x16, 0x1a},
    {0x12, 0x17, 0x1b},
    {0x0f, 0x14, 0x18},
    {0x10, 0x15, 0x19},
};

// The season lengths are the constants of an object: which one is the neighbourhood's setting for the quadrant.
constexpr uint32_t kSeasonLengthsObject = 0x322e8b61;
constexpr uint32_t kSeasonLengthsBcon = 0x1016;

// The four pictures of the progress image, side by side.
constexpr int32_t kPercentPerPicture = 25;
constexpr int32_t kPictureCount = 4;

bool AreValidDays(uint32_t quadrant, int32_t daysLeft, int32_t daysAdded)
{
    return quadrant < Ctrl::kQuadrantCount && daysLeft >= 0 && (daysAdded >= 0 || daysAdded == Ctrl::kEndlessSeason);
}

cRZString ReadText(uint16_t entry)
{
    cTSString text;
    text.Construct(kTextTable, entry, kTextGroup, cTSString::kStringTableType);
    return text.mString;
}

cRZString TooltipText(uint32_t season, int32_t daysLeft, int32_t daysAdded)
{
    if (season >= cTSUISeasonMultiButton::kSeasonCount) return cRZString();
    const SeasonTexts &texts = kSeasonTexts[season];
    if (daysAdded == Ctrl::kEndlessSeason) return ReadText(texts.mEndless);
    const uint32_t days = static_cast<uint32_t>(daysLeft + daysAdded);
    if (days <= 1) return ReadText(texts.mLastDay);
    const cRZString format = ReadText(texts.mDaysLeft);
    cRZString text;
    if (!format.IsEmpty()) text.Sprintf(format.ToChar(), days);
    return text;
}

// The days the season in `quadrant` lasts; false when the neighbourhood or the object does not say.
bool GetSeasonLength(uint32_t quadrant, int16_t *days)
{
    int32_t setting = 1;
    return GetNeighborhoodInfoSlotValue(quadrant, &setting) &&
           LookupObjectBconValue(kSeasonLengthsObject, kSeasonLengthsBcon, setting, days);
}

} // namespace

// ---- construction and the window -------------------------------------------------------------------------------------

cTSWinProcSeasonProgressionCtrl::cTSWinProcSeasonProgressionCtrl() {}

cTSWinProcSeasonProgressionCtrl::~cTSWinProcSeasonProgressionCtrl() noexcept {}

int32_t cTSWinProcSeasonProgressionCtrl::Attach(ifaces::cIGZWin *window)
{
    return window && window->SetForwardObject(this) ? 0 : -1;
}

bool cTSWinProcSeasonProgressionCtrl::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    if (!window) return false;
    mWindow = window;
    for (uint32_t i = 0; i < kQuadrantCount; ++i) {
        mSeasonButtons[i].Attach(static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromID(kSeasonButtons + i)));
        mWindow->GetChildInterfaceRecursive(kTooltipButtons + i, cIGZWinBtn::kIID, mTooltipButtons[i].AsPPVoid());
    }
    return true;
}

bool cTSWinProcSeasonProgressionCtrl::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    for (uint32_t i = 0; i < kQuadrantCount; ++i) {
        mSeasonButtons[i].Detach();
        mTooltipButtons[i] = nullptr;
    }
    mWindow = nullptr;
    return true;
}

bool cTSWinProcSeasonProgressionCtrl::OnCommand(ifaces::cIGZWin *, WindowMessage *) { return false; }

// ---- what it shows ---------------------------------------------------------------------------------------------------

bool cTSWinProcSeasonProgressionCtrl::Refresh()
{
    const cRZAutoRefCount<cITSGlobals> globals(TSGlobals());
    if (!globals) return false;
    const cRZAutoRefCount<cITSWeatherInfo> weather(static_cast<cITSWeatherInfo *>(globals->GetWeatherInfo()));
    if (!weather) return false;
    const cRZAutoRefCount<cITSNeighborhood> neighborhood(globals->GetNeighborhood());
    if (!neighborhood) return false;
    const cRZAutoRefCount<cITSNeighborhoodInfo> info(static_cast<cITSNeighborhoodInfo *>(neighborhood->GetOwner()));
    if (!info) return false;

    const uint32_t quadrant = weather->GetSeasonQuadrant();
    SetQuadrant(quadrant);
    SetDaysLeft(quadrant, weather->GetSeasonDaysStandard(), weather->GetSeasonDaysAdditional());
    for (uint32_t i = 0; i < kQuadrantCount; ++i) SetSeason(i, info->GetSlotValue(i));
    UpdateTooltips(quadrant, weather->GetSeasonDaysStandard(), weather->GetSeasonDaysAdditional());
    return true;
}

bool cTSWinProcSeasonProgressionCtrl::SetQuadrant(uint32_t quadrant)
{
    if (quadrant >= kQuadrantCount) return false;
    for (uint32_t i = 0; i < kQuadrantCount; ++i) mSeasonButtons[i].SetOn(i == quadrant);
    return true;
}

bool cTSWinProcSeasonProgressionCtrl::SetSeason(uint32_t quadrant, uint32_t season)
{
    if (quadrant >= kQuadrantCount || season >= cTSUISeasonMultiButton::kSeasonCount) return false;
    if (mSeasonButtons[quadrant].GetSeason() != season) mSeasonButtons[quadrant].SetSeason(season);
    return true;
}

bool cTSWinProcSeasonProgressionCtrl::SetDaysLeft(uint32_t quadrant, int32_t daysLeft, int32_t daysAdded)
{
    if (!AreValidDays(quadrant, daysLeft, daysAdded)) return false;
    if (daysAdded == kEndlessSeason) return SetProgress(quadrant, 0);
    int16_t length = 0;
    if (!GetSeasonLength(quadrant, &length)) return false;
    const int32_t elapsed = length - daysLeft;
    const int32_t whole = length + daysAdded;
    if (elapsed < 0 || whole < 1 || elapsed > whole) return false;
    const float part = static_cast<float>(elapsed) / static_cast<float>(whole);
    return SetProgress(quadrant, static_cast<uint8_t>(static_cast<int32_t>(part * 100.0f)));
}

bool cTSWinProcSeasonProgressionCtrl::SetProgress(uint32_t quadrant, uint8_t percent)
{
    if (quadrant >= kQuadrantCount || percent > 100) return false;
    mQuadrant = quadrant;
    mPercent = percent;
    return UpdateProgressImages();
}

bool cTSWinProcSeasonProgressionCtrl::UpdateProgressImages()
{
    bool hasAll = true;
    for (uint32_t i = 0; i < kQuadrantCount; ++i) {
        const int8_t percent = i == mQuadrant ? static_cast<int8_t>(mPercent) : kNoProgress;
        if (!UpdateProgressImage(i, percent)) hasAll = false;
    }
    return hasAll;
}

bool cTSWinProcSeasonProgressionCtrl::UpdateProgressImage(uint32_t quadrant, int8_t percent)
{
    if (percent > 100 || (percent < 0 && percent != kNoProgress)) return false;
    cRZAutoRefCount<cIGZWinBitmap> image;
    mWindow->GetChildInterfaceRecursive(kProgressImages + quadrant, cIGZWinBitmap::kIID, image.AsPPVoid());
    if (!image) return false;
    if (percent == kNoProgress) {
        static_cast<cIGZWin *>(image->GetWindow())->SetVisible(0);
        return true;
    }

    const int32_t picture = std::min(percent / kPercentPerPicture, kPictureCount - 1);
    int32_t rect[4]; // left, top, right, bottom
    image->GetImageRect(rect);
    const int32_t width = rect[2] - rect[0];
    rect[0] = width * picture;
    rect[2] = rect[0] + width;
    rect[3] -= rect[1];
    rect[1] = 0;
    image->SetImageRect(rect);
    static_cast<cIGZWin *>(image->GetWindow())->SetNeedsRedraw();
    static_cast<cIGZWin *>(image->GetWindow())->SetVisible(1);
    return true;
}

void cTSWinProcSeasonProgressionCtrl::UpdateTooltips(uint32_t quadrant, int32_t daysLeft, int32_t daysAdded)
{
    if (!AreValidDays(quadrant, daysLeft, daysAdded)) return;
    for (uint32_t i = 0; i < kQuadrantCount; ++i) {
        cIGZWinBtn *const button = mTooltipButtons[i].Get();
        if (i != quadrant) {
            button->GetWindow()->SetVisible(0);
            continue;
        }
        const cRZString text = TooltipText(mSeasonButtons[i].GetSeason(), daysLeft, daysAdded);
        button->GetWindow()->SetVisible(1);
        button->SetTooltip(&text);
    }
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSeasonProgressionCtrlAdapters;
cTSWinProcSeasonProgressionCtrl *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcSeasonProgressionCtrl::~cTSWinProcSeasonProgressionCtrl();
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
