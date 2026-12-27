#pragma once
// cRZHTTPMessage (0xb4 bytes; RVAs 1.18.0.187): one HTTP request or response, shared by the client that queues it and
// the worker thread that sends it. The game's vtable 0xe5d2dc has one slot, the deleting destructor. With it, the
// header and method names, the "a, b; c" list splitter and the HTTP date parser (namespace rzhttp).
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace rzhttp {

using HeaderField = std::pair<std::string, std::string>; // name, value
static_assert(sizeof(HeaderField) == 0x30, "a header field is two std::string");

enum Method : uint32_t {
    kMethodNone = 0,
    kMethodOptions = 1,
    kMethodGet = 2,
    kMethodHead = 3,
    kMethodPost = 4,
    kMethodPut = 5,
    kMethodDelete = 6,
    kMethodTrace = 7,
    kMethodPatch = 8,
    kMethodLink = 9,
    kMethodUnlink = 10,
};

// The header numbers the callers use; HeaderName knows all of 1 ... kLastHeader.
enum Header : uint32_t {
    kHeaderCacheControl = 0x01,
    kHeaderConnection = 0x02,
    kHeaderDate = 0x03,
    kHeaderPragma = 0x04,
    kHeaderTransferEncoding = 0x05,
    kHeaderHost = 0x0e,
    kHeaderLocation = 0x1a,
    kHeaderContentLength = 0x26,
    kHeaderExpires = 0x2c,
    kHeaderLastModified = 0x2d,
    kHeaderSetCookie = 0x34,
    kHeaderSetCookie2 = 0x35,
    kLastHeader = 0x36,
};

// 0x98fa52 / 0x98f81e (__cdecl): the method's or header's text; null for a number outside the tables.
const char *__cdecl MethodName(uint32_t method);
const char *__cdecl HeaderName(uint32_t header);

// 0x991385 (__cdecl): the first method name that agrees with `text` in the first `length` characters (case-sensitive),
// else kMethodNone. 0x99136b: the whole text.
uint32_t __cdecl MethodFromText(const char *text, uint32_t length);
uint32_t __cdecl MethodFromString(const cRZString *text);

// 0x98f57a (__cdecl): splits `text` at `separator` into parts[0 ... maxParts), all emptied first, and returns the number
// of parts. With `quotes`, double quotes are dropped and a separator between them does not split; with `trim`, blanks
// and tabs around a part go.
uint32_t __cdecl SplitList(const std::string *text, std::string *parts, uint32_t maxParts, bool quotes, char separator,
                           bool trim);

enum DateFormat : uint32_t {
    kDateUnknown = 0,
    kDateRfc1123 = 1,   // Sun, 06 Nov 1994 08:49:37 GMT
    kDateRfc850 = 2,    // Sunday, 06-Nov-94 08:49:37 GMT
    kDateRfc850Year = 3, // Sunday, 06-Nov-1994 08:49:37 GMT
    kDateAsctime = 4,   // Sun Nov  6 08:49:37 1994
};

// 0x98ef2d (__cdecl): which of the formats the text looks like, from its length, comma and number of words.
uint32_t __cdecl ClassifyDate(const cRZString *text);

// 0x991287 (__cdecl): Jan ... Dec -> 1 ... 12, else 0. 0x99154c: Mon ... Sun (or the full names) -> 1 ... 7, else 0.
uint32_t __cdecl MonthNumber(const char *name);
uint32_t __cdecl WeekdayNumber(const char *name, bool fullNames);

// 0x98faca (__cdecl): takes an HTTP date apart; false (nothing written) for a text in none of the formats.
bool __cdecl ParseDate(const cRZString *text, uint32_t *weekday, uint32_t *day, uint32_t *month, uint32_t *year,
                       uint32_t *dayOfYear, uint32_t *hour, uint32_t *minute, uint32_t *second);

// 0x9914ee (__cdecl): the parts (GMT) as seconds since 1970.
uint32_t __cdecl TimeFromParts(uint32_t weekday, uint32_t day, uint32_t month, uint32_t year, uint32_t dayOfYear,
                               uint32_t hour, uint32_t minute, uint32_t second);

// 0x991493 (__cdecl): both steps; 0 for a text that is no date.
uint32_t __cdecl TimeFromDate(const cRZString *text);

// 0x98ed9b (__cdecl): `size` bytes as base64 (with '=' at the end, a line break after every 76 characters) into `text`,
// which is not closed with a NUL; its length to `length`. Always true.
bool __cdecl EncodeBase64(const uint8_t *data, uint32_t size, char *text, uint32_t *length);

// 0x98f440 (__cdecl): makes a new, empty file in `directory`, named after the time, and stores its path; false (and an
// empty path) when none could be made.
bool __cdecl MakeBodyFile(const cRZString *directory, const cRZString *extension, cRZString *path);

} // namespace rzhttp

class cRZHTTPMessage {
public:
    static constexpr uint32_t kVTable = 0xe5d2dc; // the game's
    static const void *OwnVTable();

    cRZHTTPMessage();          // 0x98d6c3
    virtual ~cRZHTTPMessage(); // 0x98d879: deletes the body's file too; slot 0, the deleting destructor 0x98da4f
    cRZHTTPMessage(const cRZHTTPMessage &) = delete;
    cRZHTTPMessage &operator=(const cRZHTTPMessage &) = delete;

    uint32_t AddRef();  // 0x1b914d (one body with cRZUnknownMT::AddRef)
    uint32_t Release(); // 0x99108b: deletes at zero

    // 0x98e7af: deletes the file that holds the body; false without one.
    bool DeleteBodyFile();

    // 0x98e527: moves the body from memory to a file in the system's temporary directory; true as well when it is in a
    // file already, false when there is nothing to move or no file could be written.
    bool SaveBodyToFile();

    // 0x98f33d: the value of the index-th field of that header into `value` (which may be null). Without one, `value` is
    // emptied. 0x98f292: the same by name (any case).
    bool GetHeader(uint32_t header, std::string *value, uint32_t index);
    bool GetHeaderByName(const std::string *name, std::string *value, uint32_t index);

    // 0x98ffcd: appends the "Name: value" lines of `text` to the fields; a line that starts with a blank continues the
    // one before. Returns the number of fields.
    uint32_t ParseHeaders(const std::string *text);

    // 0x9910c7: takes the index-th field of that header out; false when there is none.
    bool RemoveHeader(uint32_t header, int32_t index);

    // The two parts of a response's first line, "HTTP/1.1 200 OK", which is its first field's name.
    // 0x98f107: read once and kept; 0 for what is not there. Always true.
    bool GetVersion(int32_t *major, int32_t *minor);
    // 0x98f396: 0 without one.
    uint32_t GetStatusCode();

    int32_t mRefCount = 0;                         // +0x04 (interlocked)
    cRZString mMethod;                             // +0x08
    cRZString mUrl;                                // +0x28
    cRZString mOriginalUrl;                        // +0x48 what was asked for, once a redirection has changed mUrl
    int32_t mMajorVersion = -1;                    // +0x68 GetVersion's; -1 before it
    int32_t mMinorVersion = -1;                    // +0x6c
    std::string mHeaderText;                       // +0x70 header lines not parsed yet
    std::vector<rzhttp::HeaderField> mHeaders;     // +0x88
    bool mBodyIsFile = false;                      // +0x94 mBody is the name of the file with the body
    std::string mBody;                             // +0x98
    uint32_t mRedirects = 0;                       // +0xb0 how many redirections it has followed
};
static_assert(sizeof(cRZHTTPMessage) == 0xb4, "cRZHTTPMessage size");
static_assert(offsetof(cRZHTTPMessage, mRefCount) == 0x04 && offsetof(cRZHTTPMessage, mMethod) == 0x08 &&
                  offsetof(cRZHTTPMessage, mUrl) == 0x28 && offsetof(cRZHTTPMessage, mMajorVersion) == 0x68 &&
                  offsetof(cRZHTTPMessage, mHeaderText) == 0x70 && offsetof(cRZHTTPMessage, mHeaders) == 0x88 &&
                  offsetof(cRZHTTPMessage, mBodyIsFile) == 0x94 && offsetof(cRZHTTPMessage, mBody) == 0x98 &&
                  offsetof(cRZHTTPMessage, mRedirects) == 0xb0,
              "cRZHTTPMessage layout");

extern "C" const uint8_t cRZHTTPMessage_Constructor; // 0x98d6c3
extern "C" const OwnedVTable ts2_cRZHTTPMessage_vftable;
inline const void *cRZHTTPMessage::OwnVTable() { return &ts2_cRZHTTPMessage_vftable; }

struct cRZHTTPMessageAdapters {
    static __declspec(noinline) void __fastcall Destruct(cRZHTTPMessage *self, void *); // 0x98d879
};
