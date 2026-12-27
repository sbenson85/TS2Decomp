#pragma once
// cRZURL (0x12c bytes, no vtable; RVAs 1.18.0.187): a URL taken apart when one of its parts is first asked for. Used by
// cGZWWWSystem, the HTTP and FTP clients and the HTML window. With it, the file-URL path helpers (namespace rzurl).
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

class cRZURL {
public:
    enum Kind : uint32_t {
        kNone = 0,
        kOtherScheme = 1, // scheme:anything
        kHttp = 2,
        kHttps = 3,
        kFile = 4,
        kFtp = 5,
        kMailto = 6,
        kNews = 7, // news and nntp
        kIrc = 8,
        kRelative = 9,
    };

    cRZURL();                               // 0x9929fa: a text without a scheme is not a relative URL
    explicit cRZURL(const cRZString *text); // 0x992960
    ~cRZURL();                              // 0x974c5d
    cRZURL(const cRZURL &) = delete;
    cRZURL &operator=(const cRZURL &other); // 0x992a6e

    void SetText(const cRZString *text, bool reparse); // 0x9944c1: without `reparse` the parts are kept

    // The parts. The getters take the text apart first when that is still to be done; GetPort does not.
    cRZString *GetScheme();   // 0x99351a
    cRZString *GetUser();     // 0x993643
    cRZString *GetPassword(); // 0x993453
    cRZString *GetHost();     // 0x99357c
    cRZString *GetPath();     // 0x993324
    cRZString *GetParams();   // 0x9933ee
    cRZString *GetQuery();    // 0x9934b5
    cRZString *GetFragment(); // 0x993389
    uint32_t GetPort() const { return mPort; } // folded 0x5ccb00 (not hooked)
    uint32_t GetKind();       // 0x9935e1
    bool IsRelative();        // 0x9936a5

    // These change one part and nothing else; the text follows with BuildText.
    void SetScheme(const cRZString *scheme);     // 0x99451e
    void SetUser(const cRZString *user);         // 0x994547
    void SetPassword(const cRZString *password); // 0x9944f5
    void SetHost(const cRZString *host);         // 0x994531
    void SetPort(uint32_t port) { mPort = port; } // one body with a slot of cTSWebService, 0x1cdbab (not hooked)
    void SetPath(const cRZString *path);         // 0x994495
    void SetParams(const cRZString *params);     // 0x9944df
    void SetQuery(const cRZString *query);       // 0x994508
    void SetFragment(const cRZString *fragment); // 0x9944ab

    bool BuildText(); // 0x993755: puts the text together from the parts; always true

    // 0x992d46: becomes `text`, with what it leaves out taken from `base` ("b.htm" on "http://host/a.htm" is
    // "http://host/b.htm"). Without a base, `text` as it is; the answer is then Parse's, else true. 0x992d1c: the same.
    bool Resolve(const cRZString *text, const cRZString *base);
    bool Resolve(const cRZString *text, const cRZURL *base);

    // 0x993e3f: takes `rest` apart into the members, using it up. True when the text made sense; the answer is kept in
    // mParsed, so a text that did not is taken apart again next time.
    bool Parse(cRZString *rest);

    // The steps of Parse; each takes its part off the front of `rest`.
    bool ParseScheme(cRZString *rest);        // 0x993898
    bool ParseUserInfo(cRZString *rest);      // 0x9943e6
    bool ParseHost(cRZString *rest);          // 0x993bc2
    bool ParsePathAndQuery(cRZString *rest);  // 0x994105
    bool ParseFilePath(cRZString *rest);      // 0x993f8d
    bool ParseFtpPath(cRZString *rest);       // 0x99404f
    bool ParseAddress(cRZString *rest);       // 0x994362 mailto, news
    bool ParseOpaquePath(cRZString *rest);    // 0x9943c3

    bool mAllowRelative = true; // +0x000 a text without a scheme is a relative URL, not a guess at the host's name
    bool mParsed = false;       // +0x001
    uint32_t mKind = kNone;     // +0x004
    cRZString mText;            // +0x008
    cRZString mScheme;          // +0x028 lower case
    cRZString mUser;            // +0x048
    cRZString mPassword;        // +0x068
    cRZString mHost;            // +0x088
    cRZString mPath;            // +0x0a8
    cRZString mParams;          // +0x0c8 from the ';'
    cRZString mQuery;           // +0x0e8 from the '?'
    cRZString mFragment;        // +0x108 from the '#'
    uint32_t mPort = 0;         // +0x128 0 without one

private:
    void EnsureParsed();
    void ClearPathParts();
};
static_assert(sizeof(cRZURL) == 0x12c, "cRZURL size");
static_assert(offsetof(cRZURL, mParsed) == 1 && offsetof(cRZURL, mKind) == 4 && offsetof(cRZURL, mText) == 8 &&
                  offsetof(cRZURL, mScheme) == 0x28 && offsetof(cRZURL, mUser) == 0x48 &&
                  offsetof(cRZURL, mPassword) == 0x68 && offsetof(cRZURL, mHost) == 0x88 &&
                  offsetof(cRZURL, mPath) == 0xa8 && offsetof(cRZURL, mParams) == 0xc8 &&
                  offsetof(cRZURL, mQuery) == 0xe8 && offsetof(cRZURL, mFragment) == 0x108 &&
                  offsetof(cRZURL, mPort) == 0x128,
              "cRZURL layout");

extern "C" const uint8_t cRZURL_Constructor; // 0x992960
extern "C" const uint8_t cRZURL_DefaultConstructor; // 0x9929fa
extern "C" const uint8_t cRZURL_Destructor;  // 0x974c5d

namespace rzurl {

enum Separator : int32_t { kSlash = 0, kBackslash = 1, kColon = 2 };

// 0x992ca6 (__cdecl): every `from` in the path becomes a `to`; an unknown number counts as kSlash. Always true.
bool __cdecl ReplaceSeparators(cRZString *path, int32_t from, int32_t to);

// 0x992b2b (__cdecl): takes "." and ".." out of a URL's path: "/a/./b/../c" -> "/a/c". Always true.
bool __cdecl RemoveDotSegments(cRZString *path);

// 0x99370b (__cdecl): whether the text has no scheme.
bool __cdecl IsRelative(const cRZString *text);

// 0x993145 (__cdecl): "%41" -> "A"; a '%' before two characters that are not both hexadecimal digits gives one space for
// all three. `out` may be `text`. Always true.
bool __cdecl PercentDecode(const cRZString *text, cRZString *out);

// 0x99326b (__cdecl): a file URL's path ("/C|/a%20b.htm") as a Windows path ("C:\a b.htm"). Always true.
bool __cdecl FileURLToPath(const cRZString *urlPath, cRZString *path);

} // namespace rzurl
