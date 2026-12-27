#define _CRT_SECURE_NO_WARNINGS // _stricmp, atoi, _time64 as the original
#include "rz/cRZHTTPCookies.h"

#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZLock.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <initializer_list>
#include <iterator>

#pragma comment(linker, "/alternatename:_cRZCookieManager_Constructor=??0cRZCookieManager@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZCookieManager_Destructor=??1cRZCookieManager@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cRZCookieManager_vftable=??_7cRZCookieManager@@6B@")

namespace {

constexpr const char *kDefaultFile = "CookieData.ini";
constexpr const char *kDataSection = "CookieData";
constexpr const char *kKeyFormat = "CookieData%05u";
constexpr const char *kAdminSection = "Admin";
constexpr const char *kBinaryKey = "Binary";

constexpr uint32_t kDefaultPort = 80;
constexpr uint32_t kMaxPairs = 40;
constexpr uint32_t kMaxCookiesSent = 1000;
constexpr uint32_t kMaxCookiesLoaded = 10000;
constexpr uint32_t kMaxTextSize = 0x4000;
constexpr uint32_t kOneDay = 24 * 60 * 60;

uint32_t Now() { return static_cast<uint32_t>(_time64(nullptr)); }

bool IsCurrent(const cRZCookie &cookie, uint32_t now)
{
    return now < cookie.mExpires || cookie.mExpires == cRZCookie::kExpirySession;
}

bool IsName(const std::string &name, const char *expected) { return _stricmp(name.c_str(), expected) == 0; }
bool IsAnyName(const std::string &name, std::initializer_list<const char *> expected)
{
    return std::any_of(expected.begin(), expected.end(), [&name](const char *one) { return IsName(name, one); });
}

bool StartsWith(const std::string &text, const std::string &prefix) { return text.find(prefix) == 0; }

// Whether the host is in the domain (".maxis.com"). The first place the domain is found in the host must be its end.
bool IsInDomain(const std::string &host, const std::string &domain)
{
    const size_t at = host.find(domain);
    return at < host.size() && at == host.size() - domain.size();
}

uint32_t PortOf(const cRZURL &url) { return url.mPort != 0 ? url.mPort : kDefaultPort; }

// Whether the URL's server may set the cookie: the domain has a dot inside it, and the host is one name below it.
bool MaySet(const cRZCookie &cookie, cRZURL &url)
{
    if (cookie.mPath.empty() || !StartsWith(url.GetPath()->mString, cookie.mPath)) return false;
    const std::string &domain = cookie.mDomain;
    if (domain.size() < 3 || domain.back() == '.') return false;
    if (domain.find('.', domain.front() == '.' ? 1 : 0) == std::string::npos) return false;
    const std::string &host = url.GetHost()->mString;
    return IsInDomain(host, domain) && host.find('.') >= host.size() - domain.size();
}

} // namespace

cRZCookieManager::cRZCookieManager() : mFile(kDefaultFile) {}

cRZCookieManager::~cRZCookieManager() { cRZCookieManager::Shutdown(); }

bool cRZCookieManager::Init()
{
    if (mReady) return true;
    if (mCookies.empty()) Load();
    mReady = true;
    return true;
}

bool cRZCookieManager::Shutdown()
{
    if (!mReady) return true;
    Save();
    mCookies.clear();
    mReady = false;
    return true;
}

uint32_t cRZCookieManager::AddRef()
{
    const cRZLock lock(&mLock);
    return ++mRefCount;
}

uint32_t cRZCookieManager::Release()
{
    {
        const cRZLock lock(&mLock);
        if (mRefCount > 1) return --mRefCount;
    }
    delete this;
    return 0;
}

void cRZCookieManager::SetBinary(bool binary) { mBinary = binary; }

bool cRZCookieManager::GetFile(cRZString *path)
{
    const cRZLock lock(&mLock);
    path->mString = mFile.mString;
    return true;
}

bool cRZCookieManager::SetFile(const cRZString *path)
{
    const cRZLock lock(&mLock);
    if (path->mString != mFile.mString) {
        mFile.mString = path->mString;
        Load();
    }
    return true;
}

bool cRZCookieManager::AddCookie(const cRZCookie *cookie, const cRZString *url)
{
    const cRZLock lock(&mLock);
    if (cookie->mPairs.empty()) {
        if (cookie->mText.empty()) return false;
        cRZCookie parsed;
        parsed.mText = cookie->mText;
        ParseCookie(&parsed, url);
        // DEVIATION(ub-fix): 0x974fa7 calls itself without this check, for ever when the text is nothing but quotes.
        return !parsed.mPairs.empty() && AddCookie(&parsed, url);
    }
    if (url != nullptr) {
        cRZURL from(url);
        if (!MaySet(*cookie, from) || !AllowsPort(PortOf(from), cookie)) return false;
    }

    const uint32_t same = FindSame(cookie);
    if (same < mCookies.size()) mCookies.erase(mCookies.begin() + same);
    if (!IsCurrent(*cookie, Now())) return false;
    if (mCookies.size() >= mMaxCookies) MakeRoom(4, nullptr);
    mCookies.push_back(*cookie);
    return true;
}

bool cRZCookieManager::SetCookie(const std::string *header, const cRZString *url)
{
    if (header->empty()) return false;
    cRZCookie cookie;
    cookie.mText = *header;
    return ParseCookie(&cookie, url) && AddCookie(&cookie, url);
}

bool cRZCookieManager::Clear()
{
    const cRZLock lock(&mLock);
    mCookies.clear();
    return true;
}

bool cRZCookieManager::MakeCookieHeader(cRZURL *url, std::string *header)
{
    const cRZLock lock(&mLock);
    header->erase();
    bool hasVersion = false;
    cRZCookie *cookie;
    for (uint32_t i = 0; i < kMaxCookiesSent && FindCookie(url, &cookie, i); ++i) {
        for (size_t j = 0; j < cookie->mPairs.size(); ++j) {
            const auto &[name, value] = cookie->mPairs[j];
            if (IsAnyName(name, {"comment", "commenturl", "discard", "expires", "max-age", "secure"})) continue;
            const bool isVersion = IsName(name, "version");
            if (isVersion && hasVersion) continue;

            if (i != 0 || j != 0) header->append("; ");
            if (isVersion && !header->empty()) {
                // The version goes first, and the separator just added is taken back.
                // ORIGINAL-BUG: 0x97687f this one is not remembered, so each cookie's version is put at the front.
                header->insert(0, "$" + name + "=" + value + "; ");
                header->resize(header->size() - 2);
                continue;
            }
            if (isVersion) hasVersion = true;
            if (isVersion || IsAnyName(name, {"domain", "path", "port"})) header->push_back('$');
            header->append(name);
            header->push_back('=');
            header->append(value);
        }
    }
    return !header->empty();
}

bool cRZCookieManager::GetCookieHeader(const cRZString *url, std::string *header)
{
    cRZURL parsed(url);
    return MakeCookieHeader(&parsed, header);
}

bool cRZCookieManager::GetCookies(cRZCookie *cookies, uint32_t *count)
{
    const cRZLock lock(&mLock);
    *count = (std::min)(*count, static_cast<uint32_t>(mCookies.size()));
    std::copy_n(mCookies.begin(), *count, cookies);
    return true;
}

bool cRZCookieManager::ParseCookie(cRZCookie *cookie, const cRZString *url)
{
    const cRZLock lock(&mLock);
    const uint32_t now = Now();
    cRZURL from;
    if (url != nullptr) from.SetText(url, true);

    cookie->mPairs.clear();
    cookie->mComment.erase();
    cookie->mCommentURL.erase();
    cookie->mDomain.erase();
    cookie->mPath.erase();
    cookie->mExpires = cRZCookie::kExpirySession;
    cookie->mVersion = 0;
    cookie->mPorts[0] = 0;
    cookie->mSecure = 0;

    std::string parts[kMaxPairs];
    const uint32_t partCount = rzhttp::SplitList(&cookie->mText, parts, kMaxPairs, true, ';', true);
    for (uint32_t i = 0; i < partCount; ++i) {
        const std::string &part = parts[i];
        const size_t equals = part.find('=');
        if (equals == std::string::npos) cookie->mPairs.emplace_back(part, std::string());
        else cookie->mPairs.emplace_back(part.substr(0, equals), part.substr(equals + 1));
    }

    for (const auto &[name, value] : cookie->mPairs) {
        if (IsName(name, "Comment")) {
            cookie->mComment = value;
        } else if (IsName(name, "CommentURL")) {
            cookie->mCommentURL = value;
        } else if (IsName(name, "Domain")) {
            cookie->mDomain = value;
            if (!value.empty() && value.front() != '.') cookie->mDomain.insert(0, 1, '.');
        } else if (IsName(name, "Path")) {
            cookie->mPath = value;
        } else if (IsName(name, "Secure")) {
            cookie->mSecure = 1;
        } else if (IsName(name, "Version")) {
            cookie->mVersion = static_cast<uint32_t>(std::atoi(value.c_str()));
        } else if (IsName(name, "Discard")) {
            cookie->mExpires = cRZCookie::kExpiryDiscard;
        } else if (IsName(name, "Expires")) {
            const cRZString date(value);
            cookie->mExpires = rzhttp::TimeFromDate(&date);
            if (cookie->mExpires == 0) cookie->mExpires = now + kOneDay;
        } else if (IsName(name, "Max-Age")) {
            cookie->mExpires = now + static_cast<uint32_t>(std::atoi(value.c_str()));
        } else if (IsName(name, "Port")) {
            std::string ports[cRZCookie::kMaxPorts];
            const uint32_t count = rzhttp::SplitList(&value, ports, cRZCookie::kMaxPorts, false, ',', true);
            if (count == 0) {
                // ORIGINAL-BUG: 0x9777e4 nothing has parsed the URL yet, so its port is always taken as the default.
                cookie->mPorts[0] = PortOf(from);
                cookie->mPorts[1] = 0;
            } else {
                // ORIGINAL-BUG: 0x9777e4 the last port is left out; a cookie for one port is sent to any.
                for (uint32_t i = 0; i < count - 1; ++i) {
                    cookie->mPorts[i] = static_cast<uint32_t>(std::atoi(ports[i].c_str()));
                }
                cookie->mPorts[count - 1] = 0;
            }
        }
    }

    // What the header left out comes from the URL, and goes into the text so that a saved cookie has it.
    if (cookie->mDomain.empty() && url != nullptr) {
        cookie->mDomain = from.GetHost()->mString;
        cookie->mDomain.erase(0, cookie->mDomain.find('.')); // all of a host without a dot
        if (!cookie->mDomain.empty()) cookie->mText += ";  domain=" + cookie->mDomain;
    }
    if (cookie->mPath.empty()) {
        cookie->mPath = url != nullptr ? from.GetPath()->mString : "/";
        if (!cookie->mPath.empty()) cookie->mText += "; path=" + cookie->mPath;
    }
    return true;
}

bool cRZCookieManager::FindCookieCopy(cRZURL *url, cRZCookie *cookie, uint32_t index)
{
    const cRZLock lock(&mLock);
    cRZCookie *found;
    if (!FindCookie(url, &found, index)) return false;
    *cookie = *found;
    return true;
}

bool cRZCookieManager::GetCookie(const cRZString *url, cRZCookie *cookie, uint32_t index)
{
    cRZURL parsed(url);
    return FindCookieCopy(&parsed, cookie, index);
}

bool cRZCookieManager::RemoveSavedFile()
{
    const cRZLock lock(&mLock);
    return !cRZFile::PathExists(mFile) || PathDelete(&mFile);
}

bool cRZCookieManager::Load()
{
    const cRZLock lock(&mLock);
    mCookies.clear();
    if (!cRZFile::PathExists(mFile)) return true;

    cRZIniFile file(mFile);
    const cRZString section(kDataSection);
    cRZString value;
    const bool binary = file.GetString(cRZString(kAdminSection), cRZString(kBinaryKey), &value);
    std::string buffer(kMaxTextSize, '\0');
    for (uint32_t i = 0; i < kMaxCookiesLoaded; ++i) {
        cRZString key;
        key.Sprintf(kKeyFormat, i);
        std::string text;
        if (binary) {
            const uint32_t size = file.GetBinary(section, key, buffer.data(), kMaxTextSize);
            if (size == 0) break;
            text.assign(buffer, 0, size);
            EncodeText(&text, &text);
        } else {
            if (!file.GetString(section, key, &value)) break;
            text = value.mString;
        }
        SetCookie(&text, nullptr);
    }
    return true;
}

bool cRZCookieManager::Save()
{
    const cRZLock lock(&mLock);
    RemoveSavedFile();
    if (mCookies.empty()) return true;

    cRZIniFile file(mFile);
    const cRZString section(kDataSection);
    const uint32_t now = Now();
    if (mBinary) file.SetString(cRZString(kAdminSection), cRZString(kBinaryKey), cRZString("1"));
    uint32_t saved = 0;
    for (const cRZCookie &cookie : mCookies) {
        if (now >= cookie.mExpires) continue;
        cRZString key;
        key.Sprintf(kKeyFormat, saved++);
        if (mBinary) {
            std::string text;
            EncodeText(&cookie.mText, &text);
            file.SetBinary(section, key, text.data(), static_cast<uint32_t>(text.size()));
        } else {
            file.SetString(section, key, cRZString(cookie.mText));
        }
    }
    return true;
}

bool cRZCookieManager::FindCookie(cRZURL *url, cRZCookie **cookie, uint32_t index)
{
    const uint32_t now = Now();
    uint32_t matches = 0;
    for (cRZCookie &one : mCookies) {
        if (!IsCurrent(one, now) || (one.mSecure != 0 && url->GetKind() != cRZURL::kHttps)) continue;
        if (one.mDomain.empty() || !IsInDomain(url->GetHost()->mString, one.mDomain)) continue;
        if (one.mPath.empty() || !StartsWith(url->GetPath()->mString, one.mPath)) continue;
        if (one.mPorts[0] != 0 &&
            std::find(std::begin(one.mPorts), std::end(one.mPorts), PortOf(*url)) == std::end(one.mPorts)) {
            continue;
        }
        if (matches == index) {
            *cookie = &one;
            return true;
        }
        ++matches;
    }
    return false;
}

uint32_t cRZCookieManager::FindSame(const cRZCookie *cookie)
{
    for (size_t i = 0; i < mCookies.size(); ++i) {
        const cRZCookie &one = mCookies[i];
        if (!one.mPairs.empty() && !cookie->mPairs.empty() && one.mPairs[0].first == cookie->mPairs[0].first &&
            one.mDomain == cookie->mDomain && one.mPath == cookie->mPath) {
            return static_cast<uint32_t>(i);
        }
    }
    return 0xffffffff;
}

bool cRZCookieManager::AllowsPort(uint32_t port, const cRZCookie *cookie)
{
    if (cookie->mPorts[0] == 0) return true;
    for (const uint32_t allowed : cookie->mPorts) {
        if (allowed == 0) break;
        if (allowed == port) return true;
    }
    return false;
}

uint32_t cRZCookieManager::DropExpired()
{
    const uint32_t now = Now();
    return static_cast<uint32_t>(std::erase_if(mCookies, [now](const cRZCookie &cookie) {
        return cookie.mExpires < now && cookie.mExpires != cRZCookie::kExpirySession;
    }));
}

uint32_t cRZCookieManager::MakeRoom(uint32_t, const std::string *) { return DropExpired(); }

bool cRZCookieManager::EncodeText(const std::string *text, std::string *encoded)
{
    *encoded = std::string(*text);
    return true;
}

using Adapters = cRZCookieManagerAdapters;

cRZCookieManager *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cRZCookieManager::~cRZCookieManager();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cRZCookieManager));
    return self;
}

bool __fastcall Adapters::Init(Self *self)
{
    return self->Self::Init();
}

bool __fastcall Adapters::Shutdown(Self *self)
{
    return self->Self::Shutdown();
}

uint32_t __fastcall Adapters::AddRef(Self *self)
{
    return self->Self::AddRef();
}

uint32_t __fastcall Adapters::Release(Self *self)
{
    return self->Self::Release();
}

void __fastcall Adapters::SetBinary(Self *self, void *, bool binary)
{
    self->Self::SetBinary(binary);
}

bool __fastcall Adapters::GetFile(Self *self, void *, cRZString *path)
{
    return self->Self::GetFile(path);
}

bool __fastcall Adapters::SetFile(Self *self, void *, const cRZString *path)
{
    return self->Self::SetFile(path);
}

bool __fastcall Adapters::AddCookie(Self *self, void *, const cRZCookie *cookie, const cRZString *url)
{
    return self->Self::AddCookie(cookie, url);
}

bool __fastcall Adapters::SetCookie(Self *self, void *, const std::string *header, const cRZString *url)
{
    return self->Self::SetCookie(header, url);
}

bool __fastcall Adapters::Clear(Self *self)
{
    return self->Self::Clear();
}

bool __fastcall Adapters::MakeCookieHeader(Self *self, void *, cRZURL *url, std::string *header)
{
    return self->Self::MakeCookieHeader(url, header);
}

bool __fastcall Adapters::GetCookieHeader(Self *self, void *, const cRZString *url, std::string *header)
{
    return self->Self::GetCookieHeader(url, header);
}

bool __fastcall Adapters::GetCookies(Self *self, void *, cRZCookie *cookies, uint32_t *count)
{
    return self->Self::GetCookies(cookies, count);
}

bool __fastcall Adapters::ParseCookie(Self *self, void *, cRZCookie *cookie, const cRZString *url)
{
    return self->Self::ParseCookie(cookie, url);
}

bool __fastcall Adapters::FindCookieCopy(Self *self, void *, cRZURL *url, cRZCookie *cookie, uint32_t index)
{
    return self->Self::FindCookieCopy(url, cookie, index);
}

bool __fastcall Adapters::GetCookie(Self *self, void *, const cRZString *url, cRZCookie *cookie, uint32_t index)
{
    return self->Self::GetCookie(url, cookie, index);
}

bool __fastcall Adapters::RemoveSavedFile(Self *self)
{
    return self->Self::RemoveSavedFile();
}

bool __fastcall Adapters::Load(Self *self)
{
    return self->Self::Load();
}

bool __fastcall Adapters::Save(Self *self)
{
    return self->Self::Save();
}
