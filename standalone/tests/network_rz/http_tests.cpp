// HTTP messages (headers, status line, dates, base64, lists), URLs, cookies and multipart forms. Nothing is sent: every
// input is a text written here.
#include "areas.h"

#include "rz/cRZHTTPCookies.h"
#include "rz/cRZHTTPMessage.h"
#include "rz/cRZHTTPUrl.h"
#include "rz/cRZString.h"
#include "ts/cTSWebService.h"

#ifdef SetPort // the print spooler's macro, out of the windows headers
#undef SetPort
#endif

#include <cstdint>
#include <string>

namespace golden {
namespace {

std::string Join(const std::string *parts, uint32_t count)
{
    std::string all;
    for (uint32_t i = 0; i < count; ++i) all += "[" + parts[i] + "]";
    return all;
}

std::string Fields(const cRZHTTPMessage &message)
{
    std::string all;
    for (const auto &[name, value] : message.mHeaders) all += "[" + name + "=" + value + "]";
    return all;
}

// The index-th value of a header, or "-" without one.
std::string Header(cRZHTTPMessage &message, uint32_t header, uint32_t index = 0)
{
    std::string value = "unset";
    return message.GetHeader(header, &value, index) ? value : "-";
}

std::string Base64(const std::string &data)
{
    std::string text(data.size() * 2 + 8, '#');
    uint32_t length = 0;
    rzhttp::EncodeBase64(reinterpret_cast<const uint8_t *>(data.data()), static_cast<uint32_t>(data.size()),
                         text.data(), &length);
    text.resize(length);
    return text;
}

// A date's parts as "format weekday day month year h:m:s yday", or "no" for a text in none of the formats.
std::string Date(const char *text)
{
    const cRZString date(text);
    uint32_t weekday, day, month, year, yearDay, hour, minute, second;
    if (!rzhttp::ParseDate(&date, &weekday, &day, &month, &year, &yearDay, &hour, &minute, &second)) return "no";
    cRZString out;
    out.Sprintf("%u %u %u %u %u %u:%u:%u %u", rzhttp::ClassifyDate(&date), weekday, day, month, year, hour, minute,
                second, yearDay);
    return out.mString;
}

uint32_t Time(const char *text)
{
    const cRZString date(text);
    return rzhttp::TimeFromDate(&date);
}

// A URL as "kind scheme|user|password|host|port|path|params|query|fragment".
std::string Parts(cRZURL &url)
{
    const uint32_t kind = url.GetKind();
    return std::to_string(kind) + " " + url.GetScheme()->mString + "|" + url.GetUser()->mString + "|" +
           url.GetPassword()->mString + "|" + url.GetHost()->mString + "|" + std::to_string(url.GetPort()) + "|" +
           url.GetPath()->mString + "|" + url.GetParams()->mString + "|" + url.GetQuery()->mString + "|" +
           url.GetFragment()->mString;
}

std::string Parse(const char *text)
{
    const cRZString source(text);
    cRZURL url(&source);
    return Parts(url);
}

std::string Resolve(const char *text, const char *base)
{
    const cRZString relative(text), from(base);
    cRZURL url;
    url.Resolve(&relative, &from);
    url.GetKind();
    return url.mText.mString;
}

std::string Decode(const char *text)
{
    const cRZString source(text);
    cRZString out;
    rzurl::PercentDecode(&source, &out);
    return out.mString;
}

std::string Dots(const char *path)
{
    cRZString text(path);
    rzurl::RemoveDotSegments(&text);
    return text.mString;
}

void MethodAndHeaderNames(Test &t)
{
    t.Equal("GET", std::string(rzhttp::MethodName(rzhttp::kMethodGet)), "GET");
    t.Equal("UNLINK", std::string(rzhttp::MethodName(rzhttp::kMethodUnlink)), "UNLINK");
    t.True("method 0 has no name", rzhttp::MethodName(0) == nullptr);
    t.True("method 11 has no name", rzhttp::MethodName(11) == nullptr);
    t.Equal("first header", std::string(rzhttp::HeaderName(1)), "Cache-Control");
    t.Equal("Content-Length", std::string(rzhttp::HeaderName(rzhttp::kHeaderContentLength)), "Content-Length");
    t.Equal("last header", std::string(rzhttp::HeaderName(rzhttp::kLastHeader)), "Cookie");
    t.True("past the last header", rzhttp::HeaderName(rzhttp::kLastHeader + 1) == nullptr);
}

void MethodsFromText(Test &t)
{
    t.Equal("POST", rzhttp::MethodFromText("POST", 0xffffffff), 4u);
    t.Equal("case matters", rzhttp::MethodFromText("post", 0xffffffff), 0u);
    t.Equal("a prefix of 3", rzhttp::MethodFromText("DELETE", 3), 6u);
    t.Equal("the first that agrees", rzhttp::MethodFromText("P", 1), 4u);
    const cRZString link("LINK");
    t.Equal("string", rzhttp::MethodFromString(&link), 9u);
}

void SplitsLists(Test &t)
{
    std::string parts[4];
    const std::string plain = "a, b ,\tc";
    uint32_t count = rzhttp::SplitList(&plain, parts, 4, false, ',', true);
    t.Equal("count", count, 3u);
    t.Equal("trimmed", Join(parts, count), "[a][b][c]");

    const std::string quoted = "x=\"1;2\";y";
    count = rzhttp::SplitList(&quoted, parts, 4, true, ';', false);
    t.Equal("quotes guard the separator", Join(parts, count), "[x=1;2][y]");

    count = rzhttp::SplitList(&plain, parts, 2, false, ',', false);
    t.Equal("stops at the room", count, 2u);
    t.Equal("parts as they are", Join(parts, count), "[a][ b ]");

    const std::string empty;
    t.Equal("empty text", rzhttp::SplitList(&empty, parts, 4, false, ',', true), 0u);
    const std::string quotes = "\"\"";
    count = rzhttp::SplitList(&quotes, parts, 4, true, ',', false);
    t.Equal("quotes alone count nothing", count, 0u);
    t.Equal("but give the text", parts[0], "\"\"");
}

void ParsesHeaderBlock(Test &t)
{
    cRZHTTPMessage message;
    const std::string text = "HTTP/1.1 200 OK\r\nContent-Length: 12\r\nContent-Type:\ttext/xml\r\n\r\n";
    t.Equal("fields", message.ParseHeaders(&text), 3u);
    t.Equal("list", Fields(message), "[HTTP/1.1 200 OK=][Content-Length=12][Content-Type=text/xml]");
    t.Equal("length", Header(message, rzhttp::kHeaderContentLength), "12");
    t.Equal("status", message.GetStatusCode(), 200u);
}

void HeadersFoldAndRepeat(Test &t)
{
    cRZHTTPMessage message;
    const std::string text = "Set-Cookie: a=1\r\n;b=2\r\nset-cookie: c=3\r\nCache-Control: no-cache,\r\n private\r\nVia: 1,\r\n\t2\r\n";
    message.ParseHeaders(&text);
    t.Equal("first cookie", Header(message, rzhttp::kHeaderSetCookie, 0), "a=1");
    t.Equal("second cookie", Header(message, rzhttp::kHeaderSetCookie, 1), "c=3");
    t.Equal("no third", Header(message, rzhttp::kHeaderSetCookie, 2), "-");
    t.Equal("a space continues the line", Header(message, rzhttp::kHeaderCacheControl), "no-cache,private");
    // A line that starts with a tab ends the field before it, and is lost.
    t.Equal("a tab does not", Header(message, 7), "1,");
    std::string value = "stale";
    const std::string name = "CACHE-CONTROL", missing = "Host";
    t.True("any case", message.GetHeaderByName(&name, &value, 0));
    t.True("a missing one", !message.GetHeaderByName(&missing, &value, 0));
    t.Equal("is emptied", value, "");
    t.True("number outside the table", !message.GetHeader(0x40, &value, 0));
}

void MalformedHeaders(Test &t)
{
    cRZHTTPMessage message;
    const std::string text = ": nameless\r\nNo colon here\r\nTrailing: ";
    message.ParseHeaders(&text);
    t.Equal("a nameless line and an open value are dropped", Fields(message), "[No colon here=]");
    cRZHTTPMessage unended;
    const std::string last = "A: 1\nB: http://x:80/";
    unended.ParseHeaders(&last);
    t.Equal("a colon inside a value stays", Fields(unended), "[A=1][B=http://x:80/]");
}

void RemovesHeaders(Test &t)
{
    cRZHTTPMessage message;
    const std::string text = "Via: a\r\nHost: h\r\nVIA: b\r\nVia: c\r\n";
    message.ParseHeaders(&text);
    t.True("the second Via", message.RemoveHeader(7, 1));
    t.Equal("left", Fields(message), "[Via=a][Host=h][Via=c]");
    t.True("no third", !message.RemoveHeader(7, 2));
    t.True("unknown number", !message.RemoveHeader(99, 0));
}

void StatusLines(Test &t)
{
    const auto read = [](const char *line) {
        cRZHTTPMessage message;
        const std::string text = std::string(line) + "\r\n";
        message.ParseHeaders(&text);
        int32_t major = 7, minor = 7;
        message.GetVersion(&major, &minor);
        return std::to_string(major) + "." + std::to_string(minor) + " " + std::to_string(message.GetStatusCode());
    };
    t.Equal("1.0", read("HTTP/1.0 404 Not Found"), "1.0 404");
    t.Equal("1.1", read("HTTP/1.1 302 Found"), "1.1 302");
    t.Equal("not HTTP", read("ICY/1.1 200 OK"), "0.0 200");
    t.Equal("letters for digits", read("HTTP/x.y abc"), "0.0 0");
    t.Equal("no code", read("HTTP/1.1"), "1.1 0");
    cRZHTTPMessage none;
    t.Equal("no fields", none.GetStatusCode(), 0u);
}

void ParsesDates(Test &t)
{
    t.Equal("RFC 1123", Date("Sun, 06 Nov 1994 08:49:37 GMT"), "1 7 6 11 1994 8:49:37 311");
    t.Equal("RFC 1123 with dashes", Date("Sun, 06-Nov-1994 08:49:37 GMT"), "1 7 6 11 1994 8:49:37 311");
    t.Equal("RFC 850", Date("Sunday, 06-Nov-94 08:49:37 GMT"), "2 7 6 11 1994 8:49:37 311");
    t.Equal("RFC 850, four digits", Date("Thursday, 01-Jan-2032 23:59:58 GMT"), "3 4 1 1 2032 23:59:58 3");
    // The original blanks a digit of the minutes (its second colon is one further on).
    t.Equal("asctime", Date("Sun Nov  6 08:49:37 1994"), "4 7 6 11 1994 8:4:0 311");
}

void DateEdges(Test &t)
{
    t.Equal("year 49", Date("Monday, 01-Feb-49 00:00:00 GMT"), "2 1 1 2 2049 0:0:0 33");
    t.Equal("year 50", Date("Monday, 01-Feb-50 00:00:00 GMT"), "2 1 1 2 1950 0:0:0 33");
    // A leap year's extra day is counted even in February.
    t.Equal("leap February", Date("Sunday, 29-Feb-04 01:02:03 GMT"), "2 7 29 2 2004 1:2:3 62");
    t.Equal("1900 is no leap year", Date("Mon, 31 Dec 1900 00:00:00 GMT"), "1 1 31 12 1900 0:0:0 366");
    t.Equal("unknown month", Date("Sun, 06 Xyz 1994 08:49:37 GMT"), "1 7 6 0 1994 8:49:37 7");
    t.Equal("too short", Date("Sun, 06 Nov 1994 08:49:37"), "no");
    t.Equal("too long", Date("Sunday, 06-November-1994 08:49:37 GMT, roughly speaking"), "no");
    t.Equal("no date at all", Date("tomorrow"), "no");
    t.Equal("empty", Date(""), "no");
    t.Equal("month names", rzhttp::MonthNumber("dEc"), 12u);
    t.Equal("no month", rzhttp::MonthNumber("December"), 0u);
    t.Equal("short weekday", rzhttp::WeekdayNumber("tue", false), 2u);
    t.Equal("full weekday", rzhttp::WeekdayNumber("Saturday", true), 6u);
    t.Equal("short asked as full", rzhttp::WeekdayNumber("Sat", true), 0u);
}

void DateTimes(Test &t)
{
    // Summer time is claimed for every date, so even in UTC the answer is an hour early.
    t.Equal("1994", Time("Sun, 06 Nov 1994 08:49:37 GMT"), 784111777u - 3600u);
    t.Equal("leap day 2000", Time("Tue, 29 Feb 2000 12:00:00 GMT"), 951825600u - 3600u);
    t.Equal("new year 2030", Time("Tue, 01 Jan 2030 00:00:00 GMT"), 1893456000u - 3600u);
    t.Equal("not a date", Time("yesterday"), 0u);
    t.Equal("parts", rzhttp::TimeFromParts(4, 1, 1, 1970, 1, 1, 0, 0), 0u);
    t.Equal("day rolls over", rzhttp::TimeFromParts(4, 32, 1, 1970, 1, 1, 0, 0), 31u * 86400u);
}

void Base64Lengths(Test &t)
{
    t.Equal("empty", Base64(""), "");
    t.Equal("one byte", Base64("M"), "TQ==");
    t.Equal("two bytes", Base64("Ma"), "TWE=");
    t.Equal("three bytes", Base64("Man"), "TWFu");
    t.Equal("high bytes", Base64(std::string("\xff\xfe\xfd\xfc", 4)), "//79/A==");
}

void Base64Lines(Test &t)
{
    const std::string line(57, 'a');
    const std::string one = Base64(line), two = Base64(line + line + "a");
    t.Equal("a full line ends with a break", one.size(), size_t{77});
    t.Equal("break", one.back(), '\n');
    t.Equal("two lines and a rest", two.size(), size_t{77 + 77 + 4});
    t.Equal("second break", two[153], '\n');
    t.Equal("rest", two.substr(154), "YQ==");
}

void UrlsInParts(Test &t)
{
    t.Equal("all parts", Parse("HTTP://Host.example:8080/a/b.htm;p=1?q=2#top"),
            "2 http|||Host.example|8080|/a/b.htm|;p=1|?q=2|#top");
    t.Equal("no path", Parse("http://host"), "2 http|||host|0|/|||");
    t.Equal("query without slash", Parse("https://host?x=1"), "3 https|||host|0|||?x=1|");
    t.Equal("fragment before query", Parse("http://h/p#f?q"), "2 http|||h|0|/p|||#f?q");
    t.Equal("URL: prefix", Parse("URL:http://h/x"), "2 http|||h|0|/x|||");
    t.Equal("ftp", Parse("ftp://h/dir/file;type=i"), "5 ftp|||h|0|/dir/file|;type=i||");
    t.Equal("news", Parse("news://group"), "7 news||||0|//group|||");
}

void UrlsOddOnes(Test &t)
{
    // The original takes the "//" away with the user name, and loses a mailto address altogether.
    t.Equal("user info", Parse("http://bob:secret@host/x"), "2 http|//bob|secret||0|host/x|||");
    t.Equal("mailto", Parse("mailto:a@b.example"), "0 mailto||||0||||");
    t.Equal("file", Parse("file:///C:/dir/a%20b.txt"), "4 file||||0|C:/dir/a%20b.txt|||");
    t.Equal("relative", Parse("dir/page.htm?x"), "9 ||||0|dir/page.htm||?x|");
    t.Equal("other scheme", Parse("urn:thing:1"), "1 urn||||0|thing:1|||");
    t.Equal("a long port is cut", Parse("http://h:1234567890123456789/x"),
            "2 http|||h|2147483647|/x|||");
    cRZURL empty;
    const cRZString typed("www.example.net/a");
    empty.SetText(&typed, true);
    t.Equal("a typed host name", Parts(empty), "2 |||www.example.net|0|/a|||");
    const cRZString relative("b.htm");
    t.True("no scheme is relative", rzurl::IsRelative(&relative));
    const cRZString absolute("http://h/");
    t.True("a scheme is not", !rzurl::IsRelative(&absolute));
}

void UrlsResolve(Test &t)
{
    t.Equal("sibling", Resolve("b.htm", "http://host/dir/a.htm"), "http://host/dir/b.htm");
    t.Equal("up one", Resolve("../c", "http://host/dir/sub/a"), "http://host/dir/c");
    t.Equal("from the root", Resolve("/x", "http://host:81/dir/a"), "http://host:81/x");
    t.Equal("query only", Resolve("?n=1", "http://host/a.htm"), "http://host/a.htm?n=1");
    t.Equal("absolute", Resolve("ftp://other/y", "http://host/a"), "ftp://other/y");
    t.Equal("no text", Resolve("", "http://host/a"), "http://host/a");
}

void UrlsBuildAndAssign(Test &t)
{
    const cRZString source("http://host/a");
    cRZURL url(&source);
    url.GetKind();
    const cRZString scheme("https"), host("secure"), path("/b"), query("?c"), fragment("#d"), params(";e");
    url.SetScheme(&scheme);
    url.SetHost(&host);
    url.SetPath(&path);
    url.SetParams(&params);
    url.SetQuery(&query);
    url.SetFragment(&fragment);
    url.SetPort(443);
    t.True("built", url.BuildText());
    t.Equal("text", url.mText.mString, "https://secure:443/b;e?c#d");

    const cRZString user("u"), password("p");
    url.SetUser(&user);
    url.SetPassword(&password);
    url.BuildText();
    // The original writes the user's name where the password belongs.
    t.Equal("with a user", url.mText.mString, "https://u:u@secure:443/b;e?c#d");

    cRZURL copy;
    copy = url;
    t.Equal("copy's text", copy.mText.mString, url.mText.mString);
    t.Equal("copy's port", copy.GetPort(), 443u);
}

void PercentAndPaths(Test &t)
{
    t.Equal("escapes", Decode("a%41%7a%20"), "aAz ");
    t.Equal("bad digits give a space", Decode("x%G1y"), "x y");
    t.Equal("cut short", Decode("100%4"), "100%4");
    t.Equal("dot segments", Dots("/a/./b/../c"), "/a/c");
    t.Equal("one of two dots stays", Dots("a/././b"), "a/./b");
    t.Equal("above the root", Dots("/../x"), "/x");
    t.Equal("trailing parent", Dots("/a/b/.."), "/a/");
    const cRZString url("/C|/dir/a%20b.htm");
    cRZString path;
    rzurl::FileURLToPath(&url, &path);
    t.Equal("file URL", path.mString, "C:\\dir\\a b.htm");
    cRZString separators("a/b/c");
    rzurl::ReplaceSeparators(&separators, rzurl::kSlash, rzurl::kColon);
    t.Equal("colons", separators.mString, "a:b:c");
}

// A manager that is never started reads and writes no file.
std::string CookieHeader(cRZCookieManager &manager, const char *url)
{
    const cRZString text(url);
    std::string header = "stale";
    return manager.GetCookieHeader(&text, &header) ? header : "-";
}

bool SetCookie(cRZCookieManager &manager, const std::string &header, const char *url)
{
    const cRZString text(url);
    return manager.SetCookie(&header, &text);
}

void CookiesMatch(Test &t)
{
    cRZCookieManager manager;
    t.True("kept", SetCookie(manager, "id=7", "http://www.site.example/shop/"));
    t.Equal("sent below the path", CookieHeader(manager, "http://www.site.example/shop/cart"), "id=7");
    t.Equal("same domain, other host", CookieHeader(manager, "http://img.site.example/shop/"), "id=7");
    t.Equal("other path", CookieHeader(manager, "http://www.site.example/blog/"), "-");
    t.Equal("other domain", CookieHeader(manager, "http://www.other.example/shop/"), "-");

    t.True("replaced", SetCookie(manager, "id=8", "http://www.site.example/shop/"));
    t.Equal("new value", CookieHeader(manager, "http://www.site.example/shop/"), "id=8");
    cRZCookie cookies[4];
    uint32_t count = 4;
    manager.GetCookies(cookies, &count);
    t.Equal("one cookie", count, 1u);
    t.Equal("domain from the URL", cookies[0].mDomain, ".site.example");
    t.Equal("text completed", cookies[0].mText, "id=8;  domain=.site.example; path=/shop/");
    manager.Clear();
    t.Equal("cleared", CookieHeader(manager, "http://www.site.example/shop/"), "-");
}

void CookiesRefused(Test &t)
{
    cRZCookieManager manager;
    t.True("empty header", !SetCookie(manager, "", "http://www.site.example/"));
    t.True("foreign domain", !SetCookie(manager, "a=1; domain=other.example; path=/", "http://www.site.example/"));
    t.True("top-level domain", !SetCookie(manager, "a=1; domain=.example; path=/", "http://www.site.example/"));
    t.True("two names below", !SetCookie(manager, "a=1; domain=.site.example; path=/", "http://a.b.site.example/"));
    t.True("past date", !SetCookie(manager, "a=1; expires=Thu, 01 Jan 1998 00:00:00 GMT", "http://www.site.example/"));
    t.True("discard", !SetCookie(manager, "a=1; Discard", "http://www.site.example/"));
    uint32_t count = 4;
    cRZCookie cookies[4];
    manager.GetCookies(cookies, &count);
    t.Equal("nothing kept", count, 0u);
}

void CookiesAttributes(Test &t)
{
    cRZCookieManager manager;
    cRZCookie cookie;
    cookie.mText = "k=v; Comment=hi; Domain=site.example; Path=/p; Secure; Version=1; Max-Age=100000; Port=\"80,8080\"";
    t.True("parsed", manager.ParseCookie(&cookie, nullptr));
    t.Equal("pairs", cookie.mPairs.size(), size_t{8});
    t.Equal("name", cookie.mPairs[0].first, "k");
    t.Equal("comment", cookie.mComment, "hi");
    t.Equal("dot added", cookie.mDomain, ".site.example");
    t.Equal("path", cookie.mPath, "/p");
    t.Equal("secure", cookie.mSecure, 1u);
    t.Equal("version", cookie.mVersion, 1u);
    // The original leaves the last port of the list out.
    t.Equal("first port", cookie.mPorts[0], 80u);
    t.Equal("end of ports", cookie.mPorts[1], 0u);
    t.True("that port", manager.AllowsPort(80, &cookie));
    t.True("another", !manager.AllowsPort(8080, &cookie));
    t.True("added without a URL", manager.AddCookie(&cookie, nullptr));
    t.Equal("secure only", CookieHeader(manager, "http://www.site.example/p"), "-");
    t.Equal("over https", CookieHeader(manager, "https://www.site.example/p"),
            "$Version=1; k=v; $Domain=site.example; $Path=/p; $Port=80,8080");
}

void CookiesOrder(Test &t)
{
    cRZCookieManager manager;
    SetCookie(manager, "a=1; expires=Tue, 01 Jan 2036 00:00:00 GMT", "http://www.site.example/");
    SetCookie(manager, "b=2", "http://www.site.example/");
    t.Equal("both, in order", CookieHeader(manager, "http://www.site.example/x"), "a=1; b=2");
    const cRZString url("http://www.site.example/");
    cRZCookie cookie;
    t.True("second", manager.GetCookie(&url, &cookie, 1));
    t.Equal("its name", cookie.mPairs[0].first, "b");
    t.Equal("found", manager.FindSame(&cookie), 1u);
    t.True("no third", !manager.GetCookie(&url, &cookie, 2));
    std::string encoded;
    const std::string plain = "as it is";
    manager.EncodeText(&plain, &encoded);
    t.Equal("the binary form is the text", encoded, plain);
}

void MultipartForm(Test &t)
{
    // The form methods use nothing of the service: it is not built.
    alignas(cTSWebService) static unsigned char storage[sizeof(cTSWebService)];
    auto *const service = reinterpret_cast<cTSWebService *>(storage);
    std::string body;
    service->AddPart(&body, "abc", 3, "field", nullptr, nullptr);
    const std::string boundary = body.substr(2, body.find("\r\n") - 2);
    t.True("a boundary", boundary.size() > 8);
    t.Equal("plain part", body,
            "--" + boundary + "\r\nContent-Disposition: form-data; name=\"field\"\r\n\r\nabc\r\n");
    body.clear();
    service->AddPart(&body, "<x/>\0z", 6, "meta", "text/xml", "m.xml");
    t.Equal("file part", body,
            "--" + boundary +
                "\r\nContent-Disposition: form-data; name=\"meta\"; filename=\"m.xml\"\r\nContent-Type: text/xml\r\n\r\n" +
                std::string("<x/>\0z", 6) + "\r\n");
    body.clear();
    service->CloseBody(&body);
    // The original's last boundary does not end in "--".
    t.Equal("close", body, "--" + boundary + "\r\n");
}

} // namespace

Area HttpTests()
{
    return {"HTTP, URLs and cookies",
            {{"method and header names", MethodAndHeaderNames},
             {"methods from text", MethodsFromText},
             {"splitting lists", SplitsLists},
             {"header block", ParsesHeaderBlock},
             {"folded and repeated headers", HeadersFoldAndRepeat},
             {"malformed headers", MalformedHeaders},
             {"removing headers", RemovesHeaders},
             {"status lines", StatusLines},
             {"date formats", ParsesDates},
             {"date edge cases", DateEdges},
             {"dates as seconds", DateTimes},
             {"base64 groups", Base64Lengths},
             {"base64 lines", Base64Lines},
             {"URL parts", UrlsInParts},
             {"unusual URLs", UrlsOddOnes},
             {"relative URLs", UrlsResolve},
             {"building URLs", UrlsBuildAndAssign},
             {"escapes and paths", PercentAndPaths},
             {"cookies are matched", CookiesMatch},
             {"cookies are refused", CookiesRefused},
             {"cookie attributes", CookiesAttributes},
             {"cookie order", CookiesOrder},
             {"multipart forms", MultipartForm}}};
}

} // namespace golden
