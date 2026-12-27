#include "rz/cRZHTTPUrl.h"

#include "misc/HexParse.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

#pragma comment(linker, "/alternatename:_cRZURL_Constructor=??0cRZURL@@QAE@PBVcRZString@@@Z")
#pragma comment(linker, "/alternatename:_cRZURL_DefaultConstructor=??0cRZURL@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZURL_Destructor=??1cRZURL@@QAE@XZ")

namespace {

bool IsAscii(char c) { return static_cast<signed char>(c) >= 0; }
bool IsAsciiDigit(char c) { return IsAscii(c) && std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool IsAsciiHexDigit(char c) { return IsAscii(c) && std::isxdigit(static_cast<unsigned char>(c)) != 0; }
bool IsSchemeCharacter(char c)
{
    return IsAscii(c) && (std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '+' || c == '.' || c == '-');
}

bool StartsWith(const std::string &text, const char *prefix) { return text.find(prefix, 0) == 0; }

// Moves the first `length` characters of `from` to `to`.
void MoveFront(std::string &from, size_t length, std::string &to)
{
    to.assign(from, 0, length);
    from.erase(0, length);
}

uint32_t KindOfScheme(const std::string &scheme)
{
    if (scheme == "http") return cRZURL::kHttp;
    if (scheme == "https") return cRZURL::kHttps;
    if (scheme == "file") return cRZURL::kFile;
    if (scheme == "ftp") return cRZURL::kFtp;
    if (scheme == "mailto") return cRZURL::kMailto;
    if (scheme == "news" || scheme == "nntp") return cRZURL::kNews;
    if (scheme == "irc") return cRZURL::kIrc;
    return cRZURL::kNone;
}

uint32_t KindOfHostName(const std::string &text)
{
    if (StartsWith(text, "www.")) return cRZURL::kHttp;
    if (StartsWith(text, "ftp.")) return cRZURL::kFtp;
    if (StartsWith(text, "news.") || StartsWith(text, "nntp.")) return cRZURL::kNews;
    if (StartsWith(text, "irc.")) return cRZURL::kIrc;
    return cRZURL::kNone;
}

} // namespace

cRZURL::cRZURL() : mAllowRelative(false) {}

cRZURL::cRZURL(const cRZString *text) : mText(*text) {}

cRZURL::~cRZURL() {}

cRZURL &cRZURL::operator=(const cRZURL &other)
{
    if (&other == this) return *this;
    mAllowRelative = other.mAllowRelative;
    mParsed = other.mParsed;
    mKind = other.mKind;
    mText.mString = other.mText.mString;
    mScheme.mString = other.mScheme.mString;
    mUser.mString = other.mUser.mString;
    mPassword.mString = other.mPassword.mString;
    mHost.mString = other.mHost.mString;
    mPath.mString = other.mPath.mString;
    mParams.mString = other.mParams.mString;
    mQuery.mString = other.mQuery.mString;
    mFragment.mString = other.mFragment.mString;
    mPort = other.mPort;
    return *this;
}

void cRZURL::EnsureParsed()
{
    if (mParsed) return;
    cRZString rest(mText);
    Parse(&rest);
}

void cRZURL::SetText(const cRZString *text, bool reparse)
{
    if (reparse) mParsed = false;
    mText.mString = text->mString;
}

cRZString *cRZURL::GetScheme()
{
    EnsureParsed();
    return &mScheme;
}

cRZString *cRZURL::GetUser()
{
    EnsureParsed();
    return &mUser;
}

cRZString *cRZURL::GetPassword()
{
    EnsureParsed();
    return &mPassword;
}

cRZString *cRZURL::GetHost()
{
    EnsureParsed();
    return &mHost;
}

cRZString *cRZURL::GetPath()
{
    EnsureParsed();
    return &mPath;
}

cRZString *cRZURL::GetParams()
{
    EnsureParsed();
    return &mParams;
}

cRZString *cRZURL::GetQuery()
{
    EnsureParsed();
    return &mQuery;
}

cRZString *cRZURL::GetFragment()
{
    EnsureParsed();
    return &mFragment;
}

uint32_t cRZURL::GetKind()
{
    EnsureParsed();
    return mKind;
}

bool cRZURL::IsRelative()
{
    EnsureParsed();
    return mKind == kRelative;
}

void cRZURL::SetScheme(const cRZString *scheme) { mScheme.mString = scheme->mString; }
void cRZURL::SetUser(const cRZString *user) { mUser.mString = user->mString; }
void cRZURL::SetPassword(const cRZString *password) { mPassword.mString = password->mString; }
void cRZURL::SetHost(const cRZString *host) { mHost.mString = host->mString; }
void cRZURL::SetPath(const cRZString *path) { mPath.mString = path->mString; }
void cRZURL::SetParams(const cRZString *params) { mParams.mString = params->mString; }
void cRZURL::SetQuery(const cRZString *query) { mQuery.mString = query->mString; }
void cRZURL::SetFragment(const cRZString *fragment) { mFragment.mString = fragment->mString; }

void cRZURL::ClearPathParts()
{
    mPath.mString.erase();
    mParams.mString.erase();
    mQuery.mString.erase();
    mFragment.mString.erase();
}

bool cRZURL::Parse(cRZString *rest)
{
    mKind = kNone;
    mScheme.mString.erase();
    mUser.mString.erase();
    mPassword.mString.erase();
    mHost.mString.erase();
    ClearPathParts();
    mPort = 0;

    ParseScheme(rest);
    const bool hasUserInfo = mKind == kHttp || mKind == kHttps || mKind == kFtp || mKind == kIrc;
    if (hasUserInfo) ParseUserInfo(rest);
    if (hasUserInfo || mKind == kFile || mKind == kRelative) ParseHost(rest);

    switch (mKind) {
    case kOtherScheme: mParsed = ParseOpaquePath(rest); break;
    case kHttp:
    case kHttps:
    case kIrc:
    case kRelative: mParsed = ParsePathAndQuery(rest); break;
    case kFile: mParsed = ParseFilePath(rest); break;
    case kFtp: mParsed = ParseFtpPath(rest); break;
    case kMailto:
    case kNews: mParsed = ParseAddress(rest); break;
    default: mParsed = false; break;
    }
    return mParsed;
}

bool cRZURL::ParseScheme(cRZString *rest)
{
    std::string &text = rest->mString;
    std::string &scheme = mScheme.mString;
    mKind = kNone;
    scheme.erase();

    if (StartsWith(text, "URL:") || StartsWith(text, "url:")) text.erase(0, 4);

    if (StartsWith(text, "mailto:")) {
        // ORIGINAL-BUG: 0x993898 the kind stays kNone, so Parse gives up on every "mailto:" URL and loses the address.
        MoveFront(text, 6, scheme);
        text.erase(0, 1);
        return true;
    }

    const size_t schemeEnd = text.find("://");
    if (schemeEnd != std::string::npos) {
        for (size_t i = 0; i < schemeEnd; ++i) {
            scheme.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(text[i]))));
        }
        text.erase(0, schemeEnd + 1);
    }
    mKind = KindOfScheme(scheme);
    if (mKind != kNone) return true;

    if (!mAllowRelative) { // a host's name typed on its own
        mKind = KindOfHostName(text);
        text.insert(0, "//");
        return true;
    }

    mKind = kRelative;
    const size_t colon = text.find(':');
    if (colon == std::string::npos || colon == 0) return true;
    for (size_t i = 0; i < colon; ++i) {
        if (!IsSchemeCharacter(text[i])) return true;
    }
    mKind = kOtherScheme;
    MoveFront(text, colon, scheme);
    text.erase(0, 1);
    return true;
}

bool cRZURL::ParseUserInfo(cRZString *rest)
{
    std::string &text = rest->mString;
    std::string &user = mUser.mString;
    user.erase();
    mPassword.mString.erase();
    if (!StartsWith(text, "//")) return true;
    const size_t at = text.find('@');
    if (at == std::string::npos) return true;

    // ORIGINAL-BUG: 0x9943e6 the "//" goes with the user's name, so ParseHost then finds no host and the host's name
    // becomes the start of the path.
    MoveFront(text, at, user);
    text.erase(0, 1);
    const size_t colon = user.find(':');
    if (colon != std::string::npos) {
        mPassword.mString.assign(user, colon + 1);
        user.erase(colon);
    }
    return true;
}

bool cRZURL::ParseHost(cRZString *rest)
{
    std::string &text = rest->mString;
    std::string &host = mHost.mString;
    host.erase();
    mPort = 0;
    if (!StartsWith(text, "//")) return true;
    text.erase(0, 2);
    if (mKind == kFile) return true;

    const size_t colon = text.find(':');
    const size_t slash = text.find('/');
    if (colon < slash) {
        size_t portEnd = colon + 1;
        while (portEnd < text.size() && IsAsciiDigit(text[portEnd])) ++portEnd;
        // DEVIATION(ub-fix): 0x993bc2 keeps 15 digits of the port and then writes the terminator past its buffer when
        // there are more; ours stops at 15.
        constexpr size_t kMaxPortDigits = 15;
        const std::string digits = text.substr(colon + 1, (std::min)(portEnd - colon - 1, kMaxPortDigits));
        if (!digits.empty()) mPort = static_cast<uint32_t>(std::atoi(digits.c_str()));
        host.assign(text, 0, colon);
        text.erase(0, portEnd);
        return true;
    }
    if (slash != std::string::npos) {
        MoveFront(text, slash, host);
        return true;
    }
    if (mKind == kHttp || mKind == kHttps) { // "//host?query"
        for (const char terminator : {';', '?', '#'}) {
            const size_t end = text.find(terminator);
            if (end != std::string::npos) MoveFront(text, end, host);
            if (!host.empty()) return true;
        }
    }
    MoveFront(text, text.size(), host);
    return true;
}

bool cRZURL::ParsePathAndQuery(cRZString *rest)
{
    std::string &text = rest->mString;
    std::string &path = mPath.mString;
    ClearPathParts();
    if (text.empty()) {
        if (mKind != kRelative) path = '/';
        return true;
    }

    // Takes [begin, end) as one part; what stands before the first part is the path.
    const auto takePart = [&text, &path](size_t begin, size_t end, std::string &part) {
        if (path.empty()) path.assign(text, 0, begin);
        part.assign(text, begin, end - begin);
        text.erase(0, end);
    };
    size_t query = text.find('?');
    size_t fragment = text.find('#');
    const size_t params = text.find(';');
    if (params < query && params < fragment) {
        takePart(params, (std::min)(query != std::string::npos ? query : fragment, text.size()), mParams.mString);
        query = text.find('?');
        fragment = text.find('#');
    }
    if (query < fragment) {
        takePart(query, (std::min)(fragment, text.size()), mQuery.mString);
        fragment = text.find('#');
    }
    if (fragment != std::string::npos) takePart(fragment, text.size(), mFragment.mString);
    if (path.empty()) path = text;
    text.erase();
    return true;
}

bool cRZURL::ParseFilePath(cRZString *rest)
{
    std::string &text = rest->mString;
    // Never so after ParseHost, which leaves a file URL's host in the path.
    if (mHost.mString == "localhost") mHost.mString.erase();
    if (text.size() > 2 && text[0] == '/' && std::isalpha(static_cast<unsigned char>(text[1])) != 0 && text[2] == ':') {
        text.erase(0, 1); // "/C:/..."
    }
    mParams.mString.erase();
    mQuery.mString.erase();
    mFragment.mString.erase();
    mPath.mString = text;
    text.erase();
    return true;
}

bool cRZURL::ParseFtpPath(cRZString *rest)
{
    std::string &text = rest->mString;
    ClearPathParts();
    // ORIGINAL-BUG: 0x99404f for "ftp://host" the '/' goes to `rest`, which is then emptied: the path stays empty, where
    // ParsePathAndQuery makes it "/".
    const size_t params = text.find(';');
    mPath.mString.assign(text, 0, params);
    if (params != std::string::npos) mParams.mString.assign(text, params);
    text.erase();
    return true;
}

bool cRZURL::ParseAddress(cRZString *rest)
{
    ClearPathParts();
    mPath.mString = rest->mString;
    rest->mString.erase();
    return !mPath.mString.empty();
}

bool cRZURL::ParseOpaquePath(cRZString *rest)
{
    mPath.mString = rest->mString;
    rest->mString.erase();
    return true;
}

bool cRZURL::BuildText()
{
    EnsureParsed();
    std::string &text = mText.mString;
    text = mScheme.mString;
    text.push_back(':');
    if (mKind != kMailto) text += "//";
    if (!mUser.mString.empty() || !mPassword.mString.empty()) {
        text += mUser.mString;
        if (!mPassword.mString.empty()) {
            text.push_back(':');
            text += mUser.mString; // ORIGINAL-BUG: 0x9937f9 the user's name again where the password belongs
        }
        text.push_back('@');
    }
    text += mHost.mString;
    if (mPort != 0) {
        char port[16];
        std::snprintf(port, sizeof port, ":%u", mPort);
        text += port;
    }
    text += mPath.mString;
    text += mParams.mString;
    text += mQuery.mString;
    text += mFragment.mString;
    return true;
}

// 0x992d1c
bool cRZURL::Resolve(const cRZString *text, const cRZURL *base)
{
    return Resolve(text, base != nullptr ? &base->mText : nullptr);
}

// 0x992d46
bool cRZURL::Resolve(const cRZString *text, const cRZString *base)
{
    // The parts left out here go with the next Parse.
    mParsed = false;
    mKind = kNone;
    mPort = 0;
    mText.mString.erase();
    mScheme.mString.erase();
    mPassword.mString.erase();
    mHost.mString.erase();
    mPath.mString.erase();

    if (base == nullptr || base->mString.empty()) {
        cRZString rest(*text);
        mText.mString = text->mString;
        return Parse(&rest);
    }
    if (text->mString.empty()) {
        mText.mString = base->mString;
        return true;
    }

    cRZString rest(*text);
    cRZURL url(&rest);
    url.Parse(&rest);
    const cRZString noText;
    url.SetText(&noText, false);
    cRZString baseRest(*base);
    cRZURL baseURL(&baseRest);
    baseURL.Parse(&baseRest);

    if (!url.GetScheme()->mString.empty()) {
        mText.mString = text->mString;
        return true;
    }
    url.SetScheme(baseURL.GetScheme());
    if (url.GetHost()->mString.empty()) url.SetHost(baseURL.GetHost());
    if (url.GetUser()->mString.empty()) url.SetUser(baseURL.GetUser());
    if (url.GetPassword()->mString.empty()) url.SetPassword(baseURL.GetPassword());
    if (url.GetPort() == 0) url.SetPort(baseURL.GetPort());

    const std::string &path = url.GetPath()->mString;
    if (path.empty()) {
        url.SetPath(baseURL.GetPath());
        if (url.GetParams()->mString.empty()) {
            url.SetParams(baseURL.GetParams());
            if (url.GetQuery()->mString.empty()) {
                url.SetQuery(baseURL.GetQuery());
                if (url.GetFragment()->mString.empty()) url.SetFragment(baseURL.GetFragment());
            }
        }
    } else if (path.front() != '/') {
        cRZString joined(*baseURL.GetPath());
        const size_t slash = joined.mString.find_last_of('/');
        if (slash != std::string::npos) joined.mString.erase(slash + 1);
        joined.mString += path;
        rzurl::RemoveDotSegments(&joined);
        url.SetPath(&joined);
    }
    url.BuildText();
    // ORIGINAL-BUG: 0x9930ad the kind comes along as it was for `text` alone, so the full URL still says kRelative.
    *this = url;
    return true;
}

namespace rzurl {

bool __cdecl RemoveDotSegments(cRZString *path)
{
    std::string &text = path->mString;
    // ORIGINAL-BUG: 0x992b7a the search goes on one character after the "./" just taken out, so the second of two in a row
    // ("a/././b") stays.
    for (size_t at = text.find("./"); at != std::string::npos; at = text.find("./", at + 1)) {
        const bool isParent = at != 0 && text[at - 1] == '.';
        if (!isParent) text.erase(at, 2);
    }
    if (!text.empty() && text.back() == '.' && (text.size() == 1 || text[text.size() - 2] == '/')) text.pop_back();

    // Where the segment that ends at `end` starts.
    const auto segmentStart = [&text](size_t end) {
        while (end != 0 && text[end - 1] != '/') --end;
        return end;
    };
    if (text.size() < 4) return true;
    for (size_t at = text.find("/../"); at != std::string::npos; at = text.find("/../")) {
        if (at == 0) {
            text.erase(0, 3);
            continue;
        }
        const size_t start = segmentStart(at);
        text.erase(start, at + 4 - start);
    }
    if (text.size() >= 4 && text.compare(text.size() - 3, 3, "/..") == 0) text.erase(segmentStart(text.size() - 3));
    return true;
}

bool __cdecl IsRelative(const cRZString *text) { return cRZURL(text).IsRelative(); }

bool __cdecl ReplaceSeparators(cRZString *path, int32_t from, int32_t to)
{
    const auto character = [](int32_t separator) {
        switch (separator) {
        case kBackslash: return '\\';
        case kColon: return ':';
        default: return '/';
        }
    };
    std::string &text = path->mString;
    std::replace(text.begin(), text.end(), character(from), character(to));
    return true;
}

bool __cdecl PercentDecode(const cRZString *text, cRZString *out)
{
    const std::string &in = text->mString;
    std::string decoded;
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] != '%' || i + 2 >= in.size()) {
            decoded.push_back(in[i]);
            continue;
        }
        const char digits[3] = {in[i + 1], in[i + 2], '\0'};
        const bool valid = IsAsciiHexDigit(digits[0]) && IsAsciiHexDigit(digits[1]);
        decoded.push_back(valid ? static_cast<char>(hexparse::ParseHex32(digits)) : ' ');
        i += 2;
    }
    out->mString = decoded;
    return true;
}

bool __cdecl FileURLToPath(const cRZString *urlPath, cRZString *path)
{
    cRZString result(*urlPath);
    std::string &text = result.mString;
    if (text.size() > 2 && text[0] == '/' && text[2] == '|') { // "/C|/..."
        text[2] = ':';
        text.erase(0, 1);
    }
    PercentDecode(&result, &result);
    ReplaceSeparators(&result, kSlash, kBackslash);
    path->mString = result.mString;
    return true;
}

} // namespace rzurl
