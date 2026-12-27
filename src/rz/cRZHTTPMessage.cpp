#define _CRT_SECURE_NO_WARNINGS // sscanf, as the original: every text is shorter than each word buffer
#include "rz/cRZHTTPMessage.h"

#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZHTTPUrl.h"
#include "rz/cRZRefCount.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string_view>

#pragma comment(linker, "/alternatename:_cRZHTTPMessage_Constructor=??0cRZHTTPMessage@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cRZHTTPMessage_vftable=??_7cRZHTTPMessage@@6B@")

namespace {

// cRZFile::Open's arguments.
constexpr uint32_t kAccessWrite = 2;
constexpr uint32_t kCreateAlways = 3;
constexpr uint32_t kShareRead = 1;

constexpr const char *kDefaultBodyExtension = ".tmp";

bool IsDigit(char c) { return c >= '0' && c <= '9'; }

} // namespace

namespace rzhttp {

namespace {

constexpr char kBase64Digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
constexpr const char *kBase64LineBreak = "\n";

constexpr const char *kMethodNames[] = {
    "OPTIONS", "GET", "HEAD", "POST", "PUT", "DELETE", "TRACE", "PATCH", "LINK", "UNLINK",
};

constexpr const char *kHeaderNames[] = {
    // general
    "Cache-Control", "Connection", "Date", "Pragma", "Transfer-Encoding", "Upgrade", "Via",
    // request
    "Accept", "Accept-Charset", "Accept-Encoding", "Accept-Language", "Authorization", "From", "Host",
    "If-Modified-Since", "If-Match", "If-None-Match", "If-Range", "If-Unmodified-Since", "Max-Forwards",
    "Proxy-Authorization", "Range", "Referer", "User-Agent",
    // response
    "Age", "Location", "Proxy-Authenticate", "Public", "Retry-After", "Server", "Vary", "Warning", "WWW-Authenticate",
    // entity
    "Allow", "Content-Base", "Content-Encoding", "Content-Language", "Content-Length", "Content-Location", "Content-MD5",
    "Content-Range", "Content-Type", "ETag", "Expires", "Last-Modified",
    // further ones
    "Alternates", "Content-Version", "Derived-From", "Link", "URI", "Keep-Alive", "Set-Cookie", "Set-Cookie2", "Cookie",
};
static_assert(std::size(kHeaderNames) == kLastHeader);

constexpr const char *kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
constexpr const char *kWeekdays[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
constexpr const char *kWeekdaysInFull[] = {"Monday", "Tuesday",  "Wednesday", "Thursday",
                                           "Friday", "Saturday", "Sunday"};

// Days before the month, 1 ... 12.
// DEVIATION(ub-fix): 0x98faca an unknown month (0) reads the word before the table; ours is 0. Only TimeFromParts gets
// the day of the year, and mktime ignores it.
constexpr uint32_t kDaysBeforeMonth[] = {0, 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};

constexpr uint32_t kDateTextLimit = 0x30; // every word of a date then fits a DateWord
using DateWord = char[kDateTextLimit];

uint32_t FullYear(uint32_t year)
{
    if (year < 50) return year + 2000;
    if (year < 100) return year + 1900;
    return year;
}

bool IsLeapYear(uint32_t year) { return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0; }

// ORIGINAL-BUG: 0x98faca the leap day is counted in January and February too. No effect (mktime ignores the value).
uint32_t DayOfYear(uint32_t year, uint32_t month, uint32_t day)
{
    return kDaysBeforeMonth[month] + day + (IsLeapYear(year) ? 1 : 0) + 1;
}

uint32_t Number(const char *text) { return static_cast<uint32_t>(std::atoi(text)); }

void TrimBlanks(std::string &text)
{
    constexpr const char *kBlanks = " \t";
    text.erase(0, text.find_first_not_of(kBlanks));
    text.erase(text.find_last_not_of(kBlanks) + 1);
}

} // namespace

const char *__cdecl MethodName(uint32_t method)
{
    return method - 1 < std::size(kMethodNames) ? kMethodNames[method - 1] : nullptr;
}

const char *__cdecl HeaderName(uint32_t header)
{
    return header - 1 < std::size(kHeaderNames) ? kHeaderNames[header - 1] : nullptr;
}

uint32_t __cdecl MethodFromText(const char *text, uint32_t length)
{
    for (uint32_t i = 0; i < std::size(kMethodNames); ++i) {
        if (std::strncmp(text, kMethodNames[i], length) == 0) return i + 1;
    }
    return kMethodNone;
}

uint32_t __cdecl MethodFromString(const cRZString *text) { return MethodFromText(text->ToChar(), 0xffffffff); }

uint32_t __cdecl SplitList(const std::string *text, std::string *parts, uint32_t maxParts, bool quotes, char separator,
                           bool trim)
{
    if (maxParts == 0) return 0;
    for (uint32_t i = 0; i < maxParts; ++i) parts[i].erase();

    uint32_t count = 0;
    bool inQuotes = false;
    for (const char c : *text) {
        if (c == '"' && quotes) {
            inQuotes = !inQuotes;
        } else if (c == separator && !inQuotes) {
            if (trim) TrimBlanks(parts[count]);
            if (++count == maxParts) return count;
        } else {
            parts[count].push_back(c);
        }
    }
    if (!parts[count].empty()) {
        if (trim) TrimBlanks(parts[count]);
        ++count;
    }
    // Quotes alone: the text itself is the first part, though the count stays 0.
    if (count == 0 && !text->empty()) {
        parts[0] = *text;
        if (trim) TrimBlanks(parts[0]);
    }
    return count;
}

uint32_t __cdecl ClassifyDate(const cRZString *text)
{
    const std::string &date = text->mString;
    if (date.size() >= kDateTextLimit) return kDateUnknown;

    DateWord words[6];
    const size_t comma = date.find(',');
    if (comma == 3) {
        if (date.size() != 0x1d) return kDateUnknown;
        const auto hasSixWords = [&words](const std::string &candidate) {
            return std::sscanf(candidate.c_str(), "%s%s%s%s%s%s", words[0], words[1], words[2], words[3], words[4],
                               words[5]) == 6;
        };
        if (hasSixWords(date)) return kDateRfc1123;
        std::string dashed = date; // "Sun, 06-Nov-1994 ..."
        dashed[11] = ' ';
        dashed[7] = ' ';
        return hasSixWords(dashed) ? kDateRfc1123 : kDateUnknown;
    }
    if (comma != std::string::npos) {
        if (date.size() < 0x1e || date.size() > 0x23) return kDateUnknown;
        if (std::sscanf(date.c_str(), "%s%s%s%s", words[0], words[1], words[2], words[3]) != 4) return kDateUnknown;
        // DEVIATION(ub-fix): 0x98ef2d looks for the end of the second word at 9 and 11 only, so a shorter word (or one
        // of 10) is judged by bytes the call left on the stack; ours takes the word's length.
        const size_t dayLength = std::strlen(words[1]);
        if (dayLength == std::strlen("06-Nov-94")) return kDateRfc850;
        return dayLength == std::strlen("06-Nov-1994") ? kDateRfc850Year : kDateUnknown;
    }
    if (date.size() != 0x18) return kDateUnknown;
    return std::sscanf(date.c_str(), "%s%s%s%s%s", words[0], words[1], words[2], words[3], words[4]) == 5
               ? kDateAsctime
               : kDateUnknown;
}

uint32_t __cdecl MonthNumber(const char *name)
{
    for (uint32_t i = 0; i < std::size(kMonths); ++i) {
        if (_stricmp(name, kMonths[i]) == 0) return i + 1;
    }
    return 0;
}

uint32_t __cdecl WeekdayNumber(const char *name, bool fullNames)
{
    const auto &names = fullNames ? kWeekdaysInFull : kWeekdays;
    for (uint32_t i = 0; i < std::size(names); ++i) {
        if (_stricmp(name, names[i]) == 0) return i + 1;
    }
    return 0;
}

bool __cdecl ParseDate(const cRZString *text, uint32_t *weekday, uint32_t *day, uint32_t *month, uint32_t *year,
                       uint32_t *dayOfYear, uint32_t *hour, uint32_t *minute, uint32_t *second)
{
    const uint32_t format = ClassifyDate(text);
    if (format == kDateUnknown) return false;

    std::string date = text->mString;
    DateWord words[8];

    if (format == kDateAsctime) {
        const size_t colon = date.find(':');
        // DEVIATION(ub-fix): 0x98faca blanks both characters before it checks that the text has them.
        if (colon == std::string::npos || colon + 2 >= date.size()) return false;
        date[colon] = ' ';
        // ORIGINAL-BUG: 0x98faca the second colon is at colon + 3. This blanks the last digit of the minutes, so
        // "08:49:37" reads as 8 hours, 4 minutes, 0 seconds.
        date[colon + 2] = ' ';
        if (std::sscanf(date.c_str(), "%s%s%s%s%s%s%s", words[0], words[1], words[2], words[3], words[4], words[5],
                        words[6]) != 7) {
            return false;
        }
        *weekday = WeekdayNumber(words[0], false);
        *month = MonthNumber(words[1]);
        *day = Number(words[2]);
        *hour = Number(words[3]);
        *minute = Number(words[4]);
        *second = Number(words[5]);
        *year = FullYear(Number(words[6]));
        *dayOfYear = DayOfYear(*year, *month, *day);
        return true;
    }

    // The other three become eight words: weekday day month year hour minute second zone.
    if (format == kDateRfc1123) {
        for (const size_t at : {3, 7, 11, 19, 22}) date[at] = ' ';
    } else {
        const size_t comma = date.find(',');
        const size_t yearDigits = format == kDateRfc850 ? 2 : 4;
        const size_t firstColon = comma + 12 + yearDigits;
        // DEVIATION(ub-fix): 0x98faca checks only for the short form's second colon (comma + 17), and writes past the end
        // of a long form that stops before its own.
        if (firstColon + 3 >= date.size()) return false;
        for (const size_t at : {comma, comma + 4, comma + 8, firstColon, firstColon + 3}) date[at] = ' ';
    }
    if (std::sscanf(date.c_str(), "%s%s%s%s%s%s%s%s", words[0], words[1], words[2], words[3], words[4], words[5],
                    words[6], words[7]) != 8) {
        return false;
    }
    *weekday = WeekdayNumber(words[0], format != kDateRfc1123);
    *day = Number(words[1]);
    *month = MonthNumber(words[2]);
    *year = FullYear(Number(words[3]));
    *dayOfYear = DayOfYear(*year, *month, *day);
    *hour = Number(words[4]);
    *minute = Number(words[5]);
    *second = Number(words[6]);
    return true;
}

uint32_t __cdecl TimeFromParts(uint32_t weekday, uint32_t day, uint32_t month, uint32_t year, uint32_t dayOfYear,
                               uint32_t hour, uint32_t minute, uint32_t second)
{
    std::tm parts = {};
    parts.tm_sec = static_cast<int>(second);
    parts.tm_min = static_cast<int>(minute);
    parts.tm_hour = static_cast<int>(hour);
    parts.tm_mday = static_cast<int>(day);
    parts.tm_mon = static_cast<int>(month - 1);
    parts.tm_year = static_cast<int>(year - 1900);
    parts.tm_wday = static_cast<int>(weekday - 1);
    parts.tm_yday = static_cast<int>(dayOfYear - 1);
    // ORIGINAL-BUG: 0x9914ee summer time is claimed for every date, so where the zone has it the result is an hour early.
    parts.tm_isdst = 1;
    const auto localTime = static_cast<uint32_t>(_mktime64(&parts));
    return localTime - static_cast<uint32_t>(_timezone);
}

uint32_t __cdecl TimeFromDate(const cRZString *text)
{
    uint32_t weekday, day, month, year, dayOfYear, hour, minute, second;
    if (!ParseDate(text, &weekday, &day, &month, &year, &dayOfYear, &hour, &minute, &second)) return 0;
    return TimeFromParts(weekday, day, month, year, dayOfYear, hour, minute, second);
}

bool __cdecl EncodeBase64(const uint8_t *data, uint32_t size, char *text, uint32_t *length)
{
    constexpr uint32_t kLineLength = 76;
    char *out = text;
    uint32_t lineLength = 0;
    const uint8_t *const wholeGroupsEnd = data + size / 3 * 3;
    for (; data != wholeGroupsEnd; data += 3) {
        *out++ = kBase64Digits[data[0] >> 2];
        *out++ = kBase64Digits[(data[0] & 0x03) << 4 | data[1] >> 4];
        *out++ = kBase64Digits[(data[1] & 0x0f) << 2 | data[2] >> 6];
        *out++ = kBase64Digits[data[2] & 0x3f];
        lineLength += 4;
        if (lineLength >= kLineLength) {
            for (const char *c = kBase64LineBreak; *c != '\0'; ++c) *out++ = *c;
            lineLength = 0;
        }
    }
    const uint32_t left = size % 3;
    if (left != 0) {
        const uint32_t second = left == 2 ? data[1] : 0;
        *out++ = kBase64Digits[data[0] >> 2];
        *out++ = kBase64Digits[(data[0] & 0x03) << 4 | second >> 4];
        *out++ = left == 2 ? kBase64Digits[(second & 0x0f) << 2] : '=';
        *out++ = '=';
    }
    *length = static_cast<uint32_t>(out - text);
    return true;
}

bool __cdecl MakeBodyFile(const cRZString *directory, const cRZString *extension, cRZString *path)
{
    constexpr uint32_t kAttempts = 0x2000;
    constexpr uint32_t kCreateNew = 0;
    auto number = static_cast<uint32_t>(_time64(nullptr));
    cRZFile file;
    cRZString name;
    for (uint32_t attempt = 0; attempt < kAttempts; ++attempt, --number) {
        name.Sprintf("%d", number);
        path->mString = directory->mString;
        path->mString += name.mString;
        path->mString += extension->mString;
        file.SetPath(*path);
        if (file.Open(kAccessWrite, kCreateNew, kShareRead)) {
            file.Close();
            return true;
        }
    }
    path->mString.erase();
    return false;
}

} // namespace rzhttp

cRZHTTPMessage::cRZHTTPMessage() {}

cRZHTTPMessage::~cRZHTTPMessage() { DeleteBodyFile(); }

uint32_t cRZHTTPMessage::AddRef() { return static_cast<uint32_t>(RZAtomicAdd(&mRefCount, 1)); }

uint32_t cRZHTTPMessage::Release()
{
    const auto left = static_cast<uint32_t>(RZAtomicAdd(&mRefCount, -1));
    if (left != 0) return left;
    delete this;
    return 0;
}

bool cRZHTTPMessage::DeleteBodyFile()
{
    if (!mBodyIsFile || mBody.empty()) return false;
    const cRZString path(mBody);
    return PathDelete(&path);
}

bool cRZHTTPMessage::SaveBodyToFile()
{
    if (mBodyIsFile) return true;
    if (mBody.empty()) return false;

    cRZString directory, extension, path;
    cRZURL url(&mUrl);
    GetTempDirectory(&directory);
    ExtensionOf(url.GetPath(), &extension);
    if (extension.mString.empty()) extension.mString = kDefaultBodyExtension;
    if (!rzhttp::MakeBodyFile(&directory, &extension, &path)) return false;

    cRZFile file(path);
    file.SetPath(path);
    if (!file.Open(kAccessWrite, kCreateAlways, kShareRead)) return false;
    file.SetLength(0);
    const bool saved = file.Write(mBody.data(), static_cast<uint32_t>(mBody.size()));
    if (saved) {
        mBody = path.mString;
        mBodyIsFile = true;
    }
    file.Close();
    return saved;
}

bool cRZHTTPMessage::GetHeader(uint32_t header, std::string *value, uint32_t index)
{
    const char *name = rzhttp::HeaderName(header);
    if (name == nullptr) return false;
    const std::string text(name);
    return GetHeaderByName(&text, value, index);
}

bool cRZHTTPMessage::GetHeaderByName(const std::string *name, std::string *value, uint32_t index)
{
    uint32_t matches = 0;
    for (const auto &[fieldName, fieldValue] : mHeaders) {
        if (_stricmp(fieldName.c_str(), name->c_str()) != 0) continue;
        if (matches++ != index) continue;
        if (value != nullptr) *value = fieldValue;
        return true;
    }
    if (value != nullptr) value->erase();
    return false;
}

uint32_t cRZHTTPMessage::ParseHeaders(const std::string *text)
{
    const auto isBlank = [](char c) { return c == ' ' || c == '\t'; };
    const auto isLineEnd = [](char c) { return c == '\r' || c == '\n'; };

    std::string name;
    std::string value;
    bool inName = true;
    bool atLineStart = true;
    const size_t size = text->size();
    size_t i = 0;
    const auto skipWhile = [&](const auto &matches) {
        while (i < size && matches((*text)[i])) ++i;
    };

    while (i < size) {
        const char c = (*text)[i];
        if (atLineStart) {
            atLineStart = false;
            if (isBlank(c)) { // the value goes on
                skipWhile(isBlank);
                inName = false;
                continue;
            }
        }
        if (c == ':' && value.empty()) {
            ++i;
            skipWhile(isBlank);
            inName = false;
        } else if (isLineEnd(c)) {
            skipWhile(isLineEnd);
            atLineStart = true;
            if (i < size && (*text)[i] == ' ') continue;
            if (!name.empty()) mHeaders.emplace_back(name, value);
            name.erase();
            value.erase();
            inName = true;
        } else {
            (inName ? name : value).push_back(c);
            ++i;
        }
    }
    if (!name.empty() && !value.empty()) mHeaders.emplace_back(name, value);
    return static_cast<uint32_t>(mHeaders.size());
}

bool cRZHTTPMessage::RemoveHeader(uint32_t header, int32_t index)
{
    // DEVIATION(ub-fix): 0x9910c7 compares with a null name for a number outside the table.
    const char *name = rzhttp::HeaderName(header);
    if (name == nullptr) return false;
    int32_t matches = 0;
    for (auto field = mHeaders.begin(); field != mHeaders.end(); ++field) {
        if (_stricmp(field->first.c_str(), name) != 0) continue;
        if (matches++ != index) continue;
        mHeaders.erase(field);
        return true;
    }
    return false;
}

bool cRZHTTPMessage::GetVersion(int32_t *major, int32_t *minor)
{
    if (mMajorVersion == -1) {
        mMajorVersion = 0;
        mMinorVersion = 0;
        constexpr std::string_view kShape = "HTTP/1.1";
        const std::string_view line = mHeaders.empty() ? std::string_view() : std::string_view(mHeaders.front().first);
        if (line.size() >= kShape.size() && line.starts_with("HTTP")) {
            const char majorDigit = line[kShape.find('1')];
            const char minorDigit = line[kShape.rfind('1')];
            if (IsDigit(majorDigit)) mMajorVersion = majorDigit - '0';
            if (IsDigit(minorDigit)) mMinorVersion = minorDigit - '0';
        }
    }
    *major = mMajorVersion;
    *minor = mMinorVersion;
    return true;
}

uint32_t cRZHTTPMessage::GetStatusCode()
{
    char version[0x180] = {};
    char code[sizeof version] = {};
    if (mHeaders.empty() || mHeaders.front().first.size() >= sizeof version) return 0;
    if (std::sscanf(mHeaders.front().first.c_str(), "%s%s", version, code) != 2) return 0;
    return static_cast<uint32_t>(std::atoi(code));
}

__declspec(noinline) void __fastcall cRZHTTPMessageAdapters::Destruct(cRZHTTPMessage *self, void *)
{
    self->cRZHTTPMessage::~cRZHTTPMessage();
}
