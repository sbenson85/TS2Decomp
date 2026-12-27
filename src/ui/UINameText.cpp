// The names the UI puts together from the game's text (src/ui/UINameText.h).
#include "ui/UINameText.h"

#include "app/AppInit.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSStringSet.h"
#include "ui/VacationDialogParts.h"

namespace {

constexpr uint32_t kPersistSystemService = 0x056b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924;

// The string table of the days: their letters from entry 1 on, their names from entry 8 on, and the names beside a time from
// entry 0x10 on, the last day of the count (7) first.
constexpr uint32_t kStringSetType = 0x53545223;
constexpr uint32_t kUITextGroup = 0x7f96c284;
constexpr uint32_t kDayNameInstance = 0x8a;
constexpr uint32_t kFirstDayLetterEntry = 1;
constexpr uint32_t kFirstDayNameEntry = 8;
constexpr uint32_t kFirstDayShortNameEntry = 0x10;
constexpr uint8_t kDaysInWeek = 7;
constexpr int32_t kCurrentLanguage = -1;

constexpr uint16_t kMajorTable = 200;
constexpr uint16_t kMajorNameEntry = 0x16;

// The text of `day` in the seven that start at `firstEntry`; false when the table is not there.
bool GetDayText(uint8_t day, uint32_t firstEntry, cIGZString *out)
{
    auto *const persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistSystemService, kPersistSystemIid>();
    const uint32_t key[4] = {kStringSetType, kUITextGroup, kDayNameInstance, 0};
    const uint32_t entry = day >= 1 && day <= kDaysInWeek ? firstEntry + day % kDaysInWeek : 0;
    cRZAutoRefCount<cITSStringSet> texts;
    if ((persist->GetResource(key, cITSStringSet::kIid, texts.AsPPVoid(), 0, 0) & 0xff) == 0) return false;
    out->Copy(*texts->GetString(entry, kCurrentLanguage));
    return true;
}

} // namespace

namespace ui_text {

const cRZString *__cdecl JoinFullName(const cRZString *first, const cRZString *last)
{
    static cRZString joined;
    cIGZLanguageManager *const languages = appinit::LanguageManager();
    cIGZLanguageUtility *const language = languages ? languages->GetLanguageUtility(0) : nullptr;
    if (language) {
        language->FormatFullName(first, last, &joined);
    } else if (!first->IsEmpty() && !last->IsEmpty()) {
        joined.mString = first->mString + " " + last->mString;
    } else {
        joined.mString = last->IsEmpty() ? first->mString : last->mString;
    }
    return &joined;
}

bool __cdecl GetWeekdayName(uint8_t day, cIGZString *out)
{
    return GetDayText(day, kFirstDayNameEntry, out);
}

bool __cdecl GetWeekdayShortName(uint8_t day, cIGZString *out)
{
    return GetDayText(day, kFirstDayShortNameEntry, out);
}

bool __cdecl GetWeekdayLetter(uint8_t day, cIGZString *out)
{
    return GetDayText(day, kFirstDayLetterEntry, out);
}

const cRZString *__cdecl FormatMajorName(const cIGZString *name)
{
    static cRZString formatted;
    static const cRZString format(vacation_ui::TableText(kMajorTable, kMajorNameEntry, kUITextGroup).ToChar());
    formatted.Sprintf(format.ToChar(), name->ToChar());
    return &formatted;
}

} // namespace ui_text
