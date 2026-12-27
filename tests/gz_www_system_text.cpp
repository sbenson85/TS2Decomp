// cRZHTTPMessage, the HTTP names, lists and dates (namespace rzhttp), cRZURL and the file-URL paths (namespace rzurl):
// the text side of cGZWWWSystem's network classes. Every function is called at its RVA on the original's side and
// through its hook row on ours; whole objects are compared, and the blocks each side leaves allocated.
//
// Narrowings:
//  - 0x98ef2d (ClassifyDate), 0x98faca, 0x991493: a text of 0x1e ... 0x23 characters whose comma is not at 3 and
//    whose second word is shorter than 9 characters or is 10: the original looks for the word's end at 9 (0x98f0ea)
//    and 11 (0x98f0fc) only, in a buffer it never cleared before sscanf (0x98f0dd), so the answer comes from bytes
//    earlier calls left on the stack.
//  - 0x98faca (ParseDate), and 0x991493, which calls it (0x9914bc): an asctime text without a colon, or with one in
//    the last two characters (blanks written at 0x98fc94 and 0x98fc9f, before the checks at 0x98fca4 and 0x98fcb3),
//    and a long RFC 850 text that ends before its second colon (0x98fe71 writes two characters past the one checked
//    at 0x98fdfc): the original writes past the end of the text (ours alone is run on such texts, and refuses them).
//    For a month it does not know the day of the year is not compared (the original reads the word before its table,
//    0x98fdca and 0x98ff5d).
//  - 0x993bc2 (ParseHost): ports of more than 15 digits: the original stops storing digits at 15 (0x993c94) but goes
//    on counting them (0x993ca9), and writes the final 0 at that count, past its 16-byte buffer (0x993cb8).
//  - 0x98fa52 (MethodName): Request (0x98db95) never asks for a name outside 1 ... 10, for which the original returns
//    null (0x98fa57, 0x98fa9f); here the numbers around the table are tested.
#include "gz_www_system_fakes.h"

#include "rz/cRZHTTPMessage.h"
#include "rz/cRZHTTPUrl.h"

#include <cstring>
#include <string>

namespace {

using namespace wwwfx;

const vtpair::Entry kVtPairs[] = {{"cRZHTTPMessage", cRZHTTPMessage::kVTable, &cRZHTTPMessage::OwnVTable}};
REGISTER_VT_PAIRS(kVtPairs);

std::string RandomText(Rng &rng, const char *alphabet, uint32_t maxLength)
{
    const auto letters = static_cast<uint32_t>(std::strlen(alphabet));
    std::string text;
    for (uint32_t left = Below(rng, maxLength + 1); left > 0; --left) text.push_back(alphabet[Below(rng, letters)]);
    return text;
}

// ---- names ----

DIFF_TEST(WWWSystem_HTTPNames, 0x98f81e)
{
    using NameFn = const char *(__cdecl *)(uint32_t);
    for (const uint32_t rva : {0x98f81eu, 0x98fa52u}) {
        for (uint32_t number = 0xfffffffe; number != 0x50; ++number) {
            Compare(ctx, "name " + std::to_string(rva) + " / " + std::to_string(number), [&](Side &side) {
                const char *name = side.Code<NameFn>(rva)(number);
                side.Text("name", name != nullptr ? name : "(null)");
            });
        }
    }
}

DIFF_TEST(WWWSystem_HTTPMethodFromText, 0x991385)
{
    for (const char *text : {"", "GET", "get", "GE", "G", "P", "PO", "POST", "PUT", "PA", "PATCH", "OPTIONS", "HEAD", "DELETE",
                             "TRACE", "LINK", "UNLINK", "GET /", "LINKS", "X"}) {
        for (const uint32_t length : {0u, 1u, 2u, 3u, 4u, 20u, 0xffffffffu}) {
            Compare(ctx, std::string("method '") + text + "' " + std::to_string(length), [&](Side &side) {
                side.Log("%u", side.Code<uint32_t(__cdecl *)(const char *, uint32_t)>(0x991385)(text, length));
            });
        }
        Compare(ctx, std::string("method string '") + text + "'", [&](Side &side) {
            const cRZString string(text);
            side.Log("%u", side.Code<uint32_t(__cdecl *)(const cRZString *)>(0x99136b)(&string));
        });
    }
}

DIFF_TEST(WWWSystem_HTTPDateNames, 0x991287)
{
    for (const char *name : {"", "Jan", "jan", "FEB", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec", "Janu",
                             "Mon", "tue", "Wed", "Thu", "Fri", "Sat", "Sun", "Monday", "Tuesday", "Wednesday", "THURSDAY",
                             "Friday", "Saturday", "Sunday", "Sund"}) {
        Compare(ctx, std::string("date name ") + name, [&](Side &side) {
            side.Log("month %u", side.Code<uint32_t(__cdecl *)(const char *)>(0x991287)(name));
            const auto weekday = side.Code<uint32_t(__cdecl *)(const char *, bool)>(0x99154c);
            side.Log("weekday %u %u", weekday(name, false), weekday(name, true));
        });
    }
}

// ---- lists ----

DIFF_TEST(WWWSystem_HTTPSplitList, 0x98f57a)
{
    using SplitFn = uint32_t(__cdecl *)(const std::string *, std::string *, uint32_t, bool, char, bool);
    const auto check = [&ctx](const std::string &text, uint32_t maxParts, bool quotes, char separator, bool trim) {
        return Compare(ctx, "split '" + text + "'", [&](Side &side) {
            std::string parts[6];
            for (std::string &part : parts) part = "left over";
            side.Log("%u", side.Code<SplitFn>(0x98f57a)(&text, parts, maxParts, quotes, separator, trim));
            for (const std::string &part : parts) side.Text("part", part);
        });
    };
    for (const bool quotes : {false, true}) {
        for (const bool trim : {false, true}) {
            for (const uint32_t maxParts : {0u, 1u, 2u, 6u}) {
                for (const char *text : {"", ",", ",,", " ", "a", "a,b", " a , b\t", "\"a,b\",c", "\"\"", "\" \"", "a,", "a,,b",
                                         "one, two three ,\tfour", "a,b,c,d,e,f,g", "\"open, never closed"}) {
                    check(text, maxParts, quotes, ',', trim);
                }
            }
        }
    }
    Rng rng(0x98f57a);
    for (int i = 0; i < 1500; ++i) {
        check(RandomText(rng, "ab ,\t\";", 24), Below(rng, 7), Below(rng, 2) != 0, Pick(rng, ",; "), Below(rng, 2) != 0);
    }
}

// ---- dates ----

const char *const kDates[] = {
    "Sun, 06 Nov 1994 08:49:37 GMT",
    "Sun, 06-Nov-1994 08:49:37 GMT",
    "Tue, 29 Feb 2000 23:59:59 GMT",
    "Fri, 01 Jan 2038 00:00:00 GMT",
    "Mon, 31 Dec 0007 12:00:00 GMT",
    "Sunday, 06-Nov-94 08:49:37 GMT",
    "Wednesday, 01-Jan-49 10:11:12 GMT",
    "Friday, 31-Dec-99 23:00:01 GMT",
    "Thursday, 31-Dec-50 23:00:01 GMT",
    "Sunday, 06-Nov-1994 08:49:37 GMT",
    "Wednesday, 29-Feb-2012 01:02:03 GMT",
    "Sun Nov  6 08:49:37 1994",
    "Thu Feb 29 23:59:59 2024",
    "Mon Jan  1 00:00:00 1900",
    "",
    "never",
    "0",
    "Sun, 06 Nov 1994",
    "a text that is longer than any date can be, by far",
    "Sunday, 06-Nov-94 08:49:37",
    "Sunday, 06-Nov-1994 08:49 GMTxxx",
    "Sunday, 6 Nov 1994 08:49:37",
    "Sun Nov 16 08.49.37 1994",
};

std::string SecondWord(const std::string &text)
{
    const size_t first = text.find_first_not_of(' ');
    const size_t blank = text.find(' ', first);
    const size_t begin = blank == std::string::npos ? blank : text.find_first_not_of(' ', blank);
    return begin == std::string::npos ? std::string() : text.substr(begin, text.find(' ', begin) - begin);
}

// The first two narrowings above.
bool Classifiable(const std::string &text)
{
    const size_t comma = text.find(',');
    if (comma == std::string::npos || comma == 3 || text.size() < 0x1e || text.size() > 0x23) return true;
    const size_t length = SecondWord(text).size();
    return length == 9 || length >= 11;
}
bool Parseable(const std::string &text)
{
    if (!Classifiable(text)) return false;
    const size_t comma = text.find(',');
    if (text.size() == 0x18 && comma == std::string::npos) {
        const size_t colon = text.find(':');
        return colon != std::string::npos && colon + 2 < text.size();
    }
    if (comma != std::string::npos && comma != 3 && SecondWord(text).size() == 11) return comma + 0x13 < text.size();
    return true;
}

std::string RandomDate(Rng &rng)
{
    std::string text = Pick(rng, kDates);
    for (uint32_t changes = Below(rng, 4); changes > 0 && !text.empty(); --changes) {
        const uint32_t at = Below(rng, static_cast<uint32_t>(text.size()));
        switch (Below(rng, 4)) {
        case 0: text[at] = "0123456789"[Below(rng, 10)]; break;
        case 1: text[at] = " ,:-xJ"[Below(rng, 6)]; break;
        case 2: text.insert(at, 1, " ,1a"[Below(rng, 4)]); break;
        default: text.erase(at, 1); break;
        }
    }
    return text;
}

DIFF_TEST(WWWSystem_HTTPClassifyDate, 0x98ef2d)
{
    uint32_t seen[5] = {};
    const auto check = [&](const std::string &text) {
        if (!Classifiable(text)) return;
        const std::string log = Compare(ctx, "classify '" + text + "'", [&](Side &side) {
            const cRZString string(text);
            side.Log("%u", side.Code<uint32_t(__cdecl *)(const cRZString *)>(0x98ef2d)(&string));
        });
        const uint32_t format = static_cast<uint32_t>(log[0] - '0');
        if (format < 5) ++seen[format];
    };
    for (const char *date : kDates) check(date);
    for (uint32_t length = 0x2e; length < 0x32; ++length) check(std::string(length, 'x'));
    Rng rng(0x98ef2d);
    for (int i = 0; i < 4000; ++i) check(RandomDate(rng));
    for (uint32_t format = 0; format < 5; ++format) {
        if (seen[format] == 0) ctx.Fail("format %u never seen", format);
    }
}

DIFF_TEST(WWWSystem_HTTPParseDate, 0x98faca)
{
    using ParseFn = bool(__cdecl *)(const cRZString *, uint32_t *, uint32_t *, uint32_t *, uint32_t *, uint32_t *, uint32_t *,
                                    uint32_t *, uint32_t *);
    uint32_t parsed = 0;
    const auto check = [&](const std::string &text) {
        if (!Parseable(text)) return;
        const std::string log = Compare(ctx, "parse '" + text + "'", [&](Side &side) {
            const cRZString string(text);
            uint32_t v[8] = {91, 92, 93, 94, 95, 96, 97, 98};
            const bool result = side.Code<ParseFn>(0x98faca)(&string, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]);
            if (result && v[2] == 0) v[4] = 0; // the day of the year in an unknown month
            side.Log("%d: %u %u %u %u %u %u %u %u", result, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
            side.Text("text", string); // read only
        });
        if (log[0] == '1') ++parsed;
    };
    for (const char *date : kDates) check(date);
    Rng rng(0x98faca);
    for (int i = 0; i < 6000; ++i) check(RandomDate(rng));

    // Ours only (the ub-fix in ParseDate): the original writes outside a text that lacks the colon.
    const cRZString noColon("Sun Nov  6 08 49 37 1994");
    uint32_t v[8] = {};
    if (rzhttp::ParseDate(&noColon, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7])) ctx.Fail("a date without colons parsed");
    const cRZString lateColon("Sun Nov  6 08 49 37 19:4");
    if (rzhttp::ParseDate(&lateColon, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7])) ctx.Fail("a date that ends after its colon parsed");

    if (parsed < 500) ctx.Fail("only %u dates parsed", parsed);
}

DIFF_TEST(WWWSystem_HTTPDateToTime, 0x991493)
{
    PrepareTimeZone(ctx);
    // Both runtimes read the system's zone on the first call; then the same zone, west of Greenwich, on both: with the
    // system's at 0 a zone left out would not show.
    for (const bool ours : {false, true}) {
        const cRZString date(kDates[0]);
        Side{ctx, ours, {}}.Code<uint32_t(__cdecl *)(const cRZString *)>(0x991493)(&date);
    }
    long *const zones[] = {GameAddress<long>(0x10dfc98), __timezone()};
    const long savedZones[] = {*zones[0], *zones[1]};
    for (long *zone : zones) *zone = 5 * 3600;

    using PartsFn = uint32_t(__cdecl *)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    for (const char *date : kDates) {
        if (!Parseable(date)) continue;
        Compare(ctx, std::string("time of '") + date + "'", [&](Side &side) {
            const cRZString string(date);
            side.Log("%u", side.Code<uint32_t(__cdecl *)(const cRZString *)>(0x991493)(&string));
        });
    }
    Rng rng(0x9914ee);
    for (int i = 0; i < 500; ++i) {
        const uint32_t v[] = {1 + Below(rng, 7),  1 + Below(rng, 31), 1 + Below(rng, 12), 1969 + Below(rng, 70),
                              Below(rng, 367),    Below(rng, 24),     Below(rng, 60),     Below(rng, 60)};
        Compare(ctx, "time of parts, case " + std::to_string(i), [&](Side &side) {
            side.Log("%u", side.Code<PartsFn>(0x9914ee)(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]));
        });
    }
    for (int i = 0; i < 2; ++i) *zones[i] = savedZones[i];
}

// ---- the message ----

cRZHTTPMessage *Construct(const Side &side, void *memory)
{
    return side.Code<cRZHTTPMessage *(__thiscall *)(void *)>(0x98d6c3)(memory);
}
void Destruct(const Side &side, cRZHTTPMessage *message)
{
    if (side.ours) message->cRZHTTPMessage::~cRZHTTPMessage();
    else side.ctx.Original<void(__thiscall *)(cRZHTTPMessage *)>(0x98d879)(message);
}

DIFF_TEST(WWWSystem_HTTPMessageLifetime, 0x98d6c3)
{
    const std::string path = SandboxFile("body.tmp");
    for (const bool isFile : {false, true}) {
        for (const bool hasBody : {false, true}) {
            Compare(ctx, "message lifetime", [&](Side &side) {
                Noise<cRZHTTPMessage> memory;
                cRZHTTPMessage *message = Construct(side, memory.bytes);
                side.Log("this %d", message == memory.Get());
                Dump(side, message);
                message->mHeaders.emplace_back("a header with a long name", "and a value that is long too");
                message->mHeaderText = "a text that does not fit in the string itself";
                message->mUrl.mString = message->mHeaderText;
                message->mBodyIsFile = isFile;
                if (hasBody) message->mBody = path;
                MakeFile(path);
                Destruct(side, message);
                side.Log("file left %d", FileThere(path));
                side.Log("table %d", HasTable(side, message, cRZHTTPMessage::kVTable, cRZHTTPMessage::OwnVTable()));
                RemoveFile(path);

                // On the heap, by count.
                message = Construct(side, ::operator new(sizeof(cRZHTTPMessage)));
                message->mUrl.mString = "a text that does not fit in the string itself";
                for (int i = 0; i < 3; ++i) message->AddRef();
                const auto release = side.Code<uint32_t(__thiscall *)(cRZHTTPMessage *)>(0x99108b);
                for (int i = 0; i < 3; ++i) side.Log("release %u", release(message));
            });
        }
    }
}

DIFF_TEST(WWWSystem_HTTPMessageDeleteBodyFile, 0x98e7af)
{
    const std::string path = SandboxFile("body.tmp");
    for (int i = 0; i < 6; ++i) {
        Compare(ctx, "delete body file, case " + std::to_string(i), [&](Side &side) {
            cRZHTTPMessage message;
            message.mBodyIsFile = i % 3 != 0;
            if (i % 3 != 1) message.mBody = path;
            if (i < 3) MakeFile(path);
            side.Log("%d", side.Code<bool(__thiscall *)(cRZHTTPMessage *)>(0x98e7af)(&message));
            side.Log("left %d is file %d", FileThere(path), message.mBodyIsFile);
            side.Text("body", message.mBody);
            message.mBodyIsFile = false;
            RemoveFile(path);
        });
    }
}

DIFF_TEST(WWWSystem_HTTPMessageGetHeader, 0x98f33d)
{
    const auto fill = [](cRZHTTPMessage &message) {
        message.mHeaders = {{"Date", "first date"},
                            {"Set-Cookie", "one"},
                            {"set-cookie", "two"},
                            {"date", "a second date that is a longer text"},
                            {"X-Other", ""}};
    };
    const auto run = [&](const std::string &what, auto call) {
        for (const uint32_t index : {0u, 1u, 2u}) {
            for (const bool wantValue : {true, false}) {
                Compare(ctx, what + " index " + std::to_string(index), [&](Side &side) {
                    cRZHTTPMessage message;
                    fill(message);
                    std::string value = "what was in it";
                    side.Log("%d", call(side, message, wantValue ? &value : nullptr, index));
                    side.Text("value", value);
                });
            }
        }
    };
    for (const uint32_t header : {0u, 3u, 0x34u, 0x2cu, 0x36u, 0x37u}) {
        run("header " + std::to_string(header), [header](Side &side, cRZHTTPMessage &message, std::string *value, uint32_t index) {
            return side.Code<bool(__thiscall *)(cRZHTTPMessage *, uint32_t, std::string *, uint32_t)>(0x98f33d)(&message, header,
                                                                                                              value, index);
        });
    }
    for (const char *header : {"", "DATE", "X-Other", "X-Othe", "Set-Cookie"}) {
        run(std::string("header ") + header, [header](Side &side, cRZHTTPMessage &message, std::string *value, uint32_t index) {
            const std::string name(header);
            return side.Code<bool(__thiscall *)(cRZHTTPMessage *, const std::string *, std::string *, uint32_t)>(0x98f292)(
                &message, &name, value, index);
        });
    }
}

DIFF_TEST(WWWSystem_HTTPMessageParseHeaders, 0x98ffcd)
{
    const auto check = [&ctx](const std::string &text) {
        Compare(ctx, "parse headers '" + text + "'", [&](Side &side) {
            cRZHTTPMessage message;
            message.mHeaders.emplace_back("Before", "x");
            side.Log("%u", side.Code<uint32_t(__thiscall *)(cRZHTTPMessage *, const std::string *)>(0x98ffcd)(&message, &text));
            DumpHeaders(side, message.mHeaders);
        });
    };
    for (const char *text : {"", "\r\n", "Date: now", "Date: now\r\n", "Date: now\r\nHost: here\r\n\r\n", "GET / HTTP/1.1\r\nHost: a:80\r\n",
                             "Long: one\r\n two\r\n\tthree\r\nNext:4", "Empty:\r\nNext: 1", "NoColon", ": value", "A::b", " leading: x"}) {
        check(text);
    }
    Rng rng(0x98ffcd);
    for (int i = 0; i < 3000; ++i) check(RandomText(rng, "ab: \t\r\n:", 30));
}

// ---- URLs ----

void Dump(Side &side, const cRZURL &url)
{
    side.Log("relative %d parsed %d kind %u port %u", url.mAllowRelative, url.mParsed, url.mKind, url.mPort);
    side.Text("text", url.mText);
    side.Text("scheme", url.mScheme);
    side.Text("user", url.mUser);
    side.Text("password", url.mPassword);
    side.Text("host", url.mHost);
    side.Text("path", url.mPath);
    side.Text("params", url.mParams);
    side.Text("query", url.mQuery);
    side.Text("fragment", url.mFragment);
}

const char *const kURLs[] = {
    "",
    "http://www.example.com/a/b.html?x=1&y=2#top",
    "HTTP://Example.COM:8080/",
    "https://example.com",
    "https://example.com?query",
    "http://example.com#part",
    "http://example.com;params?query#part",
    "http://host/path;params#part?query",
    "http://host/path#part;params?query",
    "http://user:password@host/path",
    "http://user@host/path",
    "http://host:/path",
    "http://host:80x/path",
    "ftp://host/dir/file.txt;type=a",
    "ftp://host",
    "ftp://me:secret@host/file",
    "file:///C:/dir/file.htm",
    "file:///C|/dir/file%20name.htm",
    "file://localhost/C:/x",
    "file:relative.htm",
    "mailto:someone@example.com",
    "news:alt.games",
    "nntp://server/group",
    "news://server/group/1",
    "irc://server:6667/channel",
    "gopher://host/x",
    "about:blank",
    "javascript:run()",
    "a b:c",
    "a-b.c+d:rest",
    ":colon",
    "URL:http://host/",
    "url:about:blank",
    "www.example.com/page",
    "ftp.example.com/file",
    "news.example.com",
    "nntp.example.com",
    "irc.example.com",
    "other.example.com",
    "../up/one.html?q",
    "//host/path",
    "//host:81/path",
    "?query",
    "#part",
    ";params",
};

std::string RandomURL(Rng &rng)
{
    std::string text = Pick(rng, kURLs);
    for (uint32_t changes = Below(rng, 4); changes > 0; --changes) {
        const uint32_t at = Below(rng, static_cast<uint32_t>(text.size()) + 1);
        switch (Below(rng, 3)) {
        case 0: text.insert(at, 1, "/:?#;@.%8A +\xe9"[Below(rng, 13)]); break;
        case 1:
            if (at < text.size()) text.erase(at, 1);
            break;
        default: text.insert(at, Pick(rng, {"://", "//", ":80", "www."})); break;
        }
    }
    return text;
}

bool HasLongNumber(const std::string &text)
{
    size_t run = 0;
    for (const char c : text) {
        run = c >= '0' && c <= '9' ? run + 1 : 0;
        if (run > 15) return true;
    }
    return false;
}

struct SideURL {
    Side &side;
    Noise<cRZURL> memory;
    cRZURL *url;
    SideURL(Side &on, const std::string &text) : side(on)
    {
        const cRZString string(text);
        url = side.Code<cRZURL *(__thiscall *)(void *, const cRZString *)>(0x992960)(memory.bytes, &string);
    }
    ~SideURL() { side.Code<void(__thiscall *)(cRZURL *)>(0x974c5d)(url); }
};

DIFF_TEST(WWWSystem_URLParse, 0x993e3f)
{
    uint32_t kinds[10] = {};
    const auto check = [&](const std::string &text, bool allowRelative) {
        if (HasLongNumber(text)) return;
        Compare(ctx, "url '" + text + "'", [&](Side &side) {
            SideURL made(side, text);
            cRZURL &url = *made.url;
            side.Log("this %d", made.url == made.memory.Get());
            Dump(side, url);
            url.mAllowRelative = allowRelative;
            side.Log("kind %u", side.Code<uint32_t(__thiscall *)(cRZURL *)>(0x9935e1)(&url));
            Dump(side, url);
            ++kinds[url.mKind];
            url.mPath.mString += "+"; // kept when the text was parsed already
            cRZString *path = side.Code<cRZString *(__thiscall *)(cRZURL *)>(0x993324)(&url);
            side.Log("the member %d", path == &url.mPath);
            side.Text("path", *path);
            cRZString rest(text);
            side.Log("parse %d", side.Code<bool(__thiscall *)(cRZURL *, cRZString *)>(0x993e3f)(&url, &rest));
            side.Text("rest", rest);
            Dump(side, url);
        });
    };
    for (const char *text : kURLs) {
        check(text, true);
        check(text, false);
    }
    check("http://host:123456789012345/", true);
    Rng rng(0x993e3f);
    for (int i = 0; i < 4000; ++i) check(RandomURL(rng), Below(rng, 2) != 0);
    for (const uint32_t kind : {0u, 1u, 2u, 3u, 4u, 5u, 7u, 8u, 9u}) {
        if (kinds[kind] == 0) ctx.Fail("no URL of kind %u", kind);
    }
}

// Each step on its own, on members that hold something and with every kind.
// The parser object of 0x9777e4: 0x9929fa (no text yet), 0x9944c1 (SetText) and 0x99357c (GetHost).
DIFF_TEST(WWWSystem_URLDefault, 0x9929fa)
{
    for (const char *text : {"http://www.host.com:81/path?a#b", "www.host.com/path", "no scheme", ""}) {
        Compare(ctx, std::string("default URL ") + text, [&](Side &side) {
            Noise<cRZURL> memory;
            auto *url = side.Code<cRZURL *(__thiscall *)(void *)>(0x9929fa)(memory.bytes);
            side.Log("this %d", url == memory.Get());
            const auto host = side.Code<cRZString *(__thiscall *)(cRZURL *)>(0x99357c);
            const auto dump = [&] {
                side.Log("relative %d parsed %d kind %u port %u", url->mAllowRelative, url->mParsed, url->mKind, url->mPort);
                for (const cRZString *part : {&url->mText, &url->mScheme, &url->mUser, &url->mPassword, &url->mHost, &url->mPath, &url->mParams,
                                              &url->mQuery, &url->mFragment}) {
                    side.Text("part", *part);
                }
            };
            dump();
            const cRZString first(text), second("ftp://other/file");
            for (const cRZString *given : {&first, &second, &first}) {
                side.Code<void(__thiscall *)(cRZURL *, const cRZString *, bool)>(0x9944c1)(url, given, given != &second);
                dump();
                side.Text("host", *host(url));
                side.Text("host", *host(url));
                dump();
            }
            side.Code<void(__thiscall *)(cRZURL *)>(0x974c5d)(url);
        });
    }
}

DIFF_TEST(WWWSystem_URLSteps, 0x993bc2)
{
    using StepFn = bool(__thiscall *)(cRZURL *, cRZString *);
    Rng rng(0x993bc2);
    for (const uint32_t rva : {0x993898u, 0x9943e6u, 0x993bc2u, 0x994105u, 0x993f8du, 0x99404fu, 0x994362u, 0x9943c3u}) {
        for (int i = 0; i < 1200; ++i) {
            const uint32_t kind = Below(rng, 10);
            std::string text = RandomURL(rng);
            if (Below(rng, 2) != 0) { // what the steps before leave
                const size_t slashes = text.find("//");
                if (slashes != std::string::npos) text.erase(0, slashes + (Below(rng, 2) != 0 ? 0 : 2));
            }
            if (Below(rng, 8) == 0) text = Pick(rng, {"/C:", "/C:/", "/C:/x", "/1:/x", "C:/x", "/", ""});
            if (HasLongNumber(text)) continue;
            const bool allowRelative = Below(rng, 2) != 0;
            const char *host = Pick(rng, {"localhost", "old host", ""});
            char what[32];
            std::snprintf(what, sizeof what, "step 0x%x kind %u '", rva, kind);
            Compare(ctx, what + text + "'", [&](Side &side) {
                SideURL made(side, "the text");
                cRZURL &url = *made.url;
                url.mAllowRelative = allowRelative;
                url.mKind = kind;
                url.mPort = 7;
                for (cRZString *part : {&url.mScheme, &url.mUser, &url.mPassword, &url.mPath, &url.mParams, &url.mQuery,
                                        &url.mFragment}) {
                    part->mString = "old";
                }
                url.mHost.mString = host;
                cRZString rest(text);
                side.Log("%d", side.Code<StepFn>(rva)(&url, &rest));
                side.Text("rest", rest);
                Dump(side, url);
            });
        }
    }
}

DIFF_TEST(WWWSystem_URLPaths, 0x99326b)
{
    const char *const paths[] = {"", "/", "/C|/dir/a%20b.htm", "/C|", "C|/x", "/C:/x\\y", "%", "%4", "%41", "%4g", "%g4", "%zz%", "a%2fb",
                                 "100%25", "%00x", "%E9t%e9", "a/b:c\\d", "%\xe9" "1x", "/c%7C/x"};
    using TextFn = bool(__cdecl *)(const cRZString *, cRZString *);
    using SeparatorFn = bool(__cdecl *)(cRZString *, int32_t, int32_t);
    const auto check = [&](const std::string &path) {
        for (const uint32_t rva : {0x993145u, 0x99326bu}) {
            Compare(ctx, "path '" + path + "'", [&](Side &side) {
                cRZString in(path);
                cRZString out("old");
                side.Log("%d", side.Code<TextFn>(rva)(&in, &out));
                side.Text("in", in);
                side.Text("out", out);
                side.Log("in place %d", side.Code<TextFn>(rva)(&in, &in));
                side.Text("in", in);
            });
        }
        for (int32_t from = -1; from < 4; ++from) {
            for (int32_t to = -1; to < 4; ++to) {
                Compare(ctx, "separators '" + path + "'", [&](Side &side) {
                    cRZString text(path);
                    side.Log("%d", side.Code<SeparatorFn>(0x992ca6)(&text, from, to));
                    side.Text("text", text);
                });
            }
        }
    };
    for (const char *path : paths) check(path);
    Rng rng(0x993145);
    for (int i = 0; i < 300; ++i) check(RandomText(rng, "%4aZg/|\\:", 12));
}

// ---- the parts of a URL, and URLs relative to another ----

using PartFn = cRZString *(__thiscall *)(cRZURL *);
using SetPartFn = void(__thiscall *)(cRZURL *, const cRZString *);
constexpr uint32_t kPartGetters[] = {0x99351a, 0x993643, 0x993453, 0x99357c, 0x993324, 0x9933ee, 0x9934b5, 0x993389};

DIFF_TEST(WWWSystem_URLParts, 0x99351a)
{
    // Each getter first on a URL not parsed yet, then on one that is, whose parts were changed since.
    for (const char *text : kURLs) {
        for (const uint32_t rva : kPartGetters) {
            Compare(ctx, "part of '" + std::string(text) + "'", [&](Side &side) {
                SideURL made(side, text);
                for (const char *change : {"", "+"}) {
                    for (cRZString *part : {&made.url->mScheme, &made.url->mUser, &made.url->mPassword, &made.url->mHost,
                                            &made.url->mPath, &made.url->mParams, &made.url->mQuery, &made.url->mFragment}) {
                        part->mString += change;
                    }
                    const cRZString *part = side.Code<PartFn>(rva)(made.url);
                    side.Log("member at %u", static_cast<uint32_t>(reinterpret_cast<uintptr_t>(part) - reinterpret_cast<uintptr_t>(made.url)));
                    side.Text("part", *part);
                    Dump(side, *made.url);
                }
            });
        }
        Compare(ctx, "relative '" + std::string(text) + "'", [&](Side &side) {
            SideURL made(side, text);
            const auto isRelative = side.Code<bool(__thiscall *)(cRZURL *)>(0x9936a5);
            side.Log("%d", isRelative(made.url));
            Dump(side, *made.url);
            made.url->mKind = cRZURL::kRelative; // kept: it is parsed, or, where that failed, parsed again
            side.Log("%d", isRelative(made.url));
            const cRZString string(text);
            side.Log("%d", side.Code<bool(__cdecl *)(const cRZString *)>(0x99370b)(&string));
        });
    }
}

DIFF_TEST(WWWSystem_URLSetParts, 0x99451e)
{
    for (const uint32_t rva : {0x99451eu, 0x994547u, 0x9944f5u, 0x994531u, 0x994495u, 0x9944dfu, 0x994508u, 0x9944abu}) {
        for (const char *text : {"", "a part", "a part that does not fit in the string itself"}) {
            Compare(ctx, "set part " + std::to_string(rva), [&](Side &side) {
                SideURL made(side, "http://me:secret@host:81/path;a?b#c");
                side.Code<bool(__thiscall *)(cRZURL *)>(0x9936a5)(made.url);
                const cRZString part(text);
                side.Code<SetPartFn>(rva)(made.url, &part);
                Dump(side, *made.url);
            });
        }
    }
}

DIFF_TEST(WWWSystem_URLAssign, 0x992a6e)
{
    for (const char *text : {"http://host:81/a/path/that/is/long/enough.html;a?b#c", "", "about:blank"}) {
        for (const bool parsed : {false, true}) {
            Compare(ctx, std::string("assign ") + text, [&](Side &side) {
                SideURL from(side, text);
                from.url->mUser.mString = "me";
                from.url->mPassword.mString = "secret";
                from.url->mAllowRelative = !parsed;
                if (parsed) side.Code<PartFn>(0x99357c)(from.url);
                SideURL to(side, "ftp://other/file");
                side.Code<PartFn>(0x99357c)(to.url);
                const auto assign = side.Code<cRZURL *(__thiscall *)(cRZURL *, const cRZURL *)>(0x992a6e);
                side.Log("%d", assign(to.url, from.url) == to.url);
                Dump(side, *to.url);
                side.Log("%d", assign(to.url, to.url) == to.url);
                Dump(side, *to.url);
                Dump(side, *from.url);
            });
        }
    }
}

DIFF_TEST(WWWSystem_URLBuildText, 0x993755)
{
    const auto check = [&](const std::string &text, bool allowRelative, const char *user, const char *password, uint32_t kind) {
        if (HasLongNumber(text)) return;
        Compare(ctx, "build '" + text + "'", [&](Side &side) {
            SideURL made(side, text);
            made.url->mAllowRelative = allowRelative;
            const auto build = side.Code<bool(__thiscall *)(cRZURL *)>(0x993755);
            side.Log("%d", build(made.url));
            Dump(side, *made.url);
            made.url->mParsed = true;
            made.url->mKind = kind;
            made.url->mUser.mString = user;
            made.url->mPassword.mString = password;
            side.Log("%d", build(made.url));
            Dump(side, *made.url);
        });
    };
    for (const char *text : kURLs) {
        for (const uint32_t kind : {2u, 6u}) {
            check(text, true, "", "", kind);
            check(text, false, "me", "", kind);
            check(text, true, "", "secret", kind);
            check(text, true, "me", "secret", kind);
        }
    }
    check("http://host:4294967295/x", true, "", "", 2);
    Rng rng(0x993755);
    for (int i = 0; i < 500; ++i) check(RandomURL(rng), Below(rng, 2) != 0, "me", "secret", Below(rng, 10));
}

DIFF_TEST(WWWSystem_URLRemoveDotSegments, 0x992b2b)
{
    const auto check = [&](const std::string &path) {
        Compare(ctx, "dots '" + path + "'", [&](Side &side) {
            cRZString text(path);
            side.Log("%d", side.Code<bool(__cdecl *)(cRZString *)>(0x992b2b)(&text));
            side.Text("text", text);
        });
    };
    for (const char *path : {"", ".", "..", "...", "/", "/.", "/..", "./", "../", "a.", "a/.", "a/..", "/a/.", "/a/..", "a/b/..", "/a/b/..",
                             "/a..", "/a/...", "./a", "a/./b", "a/././b", "a./b", "a/../b", "/../a", "/../../a", "/a/../b", "/a/b/../../c",
                             "../a/b", "../../a", "a/b/c/../../../d", "a/b.../c", "/.../a", "/a/b/../..", "a//../b", "/a/long/path/../with/./dots/.."}) {
        check(path);
    }
    Rng rng(0x992b2b);
    for (int i = 0; i < 4000; ++i) check(RandomText(rng, "a../b/.", 16));
}

DIFF_TEST(WWWSystem_URLResolve, 0x992d46)
{
    const char *const relatives[] = {"", "b.html", "/b.html", "../b.html", "./b.html", "../../../b.html", "?q", "#f", ";p", ";p?q", "?q#f",
                                     "b.html?q#f", "//other/b.html", "//other", "//other:82", "//you:word@other/x", "http://full/url",
                                     "mailto:me@host", "a:b", "dir/", "..", "."};
    const char *const bases[] = {"", "http://host/dir/a.html", "http://host/dir/sub/a.html;p1?q1#f1", "http://host:81", "http://host/a?q1",
                                 "http://me:secret@host/dir/a.html", "https://host/a#f1", "ftp://host/dir/file", "file:///C:/dir/a.htm",
                                 "host/dir/a.html", "a.html", "mailto:me@host"};
    using ResolveFn = bool(__thiscall *)(cRZURL *, const cRZString *, const void *);
    const auto check = [&](const std::string &text, const std::string &base) {
        if (HasLongNumber(text) || HasLongNumber(base)) return;
        for (const uint32_t rva : {0x992d46u, 0x992d1cu}) {
            for (const bool noBase : {false, true}) {
                if (noBase && !base.empty()) continue;
                Compare(ctx, "resolve '" + text + "' on '" + base + "'", [&](Side &side) {
                    SideURL made(side, "irc://old:secret@before:7/path;p?q#f");
                    side.Code<PartFn>(0x99357c)(made.url);
                    made.url->mHost.mString = "old host";
                    made.url->mPort = 7;
                    made.url->mUser.mString = "old user";
                    made.url->mPassword.mString = "old password";
                    const cRZString string(text), baseString(base);
                    SideURL baseURL(side, base);
                    const void *on = &baseString;
                    if (rva == 0x992d1c) on = baseURL.url;
                    if (noBase) on = nullptr;
                    side.Log("%d", side.Code<ResolveFn>(rva)(made.url, &string, on));
                    Dump(side, *made.url);
                    Dump(side, *baseURL.url);
                    side.Text("given", string);
                    side.Text("base", baseString);
                    side.Log("kind %u", side.Code<uint32_t(__thiscall *)(cRZURL *)>(0x9935e1)(made.url));
                    Dump(side, *made.url);
                });
            }
        }
    };
    for (const char *base : bases) {
        for (const char *text : relatives) check(text, base);
    }
    // Every part on its own, there or not, in the text and in the base.
    for (uint32_t bits = 0; bits < 1u << 10; ++bits) {
        const auto url = [](uint32_t parts, const char *start, const char *name) {
            return std::string((parts & 1) != 0 ? start : "") + ((parts & 2) != 0 ? std::string("/dir/") + name : "") +
                   ((parts & 4) != 0 ? std::string(";") + name : "") + ((parts & 8) != 0 ? std::string("?") + name : "") +
                   ((parts & 16) != 0 ? std::string("#") + name : "");
        };
        check(url(bits & 31, "//relative:82", "r"), url(bits >> 5, "http://base:81", "b"));
    }
    Rng rng(0x992d46);
    for (int i = 0; i < 2000; ++i) check(RandomURL(rng), RandomURL(rng));
}

} // namespace
