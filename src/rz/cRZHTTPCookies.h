#pragma once
// cRZCookieManager (0x48 bytes; RVAs 1.18.0.187): the cookies cGZWWWSystem's HTTP requests send and receive, kept in
// "CookieData.ini" between sessions. A cookie is stored as the text of its Set-Cookie header with the domain and path
// filled in, and parsed again when it is loaded.
#include "game/owned.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZHTTPMessage.h"
#include "rz/cRZHTTPUrl.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct cRZCookie {
    static constexpr uint32_t kMaxPorts = 16;
    static constexpr uint32_t kExpiryDiscard = 1; // as if expired: never kept
    static constexpr uint32_t kExpirySession = 2; // sent until the end of the session, not saved

    // The compiler's own: constructor 0x9748a1, destructor 0x974b3a, assignment 0x974ddd.
    // DEVIATION(init): 0x9748a1 constructs the texts and the list only; ParseCookie then stores the other members.
    cRZCookie() = default;

    std::string mText;                       // +0x00 the header, with the domain and path added when it had none
    std::vector<rzhttp::HeaderField> mPairs; // +0x18 every "name=value" of it; the first is the cookie's own
    std::string mComment;                    // +0x24
    std::string mCommentURL;                 // +0x3c
    std::string mDomain;                     // +0x54 starts with a '.'
    std::string mPath;                       // +0x6c
    uint32_t mVersion = 0;                   // +0x84
    uint32_t mExpires = kExpirySession;      // +0x88 one of the two above, or seconds since 1970
    uint32_t mPorts[kMaxPorts] = {};         // +0x8c up to a 0; none: any port
    uint32_t mSecure = 0;                    // +0xcc 1: for https URLs only
};
static_assert(sizeof(cRZCookie) == 0xd0, "cRZCookie size");
static_assert(offsetof(cRZCookie, mPairs) == 0x18 && offsetof(cRZCookie, mComment) == 0x24 &&
                  offsetof(cRZCookie, mCommentURL) == 0x3c && offsetof(cRZCookie, mDomain) == 0x54 &&
                  offsetof(cRZCookie, mPath) == 0x6c && offsetof(cRZCookie, mVersion) == 0x84 &&
                  offsetof(cRZCookie, mExpires) == 0x88 && offsetof(cRZCookie, mPorts) == 0x8c &&
                  offsetof(cRZCookie, mSecure) == 0xcc,
              "cRZCookie layout");

class cRZCookieManager {
public:
    static constexpr uint32_t kVTable = 0xe5b7e8; // the game's
    static const void *OwnVTable();

    cRZCookieManager();          // 0x974ad4
    virtual ~cRZCookieManager(); // slot 0, 0x974f85 (the body 0x974c2f)
    cRZCookieManager(const cRZCookieManager &) = delete;
    cRZCookieManager &operator=(const cRZCookieManager &) = delete;

    virtual bool Init();     // slot 1, 0x976dbd: loads the file unless there are cookies already
    virtual bool Shutdown(); // slot 2, 0x97859e: saves
    virtual uint32_t AddRef();                    // slot 3, 0x975a9c
    virtual uint32_t Release();                   // slot 4, 0x977fb6
    virtual void SetBinary(bool binary);          // slot 5, 0x978548: how Save writes the texts
    virtual bool GetFile(cRZString *path);        // slot 6, 0x9764a0
    virtual bool SetFile(const cRZString *path);  // slot 7, 0x97849d: another file is loaded at once

    // slot 8, 0x974fa7: keeps the cookie, in place of the one with the same name, domain and path. With a URL, only if
    // its server may set the cookie. Without pairs, the cookie's text is parsed first.
    virtual bool AddCookie(const cRZCookie *cookie, const cRZString *url);
    // slot 9, 0x9753b8: the same from a Set-Cookie header.
    virtual bool SetCookie(const std::string *header, const cRZString *url);
    virtual bool Clear(); // slot 10, 0x977fed
    // slots 11, 12 (0x97687f, 0x976b51): the "Cookie" header's value for the URL; false without cookies for it.
    virtual bool MakeCookieHeader(cRZURL *url, std::string *header);
    virtual bool GetCookieHeader(const cRZString *url, std::string *header);
    virtual bool GetCookies(cRZCookie *cookies, uint32_t *count); // slot 13, 0x976402: at most `*count`
    // slot 14, 0x9777e4: fills in the other members from the text; the URL is the one it came from, or null.
    virtual bool ParseCookie(cRZCookie *cookie, const cRZString *url);
    // slots 15, 16 (0x9767f3, 0x97683b): a copy of the `index`th cookie for the URL.
    virtual bool FindCookieCopy(cRZURL *url, cRZCookie *cookie, uint32_t index);
    virtual bool GetCookie(const cRZString *url, cRZCookie *cookie, uint32_t index);
    virtual bool RemoveSavedFile(); // slot 17, 0x975c56: true when there is no file
    virtual bool Load();            // slot 18, 0x977dbf
    virtual bool Save();            // slot 19, 0x9785bc

    // 0x9764cf: the `index`th of the cookies to send to the URL.
    bool FindCookie(cRZURL *url, cRZCookie **cookie, uint32_t index);
    // 0x976bf8: the cookie with the same name, domain and path; -1 without one.
    uint32_t FindSame(const cRZCookie *cookie);
    // 0x976ddb: whether the cookie may be used with the port.
    bool AllowsPort(uint32_t port, const cRZCookie *cookie);
    uint32_t DropExpired(); // 0x97804a: how many
    // 0x9780c6: drops the expired cookies, and returns how many.
    // DEVIATION(ub-fix): when fewer than half of `count` were, 0x9780c6 goes on to look for the oldest cookies (those of
    // `domain` spared), but drops none of them and never ends.
    uint32_t MakeRoom(uint32_t count, const std::string *domain);

    // 0x975c8d: the text as the "binary" file keeps it, or back. Nothing is changed. Always true.
    bool EncodeText(const std::string *text, std::string *encoded);

    bool mReady = false;                // +0x04 between Init and Shutdown
    uint32_t mRefCount = 0;             // +0x08
    bool mBinary = false;               // +0x0c
    uint32_t mMaxCookies = 0x4000;      // +0x10
    cRZCriticalSection mLock;           // +0x14
    std::vector<cRZCookie> mCookies;    // +0x1c
    cRZString mFile;                    // +0x28
};
static_assert(sizeof(cRZCookieManager) == 0x48, "cRZCookieManager size");
static_assert(offsetof(cRZCookieManager, mReady) == 4 && offsetof(cRZCookieManager, mBinary) == 0xc &&
                  offsetof(cRZCookieManager, mLock) == 0x14 && offsetof(cRZCookieManager, mCookies) == 0x1c &&
                  offsetof(cRZCookieManager, mFile) == 0x28,
              "cRZCookieManager layout");

extern "C" const uint8_t cRZCookieManager_Constructor; // 0x974ad4
extern "C" const uint8_t cRZCookieManager_Destructor;  // 0x974c2f
extern "C" const OwnedVTable ts2_cRZCookieManager_vftable;
inline const void *cRZCookieManager::OwnVTable() { return &ts2_cRZCookieManager_vftable; }

struct cRZCookieManagerAdapters {
    using Self = cRZCookieManager;

    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall Init(Self *self);
    static bool __fastcall Shutdown(Self *self);
    static uint32_t __fastcall AddRef(Self *self);
    static uint32_t __fastcall Release(Self *self);
    static void __fastcall SetBinary(Self *self, void *, bool binary);
    static bool __fastcall GetFile(Self *self, void *, cRZString *path);
    static bool __fastcall SetFile(Self *self, void *, const cRZString *path);
    static bool __fastcall AddCookie(Self *self, void *, const cRZCookie *cookie, const cRZString *url);
    static bool __fastcall SetCookie(Self *self, void *, const std::string *header, const cRZString *url);
    static bool __fastcall Clear(Self *self);
    static bool __fastcall MakeCookieHeader(Self *self, void *, cRZURL *url, std::string *header);
    static bool __fastcall GetCookieHeader(Self *self, void *, const cRZString *url, std::string *header);
    static bool __fastcall GetCookies(Self *self, void *, cRZCookie *cookies, uint32_t *count);
    static bool __fastcall ParseCookie(Self *self, void *, cRZCookie *cookie, const cRZString *url);
    static bool __fastcall FindCookieCopy(Self *self, void *, cRZURL *url, cRZCookie *cookie, uint32_t index);
    static bool __fastcall GetCookie(Self *self, void *, const cRZString *url, cRZCookie *cookie, uint32_t index);
    static bool __fastcall RemoveSavedFile(Self *self);
    static bool __fastcall Load(Self *self);
    static bool __fastcall Save(Self *self);
};
