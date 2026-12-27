#define _CRT_SECURE_NO_WARNINGS
#include "app/ReportText.h"

#include "game/import_slots.h"

#define NOMINMAX
#include <windows.h>

#include <cstring>
#include <new>
#include <time.h>

namespace appbase {
namespace {

constexpr uint8_t kDaysInMonth[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; // table at 0xda30ac

// Calendar arithmetic. Years are counted from March, so that the leap day ends one.
constexpr uint32_t kDaysPer400Years = 146097;
constexpr uint32_t kDaysPer4Years = 1461;
constexpr uint32_t kDaysPer5Months = 153; // March to July, and again August to December
constexpr uint32_t kJulianDayBeforeMarchYear0 = 1721119;

constexpr uint32_t kSecondsPerMinute = 60;
constexpr uint32_t kMinutesPerHour = 60;
constexpr uint32_t kHoursPerDay = 24;
constexpr uint32_t kSecondsPerHour = kMinutesPerHour * kSecondsPerMinute;
constexpr uint32_t kSecondsPerDay = kHoursPerDay * kSecondsPerHour;

// Format strings of cRZDate::Format (rdata at 0xda3128, 0xda3134, 0xda3140, 0xda314c, 0xda3158).
const char kFormatSlash[] = "%u/%u/%4u";
const char kFormatDash[] = "%u-%u-%4u";
const char kFormatDot[] = "%u.%u.%4u";
const char kFormatYearDot[] = "%4u.%u.%u";
const char kFormatYearSlash[] = "%4u/%u/%u";

// The C runtime's time zone variables the game's code reads through two tiny accessors
// (0x82f83e: seconds west of UTC; 0x82f832: the daylight flag).
int32_t TimeZone()
{
    return static_cast<int32_t>(*__timezone());
}

int32_t DaylightFlag()
{
    return *__daylight();
}

} // namespace

// ---- cRZDate ----

uint32_t __cdecl cRZDate::IsLeapYear(uint32_t year)
{
    if ((year & 3) == 0 && year % 100 != 0) return 1;
    return year % 400 == 0 ? 1 : 0;
}

uint32_t __cdecl cRZDate::IsValid(uint32_t month, uint32_t day, uint32_t year)
{
    if (day == 0 || month == 0 || month - 1 > 11) return 0;
    uint32_t length = kDaysInMonth[month - 1];
    if (IsLeapYear(year) && month == 2) ++length;
    return length >= day ? 1 : 0;
}

uint32_t __cdecl cRZDate::ToJulianDay(uint32_t month, uint32_t day, uint32_t year)
{
    uint32_t result = IsValid(month, day, year);
    if (!result) return result;
    uint32_t y = month <= 2 ? year - 1 : year;
    uint32_t century = y / 100;
    uint32_t inCentury = y - century * 100;
    uint32_t monthsSinceMarch = month > 2 ? month - 3 : month + 9;
    uint32_t daysBeforeMonth = (monthsSinceMarch * kDaysPer5Months + 2) / 5;
    return daysBeforeMonth + kJulianDayBeforeMarchYear0 + ((inCentury * kDaysPer4Years) >> 2) + day
           + ((century * kDaysPer400Years) >> 2);
}

cRZDate::cRZDate(const cRZDate &other)
    : julianDay(other.julianDay)
{
}

cRZDate::cRZDate(uint32_t days, uint32_t year)
{
    Set(days, year);
}

cRZDate::cRZDate(uint32_t month, uint32_t day, uint32_t year)
    : julianDay(ToJulianDay(month, day, year))
{
}

cRZDate::cRZDate()
    : julianDay(0) // ORIGINAL-BUG: 0x1b96f1, see the header
{
}

void cRZDate::UnidentifiedSlot0(uint32_t, uint32_t) {}

void cRZDate::UnidentifiedSlot1(uint32_t, uint32_t) {}

void cRZDate::Set(uint32_t days, uint32_t year)
{
    uint32_t base = year == 0 ? kEpochDay : ToJulianDay(12, 31, year - 1);
    julianDay = days + base;
}

void cRZDate::Decompose(uint32_t *month, uint32_t *day, uint32_t *year) const
{
    // All unsigned, in quarter days for the centuries and years and in fifths of a day for the months.
    const uint32_t quarterDays = (julianDay - kJulianDayBeforeMarchYear0) * 4 - 1;
    const uint32_t century = quarterDays / kDaysPer400Years;
    const uint32_t quarterDaysInCentury = (quarterDays - century * kDaysPer400Years) | 3;
    const uint32_t yearInCentury = quarterDaysInCentury / kDaysPer4Years;
    const uint32_t dayOfYear = (quarterDaysInCentury - yearInCentury * kDaysPer4Years + 4) / 4; // 1 is 1 March
    const uint32_t fifths = dayOfYear * 5 - 3;
    uint32_t m = fifths / kDaysPer5Months; // 0 is March
    *day = (fifths - m * kDaysPer5Months + 5) / 5;
    uint32_t y = century * 100 + yearInCentury;
    if (m < 10) {
        m += 3;
    } else {
        m -= 9;
        ++y;
    }
    *month = m;
    *year = y;
}

uint32_t cRZDate::GetMonth() const
{
    uint32_t month, day, year;
    Decompose(&month, &day, &year);
    return month;
}

uint32_t cRZDate::GetDay() const
{
    uint32_t month, day, year;
    Decompose(&month, &day, &year);
    return day;
}

uint32_t cRZDate::GetYear() const
{
    uint32_t month, day, year;
    Decompose(&month, &day, &year);
    return year;
}

uint32_t cRZDate::GetWeekday() const
{
    return ((julianDay + 1) % 7 + 6) % 7 + 1;
}

cRZDate cRZDate::GetPreviousWeekday(uint32_t weekday) const
{
    uint32_t target = weekday - 1;
    uint32_t current = GetWeekday() - 1;
    uint32_t back = current - target;
    if (!(target <= current)) back += 7;
    cRZDate result(*this);
    result.julianDay = julianDay - back;
    return result;
}

void cRZDate::Format(cIGZString *out, int32_t format) const
{
    uint32_t selector = format ? static_cast<uint32_t>(format) : 1;
    uint32_t month, day, year;
    Decompose(&month, &day, &year);
    switch (selector) {
    case 1:
    case 0xffffffffu:
        out->Sprintf(kFormatSlash, month, day, year);
        break;
    case 3:
    case 4:
    case 10:
    case 11:
        out->Sprintf(kFormatDot, day, month, year);
        break;
    case 7:
    case 8:
    case 14:
        out->Sprintf(kFormatDash, day, month, year);
        break;
    case 9:
        out->Sprintf(kFormatYearDot, year, month, day);
        break;
    case 15:
        out->Sprintf(kFormatYearSlash, year, month, day);
        break;
    default:
        out->Sprintf(kFormatSlash, day, month, year);
        break;
    }
}

// ---- cRZTime ----

cRZTime __cdecl cRZTime::FromDate(const cRZDate &date, uint32_t hours)
{
    return cRZTime(((date.julianDay - cRZDate::kEpochDay) * kHoursPerDay + hours) * kSecondsPerHour + static_cast<uint32_t>(TimeZone()));
}

cRZTime __cdecl cRZTime::DaylightStart(uint32_t year)
{
    if (year == 1974) return FromDate(cRZDate(1, 6, 1974), 2);
    if (year == 1975) return FromDate(cRZDate(2, 23, 1975), 2);
    return FromDate(cRZDate(4, 8, year).GetPreviousWeekday(7), 2);
}

cRZTime __cdecl cRZTime::DaylightEnd(uint32_t year)
{
    return FromDate(cRZDate(10, 31, year).GetPreviousWeekday(7), 1);
}

cRZTime::cRZTime(const cRZDate &date, uint32_t hour, uint32_t minute, uint32_t second)
{
    if (date.julianDay == 0) {
        seconds = 0;
        return;
    }
    uint32_t value = (((date.julianDay - cRZDate::kEpochDay) * kHoursPerDay + hour) * kMinutesPerHour + minute) * kSecondsPerMinute
                     + second - kSecondsPerHour;
    seconds = value;
    if (value != 0) seconds += static_cast<uint32_t>(TimeZone());
    uint32_t first = IsDaylightSaving();
    seconds += kSecondsPerHour;
    if (first) {
        if (IsDaylightSaving()) seconds -= kSecondsPerHour;
    } else {
        if (IsDaylightSaving()) seconds = 0;
    }
}

cRZTime::cRZTime()
{
    __time64_t now;
    _time64(&now);
    struct tm local;
    _localtime64_s(&local, &now);
    const cRZDate date(local.tm_mon + 1, local.tm_mday, local.tm_year + 1900);
    seconds = cRZTime(date, local.tm_hour, local.tm_min, local.tm_sec).seconds;
}

uint32_t cRZTime::IsDaylightSaving() const
{
    if (DaylightFlag() == 0) return 0;
    const uint32_t year = cRZDate(seconds / kSecondsPerDay, 0).GetYear();
    if (seconds < DaylightStart(year).seconds) return 0;
    if (seconds >= DaylightEnd(year).seconds) return 0;
    return 1;
}

uint32_t cRZTime::LocalSeconds() const
{
    uint32_t shifted = seconds - static_cast<uint32_t>(TimeZone());
    return cRZTime(shifted).IsDaylightSaving() == 0 ? shifted : shifted + kSecondsPerHour;
}

uint32_t cRZTime::GetHour() const
{
    return LocalSeconds() % kSecondsPerDay / kSecondsPerHour;
}

uint32_t cRZTime::GetMinute() const
{
    return LocalSeconds() % kSecondsPerHour / kSecondsPerMinute;
}

uint32_t __cdecl SecondsSinceGuidEpoch()
{
    const cRZDate origin(2, 2, 1997);
    const cRZDate today;
    const cRZTime now;
    uint32_t days = today.julianDay - origin.julianDay;
    uint32_t minutes = (now.GetHour() + days * 0x18) * 0x3c + now.GetMinute();
    return minutes * 0x3c + now.seconds % 0x3c;
}

// ---- 0x1bbb10 ----

namespace {

constexpr IatSlot kIatGetModuleHandleA = &ts2_rva_d9a114, kIatFormatMessageA = &ts2_rva_d9a134;

const char *ExceptionCodeName(uint32_t code)
{
    switch (code) {
    case 0xc0000005: return "ACCESS_VIOLATION";
    case 0x80000002: return "DATATYPE_MISALIGNMENT";
    case 0x80000003: return "BREAKPOINT";
    case 0x80000004: return "SINGLE_STEP";
    case 0xc000008c: return "ARRAY_BOUNDS_EXCEEDED";
    case 0xc000008d: return "FLT_DENORMAL_OPERAND";
    case 0xc000008e: return "FLT_DIVIDE_BY_ZERO";
    case 0xc000008f: return "FLT_INEXACT_RESULT";
    case 0xc0000090: return "FLT_INVALID_OPERATION";
    case 0xc0000091: return "FLT_OVERFLOW";
    case 0xc0000092: return "FLT_STACK_CHECK";
    case 0xc0000093: return "FLT_UNDERFLOW";
    case 0xc0000094: return "INT_DIVIDE_BY_ZERO";
    case 0xc0000095: return "INT_OVERFLOW";
    case 0xc0000096: return "PRIV_INSTRUCTION";
    case 0xc0000006: return "IN_PAGE_ERROR";
    case 0xc000001d: return "ILLEGAL_INSTRUCTION";
    case 0xc0000025: return "NONCONTINUABLE_EXCEPTION";
    case 0xc00000fd: return "STACK_OVERFLOW";
    case 0xc0000026: return "INVALID_DISPOSITION";
    case 0x80000001: return "GUARD_PAGE";
    case 0xc0000008: return "INVALID_HANDLE";
    default: return nullptr;
    }
}

} // namespace

void __stdcall DescribeExceptionCode(uint32_t code, cRZString *out)
{
    if (const char *name = ExceptionCodeName(code)) {
        out->mString.assign(name, std::strlen(name));
        return;
    }
    char text[0x200];
    std::memset(text, 0, sizeof(text));
    void *module = ImportSlot<void *(WINAPI *)(const char *), kIatGetModuleHandleA>()("NTDLL.DLL");
    ImportSlot<DWORD(WINAPI *)(DWORD, const void *, DWORD, DWORD, char *, DWORD, void *), kIatFormatMessageA>()(
        0xa00, module, code, 0, text, 0x1ff, nullptr);
    text[0x1ff] = 0;
    out->mString.assign(text, std::strlen(text));
}

// ---- hook entry points ----

cRZDate *__fastcall cRZDateAdapters::Copy(void *memory, void *, const cRZDate &other) { return ::new (memory) cRZDate(other); }

cRZDate *__fastcall cRZDateAdapters::FromDays(void *memory, void *, uint32_t days, uint32_t year)
{
    return ::new (memory) cRZDate(days, year);
}

cRZDate *__fastcall cRZDateAdapters::FromDate(void *memory, void *, uint32_t month, uint32_t day, uint32_t year)
{
    return ::new (memory) cRZDate(month, day, year);
}

cRZDate *__fastcall cRZDateAdapters::Today(void *memory, void *) { return ::new (memory) cRZDate(); }

void __fastcall cRZDateAdapters::Format(const cRZDate *date, void *, cIGZString *out, int32_t format)
{
    date->cRZDate::Format(out, format);
}

cRZTime *__fastcall cRZTimeAdapters::FromParts(void *memory, void *, const cRZDate &date, uint32_t hour, uint32_t minute,
                                               uint32_t second)
{
    return ::new (memory) cRZTime(date, hour, minute, second);
}

cRZTime *__fastcall cRZTimeAdapters::Now(void *memory, void *) { return ::new (memory) cRZTime(); }

} // namespace appbase
